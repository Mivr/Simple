#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/sync/sync_ask/tests/sync_ask_bench.h"

static const char type_text[] = "Bad argument system: it must be a string.";
static const char names_text[] = "; the names are pos, access, website, viva.";

static ask_bench_book book;

static void check_unknown_name(ctest_t *test, const char *arguments, const char *shown) {
    static char text[SYNC_ANSWERED_TEXT_MAX + 1];
    strcpy(text, "Bad argument system: no outside system is named \"");
    strcat(text, shown);
    strcat(text, "\"");
    strcat(text, names_text);
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_NOW, arguments, text));
}

static void t_one_system_named_in_another_case(ctest_t *test) {
    CHECK(test, ask_bench_open());
    CHECK(test, ask_bench_requested("{\"system\":\"PoS\"}", SYNC_SYSTEM_POS));
    CHECK(test, ask_bench_requested("{\"system\":\"ACCESS\"}", SYNC_SYSTEM_ACCESS));
    CHECK(test, ask_bench_requested("{\"system\":\"WebSite\"}", SYNC_SYSTEM_D1));
    CHECK(test, ask_bench_requested("{\"system\":\"vIVA\"}", SYNC_SYSTEM_VIVA));
}

static void t_all_systems_in_registry_order(ctest_t *test) {
    CHECK(test, ask_bench_open());
    CHECK_EQ_I64(test, sync_ask_bench_ask(SYNC_TOOL_NOW, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(ask_bench_get()), 5);
    CHECK(test, ask_bench_wanted_is(0, SYNC_ADAPTER_ICASH));
    CHECK(test, ask_bench_fetch_is(1));
    CHECK(test, ask_bench_wanted_is(2, SYNC_ADAPTER_D1));
    CHECK(test, ask_bench_wanted_is(3, SYNC_ADAPTER_VIVA));
}

static void t_empty_arguments_sync_all(ctest_t *test) {
    CHECK(test, ask_bench_open());
    CHECK(test, ask_bench_requested("{}", SYNC_SYSTEMS_ALL));
}

static void t_asking_again_asks_again(ctest_t *test) {
    CHECK(test, ask_bench_open());
    CHECK(test, ask_bench_requested("{\"system\":\"website\"}", SYNC_SYSTEM_D1));
    CHECK(test, ask_bench_requested("{\"system\":\"website\"}", SYNC_SYSTEM_D1));
    CHECK(test, ask_bench_requested("{}", SYNC_SYSTEMS_ALL));
    CHECK(test, ask_bench_requested("{}", SYNC_SYSTEMS_ALL));
}

static void t_system_must_be_a_string(ctest_t *test) {
    static const char *const arguments[] = {"{\"system\":3}", "{\"system\":null}", "{\"system\":true}",
                                            "{\"system\":[\"pos\"]}", "{\"system\":{\"name\":\"pos\"}}",
                                            "{\"system\":-1.5e3}"};
    CHECK(test, ask_bench_open());
    for (size_t index = 0; index < sizeof arguments / sizeof arguments[0]; index++) {
        CHECK(test, sync_ask_bench_refused(SYNC_TOOL_NOW, arguments[index], type_text));
    }
}

static void t_unknown_system_lists_the_names(ctest_t *test) {
    CHECK(test, ask_bench_open());
    check_unknown_name(test, "{\"system\":\"bar\"}", "bar");
    check_unknown_name(test, "{\"system\":\"\"}", "");
    check_unknown_name(test, "{\"system\":\"web-site\"}", "web-site");
    check_unknown_name(test, "{\"system\":\"d1\"}", "d1");
    check_unknown_name(test, "{\"system\":\"icash\"}", "icash");
}

static void t_unknown_system_is_cut_in_the_answer(ctest_t *test) {
    CHECK(test, ask_bench_open());
    check_unknown_name(test, "{\"system\":\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\"}",
                       "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb");
    check_unknown_name(test, "{\"system\":\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\u00e9\"}",
                       "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb");
}

static void t_a_name_that_differs_by_more_than_case_is_unknown(ctest_t *test) {
    CHECK(test, ask_bench_open());
    check_unknown_name(test, "{\"system\":\"pos \"}", "pos ");
    check_unknown_name(test, "{\"system\":\" viva\"}", " viva");
    check_unknown_name(test, "{\"system\":\"a\\nb\\u0001\"}", "a\nb\x01");
    check_unknown_name(test, "{\"system\":\"p\\u00f3s\"}", "p\xc3\xb3s");
}

static void t_another_key_is_refused_first(ctest_t *test) {
    CHECK(test, ask_bench_open());
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_NOW, "{\"systems\":\"pos\"}",
                                  "Bad argument systems: sync_now takes only system."));
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_NOW, "{\"force\":true,\"system\":\"pos\"}",
                                  "Bad argument force: sync_now takes only system."));
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_NOW, "{\"system\":\"pos\",\"force\":true}",
                                  "Bad argument force: sync_now takes only system."));
}

static void t_unbound_fails_before_submitting(ctest_t *test) {
    const char *arguments = "{\"system\":4}";
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                             .scratch_bytes = 0};
    call_request call = ask_bench_call(SYNC_TOOL_NOW, scene.tail_bytes);
    ask_bench_direct(&scene, &call, &book);
    CHECK(test, ask_bench_book_broken(&book, &call));
    CHECK(test, ask_bench_open());
    CHECK(test, sync_ask_bench_refused(SYNC_TOOL_NOW, arguments, type_text));
}

static void t_bad_call_arguments_return_false(ctest_t *test) {
    static const char *const tails[] = {"[\"till\"]", "\"till\"", "null", "[]", "7"};
    CHECK(test, ask_bench_open());
    for (size_t index = 0; index < sizeof tails / sizeof tails[0]; index++) {
        CHECK(test, sync_ask_bench_broken(SYNC_TOOL_NOW, tails[index]));
    }
}

CTEST_SUITE("sync_ask_now",
    {"one_system_named_in_another_case", t_one_system_named_in_another_case},
    {"all_systems_in_registry_order", t_all_systems_in_registry_order},
    {"empty_arguments_sync_all", t_empty_arguments_sync_all},
    {"asking_again_asks_again", t_asking_again_asks_again},
    {"system_must_be_a_string", t_system_must_be_a_string},
    {"unknown_system_lists_the_names", t_unknown_system_lists_the_names},
    {"unknown_system_is_cut_in_the_answer", t_unknown_system_is_cut_in_the_answer},
    {"a_name_that_differs_by_more_than_case_is_unknown", t_a_name_that_differs_by_more_than_case_is_unknown},
    {"another_key_is_refused_first", t_another_key_is_refused_first},
    {"unbound_fails_before_submitting", t_unbound_fails_before_submitting},
    {"bad_call_arguments_return_false", t_bad_call_arguments_return_false})
