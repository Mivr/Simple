#include "systems/front/system/front_system.h"

#include "lib/mod/caller/caller.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/endpoints/endpoints.h"
#include "lib/mod/http/http.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "lib/mod/mcpserve/reply/reply.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/mod/signin/fetch/signin_fetch.h"
#include "lib/mod/signin/signin.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/foreign/front_foreign.h"
#include "systems/front/notify/alerts/alerts.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/front/notify/notify_ask/notify_ask.h"
#include "systems/front/notify/notify_view/notify_view.h"
#include "systems/front/shared/front_people/front_people.h"
#include "systems/front/system/front_table.h"

enum { FRONT_STEP_BYTES = 2097152, FRONT_INBOX_BYTES = 131072, FRONT_INBOX_INPUTS = 4 };

static mcpserve_state front_serve_state;
static caller_state front_caller_state;
static endpoints_state front_endpoints_state;
static declare_state front_declare_state;
static signin_state front_signin_state;
static fetch_state front_fetch_state;
static outcall_state front_outcall_state;
static alerts_state front_alerts_state;
static front_people_state front_people_shared_state;

static const endpoints_state front_endpoints_initial = {.own = {.system = FRONT_SYSTEM_NUMBER, .slot = FRONT_SUBSYSTEM_SLOT}};

static const declare_state front_declare_initial = {
    .table = {.families = front_families, .actions = front_actions, .server = &front_server,
              .endpoints = front_endpoints, .tools = front_tools, .family_count = FRONT_FAMILIES,
              .action_count = FRONT_ACTIONS, .endpoint_count = FRONT_ENDPOINTS, .tool_count = FRONT_TOOLS},
    .progress = {.own = {.system = FRONT_SYSTEM_NUMBER, .slot = FRONT_SUBSYSTEM_SLOT}}};

static const outcall_state front_outcall_initial = {.blobs = {.system = FRONT_SYSTEM_NUMBER}};

static const ev_bind front_serve_binds[] = {{MCPSERVE_ENVELOPE_SLOT_FIRST, MCP_CALL_REQUEST_1},
                                            {MCPSERVE_ENVELOPE_SLOT_FIRST + 1, MCP_CALL_REQUEST_2},
                                            {MCPSERVE_ENVELOPE_SLOT_FIRST + 2, MCP_CALL_REQUEST_3},
                                            {MCPSERVE_ENVELOPE_SLOT_FIRST + 3, MCP_CALL_REQUEST_4}};

static const ev_instance front_instances[FRONT_INSTANCES] = {
    {.module = &http_module},
    {.module = &mcpserve_module, .state = &front_serve_state, .state_bytes = sizeof front_serve_state,
     .binds = front_serve_binds, .bind_count = sizeof front_serve_binds / sizeof front_serve_binds[0]},
    {.module = &reply_module},
    {.module = &caller_module, .state = &front_caller_state, .state_bytes = sizeof front_caller_state},
    {.module = &endpoints_module, .state = &front_endpoints_state, .initial = &front_endpoints_initial,
     .state_bytes = sizeof front_endpoints_state},
    {.module = &declare_module, .state = &front_declare_state, .initial = &front_declare_initial,
     .state_bytes = sizeof front_declare_state},
    {.module = &signin_module, .state = &front_signin_state, .state_bytes = sizeof front_signin_state},
    {.module = &fetch_module, .state = &front_fetch_state, .state_bytes = sizeof front_fetch_state},
    {.module = &outcall_module, .state = &front_outcall_state, .initial = &front_outcall_initial,
     .state_bytes = sizeof front_outcall_state},
};

static const ev_instance front_notify_instances[FRONT_NOTIFY_INSTANCES] = {
    {.module = &alerts_module, .state = &front_alerts_state, .state_bytes = sizeof front_alerts_state},
    {.module = &notify_ask_module},
    {.module = &notify_view_module},
};

static const ev_instance front_shared[FRONT_SHARED_INSTANCES] = {
    {.module = &front_people_module, .state = &front_people_shared_state, .state_bytes = sizeof front_people_shared_state},
};

static const ev_subsystem front_subsystems[] = {
    {.name = "mcp", .catalog = &mcp_catalog, .instances = front_instances, .instance_count = FRONT_INSTANCES},
    {.name = "notify", .catalog = &notify_catalog, .instances = front_notify_instances,
     .instance_count = FRONT_NOTIFY_INSTANCES},
};

static const ev_kind_ref front_inputs[] = {
    {MCP_HTTP_RECEIVED, &http_received_entry}, {MCP_HTTP_REFUSED, &http_refused_entry},
    {MCP_HTTP_CLOSED, &http_closed_entry},     {MCP_CLOCK_TICK, &clock_tick_entry},
    {MCP_OUTCALL_ANSWERED, &outcall_answered_entry},   {MCP_SIGNIN_ISSUER, &signin_issuer_entry},
    {MCP_IO_BLOB_STORED, &io_blob_stored_entry},       {MCP_SIGNIN_HOLD, &signin_hold_entry},
};

static const ev_kind_ref front_outlets[] = {
    {MCP_HTTP_SEND, &http_send_entry}, {MCP_HTTP_RECEIVED, &http_received_entry},
    {MCP_IO_LINE, &io_line_entry},     {MCP_OUTCALL_REQUEST, &outcall_request_entry},
    {MCP_HTTP_REFUSED, &http_refused_entry}, {MCP_CLOCK_WAKE, &clock_wake_entry},
};

const ev_system front_system = {
    .name = "front",
    .subsystems = front_subsystems,
    .subsystem_count = sizeof front_subsystems / sizeof front_subsystems[0],
    .foreign = &front_foreign,
    .shared = front_shared,
    .shared_count = FRONT_SHARED_INSTANCES,
    .inputs = front_inputs,
    .input_count = sizeof front_inputs / sizeof front_inputs[0],
    .outlets = front_outlets,
    .outlet_count = sizeof front_outlets / sizeof front_outlets[0],
    .step_bytes = FRONT_STEP_BYTES,
    .inbox_bytes = FRONT_INBOX_BYTES,
    .inbox_inputs = FRONT_INBOX_INPUTS,
};
