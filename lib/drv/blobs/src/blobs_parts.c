#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/blobs/src/blobs_internal.h"

static blobs_stream *stream_of(blobs *store, uint16_t system, uint64_t stream) {
    for (uint32_t index = 0; index < BLOBS_STREAMS; index++) {
        blobs_stream *slot = &store->streams[index];
        if (slot->state != BLOBS_STREAM_FREE && slot->system == system && slot->stream == stream) return slot;
    }
    return NULL;
}

static core_str_t staging_name(blobs_name *name, const blobs_stream *slot) {
    return blobs_part_name(name, (uint16_t)(slot->system + 1u), slot->stream);
}

static void drop_staging(blobs *store, const blobs_stream *slot) {
    blobs_name name;
    ports_kfs_t files = store->config.files;
    (void)files.ops->remove(files.ctx, staging_name(&name, slot));
}

static void break_stream(blobs *store, blobs_stream *slot) {
    drop_staging(store, slot);
    slot->state = BLOBS_STREAM_BROKEN;
}

static void end_stream(blobs *store, blobs_stream *slot) {
    drop_staging(store, slot);
    memset(slot, 0, sizeof *slot);
}

static blobs_stream *open_stream(blobs *store, uint8_t row, uint16_t system, uint64_t stream) {
    blobs_name name;
    ports_kfs_t files = store->config.files;
    blobs_stream *slot = NULL;
    ports_kfs_err_t removed;
    for (uint32_t index = 0; index < BLOBS_STREAMS && slot == NULL; index++) {
        if (store->streams[index].state == BLOBS_STREAM_FREE) slot = &store->streams[index];
    }
    if (slot == NULL) return NULL;
    *slot = (blobs_stream){.stream = stream, .system = system, .row = row, .state = BLOBS_STREAM_OPEN};
    removed = files.ops->remove(files.ctx, staging_name(&name, slot));
    if (removed == PORTS_KFS_OK || removed == PORTS_KFS_E_NOT_FOUND) return slot;
    memset(slot, 0, sizeof *slot);
    return NULL;
}

static bool part_fits(blobs *store, const blobs_stream *slot, const io_blob_part *part) {
    if (slot->state != BLOBS_STREAM_OPEN || part->index != slot->parts || slot->parts >= BLOBS_PARTS_MAX) return false;
    if (slot->received > BLOBS_BYTES_MAX || part->bytes > BLOBS_BYTES_MAX - slot->received) return false;
    return blobs_room(store, part->bytes);
}

static void add_part(blobs *store, blobs_stream *slot, const io_blob_part *part, const unsigned char *content) {
    blobs_name name;
    ports_kfs_t files = store->config.files;
    if (!part_fits(store, slot, part)) {
        break_stream(store, slot);
        return;
    }
    if (files.ops->append_sync(files.ctx, staging_name(&name, slot), content, part->bytes) != PORTS_KFS_OK) {
        break_stream(store, slot);
        return;
    }
    slot->parts++;
    slot->received += part->bytes;
}

static bool part_sound(blobs *store, const evhost_delivery *delivery, const io_blob_part *part) {
    if (part->bytes < 1u || part->bytes > IO_BLOB_PART_MAX) return false;
    if (delivery->head.len != IO_BLOB_PART_BYTES + part->bytes) return false;
    return part->starts == evhost_starts(store->config.host);
}

static void take_part(blobs *store, uint8_t row, const evhost_delivery *delivery) {
    io_blob_part part;
    blobs_stream *slot;
    if (delivery->head.len < IO_BLOB_PART_BYTES) return;
    memcpy(&part, delivery->payload, sizeof part);
    slot = stream_of(store, delivery->system, part.stream);
    if (slot != NULL && slot->row != row) return;
    if (!part_sound(store, delivery, &part)) {
        if (slot != NULL) break_stream(store, slot);
        return;
    }
    if (slot == NULL && part.index == 0) slot = open_stream(store, row, delivery->system, part.stream);
    if (slot != NULL) add_part(store, slot, &part, delivery->payload + IO_BLOB_PART_BYTES);
}

static bool close_sound(blobs *store, const blobs_stream *slot, const evhost_delivery *delivery, const io_blob_close *close) {
    if (delivery->head.len != IO_BLOB_CLOSE_BYTES || close->reserved != 0) return false;
    if (close->starts != evhost_starts(store->config.host)) return false;
    return slot->state == BLOBS_STREAM_OPEN && close->parts == slot->parts && close->bytes == slot->received;
}

static void finish_stream(blobs *store, uint8_t row, const blobs_stream *slot) {
    unsigned char digest[IO_HASH_BYTES];
    blobs_name name;
    io_blob_stored record;
    size_t got = 0;
    ports_kfs_t files = store->config.files;
    if (files.ops->read_all(files.ctx, staging_name(&name, slot), store->work, BLOBS_BYTES_MAX, &got) != PORTS_KFS_OK) return;
    if (got != slot->received || !blobs_hash(store->work, (uint32_t)got, digest)) return;
    if (!blobs_keep(store, store->work, (uint32_t)got, digest)) return;
    record = blobs_stored_record(slot->stream, got, slot->system, IO_SOURCE_PARTS);
    memcpy(record.hash, digest, IO_HASH_BYTES);
    blobs_answer(store, row, &record);
}

static void take_close(blobs *store, uint8_t row, const evhost_delivery *delivery) {
    io_blob_close close;
    blobs_stream *slot;
    if (delivery->head.len < IO_BLOB_CLOSE_BYTES) return;
    memcpy(&close, delivery->payload, sizeof close);
    slot = stream_of(store, delivery->system, close.stream);
    if (slot == NULL || slot->row != row) return;
    if (close_sound(store, slot, delivery, &close)) finish_stream(store, row, slot);
    end_stream(store, slot);
}

bool blobs_take(void *self, const evhost_delivery *delivery) {
    blobs *store = self;
    bool is_close = false;
    uint8_t row;
    if (store == NULL || delivery == NULL || !store->ready) return false;
    if (delivery->again || delivery->payload == NULL) return true;
    row = blobs_row_taking(store, delivery->system, delivery->head.kind, &is_close);
    if (row == BLOBS_NO_ROW) return true;
    if (is_close) take_close(store, row, delivery);
    else take_part(store, row, delivery);
    return true;
}
