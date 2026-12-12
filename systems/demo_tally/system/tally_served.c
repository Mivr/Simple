#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/call/call.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/roll/roll.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"
#include "systems/demo_tally/counts/counts_ask/counts_ask.h"
#include "systems/demo_tally/counts/counts_members/counts_members.h"
#include "systems/demo_tally/counts/counts_view/counts_view.h"
#include "systems/demo_tally/foreign/tally_foreign.h"
#include "systems/demo_tally/system/tally_system.h"

enum { TALLY_SERVED_SYSTEM_NUMBER = 2, TALLY_SERVED_COUNTS_SLOT = 1 };

static counter_state tally_served_counter_state;
static roll_state tally_served_roll_state;
static call_state tally_served_call_state;
static declare_state tally_served_declare_state;
static counts_members_state tally_served_members_state;

static const roll_state tally_served_roll_initial = {.label = {.len = 5, .text = "tally"}};
static const declare_state tally_served_declare_initial = {
    .table = {.tools = counts_ask_rows, .tool_count = COUNTS_ASK_TOOLS},
    .progress = {.own = {.system = TALLY_SERVED_SYSTEM_NUMBER, .slot = TALLY_SERVED_COUNTS_SLOT}},
};

static const ev_instance tally_served_instances[] = {
    {.module = &counter_module, .state = &tally_served_counter_state, .state_bytes = sizeof tally_served_counter_state},
    {.module = &roll_module, .state = &tally_served_roll_state, .initial = &tally_served_roll_initial,
     .state_bytes = sizeof tally_served_roll_state},
    {.module = &call_2_module, .state = &tally_served_call_state, .state_bytes = sizeof tally_served_call_state},
    {.module = &declare_module, .state = &tally_served_declare_state, .initial = &tally_served_declare_initial,
     .state_bytes = sizeof tally_served_declare_state},
    {.module = &counts_ask_module},
    {.module = &counts_view_module},
    {.module = &counts_members_module, .state = &tally_served_members_state,
     .state_bytes = sizeof tally_served_members_state},
};

static const ev_subsystem tally_served_subsystems[] = {
    {.name = "counts", .catalog = &counts_catalog, .instances = tally_served_instances,
     .instance_count = sizeof tally_served_instances / sizeof tally_served_instances[0]},
};

static const ev_kind_ref tally_served_inputs[] = {{COUNTS_CLOCK_TICK, &clock_tick_entry}};
static const ev_kind_ref tally_served_outlets[] = {{COUNTS_CLOCK_WAKE, &clock_wake_entry}};

const ev_system tally_served_system = {
    .name = "tally",
    .subsystems = tally_served_subsystems,
    .subsystem_count = sizeof tally_served_subsystems / sizeof tally_served_subsystems[0],
    .foreign = &tally_foreign,
    .inputs = tally_served_inputs,
    .input_count = sizeof tally_served_inputs / sizeof tally_served_inputs[0],
    .outlets = tally_served_outlets,
    .outlet_count = sizeof tally_served_outlets / sizeof tally_served_outlets[0],
    .step_bytes = 524288,
    .inbox_bytes = 4096,
    .inbox_inputs = 2,
};
