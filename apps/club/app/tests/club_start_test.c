#include <stdbool.h>
#include <stddef.h>

#include "apps/club/app/club_app.h"
#include "ctest/ctest.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/simfs/simfs.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"

static hostsim sim;
static simfs_t disk;
static _Alignas(16) unsigned char disk_store[96u * 1024u * 1024u];

static const root_config start_config = {
    .host = &club_host,
    .program = "clubd",
    .bindings = club_bindings,
    .check = club_check,
    .check_context = NULL,
    .binding_count = CLUB_BINDINGS,
    .front = CLUB_FRONT,
    .issuer_kind = MCP_SIGNIN_ISSUER,
    .keys_selector = "signin.keys",
    .endpoints_selector = "endpoints.table",
};

static bool serving(void) {
    hostsim_config given = {.root = &start_config};
    if (!simfs_init(&disk, disk_store, sizeof disk_store, 8, 88u * 1024u * 1024u)) return false;
    given.data = simfs_port(&disk);
    return hostsim_init(&sim, &given) && hostsim_serve_keys(&sim) == 1 && hostsim_start(&sim) == HOSTSIM_RUNNING &&
           hostsim_quiesce(&sim) == HOSTSIM_RUNNING;
}

static void t_the_club_host_starts_and_stops_in_simulation(ctest_t *test) {
    CHECK(test, serving());
    CHECK_EQ_U64(test, hostsim_stop(&sim), ROOT_EXIT_OK);
}

static void t_the_file_of_a_club_start_replays_the_same(ctest_t *test) {
    evreplay_report report = {0};
    CHECK(test, serving());
    CHECK_EQ_U64(test, hostsim_stop(&sim), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, hostsim_replay(&sim, &report), EVREPLAY_SAME);
}

CTEST_SUITE("club_start",
            {"the_club_host_starts_and_stops_in_simulation", t_the_club_host_starts_and_stops_in_simulation},
            {"the_file_of_a_club_start_replays_the_same", t_the_file_of_a_club_start_replays_the_same})
