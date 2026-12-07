#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/kit.h"

enum { CALL_SEQ = 100 };

static kit_walk walk;

static evstep_call_args call_of(lab_kit *kit, uint16_t act, uint16_t arg) {
    probe_go order = {.act = act, .arg = arg, .script_bytes = 0, .reserved = 0};
    evstep_call_args call = {.system = LAB_SYSTEM, .instance = ACT_INSTANCE, .payload = kit->payload};
    memcpy(kit->payload, &order, sizeof order);
    call.head = (ev_head){.len = sizeof order, .kind = PROBE_GO, .reserved = 0, .seq = CALL_SEQ, .cause = 0,
                          .time_us = -77};
    return call;
}

static void t_call_runs_one_handler_without_cascade_or_folds(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    evstep_call_args call = call_of(kit, GO_FAN, 2);
    kit->area.used = 64;
    CHECK_EQ_I64(test, evstep_call(&kit->engine, &call, &kit->area, &kit->result), EVSTEP_DONE);
    CHECK_EQ_U64(test, kit->result.start, 64);
    CHECK_EQ_U64(test, kit->result.records, 2);
    CHECK_EQ_U64(test, kit->result.next_seq, CALL_SEQ + 3u);
    CHECK(test, kit_walk_area(kit, &walk));
    CHECK_EQ_U64(test, walk.count, 2);
    for (uint32_t index = 0; index < walk.count; index++) {
        CHECK_EQ_U64(test, walk.records[index].head.kind, PROBE_FIRST);
        CHECK_EQ_U64(test, walk.records[index].head.seq, CALL_SEQ + 1u + index);
        CHECK_EQ_U64(test, walk.records[index].head.cause, CALL_SEQ);
        CHECK_EQ_I64(test, walk.records[index].head.time_us, -77);
    }
    CHECK_EQ_U64(test, lab_seen_state()->count, 0);
    CHECK(test, kit_zero_from(kit, kit->area.used) && kit_guards_hold(kit));
}

static void t_call_refusal_discards_the_outputs(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    evstep_call_args call = call_of(kit, GO_TOO_MANY, 0);
    CHECK_EQ_I64(test, evstep_call(&kit->engine, &call, &kit->area, &kit->result), EVSTEP_REFUSED);
    CHECK_EQ_U64(test, kit->area.used, 0);
    CHECK(test, kit_zero_from(kit, 0) && kit_guards_hold(kit));
    CHECK_EQ_I64(test, kit->result.reason, EV_REFUSED_TOO_MANY_EMITS);
    CHECK_EQ_U64(test, kit->result.instance, ACT_INSTANCE);
    CHECK_EQ_U64(test, kit->result.kind, PROBE_GO);
    CHECK_EQ_U64(test, kit->result.emit_kind, PROBE_FIRST);
    CHECK_EQ_U64(test, kit->result.at_seq, CALL_SEQ);
    CHECK_EQ_U64(test, kit->result.records, 0);
    CHECK_EQ_U64(test, kit->result.bytes, 0);
}

static void t_call_checks_state_like_a_step(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    evstep_call_args call = call_of(kit, GO_CHANGE_STATE, 0);
    CHECK_EQ_I64(test, evstep_call(&kit->engine, &call, &kit->area, &kit->result), EVSTEP_REFUSED);
    CHECK_EQ_I64(test, kit->result.reason, EV_REFUSED_STATE_CHANGED);
    call = call_of(kit, GO_OUT_OF_RANGE, 0);
    CHECK_EQ_I64(test, evstep_call(&kit->engine, &call, &kit->area, &kit->result), EVSTEP_REFUSED);
    CHECK_EQ_I64(test, kit->result.reason, EV_REFUSED_INVALID_EMIT);
    CHECK_EQ_U64(test, kit->area.used, 0);
}

static void t_call_of_an_instance_that_does_not_handle_the_kind_is_refused(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    evstep_call_args call = call_of(kit, GO_DECLARED, 0);
    call.instance = WATCH_INSTANCE;
    CHECK_EQ_I64(test, evstep_call(&kit->engine, &call, &kit->area, &kit->result), EVSTEP_ARG);
    call.instance = 9;
    CHECK_EQ_I64(test, evstep_call(&kit->engine, &call, &kit->area, &kit->result), EVSTEP_ARG);
    call.instance = ACT_INSTANCE;
    call.head.kind = LAB_PROBE_BASE + 77u;
    CHECK_EQ_I64(test, evstep_call(&kit->engine, &call, &kit->area, &kit->result), EVSTEP_ARG);
    call.system = 5;
    CHECK_EQ_I64(test, evstep_call(&kit->engine, &call, &kit->area, &kit->result), EVSTEP_ARG);
    CHECK_EQ_I64(test, evstep_call(&kit->engine, NULL, &kit->area, &kit->result), EVSTEP_ARG);
    CHECK_EQ_U64(test, kit->area.used, 0);
}

static void t_call_with_a_bad_payload_or_no_room_writes_nothing(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    evstep_call_args call = call_of(kit, GO_DECLARED, 0);
    call.head.len = sizeof(probe_go) - 1u;
    CHECK_EQ_I64(test, evstep_call(&kit->engine, &call, &kit->area, &kit->result), EVSTEP_INVALID);
    call = call_of(kit, GO_DECLARED, 0);
    kit->area.used = KIT_AREA_BYTES - LAB_STEP_BYTES + 8u;
    CHECK_EQ_I64(test, evstep_call(&kit->engine, &call, &kit->area, &kit->result), EVSTEP_NO_ROOM);
    call.payload = kit->area.bytes;
    kit->area.used = 0;
    CHECK_EQ_I64(test, evstep_call(&kit->engine, &call, &kit->area, &kit->result), EVSTEP_ARG);
    CHECK(test, kit_zero_from(kit, 0));
}

static void t_fold_folds_every_fold_reference_of_the_kind(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    probe_second second = {.index = 3, .seen = 0, .reserved = 0};
    desk_note note = {.value = 8};
    ev_head head = {.len = sizeof second, .kind = PROBE_SECOND, .reserved = 0, .seq = 7, .cause = 0, .time_us = 0};
    evstep_fold(&kit->plan, LAB_SYSTEM, &head, (const unsigned char *)&second);
    CHECK_EQ_U64(test, lab_seen_state()->count, 1);
    CHECK_EQ_U64(test, lab_seen_state()->seqs[0], 7);
    head = (ev_head){.len = sizeof note, .kind = POST_NOTE, .reserved = 0, .seq = 9, .cause = 0, .time_us = 0};
    evstep_fold(&kit->plan, POST_SYSTEM, &head, (const unsigned char *)&note);
    CHECK_EQ_U64(test, lab_kept_state()->notes, 1);
    CHECK_EQ_U64(test, lab_seen_state()->count, 1);
    CHECK(test, kit_guards_hold(kit));
}

static void t_fold_ignores_what_it_cannot_fold(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    probe_second second = {.index = 3, .seen = 0, .reserved = 0};
    ev_head head = {.len = sizeof second, .kind = LAB_PROBE_BASE + 70u, .reserved = 0, .seq = 7, .cause = 0,
                    .time_us = 0};
    evstep_fold(&kit->plan, LAB_SYSTEM, &head, (const unsigned char *)&second);
    head.kind = PROBE_SECOND;
    head.len = sizeof second - 1u;
    evstep_fold(&kit->plan, LAB_SYSTEM, &head, (const unsigned char *)&second);
    head.len = sizeof second;
    evstep_fold(&kit->plan, LAB_SYSTEM, &head, NULL);
    evstep_fold(&kit->plan, 7, &head, (const unsigned char *)&second);
    evstep_fold(NULL, LAB_SYSTEM, &head, (const unsigned char *)&second);
    evstep_fold(&kit->plan, LAB_SYSTEM, NULL, (const unsigned char *)&second);
    CHECK_EQ_U64(test, lab_seen_state()->count, 0);
    evstep_fold(&kit->plan, LAB_SYSTEM, &head, (const unsigned char *)&second);
    CHECK_EQ_U64(test, lab_seen_state()->count, 1);
}

CTEST_SUITE("evstep_call",
            {"call_runs_one_handler_without_cascade_or_folds", t_call_runs_one_handler_without_cascade_or_folds},
            {"call_refusal_discards_the_outputs", t_call_refusal_discards_the_outputs},
            {"call_checks_state_like_a_step", t_call_checks_state_like_a_step},
            {"call_of_an_instance_that_does_not_handle_the_kind_is_refused",
             t_call_of_an_instance_that_does_not_handle_the_kind_is_refused},
            {"call_with_a_bad_payload_or_no_room_writes_nothing", t_call_with_a_bad_payload_or_no_room_writes_nothing},
            {"fold_folds_every_fold_reference_of_the_kind", t_fold_folds_every_fold_reference_of_the_kind},
            {"fold_ignores_what_it_cannot_fold", t_fold_ignores_what_it_cannot_fold})
