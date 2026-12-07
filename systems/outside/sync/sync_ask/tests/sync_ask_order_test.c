#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/sync/sync_ask/tests/sync_ask_bench.h"

static const char type_text[] = "Bad argument system: it must be a string.";

static void t_the_type_of_system_is_checked_where_it_stands(ctest_t *test) {
    CHECK(test, ask_bench_open());
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_NOW, "{\"x\":1,\"system\":2}", "Bad argument x: sync_now takes only system."));
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_NOW, "{\"system\":2,\"x\":1}", type_text));
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_NOW, "{\"system\":null,\"force\":true,\"y\":0}", type_text));
}

static void t_an_unknown_key_comes_before_an_unknown_name(ctest_t *test) {
    CHECK(test, ask_bench_open());
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_NOW, "{\"system\":\"bar\",\"x\":1}",
                                  "Bad argument x: sync_now takes only system."));
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_NOW, "{\"x\":1,\"system\":\"bar\"}",
                                  "Bad argument x: sync_now takes only system."));
}

static void t_only_the_first_unknown_key_is_named(ctest_t *test) {
    CHECK(test, ask_bench_open());
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_NOW, "{\"b\":1,\"a\":2}", "Bad argument b: sync_now takes only system."));
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_STATUS, "{\"b\":1,\"a\":2}",
                                  "Bad argument b: get_sync_status takes no arguments."));
}

static void t_a_key_is_echoed_with_its_bytes_as_given(ctest_t *test) {
    CHECK(test, ask_bench_open());
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_NOW, "{\"a\\nb\\u0001\\u007f\":1}",
                                  "Bad argument a\nb\x01\x7f: sync_now takes only system."));
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_NOW, "{\"\":1}", "Bad argument : sync_now takes only system."));
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_NOW, "{\"System\":\"pos\"}",
                                  "Bad argument System: sync_now takes only system."));
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_NOW, "{\"\\u0434\":1}", "Bad argument \xd0\xb4: sync_now takes only system."));
}

static void t_a_long_key_of_sync_now_is_cut_on_a_character(ctest_t *test) {
    CHECK(test, ask_bench_open());
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_NOW,
                                  "{\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\xc3\xa9zzz\":0}",
                                  "Bad argument aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa: "
                                  "sync_now takes only system."));
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_NOW,
                                  "{\"kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk\":0}",
                                  "Bad argument kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk: "
                                  "sync_now takes only system."));
}

static void t_a_key_of_the_largest_size_is_cut_to_64_bytes(ctest_t *test) {
    static char arguments[ASK_BENCH_TAIL_MAX + 1];
    static char shown[128];
    const uint32_t key_bytes = CALL_ARGS_MAX - 6u;
    sync_answered answered = {.call = ask_bench_call(SYNC_TOOL_NOW, CALL_ARGS_MAX),
                              .outcome = SYNC_OUTCOME_BAD_ARGUMENTS};
    memcpy(arguments, "{\"", 2);
    memset(arguments + 2, 'k', key_bytes);
    memcpy(arguments + 2 + key_bytes, "\":1}", 4);
    strcpy(shown, "Bad argument ");
    memset(shown + strlen(shown), 'k', 64);
    strcat(shown, ": sync_now takes only system.");
    CHECK(test, ask_bench_open());
    CHECK_EQ_I64(test, ask_bench_send(&answered.call, arguments, CALL_ARGS_MAX, false), EVTEST_OK);
    CHECK(test, ask_bench_only_answered(&answered, shown));
}

static void t_the_longest_text_fits_the_answer(ctest_t *test) {
    static char shown[SYNC_ANSWERED_TEXT_MAX + 1];
    strcpy(shown, "Bad argument system: no outside system is named \"");
    memset(shown + strlen(shown), 0x7f, 64);
    strcat(shown, "\"; the names are pos, access, website, viva.");
    CHECK(test, strlen(shown) <= SYNC_ANSWERED_TEXT_MAX);
    CHECK(test, ask_bench_open());
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_NOW,
                                  "{\"system\":\"\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f"
                                  "\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f"
                                  "\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f"
                                  "\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f"
                                  "\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f"
                                  "\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\\u007f\"}",
                                  shown));
}

CTEST_SUITE("sync_ask_order",
    {"the_type_of_system_is_checked_where_it_stands", t_the_type_of_system_is_checked_where_it_stands},
    {"an_unknown_key_comes_before_an_unknown_name", t_an_unknown_key_comes_before_an_unknown_name},
    {"only_the_first_unknown_key_is_named", t_only_the_first_unknown_key_is_named},
    {"a_key_is_echoed_with_its_bytes_as_given", t_a_key_is_echoed_with_its_bytes_as_given},
    {"a_long_key_of_sync_now_is_cut_on_a_character", t_a_long_key_of_sync_now_is_cut_on_a_character},
    {"a_key_of_the_largest_size_is_cut_to_64_bytes", t_a_key_of_the_largest_size_is_cut_to_64_bytes},
    {"the_longest_text_fits_the_answer", t_the_longest_text_fits_the_answer})
