#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/expect.h"
#include "lib/rt/evstep/tests/kit.h"

static kit_walk walk;

static void fold_refused(ctest_t *test, uint16_t act, ev_refusal reason) {
    lab_kit *kit = expect_cheat(test, expect_order(act, CHEAT_WRITE), true, EVSTEP_REFUSED);
    ev_step_refused want = expect_want(reason, PROBE_GO, EV_NO_KIND);
    want.module = WATCH_INSTANCE;
    expect_refusal(test, kit, &want);
}

static lab_kit *fold_unchecked(ctest_t *test, uint16_t act) {
    return expect_cheat(test, expect_order(act, CHEAT_WRITE), false, EVSTEP_DONE);
}

static void t_fold_write_into_another_state_is_refused(ctest_t *test) {
    fold_refused(test, GO_FOLD_OTHER_STATE, EV_REFUSED_STATE_CHANGED);
}

static void t_fold_write_into_a_record_is_refused(ctest_t *test) {
    fold_refused(test, GO_FOLD_RECORD, EV_REFUSED_SEAL_BROKEN);
}

static void t_fold_write_into_the_plan_is_refused(ctest_t *test) {
    fold_refused(test, GO_FOLD_PLAN, EV_REFUSED_STATE_CHANGED);
}

static void t_fold_write_into_the_window_is_refused(ctest_t *test) {
    fold_refused(test, GO_FOLD_WINDOW, EV_REFUSED_INVALID_EMIT);
}

static void t_fold_read_of_another_state_twin_runs(ctest_t *test) {
    expect_twin_runs(test, GO_FOLD_OTHER_STATE, 1);
}

static void t_fold_read_of_a_record_twin_runs(ctest_t *test) {
    expect_twin_runs(test, GO_FOLD_RECORD, 1);
    CHECK_EQ_U64(test, lab_seen_state()->reserved, GO_FOLD_RECORD);
}

static void t_fold_read_of_the_plan_twin_runs(ctest_t *test) {
    expect_twin_runs(test, GO_FOLD_PLAN, 1);
}

static void t_fold_read_of_the_window_twin_runs(ctest_t *test) {
    expect_twin_runs(test, GO_FOLD_WINDOW, 1);
}

static void t_fold_other_state_write_without_the_flag_completes(ctest_t *test) {
    lab_kit *kit = fold_unchecked(test, GO_FOLD_OTHER_STATE);
    expect_done(test, kit, 1);
    CHECK_EQ_U64(test, lab_kept_state()->notes, 1);
}

static void t_fold_record_write_without_the_flag_completes_unsealed(ctest_t *test) {
    lab_kit *kit = fold_unchecked(test, GO_FOLD_RECORD);
    CHECK_EQ_U64(test, kit->area.bytes[EV_RECORD_EVENT_OVERHEAD], GO_FOLD_RECORD + 1u);
    CHECK(test, !kit_walk_area(kit, &walk));
    CHECK(test, kit_zero_from(kit, kit->area.used) && kit_guards_hold(kit));
}

static void t_fold_plan_write_without_the_flag_completes_and_stays(ctest_t *test) {
    lab_kit *kit = fold_unchecked(test, GO_FOLD_PLAN);
    expect_done(test, kit, 1);
    CHECK(test, !kit_plan_holds(kit));
}

static void t_fold_window_write_without_the_flag_completes_outside_records(ctest_t *test) {
    lab_kit *kit = fold_unchecked(test, GO_FOLD_WINDOW);
    uint32_t place = EV_RECORD_EVENT_OVERHEAD + LAB_STEP_BYTES;
    CHECK(test, kit_walk_area(kit, &walk) && walk.count == 1);
    CHECK(test, kit->area.used <= place);
    CHECK_EQ_U64(test, kit->area.bytes[place], STRAY_BYTE);
    CHECK(test, kit_zero_from(kit, place + 1u) && kit_guards_hold(kit));
}

CTEST_SUITE("evstep_fold_guard", {"fold_write_into_another_state_is_refused", t_fold_write_into_another_state_is_refused},
            {"fold_write_into_a_record_is_refused", t_fold_write_into_a_record_is_refused},
            {"fold_write_into_the_plan_is_refused", t_fold_write_into_the_plan_is_refused},
            {"fold_write_into_the_window_is_refused", t_fold_write_into_the_window_is_refused},
            {"fold_read_of_another_state_twin_runs", t_fold_read_of_another_state_twin_runs},
            {"fold_read_of_a_record_twin_runs", t_fold_read_of_a_record_twin_runs},
            {"fold_read_of_the_plan_twin_runs", t_fold_read_of_the_plan_twin_runs},
            {"fold_read_of_the_window_twin_runs", t_fold_read_of_the_window_twin_runs},
            {"fold_other_state_write_without_the_flag_completes", t_fold_other_state_write_without_the_flag_completes},
            {"fold_record_write_without_the_flag_completes_unsealed", t_fold_record_write_without_the_flag_completes_unsealed},
            {"fold_plan_write_without_the_flag_completes_and_stays", t_fold_plan_write_without_the_flag_completes_and_stays},
            {"fold_window_write_without_the_flag_completes_outside_records",
             t_fold_window_write_without_the_flag_completes_outside_records})
