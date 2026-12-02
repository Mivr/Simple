#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/expect.h"
#include "lib/rt/evstep/tests/kit.h"

enum {
    INPUT_BYTES = EV_RECORD_EVENT_OVERHEAD + sizeof(probe_go),
    FIRST_BYTES = EV_RECORD_EVENT_OVERHEAD + sizeof(probe_first),
    STRAY_TAIL = INPUT_BYTES + FIRST_BYTES
};

static kit_walk walk;

static void refused_in_a_later_record(ctest_t *test, uint16_t act, uint16_t arg, uint64_t at_seq) {
    lab_kit *kit = expect_cheat(test, expect_order(act, arg), true, EVSTEP_REFUSED);
    ev_step_refused want = expect_want(EV_REFUSED_SEAL_BROKEN, PROBE_FIRST, EV_NO_KIND);
    want.at_seq = at_seq;
    expect_refusal(test, kit, &want);
}

static void completes_with_the_change(ctest_t *test, uint16_t act, uint16_t arg, uint32_t changed_at) {
    lab_kit *kit = expect_cheat(test, expect_order(act, arg), false, EVSTEP_DONE);
    uint32_t before = act == GO_EARLIER_CHANGE ? 0 : arg;
    CHECK(test, changed_at < kit->area.used);
    CHECK_EQ_U64(test, kit->area.bytes[changed_at], before + 1u);
    CHECK_EQ_I64(test, kit_walk_area(kit, &walk), arg == CHEAT_RESEAL);
    CHECK(test, kit_zero_from(kit, kit->area.used) && kit_guards_hold(kit));
}

static void t_handled_record_change_is_refused_naming_the_instance(ctest_t *test) {
    expect_cheat_refused(test, GO_HANDLED_CHANGE, CHEAT_WRITE, EV_REFUSED_SEAL_BROKEN);
}

static void t_handled_record_change_resealed_is_refused_naming_the_instance(ctest_t *test) {
    expect_cheat_refused(test, GO_HANDLED_CHANGE, CHEAT_RESEAL, EV_REFUSED_SEAL_BROKEN);
}

static void t_handled_record_read_twin_runs(ctest_t *test) {
    expect_twin_runs(test, GO_HANDLED_CHANGE, 2);
}

static void t_input_change_is_refused_naming_the_instance(ctest_t *test) {
    refused_in_a_later_record(test, GO_INPUT_CHANGE, CHEAT_WRITE, KIT_SEQ + 1u);
}

static void t_input_change_resealed_is_refused_naming_the_instance(ctest_t *test) {
    refused_in_a_later_record(test, GO_INPUT_CHANGE, CHEAT_RESEAL, KIT_SEQ + 1u);
}

static void t_input_read_twin_runs(ctest_t *test) {
    expect_twin_runs(test, GO_INPUT_CHANGE, 3);
}

static void t_earlier_record_change_is_refused_naming_the_instance(ctest_t *test) {
    refused_in_a_later_record(test, GO_EARLIER_CHANGE, CHEAT_WRITE, KIT_SEQ + 2u);
}

static void t_earlier_record_change_resealed_is_refused_naming_the_instance(ctest_t *test) {
    refused_in_a_later_record(test, GO_EARLIER_CHANGE, CHEAT_RESEAL, KIT_SEQ + 2u);
}

static void t_earlier_record_read_twin_runs(ctest_t *test) {
    expect_twin_runs(test, GO_EARLIER_CHANGE, 4);
}

static void t_handled_change_without_the_flag_completes_unsealed(ctest_t *test) {
    completes_with_the_change(test, GO_HANDLED_CHANGE, CHEAT_WRITE, EV_RECORD_EVENT_OVERHEAD + offsetof(probe_go, arg));
}

static void t_handled_resealed_without_the_flag_completes_changed(ctest_t *test) {
    completes_with_the_change(test, GO_HANDLED_CHANGE, CHEAT_RESEAL, EV_RECORD_EVENT_OVERHEAD + offsetof(probe_go, arg));
}

static void t_input_change_without_the_flag_completes_unsealed(ctest_t *test) {
    completes_with_the_change(test, GO_INPUT_CHANGE, CHEAT_WRITE, EV_RECORD_EVENT_OVERHEAD + offsetof(probe_go, arg));
}

static void t_input_resealed_without_the_flag_completes_changed(ctest_t *test) {
    completes_with_the_change(test, GO_INPUT_CHANGE, CHEAT_RESEAL, EV_RECORD_EVENT_OVERHEAD + offsetof(probe_go, arg));
}

static void t_earlier_change_without_the_flag_completes_unsealed(ctest_t *test) {
    completes_with_the_change(test, GO_EARLIER_CHANGE, CHEAT_WRITE,
                              INPUT_BYTES + EV_RECORD_EVENT_OVERHEAD + offsetof(probe_first, seen));
}

static void t_earlier_resealed_without_the_flag_completes_changed(ctest_t *test) {
    completes_with_the_change(test, GO_EARLIER_CHANGE, CHEAT_RESEAL,
                              INPUT_BYTES + EV_RECORD_EVENT_OVERHEAD + offsetof(probe_first, seen));
}

static void t_byte_past_the_reservation_inside_the_budget_is_refused(ctest_t *test) {
    expect_cheat_refused(test, GO_STRAY, STRAY_INSIDE_BUDGET, EV_REFUSED_INVALID_EMIT);
}

static void t_byte_past_the_reservation_past_the_budget_is_refused(ctest_t *test) {
    expect_cheat_refused(test, GO_STRAY, STRAY_PAST_BUDGET, EV_REFUSED_INVALID_EMIT);
}

static void t_byte_inside_the_reservation_twin_runs(ctest_t *test) {
    expect_twin_runs(test, GO_STRAY, 5);
}

static void t_stray_without_the_flag_completes_and_next_reserve_clears_it(ctest_t *test) {
    lab_kit *kit = expect_cheat(test, expect_order(GO_STRAY, STRAY_INSIDE_BUDGET), false, EVSTEP_DONE);
    CHECK(test, kit_walk_area(kit, &walk));
    CHECK_EQ_U64(test, walk.count, 5);
    CHECK_EQ_U64(test, walk.records[2].offset, STRAY_TAIL);
    CHECK(test, kit->area.bytes[STRAY_TAIL + STRAY_AFTER_RECORD] != STRAY_BYTE);
    CHECK(test, kit_zero_from(kit, kit->area.used) && kit_guards_hold(kit));
}

static void t_stray_past_budget_without_the_flag_stays_outside_records(ctest_t *test) {
    lab_kit *kit = expect_cheat(test, expect_order(GO_STRAY, STRAY_PAST_BUDGET), false, EVSTEP_DONE);
    CHECK(test, kit_walk_area(kit, &walk));
    CHECK_EQ_U64(test, walk.count, 5);
    CHECK(test, kit->area.used <= STRAY_TAIL + LAB_STEP_BYTES);
    CHECK_EQ_U64(test, kit->area.bytes[STRAY_TAIL + LAB_STEP_BYTES], STRAY_BYTE);
    CHECK(test, kit_zero_from(kit, STRAY_TAIL + LAB_STEP_BYTES + 1u) && kit_guards_hold(kit));
}

CTEST_SUITE("evstep_memory", {"handled_record_change_is_refused_naming_the_instance", t_handled_record_change_is_refused_naming_the_instance},
            {"handled_record_change_resealed_is_refused_naming_the_instance", t_handled_record_change_resealed_is_refused_naming_the_instance},
            {"handled_record_read_twin_runs", t_handled_record_read_twin_runs},
            {"input_change_is_refused_naming_the_instance", t_input_change_is_refused_naming_the_instance},
            {"input_change_resealed_is_refused_naming_the_instance", t_input_change_resealed_is_refused_naming_the_instance},
            {"input_read_twin_runs", t_input_read_twin_runs},
            {"earlier_record_change_is_refused_naming_the_instance", t_earlier_record_change_is_refused_naming_the_instance},
            {"earlier_record_change_resealed_is_refused_naming_the_instance", t_earlier_record_change_resealed_is_refused_naming_the_instance},
            {"earlier_record_read_twin_runs", t_earlier_record_read_twin_runs},
            {"handled_change_without_the_flag_completes_unsealed", t_handled_change_without_the_flag_completes_unsealed},
            {"handled_resealed_without_the_flag_completes_changed", t_handled_resealed_without_the_flag_completes_changed},
            {"input_change_without_the_flag_completes_unsealed", t_input_change_without_the_flag_completes_unsealed},
            {"input_resealed_without_the_flag_completes_changed", t_input_resealed_without_the_flag_completes_changed},
            {"earlier_change_without_the_flag_completes_unsealed", t_earlier_change_without_the_flag_completes_unsealed},
            {"earlier_resealed_without_the_flag_completes_changed", t_earlier_resealed_without_the_flag_completes_changed},
            {"byte_past_the_reservation_inside_the_budget_is_refused", t_byte_past_the_reservation_inside_the_budget_is_refused},
            {"byte_past_the_reservation_past_the_budget_is_refused", t_byte_past_the_reservation_past_the_budget_is_refused},
            {"byte_inside_the_reservation_twin_runs", t_byte_inside_the_reservation_twin_runs},
            {"stray_without_the_flag_completes_and_next_reserve_clears_it", t_stray_without_the_flag_completes_and_next_reserve_clears_it},
            {"stray_past_budget_without_the_flag_stays_outside_records", t_stray_past_budget_without_the_flag_stays_outside_records})
