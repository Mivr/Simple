#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/kit.h"

static evstep_result untouched_result(void) {
    evstep_result result;
    memset(&result, 0x3C, sizeof result);
    return result;
}

static bool nothing_written(const lab_kit *kit, uint32_t used) {
    evstep_result expected = untouched_result();
    if (kit->area.used != used || !kit_zero_from(kit, 0) || !kit_guards_hold(kit)) return false;
    return memcmp(&kit->result, &expected, sizeof expected) == 0;
}

static lab_kit *ready(uint16_t act) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    probe_go order = {.act = act, .arg = 1, .script_bytes = 0, .reserved = 0};
    kit_go(kit, &order, NULL);
    kit->result = untouched_result();
    return kit;
}

static void t_null_arguments_are_refused(ctest_t *test) {
    lab_kit *kit = ready(GO_DECLARED);
    CHECK_EQ_I64(test, evstep_run(NULL, &kit->input, &kit->area, &kit->result), EVSTEP_ARG);
    CHECK_EQ_I64(test, evstep_run(&kit->engine, NULL, &kit->area, &kit->result), EVSTEP_ARG);
    CHECK_EQ_I64(test, evstep_run(&kit->engine, &kit->input, NULL, &kit->result), EVSTEP_ARG);
    CHECK_EQ_I64(test, evstep_run(&kit->engine, &kit->input, &kit->area, NULL), EVSTEP_ARG);
    kit->engine.plan = NULL;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_ARG);
    kit->area.bytes = NULL;
    kit->engine.plan = &kit->plan;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_ARG);
    kit->area.bytes = kit->arena + KIT_GUARD_BYTES;
    CHECK(test, nothing_written(kit, 0));
}

static void t_unknown_system_and_unbuilt_plan_are_refused(ctest_t *test) {
    lab_kit *kit = ready(GO_DECLARED);
    kit->input.system = 2;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_ARG);
    CHECK(test, nothing_written(kit, 0));
    kit = evstep_kit_open(&tight_application, EVWIRE_STRICT);
    kit_act(kit, GO_DECLARED, 0);
    CHECK_EQ_I64(test, kit->built, EVPLAN_WIRING);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_ARG);
    CHECK(test, kit_zero_from(kit, 0));
}

static void t_unaligned_area_and_scratch_are_refused(ctest_t *test) {
    lab_kit *kit = ready(GO_DECLARED);
    kit->area.bytes = kit->arena + KIT_GUARD_BYTES + 4;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_ARG);
    kit->area.bytes = kit->arena + KIT_GUARD_BYTES;
    kit->area.used = 4;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_ARG);
    kit->area.used = 0;
    kit->engine.scratch = kit->scratch + KIT_GUARD_BYTES + 4;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_ARG);
    kit->engine.scratch = NULL;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_ARG);
    CHECK(test, nothing_written(kit, 0));
}

static void t_scratch_smaller_than_a_module_declares_is_refused(ctest_t *test) {
    lab_kit *kit = ready(GO_DECLARED);
    kit->engine.scratch_bytes = ACT_SCRATCH_BYTES - 1u;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_ARG);
    CHECK(test, nothing_written(kit, 0));
}

static void t_scratch_of_the_declared_size_runs(ctest_t *test) {
    lab_kit *kit = ready(GO_DECLARED);
    kit->engine.scratch_bytes = ACT_SCRATCH_BYTES;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
}

static void t_used_past_the_cap_is_refused(ctest_t *test) {
    lab_kit *kit = ready(GO_DECLARED);
    kit->area.used = KIT_AREA_BYTES + 8u;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_ARG);
    kit->area.used = 0;
    CHECK(test, nothing_written(kit, 0));
}

static void t_room_below_the_step_budget_is_no_room(ctest_t *test) {
    lab_kit *kit = ready(GO_DECLARED);
    kit->area.used = KIT_AREA_BYTES;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_NO_ROOM);
    kit->area.used = KIT_AREA_BYTES - LAB_GO_RESERVATION + 8u;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_NO_ROOM);
    CHECK_EQ_U64(test, kit->area.used, KIT_AREA_BYTES - LAB_GO_RESERVATION + 8u);
    CHECK(test, kit_zero_from(kit, 0));
    kit->area.used = KIT_AREA_BYTES - LAB_GO_RESERVATION;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
}

static void t_room_is_computed_without_wrapping(ctest_t *test) {
    lab_kit *kit = ready(GO_DECLARED);
    memcpy(kit->area.bytes, kit->payload, sizeof(probe_go));
    kit->input.payload = kit->area.bytes;
    kit->area.bytes += 64;
    kit->area.cap = UINT32_MAX;
    kit->area.used = UINT32_MAX - 7u;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_NO_ROOM);
    kit->area.used = UINT32_MAX - (LAB_GO_RESERVATION - 1u);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_NO_ROOM);
    CHECK_EQ_U64(test, kit->area.used, UINT32_MAX - (LAB_GO_RESERVATION - 1u));
    kit->area.bytes -= 64;
    CHECK(test, kit_zero_from(kit, 64));
    CHECK(test, kit_guards_hold(kit));
}

static void t_payload_inside_the_area_is_refused(ctest_t *test) {
    lab_kit *kit = ready(GO_DECLARED);
    memcpy(kit->area.bytes + 4096, kit->payload, sizeof(probe_go));
    kit->input.payload = kit->area.bytes + 4096;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_ARG);
    kit->input.payload = kit->area.bytes + KIT_AREA_BYTES - 4u;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_ARG);
    CHECK_EQ_U64(test, kit->area.used, 0);
}

static void t_bad_origin_and_seq_are_refused(ctest_t *test) {
    lab_kit *kit = ready(GO_DECLARED);
    kit_routed(kit, 4, 2);
    kit->origin.system = LAB_SYSTEM + 1;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_ARG);
    kit->origin.system = 0;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_ARG);
    kit->origin.system = POST_SYSTEM + 1;
    kit->input.head.seq = 0;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_ARG);
    kit->input.head.seq = UINT64_MAX - EV_MAX_STEP_BYTES + 1u;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_ARG);
    kit->input.head.seq = UINT64_MAX - EV_MAX_STEP_BYTES;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
}

static void t_driver_input_of_another_kind_is_not_input(ctest_t *test) {
    lab_kit *kit = ready(GO_DECLARED);
    kit->input.head.kind = PROBE_FIRST;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_NOT_INPUT);
    kit->input.head.kind = LAB_PROBE_BASE + 99u;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_NOT_INPUT);
    kit->input.head.kind = LAB_NOTE;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_NOT_INPUT);
    kit->input.head.kind = EV_KIND_STEP_REFUSED;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_NOT_INPUT);
    CHECK(test, nothing_written(kit, 0));
}

static void t_routed_input_of_a_kind_not_routed_in_is_not_input(ctest_t *test) {
    lab_kit *kit = ready(GO_DECLARED);
    kit->origin = (rawfile_origin){.system = POST_SYSTEM + 1, .seq = 3, .offset = 64};
    kit->input.origin = &kit->origin;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_NOT_INPUT);
    kit->input.head.kind = EV_KIND_STARTED;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_NOT_INPUT);
    CHECK(test, nothing_written(kit, 0));
}

static void t_routed_step_refused_is_an_input(ctest_t *test) {
    lab_kit *kit = ready(GO_DECLARED);
    ev_step_refused refusal;
    memset(&refusal, 0, sizeof refusal);
    refusal.at_seq = 5;
    refusal.reason = EV_REFUSED_TOO_MANY_EMITS;
    refusal.origin_system = LAB_SYSTEM + 1;
    memcpy(kit->payload, &refusal, sizeof refusal);
    kit->input.head.kind = EV_KIND_STEP_REFUSED;
    kit->input.head.len = sizeof refusal;
    kit->origin = (rawfile_origin){.system = POST_SYSTEM + 1, .seq = 6, .offset = 128};
    kit->input.origin = &kit->origin;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    CHECK_EQ_U64(test, kit->result.records, 1);
    CHECK_EQ_U64(test, kit->area.used, 64u + sizeof refusal);
}

static void t_invalid_layout_is_refused(ctest_t *test) {
    lab_kit *kit = ready(GO_DECLARED);
    probe_go order = {.act = GO_DECLARED, .arg = 0, .script_bytes = 5, .reserved = 0};
    static const unsigned char tail[5] = {1, 2, 3, 4, 5};
    kit_go(kit, &order, tail);
    kit->input.head.len = sizeof order + 3u;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_INVALID);
    order.script_bytes = 0;
    order.reserved = 1;
    kit_go(kit, &order, NULL);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_INVALID);
    kit->input.payload = NULL;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_INVALID);
    CHECK(test, nothing_written(kit, 0));
}

static void t_out_of_range_value_is_refused_unless_stored(ctest_t *test) {
    lab_kit *kit = ready(ACT_HIGH + 1u);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_INVALID);
    CHECK(test, nothing_written(kit, 0));
    kit->input.stored = true;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    CHECK_EQ_U64(test, kit->result.records, 1);
}

static void t_input_larger_than_the_budget_allows_is_no_room(ctest_t *test) {
    static const unsigned char script[GO_SCRIPT_MAX] = {0};
    probe_go order = {.act = GO_QUIET, .arg = 0, .script_bytes = GO_SCRIPT_MAX, .reserved = 0};
    lab_kit *kit = evstep_kit_open(&tight_application, EVWIRE_BENCH);
    CHECK_EQ_I64(test, kit->built, EVPLAN_OK);
    kit_go(kit, &order, script);
    kit->result = untouched_result();
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_NO_ROOM);
    CHECK(test, nothing_written(kit, 0));
    order.script_bytes = TIGHT_STEP_BYTES - EV_STEP_REFUSAL_BYTES - EV_RECORD_EVENT_OVERHEAD - sizeof order;
    kit_go(kit, &order, script);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
}

CTEST_SUITE("evstep_args", {"null_arguments_are_refused", t_null_arguments_are_refused},
            {"unknown_system_and_unbuilt_plan_are_refused", t_unknown_system_and_unbuilt_plan_are_refused},
            {"unaligned_area_and_scratch_are_refused", t_unaligned_area_and_scratch_are_refused},
            {"scratch_smaller_than_a_module_declares_is_refused", t_scratch_smaller_than_a_module_declares_is_refused},
            {"scratch_of_the_declared_size_runs", t_scratch_of_the_declared_size_runs},
            {"used_past_the_cap_is_refused", t_used_past_the_cap_is_refused},
            {"room_below_the_step_budget_is_no_room", t_room_below_the_step_budget_is_no_room},
            {"room_is_computed_without_wrapping", t_room_is_computed_without_wrapping},
            {"payload_inside_the_area_is_refused", t_payload_inside_the_area_is_refused},
            {"bad_origin_and_seq_are_refused", t_bad_origin_and_seq_are_refused},
            {"driver_input_of_another_kind_is_not_input", t_driver_input_of_another_kind_is_not_input},
            {"routed_input_of_a_kind_not_routed_in_is_not_input", t_routed_input_of_a_kind_not_routed_in_is_not_input},
            {"routed_step_refused_is_an_input", t_routed_step_refused_is_an_input},
            {"invalid_layout_is_refused", t_invalid_layout_is_refused},
            {"out_of_range_value_is_refused_unless_stored", t_out_of_range_value_is_refused_unless_stored},
            {"input_larger_than_the_budget_allows_is_no_room", t_input_larger_than_the_budget_allows_is_no_room})
