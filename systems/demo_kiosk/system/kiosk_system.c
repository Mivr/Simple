#include "systems/demo_kiosk/system/kiosk_system.h"

#include "lib/mod/roll/roll.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"
#include "systems/demo_kiosk/desk/desk/desk.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign.h"

static desk_state kiosk_desk_state;
static roll_state kiosk_roll_state;
static const roll_state kiosk_roll_initial = {.label = {.len = 10, .text = "kiosk desk"}};

static const ev_instance kiosk_desk_instances[] = {
    {.module = &desk_module, .state = &kiosk_desk_state, .state_bytes = sizeof kiosk_desk_state},
    {.module = &roll_module, .state = &kiosk_roll_state, .initial = &kiosk_roll_initial,
     .state_bytes = sizeof kiosk_roll_state},
};

static const ev_subsystem kiosk_subsystems[] = {
    {.name = "desk", .catalog = &desk_catalog, .instances = kiosk_desk_instances,
     .instance_count = sizeof kiosk_desk_instances / sizeof kiosk_desk_instances[0]},
};

static const ev_kind_ref kiosk_inputs[] = {{DESK_ASK, &desk_ask_entry}};

static const ev_kind_ref kiosk_outlets[] = {{DESK_ANSWER, &desk_answer_entry}};

const ev_system kiosk_system = {
    .name = "kiosk",
    .subsystems = kiosk_subsystems,
    .subsystem_count = sizeof kiosk_subsystems / sizeof kiosk_subsystems[0],
    .foreign = &kiosk_foreign,
    .inputs = kiosk_inputs,
    .input_count = sizeof kiosk_inputs / sizeof kiosk_inputs[0],
    .outlets = kiosk_outlets,
    .outlet_count = sizeof kiosk_outlets / sizeof kiosk_outlets[0],
    .step_bytes = 1024,
    .inbox_bytes = 8192,
    .inbox_inputs = 64,
};
