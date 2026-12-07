#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"

enum { FRONT_NUMBER = CLUB_FRONT + 1, PART = 10, LEAST_POINTS = 12 };

static const char LIST[] = "\"action\":\"list\"";

static uint32_t asked;

static bool call_until(uint64_t point) {
    if (!club_sim_fresh(club_sim_root(0))) return false;
    if (point > 0 && !club_sim_die_at(point)) return false;
    asked = club_sim_tool("people", LIST);
    if (asked == 0) return false;
    (void)hostsim_quiesce(&club_sim_host);
    return true;
}

static uint64_t clean_points(void) {
    uint64_t before;
    uint64_t points;
    if (!club_sim_fresh(club_sim_root(0))) return 0;
    before = club_sim_points();
    asked = club_sim_tool("people", LIST);
    if (asked == 0 || hostsim_quiesce(&club_sim_host) != HOSTSIM_RUNNING) return 0;
    points = club_sim_points() - before;
    if (hostsim_answer_of(&club_sim_host, asked).len == 0 || !club_sim_stopped()) return 0;
    return club_sim_walk(&club_sim_clean) ? points : 0;
}

static uint32_t check_left(ctest_t *test) {
    bool answered = hostsim_answer_of(&club_sim_host, asked).len > 0;
    CHECK(test, !hostsim_running(&club_sim_host));
    CHECK(test, club_sim_walk_left(&club_sim_walked));
    CHECK(test, !answered || walk_kit_kinds(&club_sim_walked, FRONT_NUMBER, MCP_HTTP_SEND) > 0);
    CHECK_EQ_U64(test, club_sim_crash_left(FRONT_NUMBER, MCP_OUTCALL_REQUEST), CLUB_SIM_SOUND);
    return answered ? 1u : 0u;
}

static uint32_t sweep(ctest_t *test, uint64_t first, uint64_t last) {
    uint64_t points = clean_points();
    uint32_t answered = 0;
    CHECK(test, points >= LEAST_POINTS);
    for (uint64_t point = first; point <= last && point <= points; point++) {
        CHECK(test, call_until(point));
        answered += check_left(test);
    }
    return answered;
}

static void t_a_reply_never_leaves_before_its_commit_early(ctest_t *test) {
    CHECK(test, sweep(test, 1, PART) < PART);
}

static void t_a_reply_never_leaves_before_its_commit_late(ctest_t *test) {
    CHECK(test, sweep(test, PART + 1u, UINT64_MAX) > 0);
}

CTEST_SUITE("club_crash_call",
            {"a_reply_never_leaves_before_its_commit_early", t_a_reply_never_leaves_before_its_commit_early},
            {"a_reply_never_leaves_before_its_commit_late", t_a_reply_never_leaves_before_its_commit_late})
