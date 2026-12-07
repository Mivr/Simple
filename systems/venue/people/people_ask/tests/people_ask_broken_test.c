#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/venue/people/people_ask/tests/people_ask_bench.h"

enum { OUTCOME_AT = 42, REASON_AT = 43, TEXT_BYTES_AT = 40 };

static const char internal_failure[] = "the list of people is not available";

static ask_bench_book book;

static bool book_holds_the_internal_failure(void) {
    uint16_t text_bytes = 0;
    memcpy(&text_bytes, book.bytes + TEXT_BYTES_AT, sizeof text_bytes);
    if (book.reserved_kind != PEOPLE_ANSWERED || book.commits != 1u) return false;
    if (book.bytes[OUTCOME_AT] != PEOPLE_OUTCOME_REFUSED || book.bytes[REASON_AT] != 0u) return false;
    if (text_bytes != strlen(internal_failure)) return false;
    if (book.reserved_bytes != PEOPLE_ANSWERED_BYTES + text_bytes) return false;
    return memcmp(book.bytes + PEOPLE_ANSWERED_BYTES, internal_failure, text_bytes) == 0;
}

static void direct_on_every_tool(ctest_t *test, uint32_t scratch_bytes) {
    const char *arguments = "{\"bogus\":1}";
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                             .scratch_bytes = scratch_bytes};
    for (uint16_t tool = PEOPLE_TOOL_LIST; tool < PEOPLE_TOOL_COUNT; tool++) {
        call_request call = people_ask_bench_call(tool, scene.tail_bytes);
        people_ask_bench_direct(&scene, &call, &book);
        CHECK(test, book_holds_the_internal_failure());
    }
}

static void t_no_context_is_not_available(ctest_t *test) {
    direct_on_every_tool(test, 0);
}

static void t_no_people_slice_is_not_available(ctest_t *test) {
    direct_on_every_tool(test, sizeof(people_ask_scratch) - 1u);
}

static void t_missing_text_or_error_flag_fails_the_call(ctest_t *test) {
    direct_on_every_tool(test, 0);
    direct_on_every_tool(test, 1);
}

static void t_a_text_buffer_that_overflows_fails_the_call(ctest_t *test) {
    direct_on_every_tool(test, PEOPLE_ASK_ARENA_BYTES);
}

static void t_with_its_whole_scratch_the_ask_reads_the_arguments(ctest_t *test) {
    const char *arguments = "{\"person\":7}";
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                             .scratch_bytes = sizeof(people_ask_scratch)};
    call_request call = people_ask_bench_call(PEOPLE_TOOL_REMOVE, scene.tail_bytes);
    people_ask_bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.reserved_kind, PEOPLE_REMOVE);
    CHECK_EQ_U64(test, book.reserved_bytes, PEOPLE_REMOVE_BYTES);
    CHECK_EQ_U64(test, book.commits, 1);
}

static void t_arguments_that_are_not_an_object_are_refused(ctest_t *test) {
    static const char *const tails[] = {"[]", "null", "\"name\"", "7", "true", "[{\"person\":1}]"};
    CHECK(test, people_ask_bench_open());
    for (size_t index = 0; index < sizeof tails / sizeof tails[0]; index++) {
        for (uint16_t tool = PEOPLE_TOOL_LIST; tool < PEOPLE_TOOL_COUNT; tool++) {
            CHECK(test, people_ask_bench_broken(tool, tails[index]));
        }
    }
}

static void t_arguments_that_are_not_json_are_broken(ctest_t *test) {
    CHECK(test, people_ask_bench_open());
    CHECK(test, people_ask_bench_broken(PEOPLE_TOOL_LIST, ""));
    CHECK(test, people_ask_bench_broken(PEOPLE_TOOL_ADD, "{"));
    CHECK(test, people_ask_bench_broken(PEOPLE_TOOL_UPDATE, "{\"person\":3"));
    CHECK(test, people_ask_bench_broken(PEOPLE_TOOL_REMOVE, "{\"person\":3}x"));
    CHECK(test, people_ask_bench_broken(PEOPLE_TOOL_REMOVE, "{\"person\":}"));
    CHECK(test, people_ask_bench_broken(PEOPLE_TOOL_REMOVE, "{\"person\":3,\"person\":4}"));
    CHECK(test, people_ask_bench_broken(PEOPLE_TOOL_ADD, "{\"name\":\"\xff\"}"));
}

static void t_a_tool_index_of_4_or_more_is_broken(ctest_t *test) {
    CHECK(test, people_ask_bench_open());
    CHECK(test, people_ask_bench_broken(PEOPLE_TOOL_COUNT, "{\"person\":1}"));
    CHECK(test, people_ask_bench_broken(5, "{}"));
    CHECK(test, people_ask_bench_broken(CALL_TOOL_MAX, "{\"include_removed\":true}"));
}

static void t_a_tail_unlike_args_bytes_is_broken(ctest_t *test) {
    const char *arguments = "{\"person\":3}";
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                             .scratch_bytes = sizeof(people_ask_scratch)};
    call_request call = people_ask_bench_call(PEOPLE_TOOL_REMOVE, scene.tail_bytes + 1u);
    people_ask_bench_direct(&scene, &call, &book);
    CHECK(test, book_holds_the_internal_failure());
    call.args_bytes = scene.tail_bytes - 1u;
    people_ask_bench_direct(&scene, &call, &book);
    CHECK(test, book_holds_the_internal_failure());
    call.args_bytes = 0;
    people_ask_bench_direct(&scene, &call, &book);
    CHECK(test, book_holds_the_internal_failure());
}

static void t_a_tail_unlike_args_bytes_never_reads_past_the_view(ctest_t *test) {
    ask_bench_scene scene = {.tail = NULL, .tail_bytes = 0, .scratch_bytes = sizeof(people_ask_scratch)};
    call_request call = people_ask_bench_call(PEOPLE_TOOL_ADD, UINT32_MAX);
    people_ask_bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.reserves, 0);
    call = people_ask_bench_call(PEOPLE_TOOL_ADD, CALL_ARGS_MAX);
    people_ask_bench_direct(&scene, &call, &book);
    CHECK(test, book_holds_the_internal_failure());
}

CTEST_SUITE("people_ask_broken",
    {"no_context_is_not_available", t_no_context_is_not_available},
    {"no_people_slice_is_not_available", t_no_people_slice_is_not_available},
    {"missing_text_or_error_flag_fails_the_call", t_missing_text_or_error_flag_fails_the_call},
    {"a_text_buffer_that_overflows_fails_the_call", t_a_text_buffer_that_overflows_fails_the_call},
    {"with_its_whole_scratch_the_ask_reads_the_arguments", t_with_its_whole_scratch_the_ask_reads_the_arguments},
    {"arguments_that_are_not_an_object_are_refused", t_arguments_that_are_not_an_object_are_refused},
    {"arguments_that_are_not_json_are_broken", t_arguments_that_are_not_json_are_broken},
    {"a_tool_index_of_4_or_more_is_broken", t_a_tool_index_of_4_or_more_is_broken},
    {"a_tail_unlike_args_bytes_is_broken", t_a_tail_unlike_args_bytes_is_broken},
    {"a_tail_unlike_args_bytes_never_reads_past_the_view", t_a_tail_unlike_args_bytes_never_reads_past_the_view})
