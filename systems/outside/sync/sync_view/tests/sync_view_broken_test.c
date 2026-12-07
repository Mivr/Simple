#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/sync/sync_view/tests/sync_view_bench.h"

static view_bench_book book;

static const char *const unavailable = "Failed: the sync status is not available.";

static bool broken_is(uint16_t tool, uint8_t outcome, uint8_t systems) {
    sync_answered answered = view_bench_answered(tool, outcome, systems);
    view_bench_reply reply = {.is_error = true, .text = unavailable};
    return sync_view_bench_stored_reply_is(&answered, "", &reply);
}

static void t_an_unknown_outcome_is_broken(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    CHECK(test, broken_is(SYNC_TOOL_STATUS, 0, 0));
    for (uint32_t outcome = SYNC_OUTCOME_BAD_ARGUMENTS + 1u; outcome <= UINT8_MAX; outcome++) {
        CHECK(test, broken_is(SYNC_TOOL_NOW, (uint8_t)outcome, SYNC_SYSTEMS_ALL));
    }
}

static void t_an_unknown_tool_is_broken(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    CHECK(test, broken_is(SYNC_TOOL_COUNT, SYNC_OUTCOME_STATUS, 0));
    CHECK(test, broken_is(CALL_TOOL_MAX, SYNC_OUTCOME_REQUESTED, SYNC_SYSTEMS_ALL));
    CHECK(test, broken_is(SYNC_TOOL_COUNT, SYNC_OUTCOME_BAD_ARGUMENTS, 0));
}

static void t_an_outcome_the_tool_cannot_give_is_broken(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    CHECK(test, broken_is(SYNC_TOOL_NOW, SYNC_OUTCOME_STATUS, 0));
    CHECK(test, broken_is(SYNC_TOOL_STATUS, SYNC_OUTCOME_REQUESTED, SYNC_SYSTEMS_ALL));
}

static void t_a_request_of_no_known_system_is_broken(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    CHECK(test, broken_is(SYNC_TOOL_NOW, SYNC_OUTCOME_REQUESTED, 0));
    for (uint32_t systems = SYNC_SYSTEMS_ALL + 1u; systems <= UINT8_MAX; systems++) {
        CHECK(test, broken_is(SYNC_TOOL_NOW, SYNC_OUTCOME_REQUESTED, (uint8_t)systems));
    }
}

static void t_a_text_length_unlike_the_tail_is_broken(ctest_t *test) {
    sync_answered answered = view_bench_answered(SYNC_TOOL_STATUS, SYNC_OUTCOME_STATUS, 0);
    view_bench_reply reply = {.is_error = true, .text = unavailable};
    answered.text_bytes = 5;
    CHECK(test, sync_view_bench_open());
    sync_view_bench_direct(&answered, "", 0, &book);
    CHECK(test, book.reserves == 1u && book.commits == 1u && book.reserved_kind == SYNC_CALL_REPLY);
    CHECK(test, sync_view_bench_payload_sized(book.bytes, book.reserved_bytes, &reply, core_str_from_cstr(unavailable)));
    answered.text_bytes = 0;
    sync_view_bench_direct(&answered, "abc", 3, &book);
    CHECK(test, sync_view_bench_payload_sized(book.bytes, book.reserved_bytes, &reply, core_str_from_cstr(unavailable)));
}

static void t_a_missing_selector_says_the_status_is_unavailable(ctest_t *test) {
    sync_answered answered = view_bench_answered(SYNC_TOOL_STATUS, SYNC_OUTCOME_STATUS, 0);
    view_bench_reply reply = {.is_error = false, .text = ""};
    static const char *const expected =
        "4 outside systems.\n"
        "pos: status unavailable.\n"
        "access: status unavailable.\n"
        "website: status unavailable.\n"
        "viva: status unavailable.\n";
    CHECK(test, sync_view_bench_open());
    view_bench_direct_unread(&answered, &book);
    CHECK(test, book.reserves == 1u && book.commits == 1u);
    CHECK(test, sync_view_bench_payload_sized(book.bytes, book.reserved_bytes, &reply, core_str_from_cstr(expected)));
}

CTEST_SUITE("sync_view_broken",
            {"an_unknown_outcome_is_broken", t_an_unknown_outcome_is_broken},
            {"an_unknown_tool_is_broken", t_an_unknown_tool_is_broken},
            {"an_outcome_the_tool_cannot_give_is_broken", t_an_outcome_the_tool_cannot_give_is_broken},
            {"a_request_of_no_known_system_is_broken", t_a_request_of_no_known_system_is_broken},
            {"a_text_length_unlike_the_tail_is_broken", t_a_text_length_unlike_the_tail_is_broken},
            {"a_missing_selector_says_the_status_is_unavailable", t_a_missing_selector_says_the_status_is_unavailable})
