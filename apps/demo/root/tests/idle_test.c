#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/root/tests/kit.h"
#include "ctest/ctest.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

enum { FRONT_NUMBER = KIT_FRONT + 1, TALLY_NUMBER = KIT_TALLY + 1, IDLE_MS = 7230000, FETCH_KINDS = 10, IDLE_TICKS = 7 };

typedef struct idle_walk {
    uint64_t index;
    uint64_t from;
    uint32_t ticks;
    uint32_t fetched;
    uint32_t others;
} idle_walk;

static const uint16_t fetch_kinds[FETCH_KINDS] = {
    MCP_SIGNIN_FETCH_STATUS, MCP_OUTCALL_WANT,   MCP_OUTCALL_GO,        MCP_OUTCALL_REQUEST,     MCP_OUTCALL_ANSWERED,
    MCP_OUTCALL_RESULT,      MCP_OUTCALL_DONE,   MCP_SIGNIN_KEYS_FETCHED, MCP_SIGNIN_KEYS_WANTED, MCP_CLOCK_WAKE};

static bool is_tick(const kit_record *record) {
    return (record->system == FRONT_NUMBER && record->kind == MCP_CLOCK_TICK) ||
           (record->system == TALLY_NUMBER && record->kind == COUNTS_CLOCK_TICK);
}

static bool is_fetch(const kit_record *record) {
    for (uint32_t index = 0; index < FETCH_KINDS; index++) {
        if (record->system == FRONT_NUMBER && record->kind == fetch_kinds[index]) return true;
    }
    return false;
}

static bool sort(void *context, const kit_record *record) {
    idle_walk *walk = context;
    bool event = record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
    walk->index++;
    if (walk->index <= walk->from || !event) return true;
    walk->ticks += is_tick(record) ? 1u : 0u;
    walk->fetched += record->kind == MCP_SIGNIN_KEYS_FETCHED && record->system == FRONT_NUMBER ? 1u : 0u;
    walk->others += !is_tick(record) && !is_fetch(record) ? 1u : 0u;
    return true;
}

static uint64_t records_of_a_start(ctest_t *test) {
    idle_walk walk;
    memset(&walk, 0, sizeof walk);
    CHECK(test, kit_serving(&demo_root_config));
    CHECK(test, kit_stopped());
    CHECK(test, demo_root_kit_records(sort, &walk));
    CHECK_EQ_U64(test, walk.fetched, 1);
    return walk.index;
}

static void t_an_idle_server_appends_only_asked_ticks_and_hourly_fetches(ctest_t *test) {
    idle_walk walk = {.index = 0, .from = records_of_a_start(test)};
    CHECK(test, kit_serving(&demo_root_config));
    CHECK_EQ_I64(test, hostsim_run_for(&kit_sim, IDLE_MS), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, hostsim_idle_waits(&kit_sim), 0);
    CHECK(test, kit_stopped());
    CHECK(test, demo_root_kit_records(sort, &walk));
    CHECK_EQ_U64(test, walk.others, 0);
    CHECK_EQ_U64(test, walk.fetched, 2);
    CHECK_EQ_U64(test, walk.ticks, IDLE_TICKS);
}

CTEST_SUITE("idle", {"an_idle_server_appends_only_asked_ticks_and_hourly_fetches",
                     t_an_idle_server_appends_only_asked_ticks_and_hourly_fetches})
