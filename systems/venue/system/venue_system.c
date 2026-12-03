#include "systems/venue/system/venue_system.h"

#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/foreign/venue_foreign.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/people/people/people.h"
#include "systems/venue/people/people_ask/people_ask.h"
#include "systems/venue/people/people_view/people_view.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/reservations/catalog/reservations_tools.h"
#include "systems/venue/reservations/reservations_ask/reservations_ask.h"
#include "systems/venue/reservations/reservations_view/reservations_view.h"
#include "systems/venue/reservations/resv/resv.h"
#include "systems/venue/reservations/resv_change/resv_change.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_people/venue_people.h"

static venue_calendar_state venue_calendar_shared_state;
static venue_people_state venue_people_shared_state;
static people_state venue_people_module_state;
static call_state venue_people_call_state;
static declare_state venue_people_declare_state;
static resv_state venue_resv_state;
static call_state venue_resv_call_state;
static declare_state venue_resv_declare_state;

static const declare_state venue_people_declare_initial = {
    .table = {.tools = people_rows, .tool_count = PEOPLE_TOOLS},
    .progress = {.own = {.system = VENUE_SYSTEM_NUMBER, .slot = VENUE_PEOPLE_SLOT}}};

static const declare_state venue_resv_declare_initial = {
    .table = {.tools = reservations_tool_rows, .tool_count = RESERVATIONS_TOOLS},
    .progress = {.own = {.system = VENUE_SYSTEM_NUMBER, .slot = VENUE_RESERVATIONS_SLOT}}};

static const ev_instance venue_shared[VENUE_SHARED_INSTANCES] = {
    {.module = &venue_calendar_module, .state = &venue_calendar_shared_state, .state_bytes = sizeof venue_calendar_shared_state},
    {.module = &venue_people_module, .state = &venue_people_shared_state, .state_bytes = sizeof venue_people_shared_state},
};

static const ev_instance venue_people_instances[VENUE_PEOPLE_INSTANCES] = {
    {.module = &people_module, .state = &venue_people_module_state, .state_bytes = sizeof venue_people_module_state},
    {.module = &people_ask_module},
    {.module = &people_view_module},
    {.module = &declare_module, .state = &venue_people_declare_state, .initial = &venue_people_declare_initial,
     .state_bytes = sizeof venue_people_declare_state},
    {.module = &call_module, .state = &venue_people_call_state, .state_bytes = sizeof venue_people_call_state},
};

static const ev_instance venue_resv_instances[VENUE_RESERVATIONS_INSTANCES] = {
    {.module = &resv_module, .state = &venue_resv_state, .state_bytes = sizeof venue_resv_state},
    {.module = &resv_change_module},
    {.module = &reservations_ask_module},
    {.module = &reservations_view_module},
    {.module = &declare_module, .state = &venue_resv_declare_state, .initial = &venue_resv_declare_initial,
     .state_bytes = sizeof venue_resv_declare_state},
    {.module = &call_module, .state = &venue_resv_call_state, .state_bytes = sizeof venue_resv_call_state},
};

static const ev_subsystem venue_subsystems[] = {
    {.name = "calendar", .catalog = &calendar_catalog},
    {.name = "people", .catalog = &people_catalog, .instances = venue_people_instances,
     .instance_count = VENUE_PEOPLE_INSTANCES},
    {.name = "reservations", .catalog = &reservations_catalog, .instances = venue_resv_instances,
     .instance_count = VENUE_RESERVATIONS_INSTANCES},
};

static const ev_kind_ref venue_inputs[] = {
    {PEOPLE_CLOCK_TICK, &clock_tick_entry},
    {RESERVATIONS_CLOCK_TICK, &clock_tick_entry},
};

const ev_system venue_system = {
    .name = "venue",
    .subsystems = venue_subsystems,
    .subsystem_count = sizeof venue_subsystems / sizeof venue_subsystems[0],
    .foreign = &venue_foreign,
    .shared = venue_shared,
    .shared_count = VENUE_SHARED_INSTANCES,
    .inputs = venue_inputs,
    .input_count = sizeof venue_inputs / sizeof venue_inputs[0],
    .step_bytes = VENUE_STEP_BYTES,
    .inbox_bytes = VENUE_INBOX_BYTES,
    .inbox_inputs = VENUE_INBOX_INPUTS,
};
