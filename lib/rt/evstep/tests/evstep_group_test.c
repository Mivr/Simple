#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/kit.h"

enum {
    GROUP_GO = EV_SCOPE_KINDS + 0,
    GROUP_LEFT = EV_SCOPE_KINDS + 1,
    GROUP_RIGHT = EV_SCOPE_KINDS + 2,
    GROUP_LONE = EV_SCOPE_KINDS + 3,
    SHARED_GROUP = 1,
    SHARED_MOST = 4,
    LONE_MOST = 2
};

typedef struct group_go {
    uint16_t left;
    uint16_t right;
    uint16_t lone;
    uint16_t reserved;
} group_go;

typedef struct group_mark {
    uint64_t value;
} group_mark;

static const ev_field go_fields[] = {
    {.name = "left", .scalar = EV_U16, .offset = offsetof(group_go, left), .count = 1},
    {.name = "right", .scalar = EV_U16, .offset = offsetof(group_go, right), .count = 1},
    {.name = "lone", .scalar = EV_U16, .offset = offsetof(group_go, lone), .count = 1},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(group_go, reserved), .count = 1},
};

static const ev_field mark_fields[] = {{.name = "value", .scalar = EV_U64, .offset = 0, .count = 1}};

static const ev_entry go_entry = {.name = "marks.go", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                  .fixed_bytes = sizeof(group_go), .fields = go_fields, .field_count = 4};

static const ev_entry left_entry = {.name = "marks.left", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                    .fixed_bytes = sizeof(group_mark), .fields = mark_fields, .field_count = 1};

static const ev_entry right_entry = {.name = "marks.right", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                     .fixed_bytes = sizeof(group_mark), .fields = mark_fields, .field_count = 1};

static const ev_entry lone_entry = {.name = "marks.lone", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                    .fixed_bytes = sizeof(group_mark), .fields = mark_fields, .field_count = 1};

static const ev_entry *const group_entries[] = {&go_entry, &left_entry, &right_entry, &lone_entry};

static const ev_catalog group_catalog = {.name = "group.marks", .scope = 1, .entries = group_entries,
                                         .entry_count = 4};

static void emit_marks(ev_out *out, uint16_t kind, uint16_t count) {
    for (uint16_t index = 0; index < count; index++) {
        unsigned char *place = out->reserve(out, kind, sizeof(group_mark));
        group_mark mark = {.value = index};
        if (place == NULL) return;
        memcpy(place, &mark, sizeof mark);
        out->commit(out);
    }
}

static void on_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    group_go order;
    (void)view;
    (void)head;
    memcpy(&order, payload, sizeof order);
    emit_marks(out, GROUP_LEFT, order.left);
    emit_marks(out, GROUP_RIGHT, order.right);
    emit_marks(out, GROUP_LONE, order.lone);
}

static const ev_emit go_emits[] = {
    {.kind = GROUP_LEFT, .most = SHARED_MOST, .entry = &left_entry, .group = SHARED_GROUP, .group_most = SHARED_MOST},
    {.kind = GROUP_RIGHT, .most = SHARED_MOST, .entry = &right_entry, .group = SHARED_GROUP, .group_most = SHARED_MOST},
    {.kind = GROUP_LONE, .most = LONE_MOST, .entry = &lone_entry},
};

static const ev_handler go_handlers[] = {
    {.kind = GROUP_GO, .least = sizeof(group_go), .entry = &go_entry, .handle = on_go, .emits = go_emits,
     .emit_count = 3}};

static const ev_module hand_module = {.name = "marks.hand", .handlers = go_handlers, .handler_count = 1};

static const ev_instance group_instances[] = {{.module = &hand_module}};

static const ev_subsystem group_subsystems[] = {
    {.name = "marks", .catalog = &group_catalog, .instances = group_instances, .instance_count = 1}};

static const ev_kind_ref group_inputs[] = {{.kind = GROUP_GO, .entry = &go_entry}};

static const ev_system group_system = {.name = "group", .subsystems = group_subsystems, .subsystem_count = 1,
                                       .inputs = group_inputs, .input_count = 1, .step_bytes = LAB_STEP_BYTES,
                                       .inbox_bytes = 4096, .inbox_inputs = 8};

static const ev_system *const group_systems[] = {&group_system};

static const ev_application group_application = {.name = "group", .systems = group_systems, .system_count = 1};

static evstep_rc run_order(lab_kit *kit, uint16_t left, uint16_t right, uint16_t lone) {
    group_go order = {.left = left, .right = right, .lone = lone, .reserved = 0};
    evstep_kit_reset(kit);
    memset(kit->payload, 0, sizeof kit->payload);
    memcpy(kit->payload, &order, sizeof order);
    kit->input = (evstep_input){.system = 0, .stored = false, .origin = NULL, .payload = kit->payload};
    kit->input.head = (ev_head){.len = sizeof order, .kind = GROUP_GO, .reserved = 0, .seq = KIT_SEQ, .cause = 0,
                                .time_us = kit_time};
    return kit_run(kit);
}

static void expect_refused_at(ctest_t *test, const lab_kit *kit, uint16_t emit_kind) {
    ev_head head;
    ev_step_refused refusal;
    memset(&refusal, 0xFF, sizeof refusal);
    CHECK(test, kit_refused_cleanly(kit));
    CHECK(test, kit_refusal(kit, &head, &refusal));
    CHECK_EQ_U64(test, refusal.reason, EV_REFUSED_TOO_MANY_EMITS);
    CHECK_EQ_U64(test, refusal.kind, GROUP_GO);
    CHECK_EQ_U64(test, refusal.emit_kind, emit_kind);
}

static void expect_records(ctest_t *test, const lab_kit *kit, evstep_rc result, uint32_t records) {
    CHECK_EQ_I64(test, result, EVSTEP_DONE);
    CHECK_EQ_I64(test, kit->result.reason, EV_REFUSED_NONE);
    CHECK_EQ_U64(test, kit->result.records, records);
}

static void t_a_group_of_four_takes_four_emits_across_its_rows(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&group_application, EVWIRE_STRICT);
    CHECK_EQ_I64(test, kit->built, EVPLAN_OK);
    expect_records(test, kit, run_order(kit, 2, 2, 0), 5);
    expect_records(test, kit, run_order(kit, 4, 0, 0), 5);
    expect_records(test, kit, run_order(kit, 0, 4, 0), 5);
}

static void t_a_fifth_emit_in_a_group_of_four_is_refused(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&group_application, EVWIRE_STRICT);
    CHECK_EQ_I64(test, run_order(kit, 3, 2, 0), EVSTEP_REFUSED);
    expect_refused_at(test, kit, GROUP_RIGHT);
    CHECK_EQ_I64(test, run_order(kit, 1, 4, 0), EVSTEP_REFUSED);
    expect_refused_at(test, kit, GROUP_RIGHT);
}

static void t_a_row_outside_the_group_keeps_its_own_most(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&group_application, EVWIRE_STRICT);
    expect_records(test, kit, run_order(kit, 2, 2, 2), 7);
    CHECK_EQ_I64(test, run_order(kit, 0, 0, 3), EVSTEP_REFUSED);
    expect_refused_at(test, kit, GROUP_LONE);
}

CTEST_SUITE("evstep_group",
            {"a_group_of_four_takes_four_emits_across_its_rows", t_a_group_of_four_takes_four_emits_across_its_rows},
            {"a_fifth_emit_in_a_group_of_four_is_refused", t_a_fifth_emit_in_a_group_of_four_is_refused},
            {"a_row_outside_the_group_keeps_its_own_most", t_a_row_outside_the_group_keeps_its_own_most})
