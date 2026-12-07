#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/root/tests/kit.h"
#include "ctest/ctest.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

enum { TALLY_NUMBER = KIT_TALLY + 1 };

static uint32_t parallel_call(uint64_t at_ms) {
    return demo_root_kit_post(at_ms, NULL, "caller02", kit_tool_body("show", "\"counter\":64"));
}

static bool shown(uint32_t client) {
    return kit_tool_answered(client, "show", "\"counter\":64", "Counter 64 is 0.\n");
}

static void check_member(ctest_t *test) {
    const counts_members_book *book = kit_members();
    CHECK(test, book != NULL && book->count == 1 && book->members[0].person == 1);
}

static void t_a_new_caller_is_added_once_for_two_parallel_calls(ctest_t *test) {
    uint32_t first;
    uint32_t second;
    CHECK(test, kit_serving(&demo_root_config));
    first = parallel_call(hostsim_now(&kit_sim));
    second = parallel_call(hostsim_now(&kit_sim));
    CHECK(test, kit_quiet() && shown(first) && shown(second));
    check_member(test);
    CHECK(test, kit_stopped());
    CHECK_EQ_U64(test, kit_kinds_in_file(TALLY_NUMBER, COUNTS_CALLER_ASK), 1);
    CHECK_EQ_U64(test, kit_kinds_in_file(TALLY_NUMBER, COUNTS_CALLER_KNOWN), 1);
    CHECK_EQ_I64(test, hostsim_start(&kit_sim), HOSTSIM_RUNNING);
    first = parallel_call(hostsim_now(&kit_sim));
    CHECK(test, kit_quiet() && shown(first));
    check_member(test);
    CHECK(test, kit_stopped());
    CHECK_EQ_U64(test, kit_kinds_in_file(TALLY_NUMBER, COUNTS_CALLER_ASK), 1);
    CHECK_EQ_U64(test, kit_kinds_in_file(TALLY_NUMBER, COUNTS_CALLER_KNOWN), 2);
    CHECK(test, kit_replays_same());
}

CTEST_SUITE("caller", {"a_new_caller_is_added_once_for_two_parallel_calls",
                       t_a_new_caller_is_added_once_for_two_parallel_calls})
