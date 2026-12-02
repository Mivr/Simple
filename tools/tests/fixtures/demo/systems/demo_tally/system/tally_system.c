#include "systems/demo_tally/system/tally_system.h"

#include "lib/mod/roll/roll.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"

static counter_state tally_counter_state;
static roll_state tally_roll_state;
static const roll_state tally_roll_initial = {.label = {.len = 5, .text = "tally"}};

static const ev_instance tally_counts_instances[] = {
    {.module = &counter_module, .state = &tally_counter_state, .state_bytes = sizeof tally_counter_state},
    {.module = &roll_module, .state = &tally_roll_state, .initial = &tally_roll_initial,
     .state_bytes = sizeof tally_roll_state},
};

static const ev_subsystem tally_subsystems[] = {
    {.name = "counts", .catalog = &counts_catalog, .instances = tally_counts_instances,
     .instance_count = sizeof tally_counts_instances / sizeof tally_counts_instances[0]},
};

const ev_system tally_system = {
    .name = "tally",
    .subsystems = tally_subsystems,
    .subsystem_count = sizeof tally_subsystems / sizeof tally_subsystems[0],
    .step_bytes = 1024,
};
