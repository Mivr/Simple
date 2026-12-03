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

static blobs_stream *free_slot(blobs *store) {
    for (uint32_t index = 0; index < BLOBS_STREAMS; index++) {
        if (store->streams[index].state == BLOBS_STREAM_FREE) return &store->streams[index];
    }
    return NULL;
}

static core_str_t staging_name(blobs_name *name, const blobs_stream *slot) {
    return blobs_part_name(name, (uint16_t)(slot->system + 1u), slot->stream);
}

static ports_kfs_err_t drop_staging(blobs *store, const blobs_stream *slot) {
    blobs_name name;
    ports_kfs_t files = store->config.files;
    return files.ops->remove(files.ctx, staging_name(&name, slot));
}

static void free_stream(blobs *store, blobs_stream *slot) {
    (void)drop_staging(store, slot);
    memset(slot, 0, sizeof *slot);
}

static void answer_failure(blobs *store, const blobs_stream *slot, uint8_t outcome) {
    io_blob_stored record = blobs_stored_record(slot->stream, slot->received, slot->system, IO_SOURCE_PARTS);
    record.outcome = outcome;
    blobs_answer(store, slot->row, &record);
}

void blobs_end_stream(blobs *store, blobs_stream *slot, uint8_t outcome) {
    blobs_stream ended = *slot;
    free_stream(store, slot);
    answer_failure(store, &ended, outcome);
}

static uint8_t part_refusal(blobs *store, const blobs_stream *slot, const io_blob_part *part) {
    if (slot->parts >= BLOBS_PARTS_MAX) return IO_STORED_LIMIT;
    if (slot->received > BLOBS_BYTES_MAX || part->bytes > BLOBS_BYTES_MAX - slot->received) return IO_STORED_LIMIT;
    return blobs_room(store, part->bytes) ? IO_STORED_OK : IO_STORED_DISK;
}

static void add_part(blobs *store, blobs_stream *slot, const io_blob_part *part, const unsigned char *content) {
    blobs_name name;
    ports_kfs_t files = store->config.files;
    uint8_t refusal = part_refusal(store, slot, part);
    if (refusal == IO_STORED_OK &&
        files.ops->append_sync(files.ctx, staging_name(&name, slot), content, part->bytes) != PORTS_KFS_OK) {
        refusal = IO_STORED_DISK;
    }
    if (refusal != IO_STORED_OK) {
        blobs_end_stream(store, slot, refusal);
        return;
    }
    slot->parts++;
    slot->received += part->bytes;
    slot->idle_ms = 0;
}

static bool part_sound(blobs *store, const evhost_delivery *delivery, const io_blob_part *part) {
    if (part->bytes < 1u || part->bytes > IO_BLOB_PART_MAX) return false;
    if (delivery->head.len != IO_BLOB_PART_BYTES + part->bytes) return false;
    return part->starts == evhost_starts(store->config.host);
}

static uint8_t opening_refusal(blobs *store, const evhost_delivery *delivery, const io_blob_part *part,
                               const blobs_stream *opening) {
    ports_kfs_err_t removed;
    if (!part_sound(store, delivery, part)) return IO_STORED_REFUSED;
    if (free_slot(store) == NULL) return IO_STORED_LIMIT;
    removed = drop_staging(store, opening);
    return removed == PORTS_KFS_OK || removed == PORTS_KFS_E_NOT_FOUND ? IO_STORED_OK : IO_STORED_DISK;
}

static void first_part(blobs *store, uint8_t row, const evhost_delivery *delivery, const io_blob_part *part) {
    blobs_stream opening = {.stream = part->stream, .system = delivery->system, .row = row, .state = BLOBS_STREAM_OPEN};
    uint8_t refusal = opening_refusal(store, delivery, part, &opening);
    blobs_stream *slot;
    if (refusal != IO_STORED_OK) {
        answer_failure(store, &opening, refusal);
        return;
    }
    slot = free_slot(store);
    *slot = opening;
    add_part(store, slot, part, delivery->payload + IO_BLOB_PART_BYTES);
}

static void take_part(blobs *store, uint8_t row, const evhost_delivery *delivery) {
    io_blob_part part;
    blobs_stream *slot;
    if (delivery->head.len < IO_BLOB_PART_BYTES) return;
    memcpy(&part, delivery->payload, sizeof part);
    slot = stream_of(store, delivery->system, part.stream);
    if (slot == NULL && part.index == 0) {
        first_part(store, row, delivery, &part);
        return;
    }
    if (slot == NULL || slot->row != row) return;
    if (!part_sound(store, delivery, &part) || part.index != slot->parts) {
        blobs_end_stream(store, slot, IO_STORED_REFUSED);
        return;
    }
    add_part(store, slot, &part, delivery->payload + IO_BLOB_PART_BYTES);
}

static bool close_sound(blobs *store, const blobs_stream *slot, const evhost_delivery *delivery, const io_blob_close *close) {
    if (delivery->head.len != IO_BLOB_CLOSE_BYTES || close->reserved != 0) return false;
    if (close->starts != evhost_starts(store->config.host)) return false;
    return close->parts == slot->parts && close->bytes == slot->received;
}

static void finish_stream(blobs *store, blobs_stream *slot) {
    unsigned char digest[IO_HASH_BYTES];
    blobs_name name;
    io_blob_stored record;
    size_t got = 0;
    ports_kfs_t files = store->config.files;
    bool kept = files.ops->read_all(files.ctx, staging_name(&name, slot), store->work, BLOBS_BYTES_MAX, &got) == PORTS_KFS_OK;
    kept = kept && got == slot->received && blobs_hash(store->work, (uint32_t)got, digest);
    if (!kept || !blobs_keep(store, store->work, (uint32_t)got, digest)) {
        blobs_end_stream(store, slot, IO_STORED_DISK);
        return;
    }
    record = blobs_stored_record(slot->stream, got, slot->system, IO_SOURCE_PARTS);
    memcpy(record.hash, digest, IO_HASH_BYTES);
    blobs_answer(store, slot->row, &record);
    free_stream(store, slot);
}

static void take_close(blobs *store, uint8_t row, const evhost_delivery *delivery) {
    io_blob_close close;
    blobs_stream *slot;
    if (delivery->head.len < IO_BLOB_CLOSE_BYTES) return;
    memcpy(&close, delivery->payload, sizeof close);
    slot = stream_of(store, delivery->system, close.stream);
    if (slot == NULL || slot->row != row) return;
    if (!close_sound(store, slot, delivery, &close)) {
        blobs_end_stream(store, slot, IO_STORED_REFUSED);
        return;
    }
    finish_stream(store, slot);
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

void blobs_expire(blobs *store, uint32_t away_ms) {
    for (uint32_t index = 0; index < BLOBS_STREAMS; index++) {
        blobs_stream *slot = &store->streams[index];
        if (slot->state == BLOBS_STREAM_FREE) continue;
        if (slot->idle_ms >= BLOBS_STREAM_IDLE_MS || away_ms >= BLOBS_STREAM_IDLE_MS - slot->idle_ms) {
            blobs_end_stream(store, slot, IO_STORED_EXPIRED);
            continue;
        }
        slot->idle_ms += away_ms;
    }
}

uint32_t blobs_due_ms(const blobs *store) {
    uint32_t due = UINT32_MAX;
    for (uint32_t index = 0; index < BLOBS_STREAMS; index++) {
        const blobs_stream *slot = &store->streams[index];
        uint32_t left;
        if (slot->state == BLOBS_STREAM_FREE) continue;
        left = slot->idle_ms >= BLOBS_STREAM_IDLE_MS ? 0u : BLOBS_STREAM_IDLE_MS - slot->idle_ms;
        due = left < due ? left : due;
    }
    return due;
}
