#include "apps/demo/app/demo_app.h"

#include "lib/mod/roll/catalog/roll_catalog.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign.h"
#include "systems/demo_kiosk/system/kiosk_system.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/system/tally_system.h"

static const ev_system *const demo_systems[] = {&kiosk_system, &tally_system};

static const ev_route demo_routes[] = {
    {.from = DEMO_KIOSK, .from_kind = KIOSK_FOREIGN_COUNTS_ADD, .into = DEMO_TALLY, .into_kind = COUNTS_ADD,
     .entry = &counts_add_entry},
    {.from = DEMO_TALLY, .from_kind = COUNTS_ADDED, .into = DEMO_KIOSK, .into_kind = KIOSK_FOREIGN_COUNTS_ADDED,
     .entry = &counts_added_entry},
    {.from = DEMO_TALLY, .from_kind = COUNTS_REFUSED, .into = DEMO_KIOSK, .into_kind = KIOSK_FOREIGN_COUNTS_REFUSED,
     .entry = &counts_refused_entry},
    {.from = DEMO_TALLY, .from_kind = COUNTS_ROLL_PRESENT, .into = DEMO_KIOSK, .into_kind = DESK_ROLL_PRESENT,
     .entry = &roll_present_entry},
};

const ev_application demo_application = {
    .name = "demo",
    .systems = demo_systems,
    .system_count = sizeof demo_systems / sizeof demo_systems[0],
    .routes = demo_routes,
    .route_count = sizeof demo_routes / sizeof demo_routes[0],
};
