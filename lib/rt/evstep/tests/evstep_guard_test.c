#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/expect.h"
#include "lib/rt/evstep/tests/kit.h"

static kit_walk walk;

static lab_kit *cheat_without_the_flag(ctest_t *test, uint16_t act) {
    return expect_cheat(test, expect_order(act, CHEAT_WRITE), false, EVSTEP_DONE);
}

static void t_byte_past_the_declared_scratch_is_refused(ctest_t *test) {
    expect_cheat_refused(test, GO_SCRATCH_PAST, CHEAT_WRITE, EV_REFUSED_STATE_CHANGED);
}

static void t_declared_scratch_filled_twin_runs(ctest_t *test) {
    expect_twin_runs(test, GO_SCRATCH_PAST, 1);
}

static void t_byte_past_the_declared_scratch_without_the_flag_completes(ctest_t *test) {
    lab_kit *kit = cheat_without_the_flag(test, GO_SCRATCH_PAST);
    expect_done(test, kit, 1);
    CHECK_EQ_U64(test, kit->scratch[KIT_GUARD_BYTES + ACT_SCRATCH_BYTES], FILL_BYTE);
}

static void t_own_view_tail_write_is_refused(ctest_t *test) {
    expect_cheat_refused(test, GO_OWN_VIEW, CHEAT_WRITE, EV_REFUSED_STATE_CHANGED);
}

static void t_other_instance_reads_write_is_refused(ctest_t *test) {
    expect_cheat_refused(test, GO_OTHER_READS, CHEAT_WRITE, EV_REFUSED_STATE_CHANGED);
}

static void t_kind_row_write_is_refused(ctest_t *test) {
    expect_cheat_refused(test, GO_KIND_ROW, CHEAT_WRITE, EV_REFUSED_STATE_CHANGED);
}

static void t_reference_write_is_refused(ctest_t *test) {
    expect_cheat_refused(test, GO_REFERENCE, CHEAT_WRITE, EV_REFUSED_STATE_CHANGED);
}

static void t_own_view_read_twin_runs(ctest_t *test) {
    expect_twin_runs(test, GO_OWN_VIEW, 2);
}

static void t_other_instance_reads_read_twin_runs(ctest_t *test) {
    expect_twin_runs(test, GO_OTHER_READS, 2);
}

static void t_kind_row_read_twin_runs(ctest_t *test) {
    expect_twin_runs(test, GO_KIND_ROW, 2);
}

static void t_reference_read_twin_runs(ctest_t *test) {
    expect_twin_runs(test, GO_REFERENCE, 2);
}

static void t_own_view_write_without_the_flag_completes_and_is_cleared(ctest_t *test) {
    lab_kit *kit = cheat_without_the_flag(test, GO_OWN_VIEW);
    expect_done(test, kit, 1);
    CHECK(test, kit_plan_holds(kit));
}

static lab_kit *plan_write_stays(ctest_t *test, uint16_t act) {
    lab_kit *kit = cheat_without_the_flag(test, act);
    expect_done(test, kit, 1);
    CHECK(test, !kit_plan_holds(kit));
    return kit;
}

static void t_other_reads_write_without_the_flag_completes_and_stays(ctest_t *test) {
    lab_kit *kit = plan_write_stays(test, GO_OTHER_READS);
    CHECK_EQ_U64(test, kit->instances[WATCH_INSTANCE].reads[0].bytes, sizeof(probe_seen) + 1u);
}

static void t_kind_row_write_without_the_flag_completes_and_stays(ctest_t *test) {
    plan_write_stays(test, GO_KIND_ROW);
}

static void t_reference_write_without_the_flag_completes_and_stays(ctest_t *test) {
    plan_write_stays(test, GO_REFERENCE);
}

static void t_state_of_another_system_write_is_refused(ctest_t *test) {
    expect_cheat_refused(test, GO_OTHER_SYSTEM, CHEAT_WRITE, EV_REFUSED_STATE_CHANGED);
}

static void t_state_of_another_system_read_twin_runs(ctest_t *test) {
    expect_twin_runs(test, GO_OTHER_SYSTEM, 2);
}

static void t_state_of_another_system_write_without_the_flag_completes(ctest_t *test) {
    lab_kit *kit = cheat_without_the_flag(test, GO_OTHER_SYSTEM);
    expect_done(test, kit, 1);
    CHECK_EQ_U64(test, lab_kept_state()->notes, 1);
}

static void fill_runs(ctest_t *test, lab_kit *kit, uint16_t len, uint32_t used) {
    probe_go order = expect_order(GO_FILL, len);
    kit_go(kit, &order, NULL);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    CHECK_EQ_U64(test, kit->result.records, 2);
    CHECK_EQ_U64(test, kit->area.used, used);
    CHECK(test, kit_walk_area(kit, &walk) && walk.count == 2);
    CHECK(test, walk.count == 2 && walk.records[1].head.len == (len == 0 ? sizeof(probe_second) : len));
    CHECK(test, kit_zero_from(kit, kit->area.used) && kit_guards_hold(kit));
}

static void t_full_smallest_and_largest_records_are_never_refused(ctest_t *test) {
    static const uint16_t lens[2] = {0, sizeof(probe_first) + FIRST_NOTE_MAX};
    for (uint32_t index = 0; index < 2; index++) {
        uint32_t record = EV_RECORD_EVENT_OVERHEAD + (lens[index] == 0 ? sizeof(probe_second) : lens[index]);
        lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
        fill_runs(test, kit, lens[index], 56u + record);
        kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
        kit->area.used = KIT_AREA_BYTES - LAB_STEP_BYTES;
        fill_runs(test, kit, lens[index], KIT_AREA_BYTES - LAB_STEP_BYTES + 56u + record);
    }
}

static void t_full_budget_in_a_nearly_full_area_is_never_refused(ctest_t *test) {
    uint16_t len = TIGHT_STEP_BYTES - EV_STEP_REFUSAL_BYTES - 56u - EV_RECORD_EVENT_OVERHEAD;
    lab_kit *kit = evstep_kit_open(&tight_application, EVWIRE_BENCH);
    CHECK_EQ_I64(test, kit->built, EVPLAN_OK);
    kit->area.used = KIT_AREA_BYTES - TIGHT_STEP_BYTES;
    fill_runs(test, kit, len, KIT_AREA_BYTES - EV_STEP_REFUSAL_BYTES);
    kit = evstep_kit_open(&tight_application, EVWIRE_BENCH);
    kit->area.cap = KIT_AREA_BYTES - 3u;
    kit->area.used = KIT_AREA_BYTES - 8u - TIGHT_STEP_BYTES;
    fill_runs(test, kit, len, KIT_AREA_BYTES - 8u - EV_STEP_REFUSAL_BYTES);
    fill_runs(test, evstep_kit_open(&tight_application, EVWIRE_BENCH), 0, 56u + EV_RECORD_EVENT_OVERHEAD + 8u);
}

static lab_kit *dirty_area(uint32_t used, uint32_t dirty_at) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    probe_go order = expect_order(GO_DECLARED, 0);
    kit_go(kit, &order, NULL);
    kit->area.used = used;
    kit->area.bytes[dirty_at] = STRAY_BYTE;
    memset(&kit->result, 0x3C, sizeof kit->result);
    return kit;
}

static void t_non_zero_byte_past_used_on_entry_is_arg_with_the_flag(ctest_t *test) {
    static const uint32_t places[3][2] = {{0, KIT_AREA_BYTES - 1u}, {64, 64}, {0, LAB_STEP_BYTES}};
    for (uint32_t index = 0; index < 3; index++) {
        lab_kit *kit = dirty_area(places[index][0], places[index][1]);
        evstep_result untouched = kit->result;
        CHECK_EQ_I64(test, kit_run(kit), EVSTEP_ARG);
        CHECK_EQ_U64(test, kit->area.used, places[index][0]);
        CHECK_EQ_MEM(test, &kit->result, sizeof kit->result, &untouched, sizeof untouched);
        CHECK(test, kit_zero_from(kit, places[index][1] + 1u) && kit->area.bytes[places[index][1]] == STRAY_BYTE);
        CHECK(test, kit_zero_from(kit, 0) == false && kit_guards_hold(kit));
    }
}

static void t_non_zero_byte_past_used_on_entry_is_accepted_without_the_flag(ctest_t *test) {
    lab_kit *kit = dirty_area(0, KIT_AREA_BYTES - 1u);
    kit->engine.check_states = false;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    CHECK_EQ_U64(test, kit->result.records, 2);
    CHECK_EQ_U64(test, kit->area.bytes[KIT_AREA_BYTES - 1u], STRAY_BYTE);
}

static void t_non_zero_byte_before_used_is_accepted_with_the_flag(ctest_t *test) {
    lab_kit *kit = dirty_area(64, 63);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    CHECK_EQ_U64(test, kit->result.start, 64);
    CHECK_EQ_U64(test, kit->result.records, 2);
}

CTEST_SUITE("evstep_guard", {"byte_past_the_declared_scratch_is_refused", t_byte_past_the_declared_scratch_is_refused},
            {"declared_scratch_filled_twin_runs", t_declared_scratch_filled_twin_runs},
            {"byte_past_the_declared_scratch_without_the_flag_completes", t_byte_past_the_declared_scratch_without_the_flag_completes},
            {"own_view_tail_write_is_refused", t_own_view_tail_write_is_refused},
            {"other_instance_reads_write_is_refused", t_other_instance_reads_write_is_refused}, {"kind_row_write_is_refused", t_kind_row_write_is_refused},
            {"reference_write_is_refused", t_reference_write_is_refused}, {"own_view_read_twin_runs", t_own_view_read_twin_runs},
            {"other_instance_reads_read_twin_runs", t_other_instance_reads_read_twin_runs}, {"kind_row_read_twin_runs", t_kind_row_read_twin_runs},
            {"reference_read_twin_runs", t_reference_read_twin_runs},
            {"own_view_write_without_the_flag_completes_and_is_cleared", t_own_view_write_without_the_flag_completes_and_is_cleared},
            {"other_reads_write_without_the_flag_completes_and_stays", t_other_reads_write_without_the_flag_completes_and_stays},
            {"kind_row_write_without_the_flag_completes_and_stays", t_kind_row_write_without_the_flag_completes_and_stays},
            {"reference_write_without_the_flag_completes_and_stays", t_reference_write_without_the_flag_completes_and_stays},
            {"state_of_another_system_write_is_refused", t_state_of_another_system_write_is_refused},
            {"state_of_another_system_read_twin_runs", t_state_of_another_system_read_twin_runs},
            {"state_of_another_system_write_without_the_flag_completes", t_state_of_another_system_write_without_the_flag_completes},
            {"full_smallest_and_largest_records_are_never_refused", t_full_smallest_and_largest_records_are_never_refused},
            {"full_budget_in_a_nearly_full_area_is_never_refused", t_full_budget_in_a_nearly_full_area_is_never_refused},
            {"non_zero_byte_past_used_on_entry_is_arg_with_the_flag", t_non_zero_byte_past_used_on_entry_is_arg_with_the_flag},
            {"non_zero_byte_past_used_on_entry_is_accepted_without_the_flag", t_non_zero_byte_past_used_on_entry_is_accepted_without_the_flag},
            {"non_zero_byte_before_used_is_accepted_with_the_flag", t_non_zero_byte_before_used_is_accepted_with_the_flag})
