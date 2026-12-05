#include "apps/club/app/club_app.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "systems/front/foreign/front_foreign.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/front/system/front_system.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/foreign/venue_foreign.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/system/venue_system.h"

static const ev_system *const club_systems[] = {&venue_system, &club_money_placeholder, &club_outside_placeholder,
                                              &front_system};

static const ev_route club_routes[CLUB_ROUTES] = {
    {.from = CLUB_FRONT, .from_kind = MCP_CALL_REQUEST_1, .into = CLUB_VENUE, .into_kind = VENUE_FOREIGN_CALL_REQUEST_1,
     .entry = &call_request_1_entry},
    {.from = CLUB_FRONT, .from_kind = MCP_ENDPOINTS_VERDICT, .into = CLUB_VENUE,
     .into_kind = VENUE_FOREIGN_ENDPOINTS_VERDICT, .entry = &endpoints_verdict_entry},
    {.from = CLUB_FRONT, .from_kind = MCP_CALLER_ASK, .into = CLUB_VENUE, .into_kind = PEOPLE_CALLER_ASK,
     .entry = &caller_ask_entry},
    {.from = CLUB_VENUE, .from_kind = PEOPLE_CALL_REPLY, .into = CLUB_FRONT, .into_kind = MCP_CALL_REPLY,
     .entry = &call_reply_entry},
    {.from = CLUB_VENUE, .from_kind = RESERVATIONS_CALL_REPLY, .into = CLUB_FRONT, .into_kind = MCP_CALL_REPLY,
     .entry = &call_reply_entry},
    {.from = CLUB_VENUE, .from_kind = PEOPLE_DECLARE_ROW, .into = CLUB_FRONT, .into_kind = MCP_DECLARE_ROW,
     .entry = &declare_row_entry},
    {.from = CLUB_VENUE, .from_kind = RESERVATIONS_DECLARE_ROW, .into = CLUB_FRONT, .into_kind = MCP_DECLARE_ROW,
     .entry = &declare_row_entry},
    {.from = CLUB_VENUE, .from_kind = PEOPLE_CALLER_KNOWN, .into = CLUB_FRONT, .into_kind = MCP_CALLER_KNOWN,
     .entry = &caller_known_entry},
    {.from = CLUB_VENUE, .from_kind = PEOPLE_CALLER_GONE, .into = CLUB_FRONT, .into_kind = MCP_CALLER_GONE,
     .entry = &caller_gone_entry},
    {.from = CLUB_VENUE, .from_kind = PEOPLE_CALLER_REFUSED, .into = CLUB_FRONT, .into_kind = MCP_CALLER_REFUSED,
     .entry = &caller_refused_entry},
    {.from = CLUB_VENUE, .from_kind = CALENDAR_CALL_REPLY, .into = CLUB_FRONT, .into_kind = MCP_CALL_REPLY,
     .entry = &call_reply_entry},
    {.from = CLUB_VENUE, .from_kind = STAFF_CALL_REPLY, .into = CLUB_FRONT, .into_kind = MCP_CALL_REPLY,
     .entry = &call_reply_entry},
    {.from = CLUB_VENUE, .from_kind = FEEDBACK_CALL_REPLY, .into = CLUB_FRONT, .into_kind = MCP_CALL_REPLY,
     .entry = &call_reply_entry},
    {.from = CLUB_VENUE, .from_kind = CALENDAR_DECLARE_ROW, .into = CLUB_FRONT, .into_kind = MCP_DECLARE_ROW,
     .entry = &declare_row_entry},
    {.from = CLUB_VENUE, .from_kind = STAFF_DECLARE_ROW, .into = CLUB_FRONT, .into_kind = MCP_DECLARE_ROW,
     .entry = &declare_row_entry},
    {.from = CLUB_VENUE, .from_kind = FEEDBACK_DECLARE_ROW, .into = CLUB_FRONT, .into_kind = MCP_DECLARE_ROW,
     .entry = &declare_row_entry},
    {.from = CLUB_MONEY, .from_kind = MONEY_SALES_NIGHT_FIGURES, .into = CLUB_VENUE,
     .into_kind = VENUE_FOREIGN_MONEY_SALES_NIGHT_FIGURES, .entry = &money_sales_night_figures_entry},
    {.from = CLUB_MONEY, .from_kind = BOOKS_FISCAL_DEVICE_SET, .into = CLUB_VENUE,
     .into_kind = VENUE_FOREIGN_BOOKS_FISCAL_DEVICE_SET, .entry = &books_fiscal_device_set_entry},
    {.from = CLUB_FRONT, .from_kind = NOTIFY_OPENED, .into = CLUB_VENUE, .into_kind = VENUE_FOREIGN_NOTIFY_OPENED,
     .entry = &notify_opened_entry},
    {.from = CLUB_FRONT, .from_kind = NOTIFY_REJECTED, .into = CLUB_VENUE, .into_kind = VENUE_FOREIGN_NOTIFY_REJECTED,
     .entry = &notify_rejected_entry},
    {.from = CLUB_VENUE, .from_kind = VENUE_FOREIGN_NOTIFY_RAISE, .into = CLUB_FRONT, .into_kind = NOTIFY_RAISE,
     .entry = &notify_raise_entry},
    {.from = CLUB_VENUE, .from_kind = PEOPLE_ADDED, .into = CLUB_FRONT, .into_kind = FRONT_FOREIGN_PEOPLE_ADDED,
     .entry = &people_added_entry},
    {.from = CLUB_VENUE, .from_kind = PEOPLE_NAMED, .into = CLUB_FRONT, .into_kind = FRONT_FOREIGN_PEOPLE_NAMED,
     .entry = &people_named_entry},
    {.from = CLUB_VENUE, .from_kind = PEOPLE_EMAIL_SET, .into = CLUB_FRONT, .into_kind = FRONT_FOREIGN_PEOPLE_EMAIL_SET,
     .entry = &people_email_set_entry},
    {.from = CLUB_VENUE, .from_kind = PEOPLE_REMOVED, .into = CLUB_FRONT, .into_kind = FRONT_FOREIGN_PEOPLE_REMOVED,
     .entry = &people_removed_entry},
};

const ev_application club_application = {
    .name = "club",
    .systems = club_systems,
    .system_count = sizeof club_systems / sizeof club_systems[0],
    .routes = club_routes,
    .route_count = CLUB_ROUTES,
};

const root_binding club_bindings[CLUB_BINDINGS] = {
    {.system = CLUB_FRONT, .kind = MCP_HTTP_SEND, .driver = ROOT_DRIVER_SOCKET},
    {.system = CLUB_FRONT, .kind = MCP_HTTP_RECEIVED, .driver = ROOT_DRIVER_SOCKET},
    {.system = CLUB_FRONT, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_SOCKET},
    {.system = CLUB_FRONT, .kind = MCP_HTTP_REFUSED, .driver = ROOT_DRIVER_SOCKET},
    {.system = CLUB_FRONT, .kind = MCP_IO_LINE, .driver = ROOT_DRIVER_CONSOLE},
    {.system = CLUB_FRONT, .kind = MCP_OUTCALL_REQUEST, .reply = MCP_OUTCALL_ANSWERED, .driver = ROOT_DRIVER_HTTPS},
    {.system = CLUB_FRONT, .kind = MCP_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = CLUB_VENUE, .kind = CALENDAR_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = CLUB_VENUE, .kind = PEOPLE_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = CLUB_VENUE, .kind = RESERVATIONS_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = CLUB_VENUE, .kind = STAFF_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = CLUB_VENUE, .kind = FEEDBACK_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
};
