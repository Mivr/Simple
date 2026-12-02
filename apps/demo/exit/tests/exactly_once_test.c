#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"

static void t_cross_system_delivery_is_exactly_once(ctest_t *test) {
    exit_link_check links;
    evreplay_report report;
    uint32_t count;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    evhost_close(&exit_host);
    count = exit_walk();
    exit_check_links(count, &demo_application, &links);
    CHECK(test, links.routed > EXIT_ASKS);
    CHECK_EQ_U64(test, links.received, links.routed);
    CHECK_EQ_U64(test, links.mismatched, 0);
    CHECK_EQ_U64(test, links.pending, 0);
    CHECK_EQ_U64(test, links.route_counts_off, 0);
    CHECK_EQ_I64(test, exit_replay(&demo_application, false, &report), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.pending, 0);
    CHECK_EQ_U64(test, report.unrouted, 0);
}

static uint32_t received_in(uint32_t count, uint16_t system, uint32_t nth) {
    for (uint32_t index = 0; index < count; index++) {
        if (exit_records[index].type != RAWFILE_RECEIVED || exit_records[index].system != system) continue;
        if (nth == 0) return index;
        nth--;
    }
    return EXIT_NOT_FOUND;
}

static void t_exactly_once_check_repeated_delivery_is_caught(ctest_t *test) {
    exit_link_check links;
    uint32_t count;
    uint32_t first;
    uint32_t second;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    count = exit_walk();
    first = received_in(count, DEMO_TALLY, 0);
    second = received_in(count, DEMO_TALLY, 1);
    CHECK(test, first != EXIT_NOT_FOUND && second != EXIT_NOT_FOUND);
    exit_records[second].origin = exit_records[first].origin;
    exit_check_links(count, &demo_application, &links);
    CHECK(test, links.mismatched >= 1);
    exit_records[second].type = RAWFILE_OPEN;
    exit_check_links(count, &demo_application, &links);
    CHECK(test, links.pending >= 1);
    CHECK(test, links.route_counts_off >= 1);
}

CTEST_SUITE("exactly_once", {"cross_system_delivery_is_exactly_once", t_cross_system_delivery_is_exactly_once},
            {"exactly_once_check_repeated_delivery_is_caught", t_exactly_once_check_repeated_delivery_is_caught})
