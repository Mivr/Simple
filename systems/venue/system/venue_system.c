#include "systems/venue/system/venue_system.h"

#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "systems/venue/calendar/cal/cal.h"
#include "systems/venue/calendar/calendar_ask/calendar_ask.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/feedback/feedback_ask/feedback_ask.h"
#include "systems/venue/feedback/feedback_view/feedback_view.h"
#include "systems/venue/feedback/requests/requests.h"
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
#include "systems/venue/shared/venue_money/venue_money.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/ask_labour/ask_labour.h"
#include "systems/venue/staff/ask_shifts/ask_shifts.h"
#include "systems/venue/staff/assign/assign.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/contracts/contracts.h"
#include "systems/venue/staff/labourwatch/labourwatch.h"
#include "systems/venue/staff/shifts/shifts.h"
#include "systems/venue/staff/view_records/view_records.h"
#include "systems/venue/staff/view_report/view_report.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

static venue_calendar_state venue_calendar_shared_state;
static venue_people_state venue_people_shared_state;
static venue_money_state venue_money_shared_state;
static call_state venue_calendar_call_state;
static declare_state venue_calendar_declare_state;
static shifts_state venue_shifts_state;
static contracts_state venue_contracts_state;
static labourwatch_state venue_labourwatch_state;
static call_state venue_staff_call_state;
static declare_state venue_staff_declare_state;
static requests_state venue_requests_state;
static call_state venue_feedback_call_state;
static declare_state venue_feedback_declare_state;
static people_state venue_people_module_state;
static call_state venue_people_call_state;
static declare_state venue_people_declare_state;
static resv_state venue_resv_state;
static call_state venue_resv_call_state;
static declare_state venue_resv_declare_state;

static const declare_state venue_calendar_declare_initial = {
    .table = {.tools = calendar_rows, .tool_count = CALENDAR_TOOLS},
    .progress = {.own = {.system = VENUE_SYSTEM_NUMBER, .slot = VENUE_CALENDAR_SLOT}}};

static const declare_state venue_people_declare_initial = {
    .table = {.tools = people_rows, .tool_count = PEOPLE_TOOLS},
    .progress = {.own = {.system = VENUE_SYSTEM_NUMBER, .slot = VENUE_PEOPLE_SLOT}}};

static const declare_state venue_resv_declare_initial = {
    .table = {.tools = reservations_tool_rows, .tool_count = RESERVATIONS_TOOLS},
    .progress = {.own = {.system = VENUE_SYSTEM_NUMBER, .slot = VENUE_RESERVATIONS_SLOT}}};

static const declare_state venue_staff_declare_initial = {
    .table = {.tools = staff_tool_rows, .tool_count = STAFF_TOOLS},
    .progress = {.own = {.system = VENUE_SYSTEM_NUMBER, .slot = VENUE_STAFF_SLOT}}};

static const declare_state venue_feedback_declare_initial = {
    .table = {.tools = feedback_rows, .tool_count = FEEDBACK_TOOLS},
    .progress = {.own = {.system = VENUE_SYSTEM_NUMBER, .slot = VENUE_FEEDBACK_SLOT}}};

static const ev_bind venue_labourwatch_binds[] = {{LABOURWATCH_BIND_EVENT_SET, CALENDAR_EVENT_SET},
                                                  {LABOURWATCH_BIND_EVENT_REMOVED, CALENDAR_EVENT_REMOVED},
                                                  {LABOURWATCH_BIND_EVENT_SERIES_SET, CALENDAR_EVENT_SERIES_SET}};

static const ev_bind venue_shifts_binds[] = {{SHIFTS_BIND_EVENT_SET, CALENDAR_EVENT_SET},
                                             {SHIFTS_BIND_EVENT_SERIES_SET, CALENDAR_EVENT_SERIES_SET}};

static const ev_instance venue_shared[VENUE_SHARED_INSTANCES] = {
    {.module = &venue_calendar_module, .state = &venue_calendar_shared_state, .state_bytes = sizeof venue_calendar_shared_state},
    {.module = &venue_people_module, .state = &venue_people_shared_state, .state_bytes = sizeof venue_people_shared_state},
    {.module = &venue_money_module, .state = &venue_money_shared_state, .state_bytes = sizeof venue_money_shared_state},
};

static const ev_instance venue_calendar_instances[VENUE_CALENDAR_INSTANCES] = {
    {.module = &cal_module},
    {.module = &calendar_ask_module},
    {.module = &calendar_view_module},
    {.module = &declare_module, .state = &venue_calendar_declare_state, .initial = &venue_calendar_declare_initial,
     .state_bytes = sizeof venue_calendar_declare_state},
    {.module = &call_module, .state = &venue_calendar_call_state, .state_bytes = sizeof venue_calendar_call_state},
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

static const ev_instance venue_staff_instances[VENUE_STAFF_INSTANCES] = {
    {.module = &shifts_module, .state = &venue_shifts_state, .state_bytes = sizeof venue_shifts_state,
     .binds = venue_shifts_binds, .bind_count = sizeof venue_shifts_binds / sizeof venue_shifts_binds[0]},
    {.module = &assign_module},
    {.module = &contracts_module, .state = &venue_contracts_state, .state_bytes = sizeof venue_contracts_state},
    {.module = &labourwatch_module, .state = &venue_labourwatch_state, .state_bytes = sizeof venue_labourwatch_state,
     .binds = venue_labourwatch_binds,
     .bind_count = sizeof venue_labourwatch_binds / sizeof venue_labourwatch_binds[0]},
    {.module = &ask_shifts_module},
    {.module = &ask_labour_module},
    {.module = &view_shifts_module},
    {.module = &view_report_module},
    {.module = &view_records_module},
    {.module = &declare_module, .state = &venue_staff_declare_state, .initial = &venue_staff_declare_initial,
     .state_bytes = sizeof venue_staff_declare_state},
    {.module = &call_module, .state = &venue_staff_call_state, .state_bytes = sizeof venue_staff_call_state},
};

static const ev_instance venue_feedback_instances[VENUE_FEEDBACK_INSTANCES] = {
    {.module = &requests_module, .state = &venue_requests_state, .state_bytes = sizeof venue_requests_state},
    {.module = &feedback_ask_module},
    {.module = &feedback_view_module},
    {.module = &declare_module, .state = &venue_feedback_declare_state, .initial = &venue_feedback_declare_initial,
     .state_bytes = sizeof venue_feedback_declare_state},
    {.module = &call_module, .state = &venue_feedback_call_state, .state_bytes = sizeof venue_feedback_call_state},
};

static const ev_subsystem venue_subsystems[] = {
    {.name = "calendar", .catalog = &calendar_catalog, .instances = venue_calendar_instances,
     .instance_count = VENUE_CALENDAR_INSTANCES},
    {.name = "people", .catalog = &people_catalog, .instances = venue_people_instances,
     .instance_count = VENUE_PEOPLE_INSTANCES},
    {.name = "reservations", .catalog = &reservations_catalog, .instances = venue_resv_instances,
     .instance_count = VENUE_RESERVATIONS_INSTANCES},
    {.name = "staff", .catalog = &staff_catalog, .instances = venue_staff_instances,
     .instance_count = VENUE_STAFF_INSTANCES},
    {.name = "feedback", .catalog = &feedback_catalog, .instances = venue_feedback_instances,
     .instance_count = VENUE_FEEDBACK_INSTANCES},
};

static const ev_kind_ref venue_inputs[] = {
    {CALENDAR_CLOCK_TICK, &clock_tick_entry},
    {PEOPLE_CLOCK_TICK, &clock_tick_entry},
    {RESERVATIONS_CLOCK_TICK, &clock_tick_entry},
    {STAFF_CLOCK_TICK, &clock_tick_entry},
    {FEEDBACK_CLOCK_TICK, &clock_tick_entry},
};

static const ev_kind_ref venue_outlets[] = {
    {CALENDAR_CLOCK_WAKE, &clock_wake_entry}, {PEOPLE_CLOCK_WAKE, &clock_wake_entry},
    {RESERVATIONS_CLOCK_WAKE, &clock_wake_entry}, {STAFF_CLOCK_WAKE, &clock_wake_entry},
    {FEEDBACK_CLOCK_WAKE, &clock_wake_entry},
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
    .outlets = venue_outlets,
    .outlet_count = sizeof venue_outlets / sizeof venue_outlets[0],
    .step_bytes = VENUE_STEP_BYTES,
    .inbox_bytes = VENUE_INBOX_BYTES,
    .inbox_inputs = VENUE_INBOX_INPUTS,
};
