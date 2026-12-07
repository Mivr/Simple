#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/expect.h"
#include "lib/rt/evstep/tests/fill.h"

typedef enum { START_GO = 0, START_NOTE, START_STARTED, START_REFUSAL, START_QUIET, START_SPOIL, START_COUNT } start_kind;

typedef struct start_row {
    uint32_t bound;
    evstep_rc result;
    uint32_t records;
    uint32_t written;
} start_row;

static const start_row START_ROWS[START_COUNT] = {
    {GO_BOUND, EVSTEP_DONE, 1u + GO_OUT_MOST, GO_BOUND},
    {NOTE_BOUND, EVSTEP_DONE, 1u + NOTE_OUT_MOST, NOTE_BOUND},
    {STARTED_BOUND, EVSTEP_DONE, 2, STARTED_BOUND},
    {REFUSAL_BOUND, EVSTEP_DONE, 2, REFUSAL_BOUND},
    {QUIET_BOUND, EVSTEP_DONE, 1, QUIET_BOUND},
    {SPOIL_BOUND, EVSTEP_REFUSED, 2, SPOIL_BOUND + EV_STEP_REFUSAL_BYTES},
};

static void start_input(lab_kit *kit, uint16_t kind, const void *payload, uint32_t len) {
    memset(kit->payload, 0, sizeof kit->payload);
    memcpy(kit->payload, payload, len);
    kit->input = (evstep_input){.system = 0, .stored = false, .origin = NULL, .payload = kit->payload};
    kit->input.head = (ev_head){.len = len, .kind = kind, .reserved = 0, .seq = KIT_SEQ, .cause = 0,
                                .time_us = kit_time};
}

static void start_go(lab_kit *kit, uint16_t act) {
    _Alignas(8) unsigned char payload[sizeof(pump_order) + GO_TAIL_MAX];
    pump_order order = {.value = 1, .act = act, .tail_bytes = GO_TAIL_MAX, .reserved = 0};
    memset(payload, 'g', sizeof payload);
    memcpy(payload, &order, sizeof order);
    start_input(kit, PUMP_GO, payload, sizeof payload);
}

static void start_refusal(lab_kit *kit) {
    ev_step_refused refusal;
    memset(&refusal, 0, sizeof refusal);
    refusal.at_seq = 5;
    refusal.origin_seq = 4;
    refusal.reason = EV_REFUSED_TOO_MANY_EMITS;
    refusal.kind = FILL_POST_NOTE;
    refusal.emit_kind = EV_NO_KIND;
    refusal.origin_system = 1;
    start_input(kit, EV_KIND_STEP_REFUSED, &refusal, sizeof refusal);
    kit->origin = (rawfile_origin){.system = 2, .seq = 9, .offset = 4096};
    kit->input.origin = &kit->origin;
    kit->input.stored = true;
}

static void start_note(lab_kit *kit, uint16_t kind) {
    pump_note note = {.value = 3};
    start_input(kit, kind, &note, sizeof note);
}

static void set_start(lab_kit *kit, start_kind start) {
    if (start == START_GO) start_go(kit, GO_OUT_MOST);
    if (start == START_NOTE) kit_routed(kit, 7, 3);
    if (start == START_STARTED) kit_started(kit, 1);
    if (start == START_REFUSAL) start_refusal(kit);
    if (start == START_QUIET) start_note(kit, PUMP_QUIET);
    if (start == START_SPOIL) start_note(kit, PUMP_SPOIL);
}

static lab_kit *open_fill(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&fill_application, EVWIRE_STRICT);
    CHECK_EQ_I64(test, kit->built, EVPLAN_OK);
    return kit;
}

static void t_a_step_at_exactly_its_bound_fits(ctest_t *test) {
    for (uint32_t start = 0; start < START_COUNT; start++) {
        const start_row *row = &START_ROWS[start];
        lab_kit *kit = open_fill(test);
        set_start(kit, (start_kind)start);
        kit->area.cap = row->bound + EV_STEP_REFUSAL_BYTES;
        CHECK_EQ_I64(test, kit_run(kit), row->result);
        CHECK_EQ_U64(test, kit->area.used, row->written);
        CHECK_EQ_U64(test, kit->result.records, row->records);
        CHECK(test, kit_zero_from(kit, kit->area.used));
        CHECK(test, kit_guards_hold(kit));
    }
}

static void t_one_byte_more_is_refused_as_today(ctest_t *test) {
    for (uint32_t start = 0; start < START_COUNT; start++) {
        lab_kit *kit = open_fill(test);
        set_start(kit, (start_kind)start);
        kit->area.cap = START_ROWS[start].bound + EV_STEP_REFUSAL_BYTES - 1u;
        CHECK_EQ_I64(test, kit_run(kit), EVSTEP_NO_ROOM);
        CHECK_EQ_U64(test, kit->area.used, 0);
        CHECK(test, kit_zero_from(kit, 0));
        CHECK(test, kit_guards_hold(kit));
    }
}

static void t_a_step_reserves_the_bound_of_its_start_kind(ctest_t *test) {
    lab_kit *kit = open_fill(test);
    uint32_t used = KIT_AREA_BYTES - (GO_BOUND + EV_STEP_REFUSAL_BYTES);
    CHECK(test, KIT_AREA_BYTES - used < FILL_STEP_BYTES);
    set_start(kit, START_GO);
    kit->area.used = used;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    expect_done(test, kit, 1u + GO_OUT_MOST);
    CHECK_EQ_U64(test, kit->area.used, KIT_AREA_BYTES - EV_STEP_REFUSAL_BYTES);
    kit = open_fill(test);
    used = KIT_AREA_BYTES - (NOTE_BOUND + EV_STEP_REFUSAL_BYTES);
    set_start(kit, START_GO);
    kit->area.used = used;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_NO_ROOM);
    set_start(kit, START_NOTE);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    expect_done(test, kit, 1u + NOTE_OUT_MOST);
}

static void t_a_local_step_refused_is_not_an_input_as_today(ctest_t *test) {
    ev_step_refused refusal;
    lab_kit *kit = open_fill(test);
    memset(&refusal, 0, sizeof refusal);
    refusal.reason = EV_REFUSED_TOO_MANY_EMITS;
    start_input(kit, EV_KIND_STEP_REFUSED, &refusal, sizeof refusal);
    kit->area.cap = FILL_STEP_BYTES - 1u;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_NO_ROOM);
    kit->area.cap = FILL_STEP_BYTES;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_NOT_INPUT);
    CHECK_EQ_U64(test, kit->area.used, 0);
    CHECK(test, kit_zero_from(kit, 0));
}

static void too_many_in(ctest_t *test, uint32_t cap) {
    lab_kit *kit = open_fill(test);
    ev_step_refused want = expect_want(EV_REFUSED_TOO_MANY_EMITS, PUMP_GO, PUMP_OUT);
    start_go(kit, GO_OUT_MOST + 1u);
    kit->area.cap = cap;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_REFUSED);
    expect_refusal(test, kit, &want);
    CHECK_EQ_U64(test, fill_pump_state()->tally.gos, 0);
}

static void t_a_module_emitting_more_than_most_is_refused_as_before(ctest_t *test) {
    too_many_in(test, GO_BOUND + EV_STEP_REFUSAL_BYTES);
    too_many_in(test, FILL_STEP_BYTES);
    too_many_in(test, KIT_AREA_BYTES);
}

static void t_a_step_writing_past_its_bound_is_refused_over_budget(ctest_t *test) {
    lab_kit *kit = open_fill(test);
    ev_step_refused want = expect_want(EV_REFUSED_OVER_BUDGET, PUMP_GO, PUMP_OUT);
    evplan_kind *row = &kit->kinds[evplan_kind_of(&kit->plan, 0, PUMP_GO) - kit->kinds];
    row->bound -= 8u;
    CHECK_EQ_U64(test, evplan_step_bound(&kit->plan, 0, PUMP_GO, false), GO_BOUND - 8u);
    start_go(kit, GO_OUT_MOST);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_REFUSED);
    expect_refusal(test, kit, &want);
    kit_restore_plan(kit);
    evstep_kit_reset(kit);
    start_go(kit, GO_OUT_MOST);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    expect_done(test, kit, 1u + GO_OUT_MOST);
}

static void t_a_bench_plan_reserves_step_bytes_as_today(ctest_t *test) {
    probe_go order = {.act = GO_QUIET, .arg = 0, .script_bytes = 0, .reserved = 0};
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_BENCH);
    CHECK_EQ_I64(test, kit->built, EVPLAN_OK);
    kit_go(kit, &order, NULL);
    kit->area.cap = LAB_STEP_BYTES - 8u;
    CHECK(test, LAB_GO_RESERVATION < kit->area.cap);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_NO_ROOM);
    CHECK_EQ_U64(test, kit->area.used, 0);
    kit->area.cap = LAB_STEP_BYTES;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    kit_go(kit, &order, NULL);
    kit->area.cap = LAB_GO_RESERVATION;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
}

static void t_the_bounds_are_the_plans(ctest_t *test) {
    lab_kit *kit = open_fill(test);
    CHECK_EQ_U64(test, evplan_step_bound(&kit->plan, 0, PUMP_GO, false), GO_BOUND);
    CHECK_EQ_U64(test, evplan_step_bound(&kit->plan, 0, FILL_NOTE, true), NOTE_BOUND);
    CHECK_EQ_U64(test, evplan_step_bound(&kit->plan, 0, EV_KIND_STARTED, false), STARTED_BOUND);
    CHECK_EQ_U64(test, evplan_step_bound(&kit->plan, 0, EV_KIND_STEP_REFUSED, true), REFUSAL_BOUND);
    CHECK_EQ_U64(test, evplan_step_bound(&kit->plan, 0, PUMP_QUIET, false), QUIET_BOUND);
    CHECK_EQ_U64(test, evplan_step_bound(&kit->plan, 0, PUMP_SPOIL, false), SPOIL_BOUND);
    CHECK_EQ_U64(test, evplan_step_bound(&kit->plan, 0, EV_KIND_STEP_REFUSED, false), 0);
}

CTEST_SUITE("evstep_reserve", {"a_step_at_exactly_its_bound_fits", t_a_step_at_exactly_its_bound_fits},
            {"one_byte_more_is_refused_as_today", t_one_byte_more_is_refused_as_today},
            {"a_step_reserves_the_bound_of_its_start_kind", t_a_step_reserves_the_bound_of_its_start_kind},
            {"a_local_step_refused_is_not_an_input_as_today", t_a_local_step_refused_is_not_an_input_as_today},
            {"a_module_emitting_more_than_most_is_refused_as_before",
             t_a_module_emitting_more_than_most_is_refused_as_before},
            {"a_step_writing_past_its_bound_is_refused_over_budget",
             t_a_step_writing_past_its_bound_is_refused_over_budget},
            {"a_bench_plan_reserves_step_bytes_as_today", t_a_bench_plan_reserves_step_bytes_as_today},
            {"the_bounds_are_the_plans", t_the_bounds_are_the_plans})
