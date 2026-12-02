#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"
#include "apps/demo/exit/variant/variant.h"

static exit_states hosted;
static exit_states replayed;

static void t_removed_route_still_replays(ctest_t *test) {
    evreplay_report report;
    uint32_t count;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    CHECK(test, exit_host_states(&exit_host, &hosted));
    evhost_close(&exit_host);
    count = exit_walk();
    CHECK_EQ_I64(test, exit_replay(&variant_without_roll_route_consumed_application, false, &report), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.unrouted, exit_count_kind(count, DEMO_KIOSK, DESK_ROLL_PRESENT) - 1u);
    CHECK(test, report.unrouted > 0);
    CHECK(test, exit_replay_states(exit_replayed(), &replayed));
    CHECK_EQ_U64(test, exit_states_differ(&hosted, &replayed), 0);
}

static void t_removed_route_variant_as_stated_fails_the_wiring_check(ctest_t *test) {
    evreplay_report report;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    evhost_close(&exit_host);
    CHECK_EQ_I64(test, exit_replay(&variant_without_roll_route_application, false, &report), EVREPLAY_WIRING);
    CHECK_EQ_I64(test, report.wiring.finding, EVWIRE_NO_SUBSCRIBER);
    CHECK_EQ_U64(test, report.wiring.system, DEMO_TALLY);
}

CTEST_SUITE("removed_route", {"removed_route_still_replays", t_removed_route_still_replays},
            {"removed_route_variant_as_stated_fails_the_wiring_check",
             t_removed_route_variant_as_stated_fails_the_wiring_check})
