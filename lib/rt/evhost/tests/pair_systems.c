#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/tests/pair.h"

static desk_tally front_state;
static work_sum back_state;
static audit_seen audit_state;

static const ev_instance desk_instances[] = {
    {.module = &desk_clerk_module, .state = &front_state, .state_bytes = sizeof(desk_tally)},
};

static const ev_instance work_instances[] = {
    {.module = &work_doer_module, .state = &back_state, .state_bytes = sizeof(work_sum)},
};

static const ev_instance log_instances[] = {
    {.module = &log_keeper_module, .state = &audit_state, .state_bytes = sizeof(audit_seen)},
};

static const ev_subsystem front_subsystems[] = {
    {.name = "desk", .catalog = &front_desk_catalog, .instances = desk_instances, .instance_count = 1},
};

static const ev_subsystem forked_subsystems[] = {
    {.name = "desk", .catalog = &front_forked_catalog, .instances = desk_instances, .instance_count = 1},
};

static const ev_subsystem back_subsystems[] = {
    {.name = "work", .catalog = &back_work_catalog, .instances = work_instances, .instance_count = 1},
};

static const ev_subsystem audit_subsystems[] = {
    {.name = "log", .catalog = &audit_log_catalog, .instances = log_instances, .instance_count = 1},
};

static const ev_kind_ref front_inputs[] = {{.kind = DESK_ASK, .entry = &evhost_desk_ask_entry}};
static const ev_kind_ref front_outlets[] = {
    {.kind = DESK_REPLY, .entry = &desk_reply_entry},
    {.kind = DESK_EFFECT, .entry = &desk_effect_entry},
};
static const ev_kind_ref back_inputs[] = {{.kind = WORK_JOB, .entry = &work_job_entry}};
static const ev_kind_ref back_outlets[] = {{.kind = WORK_DONE, .entry = &work_done_entry}};

static const ev_system front_system = {.name = "front", .subsystems = front_subsystems, .subsystem_count = 1,
                                       .foreign = &front_foreign_catalog, .inputs = front_inputs, .input_count = 1,
                                       .outlets = front_outlets, .outlet_count = 2, .step_bytes = PAIR_STEP_BYTES,
                                       .inbox_bytes = FRONT_INBOX_BYTES, .inbox_inputs = FRONT_INBOX_INPUTS};

static const ev_system front_narrow_system = {
    .name = "front", .subsystems = front_subsystems, .subsystem_count = 1, .foreign = &front_foreign_catalog,
    .inputs = front_inputs, .input_count = 1, .outlets = front_outlets, .outlet_count = 1,
    .step_bytes = PAIR_STEP_BYTES, .inbox_bytes = FRONT_INBOX_BYTES, .inbox_inputs = FRONT_INBOX_INPUTS};

static const ev_system front_roomy_system = {
    .name = "front", .subsystems = front_subsystems, .subsystem_count = 1, .foreign = &front_foreign_catalog,
    .inputs = front_inputs, .input_count = 1, .outlets = front_outlets, .outlet_count = 2,
    .step_bytes = ROOMY_STEP_BYTES, .inbox_bytes = FRONT_INBOX_BYTES, .inbox_inputs = FRONT_INBOX_INPUTS};

static const ev_system front_huge_system = {
    .name = "front", .subsystems = front_subsystems, .subsystem_count = 1, .foreign = &front_foreign_catalog,
    .inputs = front_inputs, .input_count = 1, .outlets = front_outlets, .outlet_count = 2,
    .step_bytes = HUGE_STEP_BYTES, .inbox_bytes = FRONT_INBOX_BYTES, .inbox_inputs = FRONT_INBOX_INPUTS};

static const ev_system front_tiny_system = {
    .name = "front", .subsystems = front_subsystems, .subsystem_count = 1, .foreign = &front_foreign_catalog,
    .inputs = front_inputs, .input_count = 1, .outlets = front_outlets, .outlet_count = 2,
    .step_bytes = TINY_STEP_BYTES, .inbox_bytes = FRONT_INBOX_BYTES, .inbox_inputs = FRONT_INBOX_INPUTS};

static const ev_system front_renamed_system = {
    .name = "lobby", .subsystems = front_subsystems, .subsystem_count = 1, .foreign = &front_foreign_catalog,
    .inputs = front_inputs, .input_count = 1, .outlets = front_outlets, .outlet_count = 2,
    .step_bytes = PAIR_STEP_BYTES, .inbox_bytes = FRONT_INBOX_BYTES, .inbox_inputs = FRONT_INBOX_INPUTS};

static const ev_system front_forked_system = {
    .name = "front", .subsystems = forked_subsystems, .subsystem_count = 1, .foreign = &front_foreign_catalog,
    .inputs = front_inputs, .input_count = 1, .outlets = front_outlets, .outlet_count = 2,
    .step_bytes = PAIR_STEP_BYTES, .inbox_bytes = FRONT_INBOX_BYTES, .inbox_inputs = FRONT_INBOX_INPUTS};

static const ev_system front_demo_system = {
    .name = "front", .subsystems = front_subsystems, .subsystem_count = 1, .foreign = &front_foreign_catalog,
    .inputs = front_inputs, .input_count = 1, .outlets = front_outlets, .outlet_count = 2,
    .step_bytes = PAIR_STEP_BYTES, .inbox_bytes = DEMO_INBOX_BYTES, .inbox_inputs = DEMO_INBOX_INPUTS};

static const ev_system back_system = {.name = "back", .subsystems = back_subsystems, .subsystem_count = 1,
                                      .foreign = &back_foreign_catalog, .inputs = back_inputs, .input_count = 1,
                                      .outlets = back_outlets, .outlet_count = 1, .step_bytes = PAIR_STEP_BYTES,
                                      .inbox_bytes = BACK_INBOX_BYTES, .inbox_inputs = BACK_INBOX_INPUTS};

static const ev_system back_quiet_system = {.name = "back", .subsystems = back_subsystems, .subsystem_count = 1,
                                            .foreign = &back_foreign_catalog, .outlets = back_outlets,
                                            .outlet_count = 1, .step_bytes = PAIR_STEP_BYTES};

static const ev_system audit_system = {.name = "audit", .subsystems = audit_subsystems, .subsystem_count = 1,
                                       .foreign = &audit_foreign_catalog, .step_bytes = PAIR_STEP_BYTES};

static const ev_route pair_routes[] = {
    {.from = FRONT, .from_kind = DESK_ORDER, .into = BACK, .into_kind = BACK_ORDER, .entry = &desk_order_entry},
    {.from = BACK, .from_kind = WORK_DONE, .into = FRONT, .into_kind = FRONT_DONE, .entry = &work_done_entry},
};

static const ev_route trio_backfill_routes[] = {
    {.from = FRONT, .from_kind = DESK_ORDER, .into = BACK, .into_kind = BACK_ORDER, .entry = &desk_order_entry},
    {.from = BACK, .from_kind = WORK_DONE, .into = FRONT, .into_kind = FRONT_DONE, .entry = &work_done_entry},
    {.from = FRONT, .from_kind = DESK_ORDER, .into = AUDIT, .into_kind = AUDIT_ORDER, .entry = &desk_order_entry,
     .backfill = true},
};

static const ev_route trio_late_routes[] = {
    {.from = FRONT, .from_kind = DESK_ORDER, .into = BACK, .into_kind = BACK_ORDER, .entry = &desk_order_entry},
    {.from = BACK, .from_kind = WORK_DONE, .into = FRONT, .into_kind = FRONT_DONE, .entry = &work_done_entry},
    {.from = FRONT, .from_kind = DESK_ORDER, .into = AUDIT, .into_kind = AUDIT_ORDER, .entry = &desk_order_entry},
};

static const ev_system *const pair_systems[] = {&front_system, &back_system};
static const ev_system *const narrow_systems[] = {&front_narrow_system, &back_system};
static const ev_system *const roomy_systems[] = {&front_roomy_system, &back_system};
static const ev_system *const huge_systems[] = {&front_huge_system, &back_system};
static const ev_system *const tiny_systems[] = {&front_tiny_system, &back_system};
static const ev_system *const renamed_systems[] = {&front_renamed_system, &back_system};
static const ev_system *const forked_systems[] = {&front_forked_system, &back_system};
static const ev_system *const demo_systems[] = {&front_demo_system, &back_quiet_system};
static const ev_system *const trio_systems[] = {&front_system, &back_system, &audit_system};

const ev_application pair_application = {.name = "pair", .systems = pair_systems, .system_count = 2,
                                         .routes = pair_routes, .route_count = 2};
const ev_application pair_narrow_application = {.name = "pair", .systems = narrow_systems, .system_count = 2,
                                                .routes = pair_routes, .route_count = 2};
const ev_application pair_roomy_application = {.name = "pair", .systems = roomy_systems, .system_count = 2,
                                               .routes = pair_routes, .route_count = 2};
const ev_application pair_huge_application = {.name = "pair", .systems = huge_systems, .system_count = 2,
                                              .routes = pair_routes, .route_count = 2};
const ev_application pair_tiny_application = {.name = "pair", .systems = tiny_systems, .system_count = 2,
                                              .routes = pair_routes, .route_count = 2};
const ev_application pair_renamed_application = {.name = "pair", .systems = renamed_systems, .system_count = 2,
                                                 .routes = pair_routes, .route_count = 2};
const ev_application pair_forked_application = {.name = "pair", .systems = forked_systems, .system_count = 2,
                                                .routes = pair_routes, .route_count = 2};
const ev_application pair_demo_application = {.name = "pair", .systems = demo_systems, .system_count = 2,
                                              .routes = pair_routes, .route_count = 2};
const ev_application trio_backfill_application = {.name = "trio", .systems = trio_systems, .system_count = 3,
                                                  .routes = trio_backfill_routes, .route_count = 3};
const ev_application trio_late_application = {.name = "trio", .systems = trio_systems, .system_count = 3,
                                              .routes = trio_late_routes, .route_count = 3};

desk_tally *pair_front_state(void) {
    return &front_state;
}

work_sum *pair_back_state(void) {
    return &back_state;
}

audit_seen *pair_audit_state(void) {
    return &audit_state;
}

void pair_reset(void) {
    memset(&pair_knob, 0, sizeof pair_knob);
    memset(&front_state, 0, sizeof front_state);
    memset(&back_state, 0, sizeof back_state);
    memset(&audit_state, 0, sizeof audit_state);
}
