#include <string.h>

#include "systems/demo_front/mcp/catalog/mcp_catalog.h"
#include "systems/demo_tally/foreign/tally_foreign.h"
#include "systems/demo_tally/system/tally_system.h"
#include "systems/demo_tally/system/tests/served_bench.h"

static void describe_routes(served_bench *bench) {
    bench->routes[0] = (ev_route){.from = SERVED_BENCH_FRONT, .from_kind = MCP_CALL_REQUEST_2,
                                  .into = SERVED_BENCH_TALLY, .into_kind = TALLY_FOREIGN_CALL_REQUEST_2,
                                  .entry = &call_request_2_entry};
    bench->routes[1] = (ev_route){.from = SERVED_BENCH_FRONT, .from_kind = MCP_ENDPOINTS_VERDICT,
                                  .into = SERVED_BENCH_TALLY, .into_kind = TALLY_FOREIGN_ENDPOINTS_VERDICT,
                                  .entry = &endpoints_verdict_entry};
}

void served_bench_describe(served_bench *bench) {
    memset(bench, 0, sizeof *bench);
    bench->front_subsystem = (ev_subsystem){.name = "mcp", .catalog = &demo_mcp_catalog};
    bench->front = (ev_system){.name = "demo_front", .subsystems = &bench->front_subsystem, .subsystem_count = 1,
                               .step_bytes = 1024};
    describe_routes(bench);
    bench->systems[0] = &bench->front;
    bench->systems[1] = &tally_served_system;
    bench->alone = (ev_application){.name = "alone", .systems = &bench->systems[1], .system_count = 1};
    bench->pair = (ev_application){.name = "pair", .systems = bench->systems, .system_count = 2,
                                   .routes = bench->routes, .route_count = SERVED_BENCH_ROUTES};
}

evplan_rc tally_served_bench_build(served_bench *bench, const ev_application *application, evwire_mode mode) {
    evwire_report report;
    evplan_args args = {.application = application, .mode = mode,
                        .tables = {.kinds = bench->kinds, .kind_cap = SERVED_BENCH_KINDS, .refs = bench->refs,
                                   .ref_cap = SERVED_BENCH_REFS, .instances = bench->instances,
                                   .instance_cap = SERVED_BENCH_INSTANCES}};
    return evplan_build(&bench->plan, &args, &report);
}
