#include <stdbool.h>
#include <string.h>

#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/money/foreign/money_foreign.h"
#include "systems/money/system/money_system.h"
#include "systems/money/system/tests/money_bench.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/foreign/venue_foreign.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/staff/catalog/staff_catalog.h"

enum { STAND_IN_STEP_BYTES = 1048576 };

typedef struct standin_row {
    uint16_t system;
    const char *module;
    const char *subsystem;
    const ev_catalog *catalog;
} standin_row;

static const standin_row standin_rows[MONEY_BENCH_STANDINS] = {
    {MONEY_BENCH_VENUE, "calendar.source", "calendar", &calendar_catalog},
    {MONEY_BENCH_VENUE, "people.source", "people", &people_catalog},
    {MONEY_BENCH_VENUE, "reservations.source", "reservations", &reservations_catalog},
    {MONEY_BENCH_VENUE, "staff.source", "staff", &staff_catalog},
    {MONEY_BENCH_OUTSIDE, "icash.source", "icash", &icash_catalog},
    {MONEY_BENCH_OUTSIDE, "d1.source", "d1", &d1_catalog},
    {MONEY_BENCH_FRONT, "mcp.source", "mcp", &mcp_catalog},
    {MONEY_BENCH_FRONT, "notify.source", "notify", &notify_catalog},
};

static void handle_nothing(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static money_bench_standin *standin_of(money_bench *bench, uint16_t system, uint16_t kind) {
    for (uint16_t index = 0; index < MONEY_BENCH_STANDINS; index++) {
        if (standin_rows[index].system == system && standin_rows[index].catalog->scope == kind / EV_SCOPE_KINDS) {
            return &bench->standins[index];
        }
    }
    return NULL;
}

static money_bench_standin *first_standin(money_bench *bench, uint16_t system) {
    for (uint16_t index = 0; index < MONEY_BENCH_STANDINS; index++) {
        if (standin_rows[index].system == system) return &bench->standins[index];
    }
    return NULL;
}

static money_bench_standin *foreign_emitter(money_bench *bench, uint16_t system) {
    for (uint16_t index = 0; index < MONEY_BENCH_STANDINS; index++) {
        if (standin_rows[index].system == system && bench->standins[index].emit_count < EV_MAX_EMITS) {
            return &bench->standins[index];
        }
    }
    return NULL;
}

static money_bench_standin *emitter_of(money_bench *bench, const ev_route *route) {
    if (route->from_kind / EV_SCOPE_KINDS == EV_SCOPE_FOREIGN) return foreign_emitter(bench, route->from);
    return standin_of(bench, route->from, route->from_kind);
}

static money_bench_standin *handler_of(money_bench *bench, const ev_route *route) {
    if (route->into_kind / EV_SCOPE_KINDS == EV_SCOPE_FOREIGN) return first_standin(bench, route->into);
    return standin_of(bench, route->into, route->into_kind);
}

static bool has_handler(const money_bench_standin *standin, uint16_t kind) {
    for (uint16_t index = 0; index < standin->handler_count; index++) {
        if (standin->handlers[index].kind == kind) return true;
    }
    return false;
}

static void add_emit(money_bench_standin *standin, const ev_route *route) {
    standin->emits[standin->emit_count++] = (ev_emit){.kind = route->from_kind, .most = 1, .entry = route->entry};
}

static void add_handler(money_bench_standin *standin, const ev_route *route) {
    if (has_handler(standin, route->into_kind)) return;
    standin->handlers[standin->handler_count++] = (ev_handler){
        .kind = route->into_kind, .least = route->entry->fixed_bytes, .entry = route->entry, .handle = handle_nothing};
}

static void place_routes(money_bench *bench) {
    for (uint16_t index = 0; index < MONEY_BENCH_ROUTES; index++) {
        const ev_route *route = &money_bench_routes[index];
        if (route->from != MONEY_BENCH_MONEY) add_emit(emitter_of(bench, route), route);
        if (route->into != MONEY_BENCH_MONEY) add_handler(handler_of(bench, route), route);
    }
}

static void describe_standin(money_bench *bench, uint16_t index) {
    money_bench_standin *standin = &bench->standins[index];
    standin->handlers[standin->handler_count++] = (ev_handler){
        .kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = handle_nothing,
        .emits = standin->emits, .emit_count = standin->emit_count};
    standin->module = (ev_module){.name = standin_rows[index].module, .handlers = standin->handlers,
                                  .handler_count = standin->handler_count};
    standin->instance = (ev_instance){.module = &standin->module};
    bench->subsystems[index] = (ev_subsystem){.name = standin_rows[index].subsystem, .catalog = standin_rows[index].catalog,
                                              .instances = &standin->instance, .instance_count = 1};
}

static ev_system standin_system(const char *name, const ev_subsystem *subsystems, uint16_t count, const ev_catalog *foreign) {
    return (ev_system){.name = name, .subsystems = subsystems, .subsystem_count = count, .foreign = foreign,
                       .step_bytes = STAND_IN_STEP_BYTES};
}

void money_bench_describe(money_bench *bench) {
    memset(bench, 0, sizeof *bench);
    place_routes(bench);
    for (uint16_t index = 0; index < MONEY_BENCH_STANDINS; index++) describe_standin(bench, index);
    bench->venue = standin_system("venue", &bench->subsystems[0], 4, &venue_foreign);
    bench->outside = standin_system("outside", &bench->subsystems[4], 2, &outside_foreign);
    bench->front = standin_system("front", &bench->subsystems[6], 2, NULL);
    bench->systems[MONEY_BENCH_VENUE] = &bench->venue;
    bench->systems[MONEY_BENCH_MONEY] = &money_system;
    bench->systems[MONEY_BENCH_OUTSIDE] = &bench->outside;
    bench->systems[MONEY_BENCH_FRONT] = &bench->front;
    bench->application = (ev_application){.name = "bench", .systems = bench->systems, .system_count = MONEY_BENCH_SYSTEMS,
                                           .routes = money_bench_routes, .route_count = MONEY_BENCH_ROUTES};
}

evplan_rc money_bench_build(money_bench *bench, evwire_mode mode) {
    evplan_args args = {.application = &bench->application, .mode = mode,
                        .tables = {.kinds = bench->kinds, .kind_cap = MONEY_BENCH_KINDS, .refs = bench->refs,
                                   .ref_cap = MONEY_BENCH_REFS, .instances = bench->instances,
                                   .instance_cap = MONEY_BENCH_INSTANCES}};
    return evplan_build(&bench->plan, &args, &bench->report);
}

const evplan_instance *money_bench_find(const money_bench *bench, uint16_t subsystem, const char *module) {
    uint16_t count = evplan_instance_count(&bench->plan, MONEY_BENCH_MONEY);
    for (uint16_t number = 0; number < count; number++) {
        const evplan_instance *instance = evplan_instance_at(&bench->plan, MONEY_BENCH_MONEY, number);
        if (instance == NULL || instance->subsystem != subsystem) continue;
        if (strcmp(instance->module->name, module) == 0) return instance;
    }
    return NULL;
}
