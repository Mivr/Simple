#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/venue/people/people_ask/tests/people_ask_bench.h"

static ask_bench_book book;

static const char *const unknown_texts[PEOPLE_TOOL_COUNT] = {
    "unknown argument; the argument is include_removed", "unknown argument; the arguments are name and email",
    "unknown argument; the arguments are person, name and email", "unknown argument; the argument is person"};

static void t_unknown_key_text_is_constant_per_action(ctest_t *test) {
    static const char *const arguments[] = {"{\"x\":1}", "{\"\":1}", "{\"a\\nb\\u0001\":1}", "{\"Name\":\"Ana\"}",
                                            "{\"person\":\"x\",\"zz\":[1,2],\"name\":7,\"email\":false}",
                                            "{\"include_removed\":\"x\",\"include_removed \":true}"};
    CHECK(test, people_ask_bench_open());
    for (uint16_t tool = PEOPLE_TOOL_LIST; tool < PEOPLE_TOOL_COUNT; tool++) {
        for (size_t index = 0; index < sizeof arguments / sizeof arguments[0]; index++) {
            CHECK(test, people_ask_bench_refused(tool, arguments[index], unknown_texts[tool]));
        }
    }
}

static void t_the_unknown_key_check_runs_before_any_value(ctest_t *test) {
    CHECK(test, people_ask_bench_open());
    CHECK(test, people_ask_bench_refused(PEOPLE_TOOL_ADD, "{\"name\":7,\"email\":7,\"phone\":1}", unknown_texts[1]));
    CHECK(test, people_ask_bench_refused(PEOPLE_TOOL_UPDATE, "{\"person\":0,\"name\":7,\"x\":1}", unknown_texts[2]));
    CHECK(test, people_ask_bench_refused(PEOPLE_TOOL_REMOVE, "{\"x\":1,\"person\":\"y\"}", unknown_texts[3]));
    CHECK(test, people_ask_bench_refused(PEOPLE_TOOL_LIST, "{\"include_removed\":1,\"person\":1}", unknown_texts[0]));
}

static void t_a_key_of_the_largest_size_is_not_echoed(ctest_t *test) {
    static char arguments[ASK_BENCH_TAIL_MAX + 1];
    const uint32_t key_bytes = CALL_ARGS_MAX - 6u;
    people_answered answered = {.outcome = PEOPLE_OUTCOME_BAD_ARGUMENTS};
    call_request call = people_ask_bench_call(PEOPLE_TOOL_REMOVE, CALL_ARGS_MAX);
    memcpy(arguments, "{\"", 2);
    memset(arguments + 2, 'k', key_bytes);
    memcpy(arguments + 2 + key_bytes, "\":1}", 4);
    CHECK(test, people_ask_bench_open());
    CHECK_EQ_I64(test, people_ask_bench_send(&call, arguments, CALL_ARGS_MAX, false), EVTEST_OK);
    CHECK(test, people_ask_bench_only_answered(&call, &answered, unknown_texts[3]));
}

static void t_the_call_prefix_is_copied_whole(ctest_t *test) {
    const char *arguments = "{\"person\":9}";
    call_request call = {.ticket = {.conn = UINT64_MAX - 5, .person = UINT32_MAX - 7, .tool = PEOPLE_TOOL_REMOVE,
                                    .caller = CALL_CALLER_LOGGED},
                         .starts = UINT64_MAX - 11, .address = {.system = CALL_SYSTEM_MAX, .slot = CALL_SLOT_MAX},
                         .args_bytes = (uint32_t)strlen(arguments)};
    people_remove request = {.call = call, .person = 9};
    CHECK(test, people_ask_bench_open());
    CHECK_EQ_I64(test, people_ask_bench_send(&call, arguments, call.args_bytes, false), EVTEST_OK);
    CHECK(test, ask_bench_only_request(PEOPLE_REMOVE, &request, sizeof request));
}

static void t_the_call_prefix_of_a_read_and_an_answer_is_copied_whole(ctest_t *test) {
    const char *arguments = "{\"include_removed\":true}";
    const char *refused = "{\"include_removed\":0}";
    call_request call = {.ticket = {.conn = 77, .person = 0, .tool = PEOPLE_TOOL_LIST, .caller = CALL_CALLER_READER},
                         .starts = 3, .address = {.system = 1, .slot = 1}, .args_bytes = (uint32_t)strlen(arguments)};
    people_answered listed = {.outcome = PEOPLE_OUTCOME_READ, .include_removed = 1};
    people_answered answered = {.outcome = PEOPLE_OUTCOME_BAD_ARGUMENTS};
    CHECK(test, people_ask_bench_open());
    CHECK_EQ_I64(test, people_ask_bench_send(&call, arguments, call.args_bytes, false), EVTEST_OK);
    CHECK(test, people_ask_bench_only_answered(&call, &listed, ""));
    call.args_bytes = (uint32_t)strlen(refused);
    CHECK_EQ_I64(test, people_ask_bench_send(&call, refused, call.args_bytes, false), EVTEST_OK);
    CHECK(test, people_ask_bench_only_answered(&call, &answered, "include_removed must be true or false"));
}

static void t_a_call_asked_emits_one_record_and_never_the_other_kinds(ctest_t *test) {
    static const char *const arguments[] = {"{}", "{\"name\":\"Ana\"}", "{\"person\":1,\"name\":\"Ana\"}",
                                            "{\"person\":1}"};
    CHECK(test, people_ask_bench_open());
    for (uint16_t tool = PEOPLE_TOOL_LIST; tool < PEOPLE_TOOL_COUNT; tool++) {
        CHECK_EQ_I64(test, people_ask_bench_ask(tool, arguments[tool]), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(people_ask_bench_get()), 1);
        CHECK_EQ_I64(test, people_ask_bench_ask(tool, "{\"bogus\":1}"), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(people_ask_bench_get()), 1);
    }
}

static void t_a_stored_call_asked_is_answered_like_a_fresh_one(ctest_t *test) {
    const char *arguments = "{\"person\":4}";
    call_request call = people_ask_bench_call(PEOPLE_TOOL_REMOVE, (uint32_t)strlen(arguments));
    people_remove request = {.call = call, .person = 4};
    CHECK(test, people_ask_bench_open());
    CHECK_EQ_I64(test, people_ask_bench_send(&call, arguments, call.args_bytes, true), EVTEST_OK);
    CHECK(test, ask_bench_only_request(PEOPLE_REMOVE, &request, sizeof request));
}

static void t_an_envelope_out_of_range_is_dropped_without_an_answer(ctest_t *test) {
    const char *arguments = "{\"person\":3}";
    call_request call = people_ask_bench_call(PEOPLE_TOOL_REMOVE, (uint32_t)strlen(arguments));
    CHECK(test, people_ask_bench_open());
    call.ticket.caller = 0;
    CHECK_EQ_I64(test, people_ask_bench_send(&call, arguments, call.args_bytes, true), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(people_ask_bench_get()), 0);
    call = people_ask_bench_call(CALL_TOOL_MAX + 1, (uint32_t)strlen(arguments));
    CHECK_EQ_I64(test, people_ask_bench_send(&call, arguments, call.args_bytes, true), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(people_ask_bench_get()), 0);
    call = people_ask_bench_call(PEOPLE_TOOL_REMOVE, (uint32_t)strlen(arguments));
    call.address.slot = CALL_SLOT_MAX + 1;
    CHECK_EQ_I64(test, people_ask_bench_send(&call, arguments, call.args_bytes, true), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(people_ask_bench_get()), 0);
    call = people_ask_bench_call(PEOPLE_TOOL_REMOVE, (uint32_t)strlen(arguments));
    call.address.system = 0;
    CHECK_EQ_I64(test, people_ask_bench_send(&call, arguments, call.args_bytes, true), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(people_ask_bench_get()), 0);
}

static bool dropped_directly(const call_request *call, const char *arguments) {
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                             .scratch_bytes = sizeof(people_ask_scratch)};
    people_ask_bench_direct(&scene, call, &book);
    return book.reserves == 0u;
}

static void t_a_reserved_byte_or_a_long_args_count_is_dropped_unanswered(ctest_t *test) {
    const char *arguments = "{\"person\":3}";
    call_request call = people_ask_bench_call(PEOPLE_TOOL_REMOVE, (uint32_t)strlen(arguments));
    call.ticket.reserved = 1;
    CHECK(test, dropped_directly(&call, arguments));
    call = people_ask_bench_call(PEOPLE_TOOL_REMOVE, (uint32_t)strlen(arguments));
    call.address.system = CALL_SYSTEM_MAX + 1;
    CHECK(test, dropped_directly(&call, arguments));
    call = people_ask_bench_call(PEOPLE_TOOL_REMOVE, CALL_ARGS_MAX + 1);
    CHECK(test, dropped_directly(&call, arguments));
    call = people_ask_bench_call(PEOPLE_TOOL_REMOVE, (uint32_t)strlen(arguments));
    call.ticket.caller = CALL_CALLER_LOGGED + 1;
    CHECK(test, dropped_directly(&call, arguments));
    call.ticket.caller = CALL_CALLER_LOGGED;
    CHECK(test, !dropped_directly(&call, arguments));
}

CTEST_SUITE("people_ask_call",
    {"unknown_key_text_is_constant_per_action", t_unknown_key_text_is_constant_per_action},
    {"the_unknown_key_check_runs_before_any_value", t_the_unknown_key_check_runs_before_any_value},
    {"a_key_of_the_largest_size_is_not_echoed", t_a_key_of_the_largest_size_is_not_echoed},
    {"the_call_prefix_is_copied_whole", t_the_call_prefix_is_copied_whole},
    {"the_call_prefix_of_a_read_and_an_answer_is_copied_whole",
     t_the_call_prefix_of_a_read_and_an_answer_is_copied_whole},
    {"a_call_asked_emits_one_record_and_never_the_other_kinds",
     t_a_call_asked_emits_one_record_and_never_the_other_kinds},
    {"a_stored_call_asked_is_answered_like_a_fresh_one", t_a_stored_call_asked_is_answered_like_a_fresh_one},
    {"an_envelope_out_of_range_is_dropped_without_an_answer",
     t_an_envelope_out_of_range_is_dropped_without_an_answer},
    {"a_reserved_byte_or_a_long_args_count_is_dropped_unanswered",
     t_a_reserved_byte_or_a_long_args_count_is_dropped_unanswered})
