#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/outside/d1/d1_sync/tests/d1_sync_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const uint32_t push_raw = 0x80000000u;

enum {
    BOOK_SEEDED = 3,
    OPERATION_RAW = 0x8000,
    OPERATION_NEAR = 9,
    STORED_MAX = 12,
    WIDE_WORDS = 6,
    FINAL_KINDS = 3,
    TIME_MODES = 5,
    RAW_BELOW = 32,
    SMALL_COUNT = 130,
    PUSH_NEAR = 3,
    MICROS = 1000000
};

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t offset;
} fuzz_reader;

static d1_sync_sync sync_state;
static d1_sync_sync before;
static _Alignas(8) unsigned char payload[FUZZ_PAYLOAD_BYTES];
static _Alignas(8) unsigned char final_payload[FUZZ_PAYLOAD_BYTES];
static uint64_t next_seq;

static void require(bool holds) {
    if (!holds) abort();
}

static void take(fuzz_reader *reader, void *into, size_t length) {
    size_t left = reader->size - reader->offset;
    size_t taken = left < length ? left : length;
    memset(into, 0, length);
    memcpy(into, reader->data + reader->offset, taken);
    reader->offset += taken;
}

static uint8_t take_byte(fuzz_reader *reader) {
    uint8_t value;
    take(reader, &value, sizeof value);
    return value;
}

static void seed_call(fuzz_reader *reader) {
    memset(&sync_state, 0, sizeof sync_state);
    take(reader, &sync_state.operation, sizeof sync_state.operation);
    if ((sync_state.operation & OPERATION_RAW) == 0) sync_state.operation = (uint16_t)(sync_state.operation % OPERATION_NEAR);
    take(reader, &sync_state.call, sizeof sync_state.call);
    take(reader, sync_state.arg, sizeof sync_state.arg);
    for (uint32_t index = 0; index < BOOK_SEEDED; index++) {
        d1_sync_sent *sent = &sync_state.book[index];
        take(reader, sent, sizeof *sent);
        sent->operation = (uint16_t)(sent->operation % OPERATION_NEAR);
        sent->open = (uint8_t)(sent->open & 1u);
    }
}

static uint8_t mostly(uint8_t raw, uint8_t usual) {
    return raw < RAW_BELOW ? raw : usual;
}

static void seed_counts(fuzz_reader *reader) {
    uint16_t small;
    take(reader, &small, sizeof small);
    take(reader, sync_state.left_s, sizeof sync_state.left_s);
    for (uint32_t count = 0; count < D1_SYNC_COUNTS; count++) {
        if (((small >> count) & 1u) != 0) sync_state.left_s[count] %= SMALL_COUNT;
    }
    take(reader, &sync_state.fresh, sizeof sync_state.fresh);
}

static void seed_rest(fuzz_reader *reader) {
    uint8_t stream = take_byte(reader) % D1_SYNC_STREAMS;
    uint8_t phase = take_byte(reader);
    take(reader, &sync_state.book_next, sizeof sync_state.book_next);
    seed_counts(reader);
    take(reader, &sync_state.cursor_ms, sizeof sync_state.cursor_ms);
    take(reader, &sync_state.push_change, sizeof sync_state.push_change);
    if ((sync_state.push_change & push_raw) == 0) sync_state.push_change %= PUSH_NEAR;
    sync_state.push_rounds = take_byte(reader);
    sync_state.push_phase = mostly(phase, (uint8_t)(phase & 1u));
    sync_state.streak = take_byte(reader);
    sync_state.configured = mostly(take_byte(reader), 1);
    sync_state.not_configured = mostly(take_byte(reader), 0);
    take(reader, &sync_state.stream[stream], sizeof sync_state.stream[stream]);
}

static void widen(fuzz_reader *reader, unsigned char *bytes, uint32_t length) {
    static const int64_t wide[] = {INT64_MIN, INT64_MAX, 0, -1};
    uint8_t mask = take_byte(reader), values = take_byte(reader), more = take_byte(reader);
    uint32_t most = UINT32_MAX;
    if ((mask & 0x80u) != 0 && length >= sizeof most) memcpy(bytes, &most, sizeof most);
    for (uint32_t word = 0; word < WIDE_WORDS; word++) {
        int64_t value = wide[((word < 4 ? values : more) >> (2u * (word % 4u))) & 3u];
        uint32_t place = 8u * (word + 1u);
        if (((mask >> word) & 1u) != 0 && place + sizeof value <= length) memcpy(bytes + place, &value, sizeof value);
    }
}

static int64_t time_of(fuzz_reader *reader) {
    static const int64_t times[] = {INT64_MIN, 0, (int64_t)BENCH_NOW * MICROS, INT64_MAX};
    uint8_t mode = take_byte(reader) % TIME_MODES;
    int64_t raw;
    take(reader, &raw, sizeof raw);
    return mode < TIME_MODES - 1 ? times[mode] : raw;
}

static void fold_row(const ev_fold *row, const fuzz_record *record) {
    ev_head head = {.len = record->length, .kind = row->kind, .seq = record->seq, .time_us = record->time_us};
    before = sync_state;
    row->fold(&sync_state, &head, record->payload);
    require(d1_sync_fuzz_fold_holds(&before, &sync_state, row->entry, record));
}

static void fold_stored(fuzz_reader *reader) {
    const ev_selector *selector = &d1_sync_module.selectors[0];
    const ev_fold *row = &selector->folds[take_byte(reader) % selector->fold_count];
    fuzz_record record = {.payload = payload, .length = row->least};
    take(reader, payload, row->least);
    widen(reader, payload, row->least);
    d1_sync_fuzz_tie(&sync_state, row->entry, payload, take_byte(reader));
    record.time_us = time_of(reader);
    record.seq = ++next_seq;
    fold_row(row, &record);
}

static const ev_fold *row_of(uint16_t kind) {
    const ev_selector *selector = &d1_sync_module.selectors[0];
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) return &selector->folds[index];
    }
    return NULL;
}

static void fold_outputs(void) {
    static _Alignas(8) unsigned char copy[FUZZ_PAYLOAD_BYTES];
    for (uint32_t index = 0; index < d1_sync_fuzz_outputs(); index++) {
        ev_head head = {0};
        const unsigned char *bytes = NULL;
        const ev_fold *row;
        require(d1_sync_fuzz_output_at(index, &head, &bytes) && head.len <= sizeof copy);
        row = row_of(head.kind);
        if (row == NULL) continue;
        memcpy(copy, bytes, head.len);
        fold_row(row, &(fuzz_record){.payload = copy, .length = head.len, .time_us = head.time_us, .seq = head.seq});
    }
}

static bool tick_wake_holds(clockwake_need want, uint32_t count, const clock_wake *wake, const fuzz_record *record) {
    clock_tick tick;
    memcpy(&tick, record->payload, sizeof tick);
    if (want.seconds == 0) return count == 0;
    return count == 1u && wake->after_s == want.seconds && wake->from_s == tick.at_s;
}

static bool step_wake_holds(clockwake_need want, uint32_t count, const clock_wake *wake, uint32_t wake_before) {
    bool owed = want.seconds != 0 && (wake_before == 0 || want.seconds < wake_before);
    if (!owed) return count == 0;
    return count == 1u && wake->from_s == 0 && wake->after_s == (want.data_time ? want.seconds : 1u);
}

static void check_wake(uint16_t kind, const fuzz_record *record, uint32_t wake_before) {
    clockwake_need want = d1_sync_need(&sync_state, fuzz_host_venue(), record->time_us);
    clock_wake wake = {0};
    uint32_t count = fuzz_wakes(&wake);
    if (kind == D1_CLOCK_TICK) require(tick_wake_holds(want, count, &wake, record));
    else require(step_wake_holds(want, count, &wake, wake_before));
    if (count == 0) return;
    fold_row(row_of(D1_CLOCK_WAKE), &(fuzz_record){.payload = (const unsigned char *)&wake, .length = sizeof wake,
                                                    .time_us = record->time_us, .seq = ++next_seq});
    require(want.seconds == 0 || (sync_state.wake_s > 0 && sync_state.wake_s <= want.seconds));
}

static void read_final(fuzz_reader *reader, uint8_t choice, fuzz_record *record) {
    static const uint32_t lengths[] = {sizeof(clock_tick), sizeof(outcall_done), sizeof(ev_step_refused)};
    record->payload = final_payload;
    record->length = lengths[choice % FINAL_KINDS];
    take(reader, final_payload, record->length);
    widen(reader, final_payload, record->length);
    record->time_us = time_of(reader);
}

static void deliver_final(uint8_t choice, uint8_t tie, fuzz_record *record) {
    static const uint16_t kinds[] = {D1_CLOCK_TICK, D1_OUTCALL_DONE, EV_KIND_STEP_REFUSED};
    static const ev_entry *const entries[] = {&clock_tick_entry, &outcall_done_entry, &ev_rt_step_refused_entry};
    uint32_t pick = choice % FINAL_KINDS;
    uint32_t wake_before;
    d1_sync_fuzz_tie(&sync_state, entries[pick], final_payload, tie);
    record->seq = ++next_seq;
    d1_sync_fuzz_host_world((uint8_t)(choice >> 2));
    before = sync_state;
    if (!d1_sync_fuzz_host_deliver(&sync_state, kinds[pick], record, (choice & 0x80u) != 0)) return;
    require(memcmp(&before, &sync_state, sizeof sync_state) == 0);
    require(d1_sync_fuzz_outputs_hold(&sync_state, kinds[pick], record));
    wake_before = sync_state.wake_s;
    if (row_of(kinds[pick]) != NULL) fold_row(row_of(kinds[pick]), record);
    fold_outputs();
    check_wake(kinds[pick], record, wake_before);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_reader reader = {.data = data, .size = size, .offset = 0};
    fuzz_record record;
    uint8_t choice = take_byte(&reader), tie = take_byte(&reader);
    uint32_t stored = take_byte(&reader) % (STORED_MAX + 1u);
    next_seq = 0;
    seed_call(&reader);
    read_final(&reader, choice, &record);
    seed_rest(&reader);
    for (uint32_t index = 0; index < stored; index++) fold_stored(&reader);
    deliver_final(choice, tie, &record);
    return 0;
}
