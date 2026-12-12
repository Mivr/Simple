#include "lib/mod/declare/tests/declare_lite.h"

#include <string.h>

#include "lib/mod/declare/src/declare_glue.h"

enum { OUT_MAX = 16, OUT_BYTES = 8 * (DECLARE_ROW_BYTES + DECLARE_WIRE_MAX) };

enum { WAKE_NONE = 0, WAKE_RESERVED = 1, WAKE_COMMITTED = 2 };

typedef struct lite_record {
    uint16_t kind;
    uint16_t committed;
    uint32_t offset;
    uint32_t bytes;
    uint32_t reserved;
} lite_record;

static declare_state state;
static _Alignas(16) unsigned char scratch[sizeof(declare_scratch)];
static _Alignas(16) unsigned char buffer[OUT_BYTES];
static lite_record records[OUT_MAX];
static uint32_t record_count;
static uint32_t used;
static uint64_t next_seq;
static bench_set current_set;
static _Alignas(8) unsigned char wake_bytes[sizeof(clock_wake)];
static uint32_t wake_state;
static bool last_wake;

static unsigned char *reserve_wake(uint32_t length) {
    if (wake_state != WAKE_NONE || length != sizeof wake_bytes) return NULL;
    wake_state = WAKE_RESERVED;
    last_wake = true;
    return wake_bytes;
}

static unsigned char *lite_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    uint32_t room = (length + 7u) & ~7u;
    (void)out;
    if (kind == DECLARE_SLOT_WAKE) return reserve_wake(length);
    last_wake = false;
    if (record_count >= OUT_MAX || length > OUT_BYTES || used > OUT_BYTES - room) return NULL;
    records[record_count] = (lite_record){.kind = kind, .committed = 0, .offset = used, .bytes = length, .reserved = 0};
    used += room;
    return buffer + records[record_count++].offset;
}

static void lite_commit(ev_out *out) {
    (void)out;
    if (last_wake) {
        wake_state = wake_state == WAKE_RESERVED ? WAKE_COMMITTED : wake_state;
        return;
    }
    if (record_count > 0u) records[record_count - 1u].committed = 1;
}

static void *lite_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = sizeof scratch;
    return scratch;
}

void lite_open(bench_set set, call_address own) {
    memset(&state, 0, sizeof state);
    state.table = *declare_bench_table(set);
    state.progress.own = own;
    current_set = set;
    record_count = 0;
    used = 0;
    next_seq = 1;
}

bench_set lite_set(void) {
    return current_set;
}

const declare_progress *lite_progress(void) {
    return &state.progress;
}

static uint32_t place_of(uint8_t row_kind, uint16_t row) {
    const uint32_t bases[] = {0, 0, 160, 184, 376, 377};
    const uint32_t caps[] = {0, ENDPOINTS_TOOLS_MAX, ENDPOINTS_FAMILIES_MAX, ENDPOINTS_ACTIONS_MAX, 1, ENDPOINTS_ROWS_MAX};
    if (row_kind < DECLARE_TOOL || row_kind > DECLARE_ENDPOINT || row >= caps[row_kind]) return DECLARE_PLACES;
    return bases[row_kind] + row;
}

const declare_wait *lite_wait(uint8_t row_kind, uint16_t row) {
    uint32_t place = place_of(row_kind, row);
    return place < DECLARE_PLACES ? &state.progress.rows[place] : NULL;
}

static void fold(uint32_t which, const void *payload, uint32_t bytes) {
    ev_head head = {.len = bytes, .kind = 0, .reserved = 0, .seq = next_seq++, .cause = 0, .time_us = 0};
    const ev_fold *row = &declare_module.selectors[1].folds[which];
    row->fold(&state.progress, &head, payload);
}

static bool handle(uint32_t which, const void *payload, uint32_t bytes) {
    const ev_view_read reads[] = {{&state.table, sizeof(declare_table), 0}, {&state.progress, sizeof(declare_progress), 0}};
    const ev_view view = {.reads = reads, .read_count = 2};
    ev_out out = {.reserve = lite_reserve, .commit = lite_commit, .scratch = lite_scratch, .host = NULL};
    ev_head head = {.len = bytes, .kind = 0, .reserved = 0, .seq = next_seq++, .cause = 0, .time_us = 0};
    wake_state = WAKE_NONE;
    last_wake = false;
    record_count = 0;
    used = 0;
    declare_module.handlers[which].handle(&view, &head, payload, &out);
    return true;
}

static void fold_outputs(void) {
    for (uint32_t index = 0; index < record_count; index++) {
        if (records[index].committed == 1u) fold(LITE_FOLD_ROW, buffer + records[index].offset, records[index].bytes);
    }
    if (wake_state == WAKE_COMMITTED) fold(LITE_FOLD_WAKE, wake_bytes, sizeof wake_bytes);
}

static void settle(bool refused) {
    if (refused) {
        record_count = 0;
        used = 0;
        wake_state = WAKE_NONE;
    }
}

bool lite_tick(uint32_t missed, bool refused) {
    clock_tick tick = {.missed = missed, .reserved = 0};
    handle(LITE_HANDLE_TICK, &tick, sizeof tick);
    settle(refused);
    fold(LITE_FOLD_TICK, &tick, sizeof tick);
    fold_outputs();
    return true;
}

bool lite_start(bool refused) {
    ev_started started = {UINT64_MAX};
    handle(LITE_HANDLE_STARTED, &started, sizeof started);
    settle(refused);
    fold(LITE_FOLD_STARTED, &started, sizeof started);
    fold_outputs();
    return true;
}

bool lite_fold_verdict(const endpoints_verdict *verdict) {
    fold(LITE_FOLD_VERDICT, verdict, sizeof *verdict);
    return true;
}

bool lite_fold_row(const declare_row *row) {
    unsigned char payload[sizeof *row + 16];
    declare_row copy = *row;
    memset(payload, 0, sizeof payload);
    copy.wire_bytes = 16;
    memcpy(payload, &copy, sizeof copy);
    fold(LITE_FOLD_ROW, payload, sizeof payload);
    return true;
}

bool lite_fold_refused(uint64_t origin_seq, uint16_t reason) {
    ev_step_refused refused;
    memset(&refused, 0, sizeof refused);
    refused.origin_seq = origin_seq;
    refused.reason = reason;
    handle(LITE_HANDLE_REFUSED, &refused, sizeof refused);
    fold(LITE_FOLD_REFUSED, &refused, sizeof refused);
    fold_outputs();
    return true;
}

uint32_t lite_sent(void) {
    return record_count;
}

bool lite_sent_row(uint32_t nth, declare_row *row) {
    if (nth >= record_count || records[nth].bytes < sizeof *row) return false;
    memcpy(row, buffer + records[nth].offset, sizeof *row);
    return true;
}

bool lite_expected(uint8_t row_kind, uint16_t row, bench_wire *wire) {
    declare_ref ref = {.row_kind = row_kind, .reserved = 0, .row = row};
    wire->bytes = declare_wire_write(declare_bench_table(current_set), ref, wire->bytes_of, sizeof wire->bytes_of);
    if (wire->bytes == 0u) return false;
    declare_wire_hash(wire->bytes_of, wire->bytes, wire->hash);
    return true;
}

static bool fields_match(uint32_t nth, const declare_row *sent, const bench_wire *expected) {
    if (sent->wire_bytes != expected->bytes || records[nth].bytes != DECLARE_ROW_BYTES + expected->bytes) return false;
    if (sent->reserved != 0u || sent->reserved_wire != 0u) return false;
    if (sent->address.system != state.progress.own.system || sent->address.slot != state.progress.own.slot) return false;
    return memcmp(sent->hash, expected->hash, DECLARE_HASH_BYTES) == 0;
}

bool lite_row_matches(uint32_t nth, uint8_t row_kind, uint16_t row) {
    declare_row sent;
    static bench_wire expected;
    if (!lite_sent_row(nth, &sent) || !lite_expected(row_kind, row, &expected)) return false;
    if (sent.row_kind != row_kind || sent.row != row || !fields_match(nth, &sent, &expected)) return false;
    return memcmp(buffer + records[nth].offset + sizeof sent, expected.bytes_of, expected.bytes) == 0;
}
