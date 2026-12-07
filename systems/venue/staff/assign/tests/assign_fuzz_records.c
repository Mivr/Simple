#include <stdlib.h>
#include <string.h>

#include "systems/venue/staff/assign/tests/assign_fuzz.h"

_Alignas(8) unsigned char fuzz_payload[FUZZ_PAYLOAD_CAP];

static const direct_sink *current_sink;

void assign_fuzz_outputs_of_kit(void) {
    current_sink = NULL;
}

void assign_fuzz_outputs_of_sink(const direct_sink *sink) {
    current_sink = sink;
}

uint32_t assign_fuzz_out_count(void) {
    if (current_sink == NULL) return assign_bench_count();
    return current_sink->commits < DIRECT_RECORDS ? current_sink->commits : DIRECT_RECORDS;
}

uint16_t assign_fuzz_out_kind(uint32_t index) {
    return current_sink == NULL ? assign_bench_kind(index) : current_sink->kinds[index];
}

const unsigned char *assign_fuzz_out_payload(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (current_sink != NULL) return current_sink->bytes[index];
    assign_fuzz_require(evtest_output(&assign_bench_kit()->bench, index, &head, &payload));
    return payload;
}

void assign_fuzz_require(bool holds) {
    if (!holds) abort();
}

uint64_t assign_fuzz_u64(const uint8_t *bytes) {
    uint64_t value;
    memcpy(&value, bytes, sizeof value);
    return value;
}

void assign_fuzz_event_id(uint8_t index, uint8_t identity[STAFF_ID_BYTES]) {
    assign_bench_id(identity, 1u + index % FUZZ_EVENTS);
}

static uint8_t position_edge(uint8_t selector) {
    static const uint8_t edges[8] = {0, 1, 2, 3, 4, 32, 33, 255};
    return edges[selector % 8u];
}

static uint8_t slot_edge(uint8_t selector) {
    static const uint8_t edges[8] = {0, 1, 2, 3, 16, 17, 254, 255};
    return edges[selector % 8u];
}

static int32_t pay_edge(uint8_t selector) {
    static const int32_t edges[8] = {-1, 0, 7000, 1000000, 1000001, -2, INT32_MIN, INT32_MAX};
    return edges[selector % 8u];
}

static int16_t offset_edge(uint8_t selector) {
    static const int16_t edges[8] = {0, -60, 60, 1440, -1440, 1441, -1441, INT16_MIN};
    return edges[selector % 8u];
}

static uint32_t person_edge(uint8_t selector) {
    static const uint32_t edges[8] = {0, 1, 2, 3, 4, 5, UINT32_MAX, 0};
    return edges[selector % 8u];
}

static int64_t time_edge(uint8_t selector, uint64_t raw) {
    static const int64_t edges[6] = {INT64_MIN, INT64_MAX, 0, -1, BENCH_NOW, INT64_MIN + 1};
    return selector % 8u < 6u ? edges[selector % 8u] : (int64_t)raw;
}

static uint32_t row_set_record(const uint8_t *seed) {
    staff_shift_row row = {.position = position_edge(seed[2]), .slot = slot_edge(seed[3]), .flags = seed[4],
                           .person = person_edge(seed[5]), .start_offset = offset_edge(seed[6]),
                           .end_offset = offset_edge(seed[7]), .pay_cents = pay_edge(seed[8])};
    assign_fuzz_event_id(seed[1], row.event);
    memcpy(fuzz_payload, &row, sizeof row);
    return sizeof row;
}

static uint32_t row_dropped_record(const uint8_t *seed) {
    staff_row_drop drop = {.position = position_edge(seed[2]), .slot = slot_edge(seed[3])};
    assign_fuzz_event_id(seed[1], drop.event);
    memcpy(fuzz_payload, &drop, sizeof drop);
    return sizeof drop;
}

static uint32_t note_set_record(const uint8_t *seed) {
    static const uint16_t sizes[5] = {0, 1, 10, 52, 3};
    staff_note note = {.position = position_edge(seed[2]), .slot = slot_edge(seed[3]), .note_bytes = sizes[seed[4] % 5u]};
    assign_fuzz_event_id(seed[1], note.event);
    memcpy(fuzz_payload, &note, sizeof note);
    memset(fuzz_payload + sizeof note, 'n', note.note_bytes);
    return (uint32_t)sizeof note + note.note_bytes;
}

static uint32_t frozen_record(const uint8_t *seed) {
    staff_frozen fact = {.start_utc = time_edge(seed[2], assign_fuzz_u64(seed + 8)),
                         .end_utc = time_edge(seed[3], assign_fuzz_u64(seed + 8) + 1u)};
    assign_fuzz_event_id(seed[1], fact.event);
    assign_bench_series_id(fact.series, 1u + seed[4] % 2u);
    memcpy(fuzz_payload, &fact, sizeof fact);
    return sizeof fact;
}

static uint32_t defaults_record(const uint8_t *seed) {
    shifts_line line = {.position = position_edge(seed[2]), .count = (uint8_t)(1u + seed[3] % 3u),
                        .start_offset = offset_edge(seed[4]), .end_offset = offset_edge(seed[5])};
    staff_defaults fact = {.line_count = 1};
    assign_bench_series_id(fact.series, 1u + seed[1] % 2u);
    memcpy(fuzz_payload, &fact, sizeof fact);
    memcpy(fuzz_payload + sizeof fact, &line, sizeof line);
    return (uint32_t)(sizeof fact + sizeof line);
}

fuzz_record assign_fuzz_fold_record(const uint8_t *seed) {
    static const uint16_t kinds[5] = {STAFF_SHIFTS_ROW_SET, STAFF_SHIFTS_ROW_DROPPED, STAFF_SHIFTS_NOTE_SET,
                                      STAFF_SHIFTS_EVENT_FROZEN, STAFF_SHIFTS_DEFAULTS_SET};
    uint16_t kind = kinds[seed[0] % 5u];
    uint32_t length = 0;
    memset(fuzz_payload, 0, sizeof fuzz_payload);
    if (kind == STAFF_SHIFTS_ROW_SET) length = row_set_record(seed);
    if (kind == STAFF_SHIFTS_ROW_DROPPED) length = row_dropped_record(seed);
    if (kind == STAFF_SHIFTS_NOTE_SET) length = note_set_record(seed);
    if (kind == STAFF_SHIFTS_EVENT_FROZEN) length = frozen_record(seed);
    if (kind == STAFF_SHIFTS_DEFAULTS_SET) length = defaults_record(seed);
    return (fuzz_record){kind, length, length};
}

static call_request call_of(uint8_t selector, uint16_t tool) {
    call_request call = assign_bench_call(tool);
    if (selector % 16u == 0u) call.ticket.tool = CALL_TOOL_MAX + 1;
    if (selector % 16u == 1u) call.address.slot = 0;
    if (selector % 16u == 2u) call.ticket.caller = 0;
    return call;
}

static uint32_t note_tail(const uint8_t *seed, staff_put_shift *put) {
    static const char *const texts[8] = {"", "keys", "\x01", "\xff", "a b c", "0123456789012345678901234567890123456789012345678901",
                                         "caf\xc3\xa9", "0123456789012345678901234567890123456789012345678901234567890"};
    const char *text = texts[seed[9] % 8u];
    size_t bytes = strlen(text);
    if (seed[9] % 11u == 0u) return 0;
    put->note_given = seed[9] % 11u == 1u ? 0 : 1;
    put->note_bytes = (uint16_t)(seed[9] % 13u == 2u ? bytes + 1u : bytes);
    memcpy(fuzz_payload + sizeof *put, text, bytes);
    return (uint32_t)bytes;
}

static uint32_t shift_record(const uint8_t *seed, uint16_t kind) {
    staff_put_shift put = {.call = call_of(seed[15], STAFF_TOOL_ASSIGN_SHIFT), .person = person_edge(seed[4]),
                           .position = position_edge(seed[2]), .slot = slot_edge(seed[3]), .fix = seed[5] % 12u,
                           .start_offset = offset_edge(seed[6]), .end_offset = offset_edge(seed[7]),
                           .pay_cents = pay_edge(seed[8])};
    uint32_t tail_bytes;
    if (kind == STAFF_SHIFTS_ADD && seed[10] % 4u != 0u) put.slot = 0;
    if (seed[10] % 16u == 1u) put.reserved[seed[11] % 6u] = 1;
    assign_fuzz_event_id(seed[1], put.event);
    tail_bytes = note_tail(seed, &put);
    memcpy(fuzz_payload, &put, sizeof put);
    return (uint32_t)sizeof put + tail_bytes;
}

static uint32_t key_record(const uint8_t *seed) {
    staff_shift_key key = {.call = call_of(seed[15], STAFF_TOOL_UNASSIGN_SHIFT), .position = position_edge(seed[2]),
                           .slot = slot_edge(seed[3])};
    assign_fuzz_event_id(seed[1], key.event);
    if (seed[10] % 16u == 1u) key.reserved[seed[11] % 6u] = 1;
    memcpy(fuzz_payload, &key, sizeof key);
    return sizeof key;
}

fuzz_record fuzz_request_record(const uint8_t *seed) {
    static const uint16_t kinds[4] = {STAFF_SHIFTS_ASSIGN, STAFF_SHIFTS_UNASSIGN, STAFF_SHIFTS_ADD, STAFF_SHIFTS_REMOVE};
    uint16_t kind = kinds[seed[0] % 4u];
    memset(fuzz_payload, 0, sizeof fuzz_payload);
    if (kind == STAFF_SHIFTS_ASSIGN || kind == STAFF_SHIFTS_ADD) {
        uint32_t length = shift_record(seed, kind);
        return (fuzz_record){kind, length, sizeof(staff_put_shift)};
    }
    return (fuzz_record){kind, key_record(seed), sizeof(staff_shift_key)};
}

void fuzz_setup(const uint8_t *seed) {
    int64_t far = seed[9] % 4u == 0u ? INT64_MAX - 10 : BENCH_NOW + BENCH_DAY;
    shifts_line line = {BENCH_BARMAN, 2, -60, 60};
    staff_frozen frozen = {.start_utc = BENCH_NOW - BENCH_DAY, .end_utc = BENCH_NOW - BENCH_DAY + BENCH_HOUR};
    (void)assign_bench_scene();
    (void)assign_bench_series(1);
    (void)assign_bench_defaults(1, &line, 1, BENCH_NOW);
    (void)assign_bench_event(1, BENCH_NOW + BENCH_DAY, BENCH_NOW + BENCH_DAY + BENCH_HOUR);
    (void)assign_bench_link(1, 1);
    (void)assign_bench_event(2, far, far > INT64_MAX - 100 ? INT64_MAX : far + BENCH_HOUR);
    (void)assign_bench_event(3, frozen.start_utc, frozen.end_utc);
    (void)assign_bench_link(3, 1);
    (void)bench_draft(4);
    assign_bench_id(frozen.event, 3);
    assign_bench_series_id(frozen.series, 1);
    (void)assign_bench_commit_calendar();
    if (seed[10] % 2u == 0u) (void)assign_bench_fold(STAFF_SHIFTS_EVENT_FROZEN, &frozen, sizeof frozen);
}
