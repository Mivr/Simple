#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/venue/staff/view_records/tests/view_records_bench.h"
#include "systems/venue/staff/view_records/tests/view_records_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 44, TAIL_CAP = 96, POOL = 8, EVENTS = 6 };

typedef struct prng {
    uint64_t state;
} prng;

typedef struct fuzz_case {
    staff_answered_records answered;
    unsigned char tail[TAIL_CAP];
    uint32_t tail_bytes;
    int64_t now;
    bool agree;
} fuzz_case;

static const char *const names[POOL] = {"", "Alex Example", "Sam;Q", "\x01\x7F\xFF\"", "Velvet Friday", "a b",
                                        "NNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNN", "\xD0\x98\xD0\xB2\n"};

static const char *const ids[EVENTS] = {"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33", "3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99",
                                        "0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00", "7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10",
                                        "9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d", "1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f"};

static const char *const dates[4] = {"2026-12-04", "2026-12-05", "2026-12-11", "2026-11-28"};
static const uint32_t people_pool[] = {0, 1, 2, 3, 4, 5, 6, 99, 128, UINT32_MAX};
static const int32_t day_pool[] = {0, 1, 10957, 20800, 20801, 47481, 47482, INT32_MAX, INT32_MIN, -1};
static const uint32_t offset_pool[] = {0, 1, 2, 3, 10, 100, 700, UINT32_MAX};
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
        rb_person(number, names[draw(source, POOL)], draw(source, 2) == 0u ? "" : "p@example.org", draw(source, 4) != 0u);
    }
    if (draw(source, 6) == 0u) rb_people()->n_people = draw(source, 3) == 0u ? 100000u : 3u;
}

static void build_positions(prng *source) {
    static const int32_t pays[] = {-1, 0, 5000, 1000000};
    for (uint8_t number = 1; number <= 5u; number++) {
        if (draw(source, 5) != 0u) (void)rb_position(number, names[1u + draw(source, POOL - 1u)], pays[draw(source, 4)]);
    }
}

static bool together;

static void build_calendar(prng *source) {
    (void)rb_series(ids[4], names[draw(source, POOL)]);
    together = draw(source, 4) == 0u;
    for (unsigned index = 0; index < 4u; index++) {
        rb_event_spec event = {ids[index], together ? dates[0] : dates[index], 22, 0, 420, names[draw(source, POOL)], NULL,
                               (uint8_t)(1u + draw(source, 3))};
        event.hour = together || draw(source, 3) == 0u ? 22 : (int32_t)(draw(source, 5) * 3u + 8u);
        if (draw(source, 5) != 0u) (void)rb_event(&event);
    }
    if (draw(source, 8) == 0u) rb_calendar()->n_events = 100000u;
}

static void build_rows(prng *source) {
    static const uint8_t flags[] = {0, 1, 2, 4, 8, 3, 5, 15};
    unsigned count = draw(source, 12);
    for (unsigned index = 0; index < count; index++) {
        rb_row_spec row = {ids[draw(source, 4)], (uint8_t)(1u + draw(source, 6)), (uint8_t)(1u + draw(source, 3)),
                           flags[draw(source, 8)], people_pool[draw(source, 10)]};
        (void)rb_row_timed(&row, (int16_t)((int)draw(source, 5) * 60 - 120), (int16_t)((int)draw(source, 5) * 60 - 120), 100);
    }
}

static void build_ties(prng *source) {
    uint32_t person = 1u + draw(source, 5);
    for (unsigned index = 0; index < 2u; index++) {
        rb_row_spec row = {ids[index], (uint8_t)(1u + draw(source, 6)), 1, STAFF_ROW_TIMES_FIXED, person};
        (void)rb_row_timed(&row, 0, 0, 100);
    }
}

static void build_extreme_row(prng *source) {
    staff_shift_row extreme = {.position = 255, .slot = 255, .flags = 255, .person = UINT32_MAX, .pay_cents = INT32_MAX,
                               .start_offset = INT16_MAX, .end_offset = INT16_MIN};
    rb_id(extreme.event, ids[0]);
    rb_fold(STAFF_SHIFTS_ROW_SET, &extreme, sizeof extreme, 0);
    if (draw(source, 4) == 0u) (void)rb_frozen(ids[0], ids[4], INT64_MIN, INT64_MAX);
    if (draw(source, 4) == 0u) (void)rb_frozen(ids[1], ids[4], 1795946400, 1795950000);
}

static int32_t day_of(prng *source) {
    static const char *const months[] = {"2026-11-01", "2026-12-01", "2027-01-01", "2026-12-15", "2026-10-01"};
    uint32_t pick = draw(source, 8);
    return pick < 5u ? rb_day(months[pick]) : day_pool[draw(source, 10)];
}

static void build_contract(prng *source) {
    static const uint16_t dailies[] = {0, 60, 240, 480, 465, 65535};
    staff_contract contract = {.kind = (uint8_t)draw(source, 6), .person = people_pool[draw(source, 7)],
                               .start_day = draw(source, 4) == 0u ? day_of(source) : rb_day("2026-11-01"),
                               .end_day = draw(source, 4) == 0u ? day_of(source) : 0, .daily_minutes = dailies[draw(source, 6)],
                               .reference_months = (uint8_t)draw(source, 6), .flags = (uint8_t)draw(source, 3),
                               .break_minutes = (uint8_t)(draw(source, 3) * 30u), .position = (uint8_t)draw(source, 40),
                               .register_day = draw(source, 3) == 0u ? 0 : rb_day("2026-11-01"),
                               .medical_day = draw(source, 3) == 0u ? 0 : rb_day("2026-11-01")};
    contract.period_start_day = draw(source, 4) == 0u ? day_of(source) : rb_day("2026-12-01");
    if (draw(source, 4) == 0u) contract.contract = (uint16_t)draw(source, 70);
    require(rb_contract(&contract));
    if (draw(source, 5) == 0u) rb_book()->contract[rb_book()->n_contracts - 1u].contract = (uint16_t)draw(source, 70);
}

static const int32_t approved_days[] = {0, 1, -1, INT32_MIN, INT32_MAX, 20785, 84006};

static void build_approvals(prng *source) {
    static const int64_t starts[] = {1795946400, 1796000000, 1797000000, 0, INT64_MAX, INT64_MIN};
    staff_schedule_row rows[6];
    unsigned count = draw(source, 7);
    for (unsigned index = 0; index < count; index++) {
        rows[index] = (staff_schedule_row){.start_utc = starts[draw(source, 6)], .person = people_pool[draw(source, 10)],
                                           .position = (uint8_t)draw(source, 40), .slot = (uint8_t)draw(source, 4)};
        rows[index].end_utc = draw(source, 5) == 0u || rows[index].start_utc > INT64_MAX - 21600 ? starts[draw(source, 6)] : rows[index].start_utc + 21600;
    }
    require(rb_approval(rb_day("2026-12-01"), rows, (uint16_t)count));
    if (draw(source, 5) == 0u) rb_book()->approval[0].shifts = draw(source, 3) == 0u ? UINT32_MAX : draw(source, 9);
    if (draw(source, 6) == 0u) rb_book()->n_rows = draw(source, 2) == 0u ? UINT32_MAX : draw(source, 4);
    if (draw(source, 8) == 0u) rb_book()->n_approvals = draw(source, 2) == 0u ? UINT32_MAX : draw(source, 3);
}

static void build_book(prng *source) {
    unsigned count = draw(source, 8);
    for (unsigned index = 0; index < count; index++) build_contract(source);
    for (uint8_t position = 1; position <= 32u; position++) (void)rb_role(position, (uint8_t)draw(source, 4));
    if (draw(source, 3) != 0u) build_approvals(source);
    if (draw(source, 2) == 0u) rb_book()->approved_on[0] = approved_days[draw(source, 7)];
    if (draw(source, 10) == 0u) rb_book()->n_contracts = draw(source, 2) == 0u ? UINT32_MAX : 70u;
}

static void build_state(prng *source) {
    require(rb_fresh());
    build_people(source);
    build_positions(source);
    build_calendar(source);
    build_extreme_row(source);
    build_rows(source);
    if (together && draw(source, 2) == 0u) build_ties(source);
    build_book(source);
}

static uint8_t valid_outcome(uint16_t tool, uint8_t pick) {
    static const uint8_t full[] = {STAFF_OUTCOME_CHANGED, STAFF_OUTCOME_UNCHANGED, STAFF_OUTCOME_REFUSED, STAFF_OUTCOME_BAD_ARGUMENTS};
    if (tool == STAFF_TOOL_LIST_CONTRACTS || tool == STAFF_TOOL_EXPORT_SCHEDULE) {
        return pick % 2u == 0u ? STAFF_OUTCOME_READ : STAFF_OUTCOME_BAD_ARGUMENTS;
    }
    return full[pick % 4u];
}

static void start_answered(fuzz_case *current, const uint8_t *data) {
    static const uint16_t tools[] = {STAFF_TOOL_LIST_CONTRACTS, STAFF_TOOL_SET_CONTRACT, STAFF_TOOL_SET_ROLE,
                                     STAFF_TOOL_APPROVE_SCHEDULE, STAFF_TOOL_EXPORT_SCHEDULE};
    staff_answered_records *answered = &current->answered;
    uint16_t tool = data[0] % 12u < 10u ? tools[data[0] % 5u] : (uint16_t)(data[0] % 20u);
    *answered = rb_answered(tool, data[1] % 8u < 6u ? valid_outcome(tool, data[2]) : (uint8_t)(data[2] % 8u));
    answered->reason = data[3] % 9u;
    answered->position = data[4] % 36u;
    answered->role = data[5] % 4u;
    answered->person = people_pool[data[6] % 10u];
    answered->month_day = data[7] % 4u == 0u ? day_pool[data[8] % 10u] : rb_day(data[8] % 2u == 0u ? "2026-12-01" : "2026-11-01");
    answered->shifts = data[9] % 5u == 0u ? UINT32_MAX : data[10] % 4u;
    answered->minutes = data[11] % 5u == 0u ? UINT32_MAX : (uint32_t)data[12] * 7u;
    answered->offset = offset_pool[data[13] % 8u];
    answered->contract = (uint16_t)(data[14] % 9u);
    answered->part = data[15] % 4u;
    answered->late = data[16] % 3u;
    answered->call.ticket.person = people_pool[data[17] % 10u];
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
    static rm_model model;
    rm_input input = {.answered = &current->answered, .tail = current->tail, .tail_bytes = current->tail_bytes,
                      .book = rb_book(), .roster = rb_roster(), .calendar = rb_calendar(), .people = rb_people(),
                      .now = current->now};
    rm_render(&model, &input);
    if (model.used >= ROWS_TEXT_MAX) return shown.len == 0u;
    if (model.is_error != is_error || model.used != shown.len) return false;
    return model.used == 0u || memcmp(model.text, shown.ptr, model.used) == 0;
}

static void check_direct(const fuzz_case *current) {
    core_str_t shown;
    bool is_error = false;
    const rb_direct_run *run;
    rb_direct_time(current->now);
    run = rb_direct(&current->answered, (const char *)current->tail, current->tail_bytes, true);
    require(run->reserves == 1u && run->commits == 1u && run->reserved_kind == STAFF_CALL_REPLY);
    require(rb_direct_text(run, &shown, &is_error));
    require(text_agrees(current, shown, is_error));
}

static void check_kit(const fuzz_case *current) {
    core_str_t shown;
    bool is_error = false;
    require(rb_publish());
    require(rb_deliver_bytes(&current->answered, current->tail, current->tail_bytes, current->now) == EVTEST_OK);
    require(rb_rendered(&shown, &is_error));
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
