#include <string.h>

#include "systems/demo_front/mcp/catalog/mcp_catalog.h"
#include "systems/demo_tally/foreign/tally_foreign.h"
#include "systems/demo_tally/foreign/tests/tally_foreign_bench.h"
#include "systems/demo_tally/system/tally_system.h"

static void describe_front(tally_foreign_bench *bench) {
    bench->front_subsystem = (ev_subsystem){.name = "mcp", .catalog = &demo_mcp_catalog};
    bench->front = (ev_system){.name = "demo_front", .subsystems = &bench->front_subsystem, .subsystem_count = 1,
                               .step_bytes = 1024};
}

static void describe_routes(tally_foreign_bench *bench) {
    bench->routes[0] = (ev_route){.from = TALLY_FOREIGN_BENCH_FRONT, .from_kind = MCP_CALL_REQUEST_2,
                                  .into = TALLY_FOREIGN_BENCH_TALLY, .into_kind = TALLY_FOREIGN_CALL_REQUEST_2,
                                  .entry = &call_request_2_entry};
    bench->routes[1] = (ev_route){.from = TALLY_FOREIGN_BENCH_FRONT, .from_kind = MCP_ENDPOINTS_VERDICT,
                                  .into = TALLY_FOREIGN_BENCH_TALLY, .into_kind = TALLY_FOREIGN_ENDPOINTS_VERDICT,
                                  .entry = &endpoints_verdict_entry};
}

void tally_foreign_bench_describe(tally_foreign_bench *bench) {
    memset(bench, 0, sizeof *bench);
    bench->tally = tally_system;
    bench->tally.foreign = &tally_foreign;
    describe_front(bench);
    describe_routes(bench);
    bench->systems[0] = &bench->front;
    bench->systems[1] = &bench->tally;
    bench->alone = (ev_application){.name = "alone", .systems = &bench->systems[1], .system_count = 1};
    bench->pair = (ev_application){.name = "pair", .systems = bench->systems, .system_count = 2,
                                   .routes = bench->routes, .route_count = TALLY_FOREIGN_BENCH_ROUTES};
}

evwire_finding tally_foreign_bench_check(const ev_application *application, evwire_mode mode, evwire_report *report) {
    evwire_args args = {.application = application, .mode = mode};
    return evwire_check(&args, report);
}
