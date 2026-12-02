#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/expect.h"
#include "lib/rt/evstep/tests/kit.h"

static lab_kit *run_act(uint16_t act, bool check_states, evstep_rc expected, ctest_t *test) {
    lab_kit *kit = kit_open(&lab_application, EVWIRE_STRICT);
    probe_go order = {.act = act, .arg = 0, .script_bytes = 0, .reserved = 0};
    CHECK_EQ_I64(test, kit->built, EVPLAN_OK);
    kit->engine.check_states = check_states;
    kit_go(kit, &order, NULL);
    CHECK_EQ_I64(test, kit_run(kit), expected);
    return kit;
}

static void t_state_change_is_refused(ctest_t *test) {
    lab_kit *kit = run_act(GO_CHANGE_STATE, true, EVSTEP_REFUSED, test);
    ev_step_refused want = expect_want(EV_REFUSED_STATE_CHANGED, PROBE_GO, EV_NO_KIND);
    expect_refusal(test, kit, &want);
}

static void t_state_read_twin_runs(ctest_t *test) {
    lab_kit *kit = run_act(GO_READ_STATE, true, EVSTEP_DONE, test);
    expect_done(test, kit, 2);
}

static void t_state_change_passes_without_the_flag(ctest_t *test) {
    lab_kit *kit = run_act(GO_CHANGE_STATE, false, EVSTEP_DONE, test);
    expect_done(test, kit, 1);
    CHECK_EQ_U64(test, lab_seen_state()->reserved, 1);
}

static void t_write_into_the_handled_record_is_refused(ctest_t *test) {
    lab_kit *kit = run_act(GO_WRITE_HANDLED, true, EVSTEP_REFUSED, test);
    ev_step_refused want = expect_want(EV_REFUSED_SEAL_BROKEN, PROBE_GO, EV_NO_KIND);
    want.module = EV_NO_INSTANCE;
    expect_refusal(test, kit, &want);
    CHECK_EQ_U64(test, kit->area.bytes[EV_RECORD_EVENT_OVERHEAD + offsetof(probe_go, arg)], 0);
}

static void t_handled_record_read_only_twin_runs(ctest_t *test) {
    lab_kit *kit = run_act(GO_DECLARED, true, EVSTEP_DONE, test);
    expect_done(test, kit, 2);
}

static void t_seal_check_needs_the_flag(ctest_t *test) {
    lab_kit *kit = run_act(GO_WRITE_HANDLED, false, EVSTEP_DONE, test);
    rawfile_record record;
    CHECK_EQ_U64(test, kit->result.records, 1);
    CHECK(test, !rawfile_parse(kit->area.bytes, kit->area.used, 0, &record));
}

static void t_write_into_an_earlier_record_is_refused(ctest_t *test) {
    lab_kit *kit = run_act(GO_REMEMBER, true, EVSTEP_REFUSED, test);
    ev_step_refused want = expect_want(EV_REFUSED_SEAL_BROKEN, PROBE_GO, EV_NO_KIND);
    want.module = EV_NO_INSTANCE;
    expect_refusal(test, kit, &want);
}

static void t_write_into_a_pending_record_is_refused_without_the_flag(ctest_t *test) {
    lab_kit *kit = run_act(GO_PENDING, false, EVSTEP_REFUSED, test);
    ev_step_refused want = expect_want(EV_REFUSED_SEAL_BROKEN, PROBE_GO, EV_NO_KIND);
    want.module = EV_NO_INSTANCE;
    expect_refusal(test, kit, &want);
}

static void t_fan_out_passes_both_checks(ctest_t *test) {
    lab_kit *kit = run_act(GO_FAN, true, EVSTEP_DONE, test);
    expect_done(test, kit, 1);
    kit = kit_open(&lab_application, EVWIRE_STRICT);
    CHECK_EQ_I64(test, kit_act(kit, GO_FAN, 3), EVSTEP_DONE);
    expect_done(test, kit, 13);
}

CTEST_SUITE("evstep_check", {"state_change_is_refused", t_state_change_is_refused},
            {"state_read_twin_runs", t_state_read_twin_runs},
            {"state_change_passes_without_the_flag", t_state_change_passes_without_the_flag},
            {"write_into_the_handled_record_is_refused", t_write_into_the_handled_record_is_refused},
            {"handled_record_read_only_twin_runs", t_handled_record_read_only_twin_runs},
            {"seal_check_needs_the_flag", t_seal_check_needs_the_flag},
            {"write_into_an_earlier_record_is_refused", t_write_into_an_earlier_record_is_refused},
            {"write_into_a_pending_record_is_refused_without_the_flag",
             t_write_into_a_pending_record_is_refused_without_the_flag},
            {"fan_out_passes_both_checks", t_fan_out_passes_both_checks})
