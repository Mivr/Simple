#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/outside/viva/viva_sync/tests/viva_sync_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum {
    OPERATION_RAW = 0x8000,
    OPERATION_NEAR = 8,
    STORED_MAX = 12,
    WIDE_WORDS = 4,
    FINAL_KINDS = 4,
    NEED_CHECK = 3,
    TIME_MODES = 6,
    MICROS = 1000000,
    NEED_FAR = 1u << 30,
    HALF_BYTE = 128,
    COUNT_STEP = 30,
    HOUR = 3600,
    RAW_STATE = 0x8000,
    QUIET_BIT = 2,
    ACCOUNT_BIT = 0x40,
    MARGIN_NEAR = 119,
    EVENT_END_BIT = 4,
    EVENT_END_S = 7 * 3600,
    EVENT_SPAN = 4096
};

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t offset;
} fuzz_reader;

static viva_sync_sync sync_state;
static viva_sync_sync before;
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

static uint16_t near_operation(uint16_t operation) {
    return (operation & OPERATION_RAW) != 0 ? operation : (uint16_t)(operation % OPERATION_NEAR);
}

static uint32_t count_of(uint8_t code) {
    static const uint32_t near[] = {0, 1, 2, 59, 60, 61, 119, 120, 121, 899, 900, 1799, 86399, 86400, UINT32_MAX - 1u, UINT32_MAX};
    return code < HALF_BYTE ? near[code % 16u] : (uint32_t)(code - HALF_BYTE) * COUNT_STEP;
}

static uint32_t gate_of(uint8_t code) {
    return code < HALF_BYTE ? 0u : count_of((uint8_t)(code - HALF_BYTE));
}

static uint32_t age_of(uint8_t code) {
    static const uint32_t ages[] = {0, 86399, 86400, UINT32_MAX};
    return code < HALF_BYTE ? ages[code % 4u] : count_of(code);
}

static int64_t hour_of(uint8_t code) {
    return (int64_t)BENCH_EVENING + (int64_t)(int8_t)code * HOUR;
}

static void seed_flags(viva_sync_sync *sync, uint16_t flags) {
    uint8_t *const places[] = {&sync->not_configured, &sync->account_off, &sync->pass_active, &sync->pass_wanted,
                               &sync->wallets_wanted, &sync->beneficiaries_wanted, &sync->account_active,
                               &sync->account_wanted, &sync->failing, &sync->night_known, &sync->account_keys};
    for (uint32_t index = 0; index < sizeof places / sizeof places[0]; index++) *places[index] = (flags >> index) & 1u;
}

static void seed_tables(fuzz_reader *reader, viva_sync_sync *sync) {
    uint8_t used = take_byte(reader);
    for (uint32_t slot = 0; slot < VIVA_SYNC_ASKED_CAP; slot++) {
        sync->asked[slot].used = (used >> slot) & 1u;
        sync->asked[slot].call = sync->call - slot;
        sync->asked[slot].operation = (uint16_t)(take_byte(reader) % OPERATION_NEAR);
    }
    for (uint32_t slot = 0; slot < VIVA_SYNC_PENDING_CAP; slot++) {
        sync->pending[slot].used = (used >> (slot + 4u)) & 1u;
        sync->pending[slot].seq = take_byte(reader);
        sync->pending[slot].night = sync->failing_night - (int32_t)(take_byte(reader) % 3u);
    }
    used = take_byte(reader);
    sync->n_raised = (used & HALF_BYTE) != 0 ? used % (VIVA_SYNC_RAISED_CAP + 2u) : used % 3u;
    for (uint32_t index = 0; index < sync->n_raised && index < VIVA_SYNC_RAISED_CAP; index++) {
        sync->raised[index] = sync->failing_night + 1 - (int32_t)index;
    }
}

static void seed_times(fuzz_reader *reader, viva_sync_sync *sync) {
    sync->pass_started_utc = hour_of(take_byte(reader));
    sync->pass_from_utc = hour_of(take_byte(reader));
    sync->pass_to_utc = hour_of(take_byte(reader));
    sync->pass_cursor_utc = hour_of(take_byte(reader));
    sync->account_from_utc = hour_of(take_byte(reader));
    sync->account_page = take_byte(reader) % 24u;
    sync->window_s = count_of(take_byte(reader));
    sync->failing_age_s = age_of(take_byte(reader));
    sync->failing_night = bench_night(BENCH_EVENING) - (int32_t)(take_byte(reader) % 3u);
}

static void seed_state(fuzz_reader *reader) {
    uint16_t flags, sparse;
    memset(&sync_state, 0, sizeof sync_state);
    take(reader, &sync_state.operation, sizeof sync_state.operation);
    sync_state.operation = near_operation(sync_state.operation);
    take(reader, &sync_state.call, sizeof sync_state.call);
    take(reader, &sync_state.fresh, sizeof sync_state.fresh);
    take(reader, &sparse, sizeof sparse);
    sync_state.fresh &= sparse;
    take(reader, &flags, sizeof flags);
    seed_flags(&sync_state, flags);
    for (uint32_t count = 0; count < VIVA_SYNC_COUNTS; count++) sync_state.left_s[count] = gate_of(take_byte(reader));
    sync_state.fail_streak = take_byte(reader) % 10u;
    sync_state.limited_streak = take_byte(reader) % 10u;
    sync_state.last_outcome = take_byte(reader) % 12u;
    seed_times(reader, &sync_state);
    seed_tables(reader, &sync_state);
    if ((flags & RAW_STATE) != 0) take(reader, &sync_state, sizeof sync_state);
}

static void widen(fuzz_reader *reader, unsigned char *bytes, uint32_t length) {
    static const int64_t wide[] = {INT64_MIN, INT64_MAX, 0, -1};
    uint8_t mask = take_byte(reader), values = take_byte(reader);
    uint32_t most = UINT32_MAX;
    if ((mask & 0x80u) != 0 && length >= sizeof most) memcpy(bytes, &most, sizeof most);
    for (uint32_t word = 0; word < WIDE_WORDS; word++) {
        int64_t value = wide[(values >> (2u * word)) & 3u];
        uint32_t place = 8u * (word + 1u);
        if (((mask >> word) & 1u) != 0 && place + sizeof value <= length) memcpy(bytes + place, &value, sizeof value);
    }
}

static int64_t time_of(fuzz_reader *reader) {
    static const int64_t times[] = {INT64_MIN, 0, (int64_t)BENCH_EVENING * MICROS, INT64_MAX};
    uint8_t mode = take_byte(reader) % TIME_MODES;
    int64_t raw;
    int16_t near;
    take(reader, &raw, sizeof raw);
    memcpy(&near, &raw, sizeof near);
    if (mode == TIME_MODES - 2) return ((int64_t)BENCH_EVENING + (int64_t)near * 2) * MICROS;
    return mode < TIME_MODES - 2 ? times[mode] : raw;
}

static void fold_row(const ev_fold *row, const fuzz_record *record) {
    ev_head head = {.len = record->length, .kind = row->kind, .seq = record->seq, .time_us = record->time_us};
    before = sync_state;
    row->fold(&sync_state, &head, record->payload);
    require(fuzz_fold_holds(&before, &sync_state, row->entry, record));
}

static void fold_stored(fuzz_reader *reader) {
    const ev_selector *selector = &viva_sync_module.selectors[0];
    const ev_fold *row = &selector->folds[take_byte(reader) % selector->fold_count];
    fuzz_record record = {.payload = payload, .length = row->least};
    take(reader, payload, row->least);
    widen(reader, payload, row->least);
    fuzz_tie(&sync_state, row->entry, payload, take_byte(reader));
    record.time_us = time_of(reader);
    record.seq = ++next_seq;
    fold_row(row, &record);
}

static const ev_fold *row_of(uint16_t kind) {
    const ev_selector *selector = &viva_sync_module.selectors[0];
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
        require(viva_sync_fuzz_output_at(index, &head, &bytes) && head.len <= sizeof copy);
        row = row_of(head.kind);
        if (row == NULL) continue;
        memcpy(copy, bytes, head.len);
        fold_row(row, &(fuzz_record){.payload = copy, .length = head.len, .time_us = head.time_us, .seq = head.seq});
    }
}

static void read_final(fuzz_reader *reader, uint8_t choice, fuzz_record *record) {
    static const uint32_t lengths[] = {sizeof(clock_tick), sizeof(outcall_done), sizeof(ev_step_refused),
                                       sizeof(clock_tick)};
    record->payload = final_payload;
    record->length = lengths[choice % FINAL_KINDS];
    take(reader, final_payload, record->length);
    widen(reader, final_payload, record->length);
    record->time_us = time_of(reader);
}

static void shape_account(uint8_t tie) {
    sync_state.left_s[VIVA_SYNC_COUNT_TOKEN] = MARGIN_NEAR + ((uint32_t)tie >> 3 & 3u);
    sync_state.operation = 0;
    sync_state.account_active = 1;
    sync_state.account_keys = 1;
    sync_state.account_off = 0;
    sync_state.pass_active = 0;
    sync_state.not_configured = 0;
    sync_state.left_s[VIVA_SYNC_COUNT_SPACING] = sync_state.left_s[VIVA_SYNC_COUNT_RETRY] = 0;
    memset(sync_state.asked, 0, sizeof sync_state.asked);
}

static bool tick_wake_holds(clockwake_need need, uint32_t count, const clock_wake *wake, const fuzz_record *record) {
    clock_tick tick;
    memcpy(&tick, record->payload, sizeof tick);
    if (need.seconds == 0) return count == 0;
    return count == 1u && wake->after_s == need.seconds && wake->from_s == tick.at_s;
}

static bool step_wake_holds(clockwake_need need, uint32_t count, const clock_wake *wake, uint32_t wake_before) {
    bool owed = need.seconds != 0 && (wake_before == 0 || need.seconds < wake_before);
    if (!owed) return count == 0;
    return count == 1u && wake->from_s == 0 && wake->after_s == (need.data_time ? need.seconds : 1u);
}

static void check_wake(uint16_t kind, const fuzz_record *record, uint32_t wake_before) {
    const viva_sync_world *reads = fuzz_host_reads(0);
    clockwake_need need = viva_sync_need(&sync_state, reads->money, reads->venue, record->time_us);
    clock_wake wake = {0};
    uint32_t count = fuzz_wakes(&wake);
    if (kind == VIVA_CLOCK_TICK) require(tick_wake_holds(need, count, &wake, record));
    else require(step_wake_holds(need, count, &wake, wake_before));
    if (count == 0) return;
    fold_row(row_of(VIVA_CLOCK_WAKE), &(fuzz_record){.payload = (const unsigned char *)&wake, .length = sizeof wake,
                                                      .time_us = record->time_us, .seq = ++next_seq});
    require(need.seconds == 0 || (sync_state.wake_s > 0 && sync_state.wake_s <= need.seconds));
}

static void deliver_final(uint8_t choice, uint8_t tie, fuzz_record *record) {
    static const uint16_t kinds[] = {VIVA_CLOCK_TICK, VIVA_OUTCALL_DONE, EV_KIND_STEP_REFUSED};
    static const ev_entry *const entries[] = {&clock_tick_entry, &outcall_done_entry, &ev_rt_step_refused_entry};
    uint32_t pick = choice % FINAL_KINDS;
    uint32_t wake_before;
    if (pick == 0 && (tie & ACCOUNT_BIT) != 0) shape_account(tie);
    fuzz_tie(&sync_state, entries[pick], final_payload, tie);
    record->seq = ++next_seq;
    before = sync_state;
    if (!fuzz_host_deliver(&sync_state, kinds[pick], record, (choice & 0x80u) != 0)) return;
    require(memcmp(&before, &sync_state, sizeof sync_state) == 0);
    require(fuzz_outputs_hold(&sync_state, kinds[pick], record));
    wake_before = sync_state.wake_s;
    if (row_of(kinds[pick]) != NULL) fold_row(row_of(kinds[pick]), record);
    fold_outputs();
    check_wake(kinds[pick], record, wake_before);
}

static void quiet_state(uint32_t raw) {
    uint32_t running = 1u + (raw >> 12) % HOUR;
    static const uint32_t far_counts[] = {VIVA_SYNC_COUNT_WALLETS, VIVA_SYNC_COUNT_BENEFICIARIES, VIVA_SYNC_COUNT_ACCOUNT};
    for (uint32_t index = 0; index < sizeof far_counts / sizeof far_counts[0]; index++) {
        sync_state.left_s[far_counts[index]] = UINT32_MAX;
    }
    sync_state.left_s[VIVA_SYNC_COUNT_SPACING] = sync_state.left_s[VIVA_SYNC_COUNT_RETRY] = 0;
    sync_state.operation = 0;
    sync_state.fresh = 0;
    sync_state.left_s[VIVA_SYNC_COUNT_PASS_RUNNING] = running;
    sync_state.left_s[VIVA_SYNC_COUNT_PASS_IDLE] = (raw >> 24) % running;
    seed_flags(&sync_state, 0);
}

static void check_need(fuzz_reader *reader, int64_t time_us) {
    int64_t now = time_us / MICROS;
    uint32_t raw, need, wait;
    clock_tick tick = {0};
    take(reader, &raw, sizeof raw);
    if ((raw & QUIET_BIT) != 0) quiet_state(raw);
    if ((raw & EVENT_END_BIT) != 0) now = (int64_t)BENCH_EVENING + EVENT_END_S - (int64_t)((raw >> 8) % EVENT_SPAN);
    if (now < 1 || now > INT64_MAX / MICROS - NEED_FAR) return;
    need = viva_sync_need_s(&sync_state, fuzz_host_reads(now), true);
    if (need == 1u) return;
    wait = 1u + raw % (need == VIVA_SYNC_NEED_NONE ? (uint32_t)NEED_FAR : need - 1u);
    if ((raw & 1u) != 0 && need != VIVA_SYNC_NEED_NONE) wait = need - 1u;
    tick.missed = wait - 1u;
    require(fuzz_host_deliver(&sync_state, VIVA_CLOCK_TICK,
                              &(fuzz_record){.payload = (const unsigned char *)&tick, .length = sizeof tick,
                                             .time_us = (now + wait) * MICROS, .seq = ++next_seq},
                              false));
    require(fuzz_outputs() == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_reader reader = {.data = data, .size = size, .offset = 0};
    fuzz_record record;
    uint8_t choice = take_byte(&reader), tie = take_byte(&reader);
    uint32_t stored = take_byte(&reader) % (STORED_MAX + 1u);
    next_seq = 0;
    seed_state(&reader);
    read_final(&reader, choice, &record);
    for (uint32_t index = 0; index < stored; index++) fold_stored(&reader);
    fuzz_host_world((uint8_t)(choice >> 2));
    if (choice % FINAL_KINDS == NEED_CHECK) {
        check_need(&reader, record.time_us);
        return 0;
    }
    deliver_final(choice, tie, &record);
    return 0;
}
