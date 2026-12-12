#include "systems/outside/system/outside_system.h"

#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/d1/d1_parse/d1_parse.h"
#include "systems/outside/d1/d1_request/d1_request.h"
#include "systems/outside/d1/d1_sync/d1_sync.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/icash/icash_parse_menu/icash_parse_menu.h"
#include "systems/outside/icash/icash_parse_receipts/icash_parse_receipts.h"
#include "systems/outside/icash/icash_request/icash_request.h"
#include "systems/outside/icash/icash_sync/icash_sync.h"
#include "systems/outside/shared/outside_money/outside_money.h"
#include "systems/outside/shared/outside_status/outside_status.h"
#include "systems/outside/shared/outside_venue/outside_venue.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/outside/sync/sync_ask/sync_ask.h"
#include "systems/outside/sync/sync_view/sync_view.h"
#include "systems/outside/viva/catalog/viva_catalog.h"
#include "systems/outside/viva/viva_parse/viva_parse.h"
#include "systems/outside/viva/viva_request/viva_request.h"
#include "systems/outside/viva/viva_sync/viva_sync.h"

static outside_venue_state outside_venue_shared_state;
static outside_money_state outside_money_shared_state;
static outside_status_state outside_status_shared_state;
static icash_sync_state outside_icash_sync_state;
static icash_request_state outside_icash_request_state;
static icash_parse_menu_state outside_icash_menu_state;
static icash_parse_receipts_state outside_icash_receipts_state;
static outcall_state outside_icash_outcall_state;
static d1_sync_state outside_d1_sync_state;
static d1_parse_state outside_d1_parse_state;
static outcall_state outside_d1_outcall_state;
static viva_sync_state outside_viva_sync_state;
static viva_parse_state outside_viva_parse_state;
static outcall_state outside_viva_outcall_state;
static declare_state outside_sync_declare_state;
static call_state outside_sync_call_state;

static const ev_bind outside_run_wanted_binds[] = {{0, SYNC_RUN_WANTED}};

static const outcall_state outside_outcall_initial = {.blobs = {.system = OUTSIDE_SYSTEM_NUMBER}};

static const declare_state outside_sync_declare_initial = {
    .table = {.tools = sync_rows, .tool_count = SYNC_TOOLS},
    .progress = {.own = {.system = OUTSIDE_SYSTEM_NUMBER, .slot = OUTSIDE_SYNC_SLOT}}};

static const ev_instance outside_shared[OUTSIDE_SHARED_INSTANCES] = {
    {.module = &outside_venue_module, .state = &outside_venue_shared_state, .state_bytes = sizeof outside_venue_shared_state},
    {.module = &outside_money_module, .state = &outside_money_shared_state, .state_bytes = sizeof outside_money_shared_state},
    {.module = &outside_status_module, .state = &outside_status_shared_state,
     .state_bytes = sizeof outside_status_shared_state},
};

static const ev_instance outside_icash_instances[OUTSIDE_ICASH_INSTANCES] = {
    {.module = &icash_sync_module, .state = &outside_icash_sync_state, .state_bytes = sizeof outside_icash_sync_state,
     .binds = outside_run_wanted_binds, .bind_count = sizeof outside_run_wanted_binds / sizeof outside_run_wanted_binds[0]},
    {.module = &icash_request_module, .state = &outside_icash_request_state,
     .state_bytes = sizeof outside_icash_request_state},
    {.module = &icash_parse_menu_module, .state = &outside_icash_menu_state, .state_bytes = sizeof outside_icash_menu_state},
    {.module = &icash_parse_receipts_module, .state = &outside_icash_receipts_state,
     .state_bytes = sizeof outside_icash_receipts_state},
    {.module = &outcall_module, .state = &outside_icash_outcall_state, .initial = &outside_outcall_initial,
     .state_bytes = sizeof outside_icash_outcall_state},
};

static const ev_instance outside_d1_instances[OUTSIDE_D1_INSTANCES] = {
    {.module = &d1_sync_module, .state = &outside_d1_sync_state, .state_bytes = sizeof outside_d1_sync_state,
     .binds = outside_run_wanted_binds, .bind_count = sizeof outside_run_wanted_binds / sizeof outside_run_wanted_binds[0]},
    {.module = &d1_request_module},
    {.module = &d1_parse_module, .state = &outside_d1_parse_state, .state_bytes = sizeof outside_d1_parse_state},
    {.module = &outcall_module, .state = &outside_d1_outcall_state, .initial = &outside_outcall_initial,
     .state_bytes = sizeof outside_d1_outcall_state},
};

static const ev_instance outside_viva_instances[OUTSIDE_VIVA_INSTANCES] = {
    {.module = &viva_sync_module, .state = &outside_viva_sync_state, .state_bytes = sizeof outside_viva_sync_state,
     .binds = outside_run_wanted_binds, .bind_count = sizeof outside_run_wanted_binds / sizeof outside_run_wanted_binds[0]},
    {.module = &viva_request_module},
    {.module = &viva_parse_module, .state = &outside_viva_parse_state, .state_bytes = sizeof outside_viva_parse_state},
    {.module = &outcall_module, .state = &outside_viva_outcall_state, .initial = &outside_outcall_initial,
     .state_bytes = sizeof outside_viva_outcall_state},
};

static const ev_instance outside_sync_instances[OUTSIDE_SYNC_INSTANCES] = {
    {.module = &sync_ask_module},
    {.module = &sync_view_module},
    {.module = &declare_module, .state = &outside_sync_declare_state, .initial = &outside_sync_declare_initial,
     .state_bytes = sizeof outside_sync_declare_state},
    {.module = &call_3_module, .state = &outside_sync_call_state, .state_bytes = sizeof outside_sync_call_state},
};

static const ev_subsystem outside_subsystems[] = {
    {.name = "icash", .catalog = &icash_catalog, .instances = outside_icash_instances,
     .instance_count = OUTSIDE_ICASH_INSTANCES},
    {.name = "d1", .catalog = &d1_catalog, .instances = outside_d1_instances, .instance_count = OUTSIDE_D1_INSTANCES},
    {.name = "viva", .catalog = &viva_catalog, .instances = outside_viva_instances,
     .instance_count = OUTSIDE_VIVA_INSTANCES},
    {.name = "sync", .catalog = &sync_catalog, .instances = outside_sync_instances,
     .instance_count = OUTSIDE_SYNC_INSTANCES},
};

static const ev_kind_ref outside_inputs[OUTSIDE_INPUT_COUNT] = {
    {ICASH_CLOCK_TICK, &clock_tick_entry},         {D1_CLOCK_TICK, &clock_tick_entry},
    {VIVA_CLOCK_TICK, &clock_tick_entry},          {SYNC_CLOCK_TICK, &clock_tick_entry},
    {ICASH_OUTCALL_ANSWERED, &outcall_answered_entry}, {D1_OUTCALL_ANSWERED, &outcall_answered_entry},
    {VIVA_OUTCALL_ANSWERED, &outcall_answered_entry},  {ICASH_IO_BLOB_STORED, &io_blob_stored_entry},
    {D1_IO_BLOB_STORED, &io_blob_stored_entry},        {VIVA_IO_BLOB_STORED, &io_blob_stored_entry},
    {ICASH_TILLS_SET, &icash_tills_set_entry},         {D1_BRANDS_SET, &d1_brands_set_entry},
    {VIVA_CONFIG_SET, &viva_config_set_entry},         {VIVA_ACCOUNT_SET, &viva_account_set_entry},
};

static const ev_kind_ref outside_outlets[OUTSIDE_OUTLET_COUNT] = {
    {ICASH_OUTCALL_REQUEST, &outcall_request_entry},
    {D1_OUTCALL_REQUEST, &outcall_request_entry},
    {VIVA_OUTCALL_REQUEST, &outcall_request_entry},
    {ICASH_CLOCK_WAKE, &clock_wake_entry},
    {D1_CLOCK_WAKE, &clock_wake_entry},
    {VIVA_CLOCK_WAKE, &clock_wake_entry},
    {SYNC_CLOCK_WAKE, &clock_wake_entry},
};

const ev_system outside_system = {
    .name = "outside",
    .subsystems = outside_subsystems,
    .subsystem_count = sizeof outside_subsystems / sizeof outside_subsystems[0],
    .foreign = &outside_foreign,
    .shared = outside_shared,
    .shared_count = OUTSIDE_SHARED_INSTANCES,
    .inputs = outside_inputs,
    .input_count = OUTSIDE_INPUT_COUNT,
    .outlets = outside_outlets,
    .outlet_count = OUTSIDE_OUTLET_COUNT,
    .step_bytes = OUTSIDE_STEP_BYTES,
    .inbox_bytes = OUTSIDE_INBOX_BYTES,
    .inbox_inputs = OUTSIDE_INBOX_INPUTS,
};
