#include "apps/demo/app/demo_app.h"

#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"
#include "systems/demo_front/system/front_system.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign.h"
#include "systems/demo_kiosk/system/kiosk_system.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/foreign/tally_foreign.h"
#include "systems/demo_tally/system/tally_system.h"

static const ev_system *const demo_served_systems[] = {&kiosk_system, &tally_served_system, &demo_front_system};

static const ev_route demo_served_routes[DEMO_SERVED_ROUTES] = {
    {.from = DEMO_SERVED_KIOSK, .from_kind = KIOSK_FOREIGN_COUNTS_ADD, .into = DEMO_SERVED_TALLY,
     .into_kind = COUNTS_ADD, .entry = &counts_add_entry},
    {.from = DEMO_SERVED_TALLY, .from_kind = COUNTS_ADDED, .into = DEMO_SERVED_KIOSK,
     .into_kind = KIOSK_FOREIGN_COUNTS_ADDED, .entry = &counts_added_entry},
    {.from = DEMO_SERVED_TALLY, .from_kind = COUNTS_REFUSED, .into = DEMO_SERVED_KIOSK,
     .into_kind = KIOSK_FOREIGN_COUNTS_REFUSED, .entry = &counts_refused_entry},
    {.from = DEMO_SERVED_TALLY, .from_kind = COUNTS_ROLL_PRESENT, .into = DEMO_SERVED_KIOSK,
     .into_kind = DESK_ROLL_PRESENT, .entry = &roll_present_entry},
    {.from = DEMO_SERVED_FRONT, .from_kind = MCP_CALL_REQUEST_2, .into = DEMO_SERVED_TALLY,
     .into_kind = TALLY_FOREIGN_CALL_REQUEST_2, .entry = &call_request_2_entry},
    {.from = DEMO_SERVED_FRONT, .from_kind = MCP_ENDPOINTS_VERDICT, .into = DEMO_SERVED_TALLY,
     .into_kind = TALLY_FOREIGN_ENDPOINTS_VERDICT, .entry = &endpoints_verdict_entry},
    {.from = DEMO_SERVED_FRONT, .from_kind = MCP_CALLER_ASK, .into = DEMO_SERVED_TALLY,
     .into_kind = COUNTS_CALLER_ASK, .entry = &caller_ask_entry},
    {.from = DEMO_SERVED_TALLY, .from_kind = COUNTS_CALL_REPLY, .into = DEMO_SERVED_FRONT,
     .into_kind = MCP_CALL_REPLY, .entry = &call_reply_entry},
    {.from = DEMO_SERVED_TALLY, .from_kind = COUNTS_DECLARE_ROW, .into = DEMO_SERVED_FRONT,
     .into_kind = MCP_DECLARE_ROW, .entry = &declare_row_entry},
    {.from = DEMO_SERVED_TALLY, .from_kind = COUNTS_CALLER_KNOWN, .into = DEMO_SERVED_FRONT,
     .into_kind = MCP_CALLER_KNOWN, .entry = &caller_known_entry},
    {.from = DEMO_SERVED_TALLY, .from_kind = COUNTS_CALLER_REFUSED, .into = DEMO_SERVED_FRONT,
     .into_kind = MCP_CALLER_REFUSED, .entry = &caller_refused_entry},
};

const ev_application demo_served_application = {
    .name = "demo",
    .systems = demo_served_systems,
    .system_count = sizeof demo_served_systems / sizeof demo_served_systems[0],
    .routes = demo_served_routes,
    .route_count = DEMO_SERVED_ROUTES,
};

const root_binding demo_served_bindings[DEMO_SERVED_BINDINGS] = {
    {.system = DEMO_SERVED_FRONT, .kind = MCP_HTTP_SEND, .driver = ROOT_DRIVER_SOCKET},
    {.system = DEMO_SERVED_FRONT, .kind = MCP_HTTP_RECEIVED, .driver = ROOT_DRIVER_SOCKET},
    {.system = DEMO_SERVED_FRONT, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_SOCKET},
    {.system = DEMO_SERVED_FRONT, .kind = MCP_IO_LINE, .driver = ROOT_DRIVER_CONSOLE},
    {.system = DEMO_SERVED_FRONT, .kind = MCP_OUTCALL_REQUEST, .reply = MCP_OUTCALL_ANSWERED,
     .driver = ROOT_DRIVER_HTTPS},
    {.system = DEMO_SERVED_FRONT, .kind = MCP_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = DEMO_SERVED_TALLY, .kind = COUNTS_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = DEMO_SERVED_KIOSK, .kind = DESK_ANSWER, .driver = ROOT_DRIVER_DROP},
    {.system = DEMO_SERVED_FRONT, .kind = MCP_HTTP_REFUSED, .driver = ROOT_DRIVER_SOCKET},
    {.system = DEMO_SERVED_FRONT, .kind = MCP_CLOCK_WAKE, .driver = ROOT_DRIVER_CLOCK},
    {.system = DEMO_SERVED_TALLY, .kind = COUNTS_CLOCK_WAKE, .driver = ROOT_DRIVER_CLOCK},
    {.system = DEMO_SERVED_FRONT, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_CLOCK},
    {.system = DEMO_SERVED_TALLY, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_CLOCK},
};
