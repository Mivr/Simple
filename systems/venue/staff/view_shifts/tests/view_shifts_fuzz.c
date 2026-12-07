#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 40, TAIL_CAP = 160, POOL = 8, EVENTS = 6 };

typedef struct prng {
    uint64_t state;
} prng;

typedef struct fuzz_case {
    staff_answered_shifts answered;
    unsigned char tail[TAIL_CAP];
    uint32_t tail_bytes;
    int64_t now;
    bool agree;
} fuzz_case;

static const char *const names[POOL] = {"", "Alex Example", "Sam", "\x01\x7F\xFF;", "Velvet Friday", "a b",
                                        "NNNNNNNNNNNNNNNNNNNNNNNN", "\xD0\x98\xD0\xB2"};

static const char *const ids[EVENTS] = {"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33", "3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99",
                                        "0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00", "7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10",
                                        "9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d", "1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f"};

static const uint32_t people_pool[] = {0, 1, 2, 3, 4, 5, 6, 99, 128, UINT32_MAX};
static const int32_t night_pool[] = {-1, 0, 20000, 20800, 20801, 20810, 20835, 84005, 84006, INT32_MAX, INT32_MIN};
static const uint32_t offset_pool[] = {0, 1, 2, 3, 10, 700, UINT32_MAX};
static const int64_t now_pool[] = {0, 1795946400, 1796000000, 1797000000, 1830000000, 9000000000000LL};

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t draw(prng *source, uint32_t bound) {
    source->state ^= source->state << 13;
    source->state ^= source->state >> 7;
    source->state ^= source->state << 17;
    return (uint32_t)(source->state >> 11) % bound;
}

static void build_people(prng *source) {
    for (uint32_t number = 1; number <= 5u; number++) {
        vb_person(number, names[draw(source, POOL)], draw(source, 2) == 0u ? "" : "p@example.org", draw(source, 4) != 0u);
    }
    if (draw(source, 6) == 0u) vb_people()->n_people = draw(source, 3) == 0u ? 100000u : 3u;
}

static void build_positions(prng *source) {
    static const int32_t pays[] = {-1, 0, 5000, 1000000};
    for (uint8_t number = 1; number <= 5u; number++) {
        if (draw(source, 5) != 0u) (void)vb_position(number, names[1u + draw(source, POOL - 1u)], pays[draw(source, 4)]);
    }
}

static void build_calendar(prng *source) {
    (void)view_shifts_vb_series(ids[4], names[draw(source, POOL)]);
    (void)view_shifts_vb_series(ids[5], names[draw(source, POOL)]);
    for (unsigned index = 0; index < 4u; index++) {
        vb_event_spec event = {ids[index], "2026-12-04", 22, 0, 420, names[draw(source, POOL)], draw(source, 2) == 0u ? ids[4] : NULL,
                               (uint8_t)(1u + draw(source, 3))};
        event.series = draw(source, 3) == 0u ? ids[5] : event.series;
        event.hour = (int32_t)(draw(source, 5) * 3u + 8u);
        if (draw(source, 5) != 0u && view_shifts_vb_event(&event)) vb_calendar()->events[0].core.brand = (uint8_t)(draw(source, 8) == 0u ? 0u : 1u);
    }
    if (draw(source, 8) == 0u) vb_calendar()->n_events = 100000u;
}

static void build_defaults(prng *source) {
    for (unsigned index = 4; index < 6u; index++) {
        shifts_line lines[4];
        unsigned count = draw(source, 5);
        for (unsigned line = 0; line < count; line++) {
            lines[line] = (shifts_line){(uint8_t)(1u + draw(source, 6)), (uint8_t)(1u + draw(source, 3)),
                                        (int16_t)((int)draw(source, 7) * 30 - 90), (int16_t)((int)draw(source, 5) * 30 - 30)};
        }
        (void)vb_defaults(ids[index], lines, count, 1795000000 + (int64_t)draw(source, 4) * 500000);
    }
}

static void build_rows(prng *source) {
    static const uint8_t flags[] = {0, 1, 2, 4, 8, 3, 5, 15};
    unsigned count = draw(source, 10);
    for (unsigned index = 0; index < count; index++) {
        vb_row_spec row = {ids[draw(source, 5) == 0u ? 5 : draw(source, 4)], (uint8_t)(1u + draw(source, 6)), (uint8_t)(1u + draw(source, 3)),
                           flags[draw(source, 8)], people_pool[draw(source, 10)]};
        (void)vb_row_timed(&row, (int16_t)((int)draw(source, 5) * 60 - 120), (int16_t)((int)draw(source, 5) * 60 - 120),
                           draw(source, 3) == 0u ? SHIFTS_NO_PAY : (int32_t)draw(source, 100000));
        if (draw(source, 4) == 0u) (void)vb_note(row.event, row.position, row.slot, names[draw(source, POOL)]);
    }
}

static void build_extremes(prng *source) {
    staff_shift_row extreme = {.position = 255, .slot = 255, .flags = 255, .person = UINT32_MAX, .pay_cents = INT32_MAX,
                               .start_offset = INT16_MAX, .end_offset = INT16_MIN};
    vb_id(extreme.event, ids[0]);
    vb_fold(STAFF_SHIFTS_ROW_SET, &extreme, sizeof extreme, 0);
    extreme.position = (uint8_t)(1u + draw(source, 5));
    extreme.slot = 1;
    vb_fold(STAFF_SHIFTS_ROW_SET, &extreme, sizeof extreme, INT64_MIN);
    if (draw(source, 4) == 0u) (void)vb_frozen(ids[0], ids[4], INT64_MIN, INT64_MAX);
    if (draw(source, 4) == 0u) (void)vb_frozen(ids[1], ids[4], 1795946400, 1795950000);
    if (draw(source, 16) == 0u) (void)vb_fill_entries(SHIFTS_EVENTS_CAP);
    if (draw(source, 12) == 0u) (void)vb_series_with_defaults(1u + draw(source, 60));
}

static void build_state(prng *source) {
    require(vb_fresh());
    build_people(source);
    build_positions(source);
    build_calendar(source);
    build_defaults(source);
    build_extremes(source);
    build_rows(source);
}

static uint8_t valid_outcome(uint16_t tool, uint8_t pick) {
    static const uint8_t reads[] = {STAFF_OUTCOME_READ, STAFF_OUTCOME_BAD_ARGUMENTS};
    static const uint8_t full[] = {STAFF_OUTCOME_CHANGED, STAFF_OUTCOME_UNCHANGED, STAFF_OUTCOME_REFUSED, STAFF_OUTCOME_BAD_ARGUMENTS};
    if (tool == STAFF_TOOL_LIST_SHIFTS || tool == STAFF_TOOL_MY_SHIFTS || tool == STAFF_TOOL_LIST_DEFAULT_SHIFTS ||
        tool == STAFF_TOOL_LIST_POSITIONS) {
        return reads[pick % 2u];
    }
    return full[pick % 4u];
}

static void start_ids(fuzz_case *current, const uint8_t *data) {
    if (data[22] % 5u != 0u) vb_on_event(&current->answered, ids[data[22] % EVENTS]);
    if (data[23] % 5u != 0u) vb_on_series(&current->answered, ids[4u + data[23] % 2u]);
}

static int32_t clamped_night(int64_t night) {
    if (night > INT32_MAX) return INT32_MAX;
    return night < INT32_MIN ? INT32_MIN : (int32_t)night;
}

static void start_answered(fuzz_case *current, const uint8_t *data) {
    staff_answered_shifts *answered = &current->answered;
    uint16_t tool = data[0] % 12u;
    *answered = vb_answered(tool, data[1] % 8u < 6u ? valid_outcome(tool, data[2]) : (uint8_t)(data[2] % 8u));
    answered->reason = data[3] % 21u;
    answered->position = data[4] % 40u;
    answered->slot = data[5] % 6u == 0u ? data[6] : (uint8_t)(data[6] % 4u);
    answered->person = people_pool[data[7] % 10u];
    answered->holder = data[8] % 3u;
    answered->target = data[9] % 6u;
    answered->note_outcome = data[10] % 7u;
    answered->note_reason = data[11] % 21u;
    answered->offset = offset_pool[data[12] % 7u];
    answered->from_night = night_pool[data[13] % 11u];
    answered->to_night = data[14] % 3u == 0u ? clamped_night((int64_t)answered->from_night + (int64_t)(data[15] % 40u)) : night_pool[data[14] % 11u];
    answered->call.ticket.person = people_pool[data[16] % 10u];
    start_ids(current, data);
}

static void start_case(fuzz_case *current, const uint8_t *data, size_t size) {
    size_t rest = size - HEADER_BYTES;
    memset(current, 0, sizeof *current);
    start_answered(current, data);
    current->tail_bytes = (uint32_t)(rest < TAIL_CAP ? rest : TAIL_CAP);
    memcpy(current->tail, data + HEADER_BYTES, current->tail_bytes);
    current->agree = (data[24] & 3u) != 0u;
    current->answered.text_bytes = current->agree ? (uint16_t)current->tail_bytes : (uint16_t)(data[25] | (data[26] << 8));
    if (current->answered.text_bytes == current->tail_bytes) current->agree = true;
    current->now = now_pool[data[27] % 6u];
}

static bool text_agrees(const fuzz_case *current, core_str_t shown, bool is_error) {
    static vm_model model;
    vm_input input = {.answered = &current->answered, .tail = current->tail, .tail_bytes = current->tail_bytes,
                      .roster = vb_roster(), .calendar = vb_calendar(), .people = vb_people(), .now = current->now};
    vm_render(&model, &input);
    if (model.is_error != is_error || model.used != shown.len) return false;
    return model.used == 0u || memcmp(model.text, shown.ptr, model.used) == 0;
}

static void check_direct(const fuzz_case *current) {
    core_str_t shown;
    bool is_error = false;
    const vb_direct_run *run;
    vb_direct_time(current->now);
    run = vb_direct(&current->answered, (const char *)current->tail, current->tail_bytes, true);
    require(run->reserves == 1u && run->commits == 1u && run->reserved_kind == STAFF_CALL_REPLY);
    require(vb_direct_text(run, &shown, &is_error));
    require(text_agrees(current, shown, is_error));
}

static void check_kit(const fuzz_case *current) {
    core_str_t shown;
    bool is_error = false;
    require(vb_publish());
    require(vb_deliver_bytes(&current->answered, current->tail, current->tail_bytes, current->now) == EVTEST_OK);
    require(vb_rendered(&shown, &is_error));
    require(text_agrees(current, shown, is_error));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static fuzz_case current;
    prng source;
    if (size < HEADER_BYTES) return 0;
    memcpy(&source.state, data + 28, 8);
    source.state |= 1u;
    build_state(&source);
    start_case(&current, data, size);
    check_direct(&current);
    if (current.agree && (data[36] & 3u) == 0u) check_kit(&current);
    return 0;
}
