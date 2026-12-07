#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/notify_ask/tests/notify_ask_bench.h"

static const char bad_status[] = "status: give open, done or all.";
static const char bad_from[] = "from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.";
static const char bad_to[] = "to_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.";
static const char reversed[] = "to_date: must not be before from_date.";
static const char bad_offset[] = "offset: give a whole number from 0 to 2048.";
static const char id_required[] = "notification_id: required.";
static const char bad_id[] = "notification_id: give a whole number from 1 to 2048.";
static const char bad_note[] = "note: give 1 to 160 bytes of text without line breaks.";
static char note_arguments[1024];
static bench_sink sink;

static bool open_one(void) {
    return notify_ask_bench_open() && ask_bench_raise_many(1);
}

static bool list_error(const char *arguments, const char *text) {
    return notify_ask_bench_refused(NOTIFY_ASK_LIST, arguments, text);
}

static bool mark_error(const char *arguments, const char *text) {
    return notify_ask_bench_refused(NOTIFY_ASK_MARK, arguments, text);
}

static const char *note_args(const char *unit, size_t times) {
    strcpy(note_arguments, "{\"notification_id\":1,\"note\":\"");
    for (size_t count = 0; count < times; count++) strcat(note_arguments, unit);
    strcat(note_arguments, "\"}");
    return note_arguments;
}

static const char *repeated(const char *unit, size_t times) {
    static char text[NOTIFY_NOTE_MAX * 2 + 1];
    text[0] = '\0';
    for (size_t count = 0; count < times; count++) strcat(text, unit);
    return text;
}

static bool unbound(uint16_t tool, const char *arguments) {
    bench_scene scene = ask_bench_scene(arguments);
    call_request call = notify_ask_bench_call(tool, scene.tail_bytes);
    notify_answered answered = {.call = call, .outcome = NOTIFY_OUTCOME_REFUSED};
    scene.without_list = true;
    ask_bench_run(&scene, &call, &sink);
    return notify_ask_bench_answered_is(&sink, &answered, "notifications are not available.");
}

static bool unbound_error(uint16_t tool, const char *arguments, const char *text) {
    bench_scene scene = ask_bench_scene(arguments);
    call_request call = notify_ask_bench_call(tool, scene.tail_bytes);
    notify_answered answered = {.call = call, .outcome = NOTIFY_OUTCOME_BAD_ARGUMENTS};
    scene.without_list = true;
    ask_bench_run(&scene, &call, &sink);
    return notify_ask_bench_answered_is(&sink, &answered, text);
}

static void t_list_refuses_what_is_not_an_object(ctest_t *test) {
    CHECK(test, open_one());
    CHECK(test, notify_ask_bench_broken(NOTIFY_ASK_LIST, "[]"));
    CHECK(test, notify_ask_bench_broken(NOTIFY_ASK_LIST, "\"open\""));
    CHECK(test, notify_ask_bench_broken(NOTIFY_ASK_LIST, "3"));
    CHECK(test, notify_ask_bench_broken(NOTIFY_ASK_LIST, "null"));
}

static void t_unknown_arguments_are_named_and_cut_at_64_bytes(ctest_t *test) {
    CHECK(test, open_one());
    CHECK(test, list_error("{\"bogus\":1}", "unknown argument: bogus."));
    CHECK(test, list_error("{\"status\":\"x\",\"action\":\"list\"}", "unknown argument: action."));
    CHECK(test, list_error("{\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\":1}",
                           "unknown argument: aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa."));
    CHECK(test, mark_error("{\"a\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6"
                           "\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6"
                           "\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6"
                           "\xd0\xb6\xd0\xb6\xd0\xb6\":1}",
                           "unknown argument: a\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6"
                           "\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6"
                           "\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6\xd0\xb6."));
    CHECK(test, mark_error("{\"a\\nb\":1}", "unknown argument: a?b."));
    CHECK(test, mark_error("{\"note\":\"\",\"action\":1}", "unknown argument: action."));
}

static void t_status_must_be_one_of_three_words(ctest_t *test) {
    notify_answered all = {.show = NOTIFY_SHOW_ALL, .to_day = NOTIFY_ASK_NO_UPPER_DAY};
    CHECK(test, open_one());
    CHECK(test, list_error("{\"status\":\"closed\"}", bad_status));
    CHECK(test, list_error("{\"status\":\"Open\"}", bad_status));
    CHECK(test, list_error("{\"status\":1}", bad_status));
    CHECK(test, list_error("{\"status\":\"\"}", bad_status));
    CHECK(test, list_error("{\"from_date\":\"x\",\"status\":\"x\"}", bad_status));
    CHECK(test, notify_ask_bench_read_is("{\"status\":\"all\"}", &all));
}

static bool each_refused(uint16_t tool, const char *const *arguments, size_t count, const char *text) {
    bool all = true;
    for (size_t index = 0; index < count; index++) all = notify_ask_bench_refused(tool, arguments[index], text) && all;
    return all;
}

static void t_dates_must_be_real_days_this_century(ctest_t *test) {
    static const char *const from_cases[] = {"{\"from_date\":\"2026-13-01\"}", "{\"from_date\":\"1999-12-31\"}",
                                             "{\"from_date\":20261201}", "{\"to_date\":\"x\",\"from_date\":\"y\"}"};
    static const char *const to_cases[] = {"{\"to_date\":\"2100-01-01\"}", "{\"to_date\":\"2026-02-30\"}"};
    static const char *const reversed_cases[] = {
        "{\"from_date\":\"2026-12-02\",\"to_date\":\"2026-12-01\"}",
        "{\"offset\":-1,\"from_date\":\"2026-12-02\",\"to_date\":\"2026-12-01\"}"};
    notify_answered whole = {.show = NOTIFY_SHOW_OPEN, .from_day = 10957, .to_day = 47481};
    notify_answered one = {.show = NOTIFY_SHOW_OPEN, .from_day = 20788, .to_day = 20788};
    CHECK(test, open_one());
    CHECK(test, each_refused(NOTIFY_ASK_LIST, from_cases, 4, bad_from));
    CHECK(test, each_refused(NOTIFY_ASK_LIST, to_cases, 2, bad_to));
    CHECK(test, each_refused(NOTIFY_ASK_LIST, reversed_cases, 2, reversed));
    CHECK(test, notify_ask_bench_read_is("{\"from_date\":\"2000-01-01\",\"to_date\":\"2099-12-31\"}", &whole));
    CHECK(test, notify_ask_bench_read_is("{\"from_date\":\"2026-12-01\",\"to_date\":\"2026-12-01\"}", &one));
}

static void t_offset_is_a_whole_number_up_to_2048(ctest_t *test) {
    notify_answered last = {.show = NOTIFY_SHOW_OPEN, .to_day = NOTIFY_ASK_NO_UPPER_DAY, .offset = 2048};
    CHECK(test, open_one());
    CHECK(test, list_error("{\"offset\":-1}", bad_offset));
    CHECK(test, list_error("{\"offset\":1.5}", bad_offset));
    CHECK(test, list_error("{\"offset\":1.0}", bad_offset));
    CHECK(test, list_error("{\"offset\":1e2}", bad_offset));
    CHECK(test, list_error("{\"offset\":\"3\"}", bad_offset));
    CHECK(test, list_error("{\"offset\":2049}", bad_offset));
    CHECK(test, list_error("{\"offset\":99999999999}", bad_offset));
    CHECK(test, notify_ask_bench_read_is("{\"offset\":2048}", &last));
}

static void t_an_unbound_list_answers_not_available_after_the_argument_checks(ctest_t *test) {
    CHECK(test, open_one());
    CHECK(test, unbound_error(NOTIFY_ASK_LIST, "{\"status\":\"x\"}", bad_status));
    CHECK(test, unbound_error(NOTIFY_ASK_LIST, "{\"offset\":3000}", bad_offset));
    CHECK(test, unbound(NOTIFY_ASK_LIST, "{}"));
    CHECK(test, unbound(NOTIFY_ASK_LIST, "{\"status\":\"done\"}"));
}

static void t_mark_needs_an_object_and_the_id(ctest_t *test) {
    CHECK(test, open_one());
    CHECK(test, notify_ask_bench_broken(NOTIFY_ASK_MARK, "[1]"));
    CHECK(test, mark_error("{}", id_required));
    CHECK(test, mark_error("{\"note\":\"x\"}", id_required));
    CHECK(test, mark_error("{\"note\":\"\"}", id_required));
}

static void t_the_id_is_a_whole_number_from_1_to_2048_that_exists(ctest_t *test) {
    static const char *const wrong_cases[] = {
        "{\"notification_id\":0}",   "{\"notification_id\":2049}", "{\"notification_id\":-1}",
        "{\"notification_id\":1.0}", "{\"notification_id\":1e0}",  "{\"notification_id\":\"1\"}",
        "{\"notification_id\":true}"};
    static const char *const second_cases[] = {"{\"notification_id\":2}", "{\"notification_id\":2,\"note\":\"\"}"};
    CHECK(test, open_one());
    CHECK(test, each_refused(NOTIFY_ASK_MARK, wrong_cases, 7, bad_id));
    CHECK(test, each_refused(NOTIFY_ASK_MARK, second_cases, 2, "notification_id: no notification 2."));
    CHECK(test, mark_error("{\"notification_id\":2048}", "notification_id: no notification 2048."));
}

static void t_the_note_is_1_to_160_bytes_of_one_line_text(ctest_t *test) {
    static const char cyrillic[] = "\xd0\xb6";
    static const char *const wrong_cases[] = {
        "{\"notification_id\":1,\"note\":\"\"}",          "{\"notification_id\":1,\"note\":\"a\\nb\"}",
        "{\"notification_id\":1,\"note\":\"a\\rb\"}",     "{\"notification_id\":1,\"note\":\"a\\tb\"}",
        "{\"notification_id\":1,\"note\":\"a\\u007fb\"}", "{\"notification_id\":1,\"note\":5}"};
    CHECK(test, open_one());
    CHECK(test, each_refused(NOTIFY_ASK_MARK, wrong_cases, 6, bad_note));
    CHECK(test, mark_error(note_args("x", 161), bad_note));
    CHECK(test, mark_error(note_args(cyrillic, 81), bad_note));
    CHECK(test, ask_bench_marked(note_args(cyrillic, 80), 1, repeated(cyrillic, 80)));
}

static void t_the_longest_ascii_note_is_accepted(ctest_t *test) {
    CHECK(test, open_one());
    CHECK(test, ask_bench_marked(note_args("x", 160), 1, repeated("x", 160)));
}

static void t_an_unbound_mark_answers_not_available_after_the_argument_checks(ctest_t *test) {
    CHECK(test, open_one());
    CHECK(test, unbound_error(NOTIFY_ASK_MARK, "{\"notification_id\":0}", bad_id));
    CHECK(test, unbound_error(NOTIFY_ASK_MARK, "{\"notification_id\":1,\"note\":\"\"}", bad_note));
    CHECK(test, unbound(NOTIFY_ASK_MARK, "{\"notification_id\":7}"));
    CHECK_EQ_U64(test, sink.kinds[0], NOTIFY_ANSWERED);
}

CTEST_SUITE("notify_ask_args", {"list_refuses_what_is_not_an_object", t_list_refuses_what_is_not_an_object},
            {"unknown_arguments_are_named_and_cut_at_64_bytes", t_unknown_arguments_are_named_and_cut_at_64_bytes},
            {"status_must_be_one_of_three_words", t_status_must_be_one_of_three_words},
            {"dates_must_be_real_days_this_century", t_dates_must_be_real_days_this_century},
            {"offset_is_a_whole_number_up_to_2048", t_offset_is_a_whole_number_up_to_2048},
            {"an_unbound_list_answers_not_available_after_the_argument_checks",
             t_an_unbound_list_answers_not_available_after_the_argument_checks},
            {"mark_needs_an_object_and_the_id", t_mark_needs_an_object_and_the_id},
            {"the_id_is_a_whole_number_from_1_to_2048_that_exists",
             t_the_id_is_a_whole_number_from_1_to_2048_that_exists},
            {"the_note_is_1_to_160_bytes_of_one_line_text", t_the_note_is_1_to_160_bytes_of_one_line_text},
            {"the_longest_ascii_note_is_accepted", t_the_longest_ascii_note_is_accepted},
            {"an_unbound_mark_answers_not_available_after_the_argument_checks",
             t_an_unbound_mark_answers_not_available_after_the_argument_checks})
