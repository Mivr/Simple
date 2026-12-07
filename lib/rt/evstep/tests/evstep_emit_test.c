#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/expect.h"
#include "lib/rt/evstep/tests/kit.h"

static lab_kit *run_act(uint16_t act, uint16_t arg, evstep_rc expected, ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    CHECK_EQ_I64(test, kit->built, EVPLAN_OK);
    CHECK_EQ_I64(test, kit_act(kit, act, arg), expected);
    return kit;
}

static void expect(ctest_t *test, const lab_kit *kit, ev_refusal reason, uint16_t emit_kind) {
    ev_step_refused want = expect_want(reason, PROBE_GO, emit_kind);
    expect_refusal(test, kit, &want);
}

static void t_undeclared_emit_is_refused(ctest_t *test) {
    lab_kit *kit = run_act(GO_UNDECLARED, 0, EVSTEP_REFUSED, test);
    expect(test, kit, EV_REFUSED_UNDECLARED_EMIT, PROBE_STRAY);
}

static void t_declared_emit_twin_runs(ctest_t *test) {
    lab_kit *kit = run_act(GO_DECLARED, 0, EVSTEP_DONE, test);
    expect_done(test, kit, 2);
}

static void t_too_many_emits_is_refused(ctest_t *test) {
    lab_kit *kit = run_act(GO_TOO_MANY, 0, EVSTEP_REFUSED, test);
    expect(test, kit, EV_REFUSED_TOO_MANY_EMITS, PROBE_FIRST);
}

static void t_most_emits_twin_runs(ctest_t *test) {
    lab_kit *kit = run_act(GO_MOST, 0, EVSTEP_DONE, test);
    expect_done(test, kit, 1 + GO_FIRST_MOST);
}

static void t_short_length_is_refused(ctest_t *test) {
    lab_kit *kit = run_act(GO_SHORT, 0, EVSTEP_REFUSED, test);
    expect(test, kit, EV_REFUSED_BAD_LENGTH, PROBE_FIRST);
}

static void t_long_length_is_refused(ctest_t *test) {
    lab_kit *kit = run_act(GO_LONG, 0, EVSTEP_REFUSED, test);
    expect(test, kit, EV_REFUSED_BAD_LENGTH, PROBE_FIRST);
}

static void t_longest_length_twin_runs(ctest_t *test) {
    lab_kit *kit = run_act(GO_LONGEST, 0, EVSTEP_DONE, test);
    expect_done(test, kit, 2);
}

static void t_reserve_while_open_is_refused(ctest_t *test) {
    lab_kit *kit = run_act(GO_DOUBLE_RESERVE, 0, EVSTEP_REFUSED, test);
    expect(test, kit, EV_REFUSED_OPEN_RESERVATION, PROBE_SECOND);
}

static void t_return_with_open_reservation_is_refused(ctest_t *test) {
    lab_kit *kit = run_act(GO_LEAVE_OPEN, 0, EVSTEP_REFUSED, test);
    expect(test, kit, EV_REFUSED_OPEN_RESERVATION, PROBE_SECOND);
}

static void t_reserve_commit_twice_twin_runs(ctest_t *test) {
    lab_kit *kit = run_act(GO_TWO_RESERVATIONS, 0, EVSTEP_DONE, test);
    expect_done(test, kit, 3);
}

static void t_commit_without_reserve_is_refused(ctest_t *test) {
    lab_kit *kit = run_act(GO_COMMIT_ALONE, 0, EVSTEP_REFUSED, test);
    expect(test, kit, EV_REFUSED_COMMIT_WITHOUT_RESERVE, EV_NO_KIND);
}

static void t_second_commit_of_one_reserve_is_refused(ctest_t *test) {
    lab_kit *kit = run_act(GO_DOUBLE_COMMIT, 0, EVSTEP_REFUSED, test);
    expect(test, kit, EV_REFUSED_COMMIT_WITHOUT_RESERVE, EV_NO_KIND);
}

static lab_kit *run_tight(uint16_t arg, evstep_rc expected, ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&tight_application, EVWIRE_BENCH);
    CHECK_EQ_I64(test, kit->built, EVPLAN_OK);
    CHECK_EQ_I64(test, kit_act(kit, GO_SIZED, arg), expected);
    return kit;
}

static void t_reserve_past_the_budget_is_refused(ctest_t *test) {
    lab_kit *kit = run_tight(sizeof(probe_first) + 25u, EVSTEP_REFUSED, test);
    expect(test, kit, EV_REFUSED_OVER_BUDGET, PROBE_FIRST);
}

static void t_reserve_up_to_the_budget_twin_runs(ctest_t *test) {
    lab_kit *kit = run_tight(sizeof(probe_first) + 24u, EVSTEP_DONE, test);
    expect_done(test, kit, 2);
    CHECK_EQ_U64(test, kit->area.used, TIGHT_STEP_BYTES - EV_STEP_REFUSAL_BYTES);
}

static void t_refusal_after_the_first_stops_every_emit(ctest_t *test) {
    static const unsigned char script[] = {2, 1, 9, 9, 3, 0, 0, 0, 2, 3, 12};
    probe_go order = {.act = GO_SCRIPT, .arg = 0, .script_bytes = sizeof script, .reserved = 0};
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    kit_go(kit, &order, script);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_REFUSED);
    expect(test, kit, EV_REFUSED_UNDECLARED_EMIT, PROBE_STRAY);
}

static void t_refusal_in_a_later_record_names_that_record(ctest_t *test) {
    static const unsigned char script[] = {0, 1, 2, 1, 2, 3, 12};
    probe_go order = {.act = GO_SCRIPT, .arg = 0, .script_bytes = sizeof script, .reserved = 0};
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    ev_step_refused want = expect_want(EV_REFUSED_UNDECLARED_EMIT, PROBE_FIRST, PROBE_STRAY);
    want.at_seq = KIT_SEQ + 1u;
    kit_go(kit, &order, script);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_REFUSED);
    expect_refusal(test, kit, &want);
}

CTEST_SUITE("evstep_emit", {"undeclared_emit_is_refused", t_undeclared_emit_is_refused},
            {"declared_emit_twin_runs", t_declared_emit_twin_runs},
            {"too_many_emits_is_refused", t_too_many_emits_is_refused},
            {"most_emits_twin_runs", t_most_emits_twin_runs},
            {"short_length_is_refused", t_short_length_is_refused},
            {"long_length_is_refused", t_long_length_is_refused},
            {"longest_length_twin_runs", t_longest_length_twin_runs},
            {"reserve_while_open_is_refused", t_reserve_while_open_is_refused},
            {"return_with_open_reservation_is_refused", t_return_with_open_reservation_is_refused},
            {"reserve_commit_twice_twin_runs", t_reserve_commit_twice_twin_runs},
            {"commit_without_reserve_is_refused", t_commit_without_reserve_is_refused},
            {"second_commit_of_one_reserve_is_refused", t_second_commit_of_one_reserve_is_refused},
            {"reserve_past_the_budget_is_refused", t_reserve_past_the_budget_is_refused},
            {"reserve_up_to_the_budget_twin_runs", t_reserve_up_to_the_budget_twin_runs},
            {"refusal_after_the_first_stops_every_emit", t_refusal_after_the_first_stops_every_emit},
            {"refusal_in_a_later_record_names_that_record", t_refusal_in_a_later_record_names_that_record})
