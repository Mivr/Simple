#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/blobs/src/blobs_internal.h"

static drv_push_rc push_pending(blobs *store, const blobs_pending *pending) {
    evhost_input input = {.system = pending->system, .kind = pending->kind, .len = (uint32_t)sizeof pending->record,
                          .payload = &pending->record};
    return drv_inlet_push(&store->inlet, &input);
}

void blobs_answers_flush(blobs *store) {
    if (drv_inlet_retry(&store->inlet) != DRV_PUSHED) return;
    while (store->pending_count > 0 && !drv_inlet_holding(&store->inlet)) {
        blobs_pending pending = store->pending[store->pending_first % BLOBS_ANSWERS];
        store->pending_first = (store->pending_first + 1u) % BLOBS_ANSWERS;
        store->pending_count--;
        if (push_pending(store, &pending) == DRV_STOPPED) return;
    }
}

void blobs_answer(blobs *store, uint8_t row, const io_blob_stored *record) {
    blobs_pending pending = {.record = *record, .system = store->kinds[row].system, .kind = store->kinds[row].stored_kind};
    blobs_answers_flush(store);
    if (store->pending_count == 0 && !drv_inlet_holding(&store->inlet)) {
        (void)push_pending(store, &pending);
        return;
    }
    if (store->pending_count >= BLOBS_ANSWERS) return;
    store->pending[(store->pending_first + store->pending_count) % BLOBS_ANSWERS] = pending;
    store->pending_count++;
}

io_blob_stored blobs_stored_record(uint64_t stream, uint64_t bytes, uint16_t system, uint8_t source) {
    io_blob_stored record;
    memset(&record, 0, sizeof record);
    record.stream = stream;
    record.bytes = bytes;
    record.system = (uint16_t)(system + 1u);
    record.source = source;
    return record;
}

static bool put_valid(const blobs_put_request *put) {
    if (put->system >= EV_MAX_SYSTEMS) return false;
    if (put->source < IO_SOURCE_DRIVER || put->source > IO_SOURCE_PARTS) return false;
    for (uint32_t index = 0; index < sizeof put->reserved; index++) {
        if (put->reserved[index] != 0) return false;
    }
    if (put->bytes == NULL && put->len > 0) return false;
    return put->len <= BLOBS_BYTES_MAX;
}

bool blobs_put(blobs *store, const blobs_put_request *put, unsigned char *hash) {
    unsigned char digest[IO_HASH_BYTES];
    io_blob_stored record;
    uint8_t row;
    if (store == NULL || put == NULL || hash == NULL || !store->ready || store->low_space) return false;
    if (!put_valid(put)) return false;
    row = blobs_row_storing(store, put->system, put->kind);
    if (row == BLOBS_NO_ROW || !blobs_hash(put->bytes, (uint32_t)put->len, digest)) return false;
    if (!blobs_keep(store, put->bytes, (uint32_t)put->len, digest)) return false;
    record = blobs_stored_record(put->stream, put->len, put->system, put->source);
    memcpy(record.hash, digest, IO_HASH_BYTES);
    blobs_answer(store, row, &record);
    memcpy(hash, digest, IO_HASH_BYTES);
    return true;
}

static uint32_t blobs_idle(const void *self) {
    const blobs *store = self;
    uint32_t due;
    if (store == NULL || !store->ready) return UINT32_MAX;
    due = blobs_due_ms(store);
    if (store->low_space) return due;
    return drv_inlet_holding(&store->inlet) || store->pending_count > 0 ? 0u : due;
}

static void blobs_turn(void *self, const drv_turn *turn) {
    blobs *store = self;
    if (store == NULL || turn == NULL || !store->ready) return;
    store->low_space = turn->low_space;
    blobs_expire(store, turn->away_ms);
    blobs_answers_flush(store);
}

static bool blobs_busy(const void *self) {
    (void)self;
    return false;
}

drv blobs_driver(blobs *store) {
    return (drv){.self = store, .take = blobs_take, .idle_ms = blobs_idle, .turn = blobs_turn, .busy = blobs_busy};
}
