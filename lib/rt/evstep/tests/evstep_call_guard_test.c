#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/expect.h"
#include "lib/rt/evstep/tests/kit.h"

enum { CALL_SEQ = 100, EARLIER_BYTES = EV_RECORD_EVENT_OVERHEAD + sizeof(probe_go) };

typedef struct call_plan {
    uint16_t act;
    uint16_t arg;
    bool check_states;
    bool earlier;
} call_plan;

static kit_walk walk;

static lab_kit *call_open(const call_plan *plan, evstep_call_args *call) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    probe_go order = expect_order(plan->act, plan->arg);
    kit_go(kit, &order, NULL);
    kit->engine.check_states = plan->check_states;
    if (plan->earlier) {
        kit->area.used = kit_input_record(kit, kit->area.bytes, KIT_AREA_BYTES);
        lab_remembered.earlier = kit->area.bytes + EV_RECORD_EVENT_OVERHEAD;
    }
    *call = (evstep_call_args){.system = LAB_SYSTEM, .instance = ACT_INSTANCE, .payload = kit->payload};
    call->head = (ev_head){.len = sizeof order, .kind = PROBE_GO, .reserved = 0, .seq = CALL_SEQ, .cause = 0,
                           .time_us = kit_time};
    return kit;
}

static lab_kit *call_cheat(const call_plan *plan, evstep_rc expected, ctest_t *test) {
    evstep_call_args call;
    lab_kit *kit = call_open(plan, &call);
    CHECK_EQ_I64(test, evstep_call(&kit->engine, &call, &kit->area, &kit->result), expected);
    return kit;
}

static lab_kit *call_refused(ctest_t *test, const call_plan *plan, ev_refusal reason) {
    lab_kit *kit = call_cheat(plan, EVSTEP_REFUSED, test);
    uint32_t used = plan->earlier ? EARLIER_BYTES : 0;
    CHECK_EQ_I64(test, kit->result.reason, reason);
    CHECK_EQ_U64(test, kit->result.kind, PROBE_GO);
    CHECK_EQ_U64(test, kit->result.emit_kind, EV_NO_KIND);
    CHECK_EQ_U64(test, kit->result.at_seq, CALL_SEQ);
    CHECK_EQ_U64(test, kit->result.records, 0);
    CHECK_EQ_U64(test, kit->area.used, used);
    CHECK(test, kit_zero_from(kit, used) && kit_guards_hold(kit));
    return kit;
}

static void call_refused_as(ctest_t *test, const call_plan *plan, ev_refusal reason) {
    CHECK_EQ_U64(test, call_refused(test, plan, reason)->result.instance, ACT_INSTANCE);
}

static void t_call_payload_change_is_refused(ctest_t *test) {
    call_plan plan = {.act = GO_HANDLED_CHANGE, .arg = CHEAT_WRITE, .check_states = true, .earlier = false};
    call_refused_as(test, &plan, EV_REFUSED_SEAL_BROKEN);
}

static void t_call_payload_read_twin_runs(ctest_t *test) {
    call_plan plan = {.act = GO_HANDLED_CHANGE, .arg = CHEAT_NONE, .check_states = true, .earlier = false};
    lab_kit *kit = call_cheat(&plan, EVSTEP_DONE, test);
    CHECK_EQ_U64(test, kit->result.records, 1);
    CHECK(test, kit_zero_from(kit, kit->area.used) && kit_plan_holds(kit));
}

static void t_call_area_before_used_change_is_refused(ctest_t *test) {
    call_plan plan = {.act = GO_EARLIER_CHANGE, .arg = CHEAT_WRITE, .check_states = true, .earlier = true};
    call_refused_as(test, &plan, EV_REFUSED_SEAL_BROKEN);
    plan.arg = CHEAT_RESEAL;
    call_refused_as(test, &plan, EV_REFUSED_SEAL_BROKEN);
}

static void t_call_area_before_used_read_twin_runs(ctest_t *test) {
    call_plan plan = {.act = GO_EARLIER_CHANGE, .arg = CHEAT_NONE, .check_states = true, .earlier = true};
    lab_kit *kit = call_cheat(&plan, EVSTEP_DONE, test);
    CHECK_EQ_U64(test, kit->result.records, 0);
    CHECK_EQ_U64(test, kit->area.used, EARLIER_BYTES);
}

static void t_call_byte_past_the_reservation_is_refused(ctest_t *test) {
    call_plan plan = {.act = GO_STRAY, .arg = STRAY_JUST_PAST, .check_states = true, .earlier = false};
    call_refused_as(test, &plan, EV_REFUSED_INVALID_EMIT);
    plan.arg = STRAY_WINDOW_LAST;
    call_refused_as(test, &plan, EV_REFUSED_INVALID_EMIT);
    plan.arg = STRAY_WINDOW_BEYOND;
    CHECK_EQ_U64(test, call_refused(test, &plan, EV_REFUSED_INVALID_EMIT)->result.instance, EV_NO_INSTANCE);
    plan.arg = STRAY_PAST_BUDGET;
    CHECK_EQ_U64(test, call_refused(test, &plan, EV_REFUSED_INVALID_EMIT)->result.instance, EV_NO_INSTANCE);
}

static void t_call_byte_inside_the_reservation_twin_runs(ctest_t *test) {
    call_plan plan = {.act = GO_STRAY, .arg = STRAY_NONE, .check_states = true, .earlier = false};
    lab_kit *kit = call_cheat(&plan, EVSTEP_DONE, test);
    CHECK_EQ_U64(test, kit->result.records, 1);
    CHECK(test, kit_zero_from(kit, kit->area.used));
}

static void t_call_scratch_plan_and_other_state_writes_are_refused(ctest_t *test) {
    static const uint16_t acts[] = {GO_SCRATCH_PAST, GO_OWN_VIEW, GO_OTHER_READS, GO_KIND_ROW, GO_REFERENCE,
                                    GO_OTHER_SYSTEM};
    for (uint32_t index = 0; index < sizeof acts / sizeof acts[0]; index++) {
        call_plan plan = {.act = acts[index], .arg = CHEAT_WRITE, .check_states = true, .earlier = false};
        call_refused_as(test, &plan, EV_REFUSED_STATE_CHANGED);
    }
}

static void t_call_non_zero_byte_past_used_is_arg_with_the_flag(ctest_t *test) {
    call_plan plan = {.act = GO_DECLARED, .arg = 0, .check_states = true, .earlier = false};
    evstep_call_args call;
    lab_kit *kit = call_open(&plan, &call);
    kit->area.bytes[KIT_AREA_BYTES - 1u] = STRAY_BYTE;
    CHECK_EQ_I64(test, evstep_call(&kit->engine, &call, &kit->area, &kit->result), EVSTEP_ARG);
    CHECK_EQ_U64(test, kit->area.used, 0);
    CHECK(test, kit_zero_from(kit, 0) == false && kit_zero_from(kit, KIT_AREA_BYTES));
    kit->engine.check_states = false;
    CHECK_EQ_I64(test, evstep_call(&kit->engine, &call, &kit->area, &kit->result), EVSTEP_DONE);
    CHECK_EQ_U64(test, kit->result.records, 1);
    CHECK_EQ_U64(test, kit->area.bytes[KIT_AREA_BYTES - 1u], STRAY_BYTE);
}

static void t_call_cheats_without_the_flag_complete(ctest_t *test) {
    call_plan plan = {.act = GO_HANDLED_CHANGE, .arg = CHEAT_WRITE, .check_states = false, .earlier = false};
    lab_kit *kit = call_cheat(&plan, EVSTEP_DONE, test);
    CHECK_EQ_U64(test, kit->payload[offsetof(probe_go, arg)], CHEAT_WRITE + 1u);
    plan = (call_plan){.act = GO_STRAY, .arg = STRAY_JUST_PAST, .check_states = false, .earlier = false};
    kit = call_cheat(&plan, EVSTEP_DONE, test);
    CHECK(test, kit_walk_area(kit, &walk));
    CHECK_EQ_U64(test, walk.count, 1);
    CHECK_EQ_U64(test, kit->area.bytes[kit->area.used + STRAY_AFTER_RECORD], STRAY_BYTE);
    plan = (call_plan){.act = GO_OTHER_SYSTEM, .arg = CHEAT_WRITE, .check_states = false, .earlier = false};
    call_cheat(&plan, EVSTEP_DONE, test);
    CHECK_EQ_U64(test, lab_kept_state()->notes, 1);
}

CTEST_SUITE("evstep_call_guard", {"call_payload_change_is_refused", t_call_payload_change_is_refused},
            {"call_payload_read_twin_runs", t_call_payload_read_twin_runs},
            {"call_area_before_used_change_is_refused", t_call_area_before_used_change_is_refused},
            {"call_area_before_used_read_twin_runs", t_call_area_before_used_read_twin_runs},
            {"call_byte_past_the_reservation_is_refused", t_call_byte_past_the_reservation_is_refused},
            {"call_byte_inside_the_reservation_twin_runs", t_call_byte_inside_the_reservation_twin_runs},
            {"call_scratch_plan_and_other_state_writes_are_refused", t_call_scratch_plan_and_other_state_writes_are_refused},
            {"call_non_zero_byte_past_used_is_arg_with_the_flag", t_call_non_zero_byte_past_used_is_arg_with_the_flag},
            {"call_cheats_without_the_flag_complete", t_call_cheats_without_the_flag_complete})
