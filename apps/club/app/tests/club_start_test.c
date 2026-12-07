#include <stdbool.h>
#include <stddef.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/tests/club_disk.h"
#include "ctest/ctest.h"
#include "lib/sim/hostsim/hostsim.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"

static hostsim sim;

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
    return club_disk_ready(&given) && hostsim_init(&sim, &given) && hostsim_serve_keys(&sim) == 1 && hostsim_start(&sim) == HOSTSIM_RUNNING &&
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

static void t_the_simulated_disk_is_the_push_mark_and_the_run(ctest_t *test) {
    hostsim_config given = {.root = &start_config};
    uint64_t mark = hostsim_push_mark(&start_config);
    CHECK_EQ_U64(test, club_disk_bytes(&start_config), mark + CLUB_DISK_RUN_BYTES);
    CHECK(test, mark > HOSTSIM_DATA_BYTES);
    CHECK(test, simfs_storage_bytes(CLUB_DISK_FILES, (size_t)club_disk_bytes(&start_config)) <= CLUB_DISK_STORE_BYTES);
    CHECK(test, club_disk_ready(&given));
    CHECK(test, given.data.ops != NULL);
}

static void t_a_root_without_a_host_gets_no_disk(ctest_t *test) {
    root_config bare = start_config;
    hostsim_config given = {.root = &bare};
    bare.host = NULL;
    CHECK_EQ_U64(test, club_disk_bytes(&bare), 0);
    CHECK(test, !club_disk_ready(&given));
}

CTEST_SUITE("club_start",
            {"the_simulated_disk_is_the_push_mark_and_the_run", t_the_simulated_disk_is_the_push_mark_and_the_run},
            {"a_root_without_a_host_gets_no_disk", t_a_root_without_a_host_gets_no_disk},
            {"the_club_host_starts_and_stops_in_simulation", t_the_club_host_starts_and_stops_in_simulation},
            {"the_file_of_a_club_start_replays_the_same", t_the_file_of_a_club_start_replays_the_same})
