#include "apps/demo/exit/variant/variant.h"

#include "apps/demo/app/demo_app.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/mod/roll/roll.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"
#include "systems/demo_kiosk/desk/desk/desk.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign.h"
#include "systems/demo_kiosk/system/kiosk_system.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"
#include "systems/demo_tally/system/tally_system.h"

enum { VARIANT_TALLIES = 4, VARIANT_STEP_BYTES = 1024, VARIANT_INBOX_BYTES = 8192, VARIANT_INBOX_INPUTS = 64 };

static counter_state counter_states[VARIANT_TALLIES];
static roll_state tally_roll_states[VARIANT_TALLIES];
static desk_state waiting_desk_state;
static counter_state seen_counter_state;
static roll_state seen_roll_state;
static variant_seen_state seen_state;
static roll_state waiting_roll_state;
static const roll_state tally_label = {.label = {.len = 5, .text = "tally"}};
static const roll_state kiosk_label = {.label = {.len = 10, .text = "kiosk desk"}};

static const ev_instance tally_instances[VARIANT_TALLIES][2] = {
    {{.module = &variant_plus_one_module, .state = &counter_states[0], .state_bytes = sizeof(counter_state)},
     {.module = &roll_module, .state = &tally_roll_states[0], .initial = &tally_label, .state_bytes = sizeof(roll_state)}},
    {{.module = &variant_undeclared_module, .state = &counter_states[1], .state_bytes = sizeof(counter_state)},
     {.module = &roll_module, .state = &tally_roll_states[1], .initial = &tally_label, .state_bytes = sizeof(roll_state)}},
    {{.module = &variant_stray_module, .state = &counter_states[2], .state_bytes = sizeof(counter_state)},
     {.module = &roll_module, .state = &tally_roll_states[2], .initial = &tally_label, .state_bytes = sizeof(roll_state)}},
    {{.module = &variant_raw_module, .state = &counter_states[3], .state_bytes = sizeof(counter_state)},
     {.module = &roll_module, .state = &tally_roll_states[3], .initial = &tally_label, .state_bytes = sizeof(roll_state)}},
};

static const ev_subsystem tally_subsystems[VARIANT_TALLIES][1] = {
    {{.name = "counts", .catalog = &counts_catalog, .instances = tally_instances[0], .instance_count = 2}},
    {{.name = "counts", .catalog = &counts_catalog, .instances = tally_instances[1], .instance_count = 2}},
    {{.name = "counts", .catalog = &counts_catalog, .instances = tally_instances[2], .instance_count = 2}},
    {{.name = "counts", .catalog = &counts_catalog, .instances = tally_instances[3], .instance_count = 2}},
};

static const ev_system tally_systems[VARIANT_TALLIES] = {
    {.name = "tally", .subsystems = tally_subsystems[0], .subsystem_count = 1, .step_bytes = VARIANT_STEP_BYTES},
    {.name = "tally", .subsystems = tally_subsystems[1], .subsystem_count = 1, .step_bytes = VARIANT_STEP_BYTES},
    {.name = "tally", .subsystems = tally_subsystems[2], .subsystem_count = 1, .step_bytes = VARIANT_STEP_BYTES},
    {.name = "tally", .subsystems = tally_subsystems[3], .subsystem_count = 1, .step_bytes = VARIANT_STEP_BYTES},
};

static const ev_instance seen_instances[] = {
    {.module = &counter_module, .state = &seen_counter_state, .state_bytes = sizeof(counter_state)},
    {.module = &roll_module, .state = &seen_roll_state, .initial = &tally_label, .state_bytes = sizeof(roll_state)},
    {.module = &variant_seen_module, .state = &seen_state, .state_bytes = sizeof seen_state},
};

static const ev_subsystem seen_subsystems[] = {
    {.name = "counts", .catalog = &counts_catalog, .instances = seen_instances, .instance_count = 3},
};

static const ev_system tally_seen_system = {
    .name = "tally", .subsystems = seen_subsystems, .subsystem_count = 1, .step_bytes = VARIANT_STEP_BYTES,
};

static const ev_instance waiting_instances[] = {
    {.module = &desk_module, .state = &waiting_desk_state, .state_bytes = sizeof waiting_desk_state},
    {.module = &roll_module, .state = &waiting_roll_state, .initial = &kiosk_label, .state_bytes = sizeof(roll_state)},
};

static const ev_subsystem waiting_subsystems[] = {
    {.name = "desk", .catalog = &desk_catalog, .instances = waiting_instances, .instance_count = 2},
};

static const ev_kind_ref waiting_inputs[] = {{DESK_ASK, &desk_ask_entry}};

static const ev_kind_ref waiting_outlets[] = {{DESK_ANSWER, &desk_answer_entry}, {DESK_WAITING, &desk_waiting_entry}};

static const ev_system kiosk_waiting_system = {
    .name = "kiosk", .subsystems = waiting_subsystems, .subsystem_count = 1, .foreign = &kiosk_foreign,
    .inputs = waiting_inputs, .input_count = 1, .outlets = waiting_outlets, .outlet_count = 2,
    .step_bytes = VARIANT_STEP_BYTES, .inbox_bytes = VARIANT_INBOX_BYTES, .inbox_inputs = VARIANT_INBOX_INPUTS,
};

static const ev_route variant_routes[] = {
    {.from = DEMO_KIOSK, .from_kind = KIOSK_FOREIGN_COUNTS_ADD, .into = DEMO_TALLY, .into_kind = COUNTS_ADD,
     .entry = &counts_add_entry},
    {.from = DEMO_TALLY, .from_kind = COUNTS_ADDED, .into = DEMO_KIOSK, .into_kind = KIOSK_FOREIGN_COUNTS_ADDED,
     .entry = &counts_added_entry},
    {.from = DEMO_TALLY, .from_kind = COUNTS_REFUSED, .into = DEMO_KIOSK, .into_kind = KIOSK_FOREIGN_COUNTS_REFUSED,
     .entry = &counts_refused_entry},
    {.from = DEMO_TALLY, .from_kind = COUNTS_ROLL_PRESENT, .into = DEMO_KIOSK, .into_kind = DESK_ROLL_PRESENT,
     .entry = &roll_present_entry},
};

static const ev_system *const plus_one_systems[] = {&kiosk_system, &tally_systems[0]};
static const ev_system *const undeclared_systems[] = {&kiosk_system, &tally_systems[1]};
static const ev_system *const stray_systems[] = {&kiosk_system, &tally_systems[2]};
static const ev_system *const raw_systems[] = {&kiosk_system, &tally_systems[3]};
static const ev_system *const waiting_systems[] = {&kiosk_waiting_system, &tally_system};
static const ev_system *const demo_systems[] = {&kiosk_system, &tally_system};
static const ev_system *const seen_systems[] = {&kiosk_system, &tally_seen_system};

const ev_application variant_plus_one_application = {
    .name = "demo", .systems = plus_one_systems, .system_count = 2, .routes = variant_routes, .route_count = 4};

const ev_application variant_undeclared_application = {
    .name = "demo", .systems = undeclared_systems, .system_count = 2, .routes = variant_routes, .route_count = 4};

const ev_application variant_stray_application = {
    .name = "demo", .systems = stray_systems, .system_count = 2, .routes = variant_routes, .route_count = 4};

const ev_application variant_raw_application = {
    .name = "demo", .systems = raw_systems, .system_count = 2, .routes = variant_routes, .route_count = 4};

const ev_application variant_waiting_outlet_application = {
    .name = "demo", .systems = waiting_systems, .system_count = 2, .routes = variant_routes, .route_count = 4};

const ev_application variant_without_roll_route_application = {
    .name = "demo", .systems = demo_systems, .system_count = 2, .routes = variant_routes, .route_count = 3};

const ev_application variant_without_roll_route_consumed_application = {
    .name = "demo", .systems = seen_systems, .system_count = 2, .routes = variant_routes, .route_count = 3};
