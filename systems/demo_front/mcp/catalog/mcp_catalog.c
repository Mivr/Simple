#include "systems/demo_front/mcp/catalog/mcp_catalog.h"

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/mcpserve/catalog/mcpserve_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"

static const ev_entry *const mcp_entries[] = {
    &clock_tick_entry, &io_line_entry, &io_blob_part_entry,
    &io_blob_close_entry, &io_blob_stored_entry, &http_received_entry,
    &http_refused_entry, &http_closed_entry, &http_send_entry,
    &call_request_1_entry, &call_request_2_entry, &call_request_3_entry,
    &call_request_4_entry, &call_request_5_entry, &call_request_6_entry,
    &call_request_7_entry, &call_request_8_entry, &call_request_9_entry,
    &call_request_10_entry, &call_request_11_entry, &call_request_12_entry,
    &call_request_13_entry, &call_request_14_entry, &call_request_15_entry,
    &call_request_16_entry, &call_asked_entry, &call_reply_entry,
    &declare_row_entry, &endpoints_verdict_entry, &caller_ask_entry,
    &caller_known_entry, &caller_gone_entry, &caller_refused_entry,
    &mcpserve_pending_entry, &mcpserve_resumed_entry, &signin_issuer_entry,
    &signin_keys_wanted_entry, &signin_fetch_now_entry, &signin_fetch_status_entry,
    &signin_keys_fetched_entry,
    &outcall_want_entry, &outcall_go_entry, &outcall_result_entry,
    &outcall_done_entry, &outcall_request_entry, &outcall_answered_entry, &clock_wake_entry,
    &signin_hold_entry};

static const ev_catalog *const mcp_libraries[] = {
    &clock_library, &io_library, &http_library, &call_library,
    &declare_library, &endpoints_library, &caller_library, &mcpserve_library,
    &signin_library, &outcall_library};

const ev_catalog demo_mcp_catalog = {
    .name = "demo_front.mcp",
    .scope = MCP_SCOPE,
    .entries = mcp_entries,
    .entry_count = sizeof mcp_entries / sizeof mcp_entries[0],
    .libraries = mcp_libraries,
    .library_count = sizeof mcp_libraries / sizeof mcp_libraries[0],
};
