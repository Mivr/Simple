#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/httproute/httproute.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/caller.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/endpoints/endpoints.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/http/http.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/mcpserve/catalog/mcpserve_catalog.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "lib/mod/mcpserve/reply/reply.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/mod/signin/fetch/signin_fetch.h"
#include "lib/mod/signin/signin.h"
#include "lib/sim/hostsim/tests/j1.h"

enum { FRONT_STEP_BYTES = 2097152, FRONT_INBOX_BYTES = 131072, FRONT_INBOX_INPUTS = 4, FRONT_NUMBER = J1_FRONT + 1 };

static const ev_entry *const front_entries[] = {
    &clock_tick_entry,       &io_line_entry,          &io_blob_part_entry,       &io_blob_close_entry,
    &io_blob_stored_entry,   &http_received_entry,    &http_refused_entry,       &http_closed_entry,
    &http_send_entry,        &call_request_1_entry,   &call_request_2_entry,     &call_request_3_entry,
    &call_request_4_entry,   &call_request_5_entry,   &call_request_6_entry,     &call_request_7_entry,
    &call_request_8_entry,   &call_request_9_entry,   &call_request_10_entry,    &call_request_11_entry,
    &call_request_12_entry,  &call_request_13_entry,  &call_request_14_entry,    &call_request_15_entry,
    &call_request_16_entry,  &call_asked_entry,       &call_reply_entry,         &declare_row_entry,
    &endpoints_verdict_entry, &caller_ask_entry,      &caller_known_entry,       &caller_gone_entry,
    &caller_refused_entry,   &mcpserve_pending_entry, &mcpserve_resumed_entry,   &signin_issuer_entry,
    &signin_keys_wanted_entry, &signin_fetch_now_entry, &signin_fetch_status_entry, &signin_keys_fetched_entry,
    &outcall_want_entry,     &outcall_go_entry,       &outcall_result_entry,     &outcall_done_entry,
    &outcall_request_entry,  &outcall_answered_entry, &clock_wake_entry, &signin_hold_entry};

static const ev_catalog *const front_libraries[] = {&clock_library,     &io_library,        &http_library,
                                                    &call_library,      &declare_library,   &endpoints_library,
                                                    &caller_library,    &mcpserve_library,  &signin_library,
                                                    &outcall_library};

static const ev_catalog front_catalog = {.name = "j1front.mcp", .scope = 1, .entries = front_entries,
                                         .entry_count = sizeof front_entries / sizeof front_entries[0],
                                         .libraries = front_libraries,
                                         .library_count = sizeof front_libraries / sizeof front_libraries[0]};

static const declare_server front_server = {.name = "j1", .version = "0.1.0",
                                            .instructions = "Two invented systems, each with a tool in slot 1.",
                                            .service_email = "reader@service.test", .service_name = "Invented reader",
                                            .has_directory = 0};

static const declare_family front_families[] = {
    {.name = "alpha", .title = "Alpha", .summary = "The first invented system.", .order = 0},
    {.name = "beta", .title = "Beta", .summary = "The second invented system.", .order = 1},
};

static const declare_action front_actions[] = {
    {.family = "alpha", .name = "echo", .summary = "Answers which system took the call.", .tool = "alpha_echo"},
    {.family = "beta", .name = "echo", .summary = "Answers which system took the call.", .tool = "beta_echo"},
};

static const declare_endpoint front_endpoints[] = {
    {.path = "/mcp", .verbs = 1 << (HTTPROUTE_POST - 1), .serve = 1, .order = 0}};

static mcpserve_state front_serve_state;
static caller_state front_caller_state;
static endpoints_state front_endpoints_state;
static declare_state front_declare_state;
static signin_state front_signin_state;
static fetch_state front_fetch_state;
static outcall_state front_outcall_state;

static const endpoints_state front_endpoints_initial = {.own = {.system = FRONT_NUMBER, .slot = 1}};

static const declare_state front_declare_initial = {
    .table = {.families = front_families, .actions = front_actions, .server = &front_server,
              .endpoints = front_endpoints, .family_count = 2, .action_count = 2, .endpoint_count = 1},
    .progress = {.own = {.system = FRONT_NUMBER, .slot = 1}}};

static const ev_bind front_serve_binds[] = {{MCPSERVE_ENVELOPE_SLOT_FIRST, J1_REQUEST_1},
                                            {MCPSERVE_ENVELOPE_SLOT_FIRST + 1, J1_REQUEST_2}};

static const ev_instance front_instances[] = {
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
    {.module = &outcall_module, .state = &front_outcall_state, .state_bytes = sizeof front_outcall_state},
};

static const ev_subsystem front_subsystems[] = {
    {.name = "mcp", .catalog = &front_catalog, .instances = front_instances,
     .instance_count = sizeof front_instances / sizeof front_instances[0]}};

static const ev_kind_ref front_inputs[] = {
    {J1_RECEIVED, &http_received_entry}, {J1_REFUSED, &http_refused_entry}, {J1_CLOSED, &http_closed_entry},
    {J1_TICK, &clock_tick_entry},        {J1_ANSWERED, &outcall_answered_entry}, {J1_ISSUER, &signin_issuer_entry}};

static const ev_kind_ref front_outlets[] = {{J1_SEND, &http_send_entry}, {J1_RECEIVED, &http_received_entry},
                                            {J1_LINE, &io_line_entry},   {J1_OUTCALL_REQUEST, &outcall_request_entry}};

const ev_system j1_front_system = {.name = "front", .subsystems = front_subsystems, .subsystem_count = 1,
                                   .inputs = front_inputs, .input_count = sizeof front_inputs / sizeof front_inputs[0],
                                   .outlets = front_outlets,
                                   .outlet_count = sizeof front_outlets / sizeof front_outlets[0],
                                   .step_bytes = FRONT_STEP_BYTES, .inbox_bytes = FRONT_INBOX_BYTES,
                                   .inbox_inputs = FRONT_INBOX_INPUTS};

static const ev_system *const j1_systems[] = {&j1_alpha_system, &j1_beta_system, &j1_front_system};

static const ev_route j1_routes[J1_ROUTES] = {
    {.from = J1_FRONT, .from_kind = J1_REQUEST_1, .into = J1_ALPHA, .into_kind = J1_FOREIGN_REQUEST,
     .entry = &call_request_1_entry},
    {.from = J1_FRONT, .from_kind = J1_REQUEST_2, .into = J1_BETA, .into_kind = J1_FOREIGN_REQUEST,
     .entry = &call_request_2_entry},
    {.from = J1_FRONT, .from_kind = J1_VERDICT, .into = J1_ALPHA, .into_kind = J1_FOREIGN_VERDICT,
     .entry = &endpoints_verdict_entry},
    {.from = J1_FRONT, .from_kind = J1_VERDICT, .into = J1_BETA, .into_kind = J1_FOREIGN_VERDICT,
     .entry = &endpoints_verdict_entry},
    {.from = J1_ALPHA, .from_kind = J1_TOOL_REPLY, .into = J1_FRONT, .into_kind = J1_REPLY, .entry = &call_reply_entry},
    {.from = J1_BETA, .from_kind = J1_TOOL_REPLY, .into = J1_FRONT, .into_kind = J1_REPLY, .entry = &call_reply_entry},
    {.from = J1_ALPHA, .from_kind = J1_TOOL_DECLARE_ROW, .into = J1_FRONT, .into_kind = J1_DECLARE_ROW,
     .entry = &declare_row_entry},
    {.from = J1_BETA, .from_kind = J1_TOOL_DECLARE_ROW, .into = J1_FRONT, .into_kind = J1_DECLARE_ROW,
     .entry = &declare_row_entry},
};

const ev_application j1_application = {.name = "hostsimj1", .systems = j1_systems, .system_count = J1_SYSTEMS,
                                       .routes = j1_routes, .route_count = J1_ROUTES};

const root_binding j1_bindings[J1_BINDINGS] = {
    {.system = J1_FRONT, .kind = J1_SEND, .driver = ROOT_DRIVER_SOCKET},
    {.system = J1_FRONT, .kind = J1_RECEIVED, .driver = ROOT_DRIVER_SOCKET},
    {.system = J1_FRONT, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_SOCKET},
    {.system = J1_FRONT, .kind = J1_LINE, .driver = ROOT_DRIVER_CONSOLE},
    {.system = J1_FRONT, .kind = J1_OUTCALL_REQUEST, .reply = J1_ANSWERED, .driver = ROOT_DRIVER_HTTPS},
    {.system = J1_FRONT, .kind = J1_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = J1_ALPHA, .kind = J1_TOOL_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = J1_BETA, .kind = J1_TOOL_TICK, .driver = ROOT_DRIVER_CLOCK},
};
