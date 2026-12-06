#include <string.h>

#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/outside/system/outside_system.h"
#include "systems/outside/system/tests/outside_bench.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"

enum { STAND_IN_STEP_BYTES = 1048576 };

typedef struct standin_row {
    uint16_t system;
    const char *module;
    const char *subsystem;
    const ev_catalog *catalog;
} standin_row;

static const standin_row standin_rows[OUTSIDE_BENCH_STANDINS] = {
    {OUTSIDE_BENCH_VENUE, "calendar.source", "calendar", &calendar_catalog},
    {OUTSIDE_BENCH_VENUE, "reservations.source", "reservations", &reservations_catalog},
    {OUTSIDE_BENCH_MONEY, "money.source", "money", &money_catalog},
    {OUTSIDE_BENCH_MONEY, "pos.source", "pos", &pos_catalog},
    {OUTSIDE_BENCH_MONEY, "bank.source", "bank", &bank_catalog},
    {OUTSIDE_BENCH_FRONT, "mcp.source", "mcp", &mcp_catalog},
    {OUTSIDE_BENCH_FRONT, "notify.source", "notify", &notify_catalog},
};

static void handle_nothing(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static outside_bench_standin *standin_of(outside_bench *bench, uint16_t system, uint16_t kind) {
    for (uint16_t index = 0; index < OUTSIDE_BENCH_STANDINS; index++) {
        if (standin_rows[index].system == system && standin_rows[index].catalog->scope == kind / EV_SCOPE_KINDS) {
            return &bench->standins[index];
        }
    }
    return NULL;
}

static void add_emit(outside_bench_standin *standin, const ev_route *route) {
    standin->emits[standin->emit_count++] = (ev_emit){.kind = route->from_kind, .most = 1, .entry = route->entry};
}

static void add_handler(outside_bench_standin *standin, const ev_route *route) {
    standin->handlers[standin->handler_count++] = (ev_handler){
        .kind = route->into_kind, .least = route->entry->fixed_bytes, .entry = route->entry, .handle = handle_nothing};
}

static void place_routes(outside_bench *bench) {
    for (uint16_t index = 0; index < OUTSIDE_BENCH_ROUTES; index++) {
        const ev_route *route = &outside_bench_routes[index];
        if (route->from != OUTSIDE_BENCH_OUTSIDE) add_emit(standin_of(bench, route->from, route->from_kind), route);
        if (route->into != OUTSIDE_BENCH_OUTSIDE) add_handler(standin_of(bench, route->into, route->into_kind), route);
    }
}

static void describe_standin(outside_bench *bench, uint16_t index) {
    outside_bench_standin *standin = &bench->standins[index];
    standin->handlers[standin->handler_count++] = (ev_handler){
        .kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = handle_nothing,
        .emits = standin->emits, .emit_count = standin->emit_count};
    standin->module = (ev_module){.name = standin_rows[index].module, .handlers = standin->handlers,
                                  .handler_count = standin->handler_count};
    standin->instance = (ev_instance){.module = &standin->module};
    bench->subsystems[index] = (ev_subsystem){.name = standin_rows[index].subsystem, .catalog = standin_rows[index].catalog,
                                              .instances = &standin->instance, .instance_count = 1};
}

static ev_system standin_system(const char *name, const ev_subsystem *subsystems, uint16_t count) {
    return (ev_system){.name = name, .subsystems = subsystems, .subsystem_count = count, .step_bytes = STAND_IN_STEP_BYTES};
}

void outside_bench_describe(outside_bench *bench) {
    memset(bench, 0, sizeof *bench);
    place_routes(bench);
    for (uint16_t index = 0; index < OUTSIDE_BENCH_STANDINS; index++) describe_standin(bench, index);
    bench->venue = standin_system("venue", &bench->subsystems[0], 2);
    bench->money = standin_system("money", &bench->subsystems[2], 3);
    bench->front = standin_system("front", &bench->subsystems[5], 2);
    bench->systems[OUTSIDE_BENCH_VENUE] = &bench->venue;
    bench->systems[OUTSIDE_BENCH_MONEY] = &bench->money;
    bench->systems[OUTSIDE_BENCH_OUTSIDE] = &outside_system;
    bench->systems[OUTSIDE_BENCH_FRONT] = &bench->front;
    bench->application = (ev_application){.name = "bench", .systems = bench->systems, .system_count = OUTSIDE_BENCH_SYSTEMS,
                                           .routes = outside_bench_routes, .route_count = OUTSIDE_BENCH_ROUTES};
}

evplan_rc outside_bench_build(outside_bench *bench, evwire_mode mode) {
    evplan_args args = {.application = &bench->application, .mode = mode,
                        .tables = {.kinds = bench->kinds, .kind_cap = OUTSIDE_BENCH_KINDS, .refs = bench->refs,
                                   .ref_cap = OUTSIDE_BENCH_REFS, .instances = bench->instances,
                                   .instance_cap = OUTSIDE_BENCH_INSTANCES}};
    return evplan_build(&bench->plan, &args, &bench->report);
}

const evplan_instance *outside_bench_find(const outside_bench *bench, uint16_t subsystem, const char *module) {
    uint16_t count = evplan_instance_count(&bench->plan, OUTSIDE_BENCH_OUTSIDE);
    for (uint16_t number = 0; number < count; number++) {
        const evplan_instance *instance = evplan_instance_at(&bench->plan, OUTSIDE_BENCH_OUTSIDE, number);
        if (instance == NULL || instance->subsystem != subsystem) continue;
        if (strcmp(instance->module->name, module) == 0) return instance;
    }
    return NULL;
}
