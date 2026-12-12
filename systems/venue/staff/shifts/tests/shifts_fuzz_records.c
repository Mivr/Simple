#include <stdlib.h>
#include <string.h>

#include "systems/venue/staff/shifts/tests/shifts_fuzz.h"

_Alignas(8) unsigned char shifts_fuzz_payload[FUZZ_PAYLOAD_CAP];

static const direct_sink *current_sink;
static direct_sink without_wakes;

void fuzz_outputs_of_kit(void) {
    current_sink = NULL;
}

void fuzz_outputs_of_sink(const direct_sink *sink) {
    uint32_t count = sink->commits < DIRECT_RECORDS ? sink->commits : DIRECT_RECORDS;
    uint32_t kept = 0;
    memset(&without_wakes, 0, sizeof without_wakes);
    for (uint32_t index = 0; index < count; index++) {
        if (sink->kinds[index] == STAFF_CLOCK_WAKE) {
            fuzz_require(index + 1u == count);
            continue;
        }
        without_wakes.kinds[kept] = sink->kinds[index];
        without_wakes.lengths[kept] = sink->lengths[index];
        memcpy(without_wakes.bytes[kept], sink->bytes[index], sizeof sink->bytes[index]);
        kept++;
    }
    without_wakes.commits = kept;
    without_wakes.reserves = kept;
    current_sink = &without_wakes;
}

bool fuzz_folded(void) {
    return current_sink == NULL;
}

uint32_t fuzz_out_count(void) {
    if (current_sink == NULL) return shifts_bench_count();
    return current_sink->commits < DIRECT_RECORDS ? current_sink->commits : DIRECT_RECORDS;
}

uint16_t fuzz_out_kind(uint32_t index) {
    return current_sink == NULL ? shifts_bench_kind(index) : current_sink->kinds[index];
}

const unsigned char *fuzz_out_payload(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (current_sink != NULL) return current_sink->bytes[index];
    fuzz_require(evtest_output(&shifts_bench_kit()->bench, index, &head, &payload));
    return payload;
}

void fuzz_require(bool holds) {
    if (!holds) abort();
}

uint64_t fuzz_u64(const uint8_t *bytes) {
    uint64_t value;
    memcpy(&value, bytes, sizeof value);
    return value;
}

int64_t fuzz_time(uint8_t selector, uint64_t raw) {
    static const int64_t edges[7] = {INT64_MIN, INT64_MAX, 0, -1, 1, BENCH_NOW * 1000000, INT64_MIN + 1};
    if (selector % 9u < 7u) return edges[selector % 9u];
    return (int64_t)raw;
}

void fuzz_event_id(uint8_t index, uint8_t identity[STAFF_ID_BYTES]) {
    shifts_bench_id(identity, 1u + index % FUZZ_EVENTS);
}

static void series_id(uint8_t index, uint8_t identity[STAFF_ID_BYTES]) {
    shifts_bench_series_id(identity, index % (FUZZ_SERIES + 1u));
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

static void name_of(uint8_t selector, char name[SHIFTS_NAME_BYTES]) {
    static const char *const names[12] = {"barman", "host", "door", " lead", "bar|", "x\ty", "\xc3\xa9t\xc3\xa9",
                                          "\xff", "", "a\0b", "garderobe \xc3\xa9t\xc3\xa9 crew 24b", "HOST"};
    const char *chosen = names[selector % 12u];
    size_t bytes = selector % 12u == 9u ? 3u : strlen(chosen);
    memset(name, 0, SHIFTS_NAME_BYTES);
    memcpy(name, chosen, bytes);
}

static size_t name_length(const char *name) {
    size_t length = 0;
    while (length < SHIFTS_NAME_BYTES && name[length] != 0) length++;
    return length;
}

static bool letters_valid(const char *name, size_t length) {
    for (size_t index = 0; index < length; index++) {
        unsigned char letter = (unsigned char)name[index];
        if (letter == 0xC3 && index + 1u < length && (unsigned char)name[index + 1u] == 0xA9) {
            index++;
        } else if (letter < 0x20 || letter >= 0x7F || letter == '|') {
            return false;
        }
    }
    return true;
}

bool fuzz_name_valid(const char *name) {
    size_t length = name_length(name);
    if (length == 0 || !letters_valid(name, length)) return false;
    for (size_t index = length; index < SHIFTS_NAME_BYTES; index++) {
        if (name[index] != 0) return false;
    }
    return name[0] != ' ' && name[length - 1u] != ' ';
}

static uint32_t position_set_record(const uint8_t *seed) {
    staff_position fact = {.position = position_edge(seed[1]), .pay_cents = pay_edge(seed[2])};
    name_of(seed[3], fact.name);
    memcpy(shifts_fuzz_payload, &fact, sizeof fact);
    return sizeof fact;
}

static uint32_t lines_into(unsigned char *place, const uint8_t *seed, uint16_t count) {
    static const uint8_t counts[6] = {1, 2, 12, 0, 13, 255};
    for (uint16_t index = 0; index < count; index++) {
        shifts_line line = {.position = position_edge(seed[(3u + index) % 16u]), .count = counts[seed[(5u + index) % 16u] % 6u],
                            .start_offset = offset_edge(seed[(7u + index) % 16u]),
                            .end_offset = offset_edge(seed[(9u + index) % 16u])};
        memcpy(place + index * sizeof line, &line, sizeof line);
    }
    return (uint32_t)(count * sizeof(shifts_line));
}

static uint32_t defaults_set_record(const uint8_t *seed) {
    staff_defaults fact = {.line_count = (uint16_t)(seed[2] % (SHIFTS_LINES_CAP + 1u))};
    series_id(seed[1], fact.series);
    memcpy(shifts_fuzz_payload, &fact, sizeof fact);
    return (uint32_t)sizeof fact + lines_into(shifts_fuzz_payload + sizeof fact, seed, fact.line_count);
}

static uint32_t row_set_record(const uint8_t *seed) {
    staff_shift_row row = {.position = position_edge(seed[2]), .slot = slot_edge(seed[3]), .flags = seed[4],
                           .person = seed[5] % 3u == 0u ? UINT32_MAX : seed[5], .start_offset = offset_edge(seed[6]),
                           .end_offset = offset_edge(seed[7]), .pay_cents = pay_edge(seed[8])};
    fuzz_event_id(seed[1], row.event);
    memcpy(shifts_fuzz_payload, &row, sizeof row);
    return sizeof row;
}

static uint32_t row_dropped_record(const uint8_t *seed) {
    staff_row_drop drop = {.position = position_edge(seed[2]), .slot = slot_edge(seed[3])};
    fuzz_event_id(seed[1], drop.event);
    memcpy(shifts_fuzz_payload, &drop, sizeof drop);
    return sizeof drop;
}

static uint32_t note_set_record(const uint8_t *seed) {
    static const uint16_t sizes[6] = {0, 1, 10, 52, 53, 52};
    staff_note note = {.position = position_edge(seed[2]), .slot = slot_edge(seed[3]),
                       .note_bytes = sizes[seed[4] % 6u]};
    fuzz_event_id(seed[1], note.event);
    memcpy(shifts_fuzz_payload, &note, sizeof note);
    memset(shifts_fuzz_payload + sizeof note, seed[5] % 4u == 0u ? 0 : 'n', note.note_bytes);
    return (uint32_t)sizeof note + note.note_bytes;
}

static uint32_t frozen_record(const uint8_t *seed) {
    staff_frozen fact = {.start_utc = fuzz_time(seed[2], fuzz_u64(seed + 8)),
                         .end_utc = fuzz_time(seed[3], fuzz_u64(seed + 8) + 1u)};
    fuzz_event_id(seed[1], fact.event);
    series_id(seed[4], fact.series);
    memcpy(shifts_fuzz_payload, &fact, sizeof fact);
    return sizeof fact;
}

static uint32_t rejected_record(const uint8_t *seed) {
    staff_shift_refusal fact = {.command = (uint16_t)(1u + seed[1] % 7u), .reason = (uint8_t)(1u + seed[2] % 18u)};
    memcpy(shifts_fuzz_payload, &fact, sizeof fact);
    return sizeof fact;
}

fuzz_record fuzz_fold_record(const uint8_t *seed) {
    static const uint16_t kinds[7] = {STAFF_SHIFTS_POSITION_SET, STAFF_SHIFTS_DEFAULTS_SET, STAFF_SHIFTS_ROW_SET,
                                      STAFF_SHIFTS_ROW_DROPPED, STAFF_SHIFTS_NOTE_SET, STAFF_SHIFTS_EVENT_FROZEN,
                                      STAFF_SHIFTS_REJECTED};
    uint16_t kind = kinds[seed[0] % 7u];
    uint32_t length = 0;
    memset(shifts_fuzz_payload, 0, sizeof shifts_fuzz_payload);
    if (kind == STAFF_SHIFTS_POSITION_SET) length = position_set_record(seed);
    if (kind == STAFF_SHIFTS_DEFAULTS_SET) length = defaults_set_record(seed);
    if (kind == STAFF_SHIFTS_ROW_SET) length = row_set_record(seed);
    if (kind == STAFF_SHIFTS_ROW_DROPPED) length = row_dropped_record(seed);
    if (kind == STAFF_SHIFTS_NOTE_SET) length = note_set_record(seed);
    if (kind == STAFF_SHIFTS_EVENT_FROZEN) length = frozen_record(seed);
    if (kind == STAFF_SHIFTS_REJECTED) length = rejected_record(seed);
    return (fuzz_record){kind, length};
}

static call_request call_of(uint8_t selector, uint16_t tool) {
    call_request call = shifts_bench_call(tool);
    if (selector % 8u == 0u) call.ticket.tool = CALL_TOOL_MAX + 1;
    if (selector % 8u == 1u) call.address.slot = 0;
    if (selector % 8u == 2u) call.ticket.caller = 0;
    return call;
}

static uint32_t put_position_record(const uint8_t *seed) {
    staff_put_position request = {.call = call_of(seed[15], STAFF_TOOL_SET_POSITION),
                                  .position = position_edge(seed[1]), .pay_cents = pay_edge(seed[2])};
    name_of(seed[3], request.name);
    memcpy(shifts_fuzz_payload, &request, sizeof request);
    return sizeof request;
}

static uint32_t put_defaults_record(const uint8_t *seed) {
    staff_put_defaults request = {.call = call_of(seed[15], STAFF_TOOL_SET_DEFAULT_SHIFTS),
                                  .line_count = (uint16_t)(seed[2] % (SHIFTS_LINES_CAP + 1u))};
    series_id(seed[1], request.series);
    memcpy(shifts_fuzz_payload, &request, sizeof request);
    return (uint32_t)sizeof request + lines_into(shifts_fuzz_payload + sizeof request, seed, request.line_count);
}

fuzz_record fuzz_step_record(const uint8_t *seed) {
    clock_tick tick = {.missed = seed[1]};
    memset(shifts_fuzz_payload, 0, sizeof shifts_fuzz_payload);
    if (seed[0] % FUZZ_REQUESTS == 0u) return (fuzz_record){STAFF_SHIFTS_PUT_POSITION, put_position_record(seed)};
    if (seed[0] % FUZZ_REQUESTS == 1u) return (fuzz_record){STAFF_SHIFTS_PUT_DEFAULTS, put_defaults_record(seed)};
    memcpy(shifts_fuzz_payload, &tick, sizeof tick);
    return (fuzz_record){STAFF_CLOCK_TICK, sizeof tick};
}

void fuzz_setup_calendar(const uint8_t *seed) {
    static const int64_t starts[6] = {BENCH_NOW - 31 * BENCH_DAY, BENCH_NOW - 31 * BENCH_DAY - 1, BENCH_NOW,
                                      BENCH_NOW, BENCH_NOW - 3 * BENCH_DAY, BENCH_NOW + 1};
    int64_t start = seed[9] % 4u == 0u ? BENCH_NOW : starts[seed[0] % 6u];
    shifts_line line = {BENCH_BARMAN, 1, 0, 0};
    if (seed[9] % 4u == 0u) (void)bench_defaults(1, &line, 1, BENCH_NOW);
    (void)bench_series(1);
    (void)bench_series(2);
    (void)bench_event(1, BENCH_NOW - BENCH_HOUR, BENCH_NOW + BENCH_HOUR);
    (void)bench_event(2, BENCH_NOW - 5 * BENCH_DAY, BENCH_NOW - 5 * BENCH_DAY + BENCH_HOUR);
    (void)bench_event(3, start, start + 60);
    (void)bench_event(4, BENCH_NOW - 40 * BENCH_DAY, BENCH_NOW - 39 * BENCH_DAY);
    (void)bench_link(1, 1);
    (void)bench_link(2, 2);
    (void)bench_link(3, seed[9] % 4u == 0u ? 1u : 1u + seed[9] % 2u);
    (void)bench_link(4, 1);
    (void)bench_commit_calendar();
}
