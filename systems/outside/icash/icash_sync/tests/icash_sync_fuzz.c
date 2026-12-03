#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/outside/icash/icash_sync/tests/icash_sync_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STORED_MAX = 12, WIDE_WORDS = 4, FINAL_KINDS = 4, TIME_MODES = 5, MICROS = 1000000 };

typedef struct {
    const uint8_t *data;
    size_t size;
    size_t at;
} fuzz_reader;

static icash_sync_sync sync_state;
static icash_sync_sync before;
static _Alignas(8) unsigned char payload[FUZZ_PAYLOAD_BYTES];
static uint64_t next_seq;

static void require(bool holds) {
    if (!holds) abort();
}

static void take(fuzz_reader *reader, void *into, size_t length) {
    size_t left = reader->size - reader->at;
    size_t taken = left < length ? left : length;
    memset(into, 0, length);
    memcpy(into, reader->data + reader->at, taken);
    reader->at += taken;
}

static uint8_t take_byte(fuzz_reader *reader) {
    uint8_t value;
    take(reader, &value, sizeof value);
    return value;
}

static void seed_state(fuzz_reader *reader) {
    memset(&sync_state, 0, sizeof sync_state);
    take(reader, &sync_state.queue_head, sizeof sync_state.queue_head);
    take(reader, &sync_state.queue_len, sizeof sync_state.queue_len);
    take(reader, &sync_state.fetched_next, sizeof sync_state.fetched_next);
    take(reader, &sync_state.book_next, sizeof sync_state.book_next);
    take(reader, sync_state.left_s, sizeof sync_state.left_s);
    take(reader, &sync_state.fresh, sizeof sync_state.fresh);
    take(reader, &sync_state.operation, sizeof sync_state.operation);
    take(reader, &sync_state.call, sizeof sync_state.call);
    take(reader, &sync_state.arg.item_id, sizeof sync_state.arg.item_id);
    take(reader, &sync_state.not_configured, sizeof sync_state.not_configured);
    take(reader, &sync_state.pull_phase, sizeof sync_state.pull_phase);
    take(reader, sync_state.book, 2 * sizeof sync_state.book[0]);
}

static void widen(fuzz_reader *reader, uint32_t length) {
    static const int64_t wide[] = {INT64_MIN, INT64_MAX, 0, -1};
    uint8_t mask = take_byte(reader), values = take_byte(reader);
    uint32_t most = UINT32_MAX;
    if ((mask & 0x80u) != 0 && length >= sizeof most) memcpy(payload, &most, sizeof most);
    for (uint32_t word = 0; word < WIDE_WORDS; word++) {
        int64_t value = wide[(values >> (2u * word)) & 3u];
        uint32_t at = 8u * (word + 1u);
        if (((mask >> word) & 1u) != 0 && at + sizeof value <= length) memcpy(payload + at, &value, sizeof value);
    }
}

static int64_t time_of(fuzz_reader *reader) {
    static const int64_t times[] = {INT64_MIN, 0, (int64_t)BENCH_EVENING * MICROS, INT64_MAX};
    uint8_t mode = take_byte(reader) % TIME_MODES;
    int64_t raw;
    take(reader, &raw, sizeof raw);
    return mode < TIME_MODES - 1 ? times[mode] : raw;
}

static void fold_row(const ev_fold *row, const fuzz_record *record) {
    ev_head head = {.len = record->length, .kind = row->kind, .seq = record->seq, .time_us = record->time_us};
    before = sync_state;
    row->fold(&sync_state, &head, record->payload);
    require(fuzz_fold_holds(&before, &sync_state, row->entry, record));
}

static void fold_stored(fuzz_reader *reader) {
    const ev_selector *selector = &icash_sync_module.selectors[0];
    const ev_fold *row = &selector->folds[take_byte(reader) % selector->fold_count];
    fuzz_record record = {.payload = payload, .length = row->least};
    take(reader, payload, row->least);
    widen(reader, row->least);
    record.time_us = time_of(reader);
    record.seq = ++next_seq;
    fold_row(row, &record);
}

static const ev_fold *row_of(uint16_t kind) {
    const ev_selector *selector = &icash_sync_module.selectors[0];
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) return &selector->folds[index];
    }
    return NULL;
}

static void fold_outputs(void) {
    static _Alignas(8) unsigned char copy[FUZZ_PAYLOAD_BYTES];
    for (uint32_t index = 0; index < fuzz_outputs(); index++) {
        ev_head head = {0};
        const unsigned char *bytes = NULL;
        const ev_fold *row;
        require(fuzz_output_at(index, &head, &bytes) && head.len <= sizeof copy);
        row = row_of(head.kind);
        if (row == NULL) continue;
        memcpy(copy, bytes, head.len);
        fold_row(row, &(fuzz_record){.payload = copy, .length = head.len, .time_us = head.time_us, .seq = head.seq});
    }
}

static void deliver_final(fuzz_reader *reader) {
    static const uint16_t kinds[] = {ICASH_CLOCK_TICK, ICASH_OUTCALL_DONE, ICASH_LISTED, EV_KIND_STEP_REFUSED};
    static const uint32_t lengths[] = {sizeof(clock_tick), sizeof(outcall_done), sizeof(icash_listed),
                                       sizeof(ev_step_refused)};
    uint8_t choice = take_byte(reader);
    uint32_t pick = choice % FINAL_KINDS;
    fuzz_record record = {.payload = payload, .length = lengths[pick]};
    take(reader, payload, record.length);
    widen(reader, record.length);
    record.time_us = time_of(reader);
    record.seq = ++next_seq;
    fuzz_host_world((uint8_t)(choice >> 2));
    before = sync_state;
    if (!fuzz_host_deliver(&sync_state, kinds[pick], &record, (choice & 0x80u) != 0)) return;
    require(memcmp(&before, &sync_state, sizeof sync_state) == 0);
    require(fuzz_outputs_hold(&sync_state, kinds[pick], &record));
    if (row_of(kinds[pick]) != NULL) fold_row(row_of(kinds[pick]), &record);
    fold_outputs();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_reader reader = {.data = data, .size = size, .at = 0};
    uint32_t stored;
    next_seq = 0;
    seed_state(&reader);
    stored = take_byte(&reader) % (STORED_MAX + 1u);
    for (uint32_t index = 0; index < stored; index++) fold_stored(&reader);
    deliver_final(&reader);
    return 0;
}
