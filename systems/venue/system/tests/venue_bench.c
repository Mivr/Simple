#include <string.h>

#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/venue/foreign/venue_foreign.h"
#include "systems/venue/system/tests/venue_bench.h"
#include "systems/venue/system/venue_system.h"

static void describe_routes(venue_bench *bench) {
    bench->routes[0] = (ev_route){.from = VENUE_BENCH_FRONT, .from_kind = MCP_CALL_REQUEST_1,
                                  .into = VENUE_BENCH_VENUE, .into_kind = VENUE_FOREIGN_CALL_REQUEST_1,
                                  .entry = &call_request_1_entry};
    bench->routes[1] = (ev_route){.from = VENUE_BENCH_FRONT, .from_kind = MCP_ENDPOINTS_VERDICT,
                                  .into = VENUE_BENCH_VENUE, .into_kind = VENUE_FOREIGN_ENDPOINTS_VERDICT,
                                  .entry = &endpoints_verdict_entry};
    bench->routes[2] = (ev_route){.from = VENUE_BENCH_MONEY, .from_kind = MONEY_SALES_NIGHT_FIGURES,
                                  .into = VENUE_BENCH_VENUE, .into_kind = VENUE_FOREIGN_MONEY_SALES_NIGHT_FIGURES,
                                  .entry = &money_sales_night_figures_entry};
    bench->routes[3] = (ev_route){.from = VENUE_BENCH_MONEY, .from_kind = BOOKS_FISCAL_DEVICE_SET,
                                  .into = VENUE_BENCH_VENUE, .into_kind = VENUE_FOREIGN_BOOKS_FISCAL_DEVICE_SET,
                                  .entry = &books_fiscal_device_set_entry};
    bench->routes[4] = (ev_route){.from = VENUE_BENCH_FRONT, .from_kind = NOTIFY_OPENED,
                                  .into = VENUE_BENCH_VENUE, .into_kind = VENUE_FOREIGN_NOTIFY_OPENED,
                                  .entry = &notify_opened_entry};
    bench->routes[5] = (ev_route){.from = VENUE_BENCH_FRONT, .from_kind = NOTIFY_REJECTED,
                                  .into = VENUE_BENCH_VENUE, .into_kind = VENUE_FOREIGN_NOTIFY_REJECTED,
                                  .entry = &notify_rejected_entry};
    bench->routes[6] = (ev_route){.from = VENUE_BENCH_VENUE, .from_kind = VENUE_FOREIGN_NOTIFY_RAISE,
                                  .into = VENUE_BENCH_FRONT, .into_kind = NOTIFY_RAISE,
                                  .entry = &notify_raise_entry};
}

void venue_bench_describe(venue_bench *bench) {
    memset(bench, 0, sizeof *bench);
    bench->front_subsystems[0] = (ev_subsystem){.name = "mcp", .catalog = &mcp_catalog};
    bench->front_subsystems[1] = (ev_subsystem){.name = "notify", .catalog = &notify_catalog};
    bench->front = (ev_system){.name = "front", .subsystems = bench->front_subsystems, .subsystem_count = 2,
                               .step_bytes = 1024};
    bench->money_subsystems[0] = (ev_subsystem){.name = "money", .catalog = &money_catalog};
    bench->money_subsystems[1] = (ev_subsystem){.name = "books", .catalog = &books_catalog};
    bench->money = (ev_system){.name = "money", .subsystems = bench->money_subsystems, .subsystem_count = 2,
                               .step_bytes = 1024};
    describe_routes(bench);
    bench->systems[0] = &venue_system;
    bench->systems[1] = &bench->front;
    bench->systems[2] = &bench->money;
    bench->alone = (ev_application){.name = "alone", .systems = bench->systems, .system_count = 1};
    bench->pair = (ev_application){.name = "pair", .systems = bench->systems, .system_count = 3,
                                   .routes = bench->routes, .route_count = VENUE_BENCH_ROUTES};
}

evplan_rc venue_bench_build(venue_bench *bench, const ev_application *application, evwire_mode mode) {
    evplan_args args = {.application = application, .mode = mode,
                        .tables = {.kinds = bench->kinds, .kind_cap = VENUE_BENCH_KINDS, .refs = bench->refs,
                                   .ref_cap = VENUE_BENCH_REFS, .instances = bench->instances,
                                   .instance_cap = VENUE_BENCH_INSTANCES}};
    return evplan_build(&bench->plan, &args, &bench->report);
}

const evplan_instance *venue_bench_find(const venue_bench *bench, uint16_t subsystem, const char *module) {
    uint16_t count = evplan_instance_count(&bench->plan, VENUE_BENCH_VENUE);
    for (uint16_t number = 0; number < count; number++) {
        const evplan_instance *instance = evplan_instance_at(&bench->plan, VENUE_BENCH_VENUE, number);
        if (instance == NULL || instance->subsystem != subsystem) continue;
        if (strcmp(instance->module->name, module) == 0) return instance;
    }
    return NULL;
}
