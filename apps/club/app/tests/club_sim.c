#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "apps/club/app/tests/club_sim.h"
#include "apps/club/venue/club_venue.h"
#include "lib/drv/clock/drvclock.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"

enum { BATCH = 16, BODY_BYTES = 1024, FIELD_BYTES = 160 };

static evhost_config chosen_host;
static root_config chosen;
static char body[BODY_BYTES];
static char fields[FIELD_BYTES];

const root_config *club_sim_root(uint16_t group_steps) {
    chosen_host = club_host;
    if (group_steps > 0) chosen_host.group_steps = group_steps;
    chosen = (root_config){.host = group_steps > 0 ? &chosen_host : &club_host,
                           .program = "clubd",
                           .bindings = club_bindings,
                           .check = club_check,
                           .check_context = NULL,
                           .binding_count = CLUB_BINDINGS,
                           .front = CLUB_FRONT,
                           .issuer_kind = MCP_SIGNIN_ISSUER,
                           .keys_selector = "signin.keys",
                           .endpoints_selector = "endpoints.table",
                           .settings = club_settings,
                           .setting_count = CLUB_SETTINGS,
                           .clock_mode = DRVCLOCK_ASKED};
    return &chosen;
}

uint32_t club_sim_tool(const char *tool, const char *arguments) {
    hostsim_request request = {.token = hostsim_token("caller01")};
    int written = snprintf(body, sizeof body,
                           "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"%s\","
                           "\"arguments\":{%s}}}",
                           tool, arguments);
    if (written <= 0 || (size_t)written >= sizeof body) return 0;
    request.body = (core_str_t){body, (size_t)written};
    return hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
}

static bool add_person(uint32_t number) {
    int written = snprintf(fields, sizeof fields,
                           "\"action\":\"add\",\"name\":\"Person %u\",\"email\":\"person%u@example.org\"",
                           (unsigned)number, (unsigned)number);
    if (written <= 0 || (size_t)written >= sizeof fields) return false;
    return club_sim_tool("people", fields) != 0;
}

static bool batch_answered(uint32_t count) {
    for (uint32_t client = 1; client <= count; client++) {
        if (!hostsim_settled(&club_sim_host, client) || hostsim_answer_of(&club_sim_host, client).len == 0) return false;
    }
    club_sim_host.client_count = 0;
    return true;
}

bool club_sim_people(uint32_t count) {
    uint32_t added = 0;
    while (added < count) {
        uint32_t batch = count - added < BATCH ? count - added : BATCH;
        for (uint32_t index = 0; index < batch; index++) {
            if (!add_person(added + index + 1u)) return false;
        }
        if (hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING || !batch_answered(batch)) return false;
        added += batch;
    }
    return true;
}


static bool crash_before(uint64_t point) {
    if (point > 0 && !club_sim_die_at(point)) return false;
    if (hostsim_start(&club_sim_host) == HOSTSIM_RUNNING) (void)hostsim_settle(&club_sim_host);
    return true;
}

bool club_sim_until(bool restart, uint64_t point) {
    hostsim_config given = {.root = club_sim_root(0)};
    if (restart) return club_sim_fresh(club_sim_root(0)) && club_sim_stopped() && crash_before(point);
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given) || hostsim_serve_keys(&club_sim_host) != 1) return false;
    return crash_before(point);
}

uint64_t club_sim_clean_points(bool restart) {
    uint64_t before = 0;
    uint64_t points;
    if (restart && (!club_sim_fresh(club_sim_root(0)) || !club_sim_stopped())) return 0;
    if (restart) before = club_sim_points();
    if (restart ? !club_sim_again() : !club_sim_until(false, 0)) return 0;
    points = club_sim_points() - before;
    if (!hostsim_running(&club_sim_host) || !club_sim_stopped()) return 0;
    return club_sim_walk(&club_sim_clean) ? points : 0;
}

club_sim_left club_sim_crash_left(uint16_t system, uint16_t effect_kind) {
    uint64_t exchanges = hostsim_exchanges(&club_sim_host);
    if (hostsim_running(&club_sim_host)) return CLUB_SIM_STILL_RUNNING;
    if (!club_sim_walk_left(&club_sim_walked)) return CLUB_SIM_UNREADABLE;
    if (!walk_kit_prefix(&club_sim_clean, &club_sim_walked)) return CLUB_SIM_NOT_A_PREFIX;
    if (walk_kit_kinds(&club_sim_walked, system, effect_kind) < exchanges) return CLUB_SIM_EFFECT_UNCOMMITTED;
    return club_sim_recovered() ? CLUB_SIM_SOUND : CLUB_SIM_NOT_RECOVERED;
}

void club_sim_groups(uint32_t bound, walk_kit_groups *groups) {
    walk_kit_rule rule = {.bound = bound, .room = CLUB_SIM_ROOM, .set_aside = {EV_KIND_STARTED, EV_KIND_STEP_REFUSED}};
    walk_kit_group_steps(&club_sim_walked, &rule, groups);
}
