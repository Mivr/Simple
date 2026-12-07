#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/notify_view/tests/notify_view_bench.h"

static bool contains(const char *text, const char *needle, size_t length) {
    size_t total = view_bench_text_len();
    for (size_t place = 0; place + length <= total; place++) {
        if (memcmp(text + place, needle, length) == 0) return true;
    }
    return false;
}

static bool seeded(void) {
    view_bench_raise raise = view_bench_numbered(NOTIFY_KIND_INVOICE_UNPAID, 31, view_bench_local("2026-12-03", 9, 15), "aXz");
    return view_bench_open() && notify_view_bench_person(VB_ANA, "aXz") && view_bench_raise_one(&raise) == 1 &&
           view_bench_close(1, VB_ANA, view_bench_local("2026-12-04", 9, 15), "aXz");
}

static void put_byte(unsigned value) {
    alerts_list *list = view_bench_list_mut();
    list->records[0].title[1] = (char)value;
    list->pool[list->records[0].note_at + 1u] = (char)value;
    if (value != 0) view_bench_people_mut()->person[0].name[1] = (char)value;
}

static bool line_holds(unsigned value, const char *before, const char *after) {
    notify_answered list = view_bench_listing(NOTIFY_SHOW_ALL, 0, NOTIFY_VIEW_NO_UPPER_DAY, 0);
    const char *text = view_bench_ok(&list);
    char wanted[64];
    size_t length = strlen(before);
    memcpy(wanted, before, length);
    wanted[length++] = 'a';
    wanted[length++] = (char)value;
    wanted[length++] = 'z';
    memcpy(wanted + length, after, strlen(after));
    return contains(text, wanted, length + strlen(after));
}

static void t_user_texts_are_written_as_alerttool_wrote_them(ctest_t *test) {
    CHECK(test, seeded());
    for (unsigned value = 0; value <= UINT8_MAX; value++) {
        put_byte(value);
        CHECK(test, line_holds(value, " | ", " | raised "));
        CHECK(test, line_holds(value, " | note: ", "\n"));
        if (value != 0) CHECK(test, line_holds(value, " | done by ", " 2026-12-04 09:15"));
    }
}

static void t_a_name_shows_in_the_unchanged_and_the_done_replies(ctest_t *test) {
    notify_answered again = view_bench_marked(NOTIFY_OUTCOME_UNCHANGED, 1, 0);
    notify_answered done = view_bench_marked(NOTIFY_OUTCOME_CHANGED, 1, 0);
    CHECK(test, seeded());
    CHECK(test, strstr(view_bench_ok(&again), "was already done by aXz 2026-12-04 09:15.\n") != NULL);
    CHECK(test, strstr(view_bench_ok(&done), " | done by aXz 2026-12-04 09:15 | note: aXz\n") != NULL);
}

static void t_an_argument_error_is_shown_as_given_with_one_line_end(ctest_t *test) {
    notify_answered bad = view_bench_marked(NOTIFY_OUTCOME_BAD_ARGUMENTS, 0, 0);
    view_bench_reply plain = {.is_error = true, .text = "notification_id: required.\n"};
    view_bench_reply ended = {.is_error = true, .text = "offset: give a whole number from 0 to 2048.\n"};
    view_bench_reply empty = {.is_error = true, .text = "\n"};
    CHECK(test, seeded());
    bad.text_bytes = 26;
    CHECK(test, notify_view_bench_says(&bad, "notification_id: required.", &plain));
    bad.text_bytes = 27;
    CHECK(test, notify_view_bench_says(&bad, "notification_id: required.\n", &plain));
    bad.call.ticket.tool = NOTIFY_VIEW_TOOL_LIST_NOTIFICATIONS;
    bad.text_bytes = 43;
    CHECK(test, notify_view_bench_says(&bad, "offset: give a whole number from 0 to 2048.", &ended));
    bad.text_bytes = 0;
    CHECK(test, notify_view_bench_says(&bad, "", &empty));
}

static void t_an_argument_error_with_every_byte_value_is_shown_as_given(ctest_t *test) {
    notify_answered bad = view_bench_marked(NOTIFY_OUTCOME_BAD_ARGUMENTS, 0, 0);
    char tail[4] = {'a', 'b', 'c', 0};
    static view_bench_run run;
    core_str_t text;
    bool is_error = false;
    CHECK(test, seeded());
    bad.text_bytes = 3;
    run.reads = 2;
    for (unsigned value = 1; value <= UINT8_MAX; value++) {
        tail[1] = (char)value;
        CHECK(test, view_bench_run_is(&bad, tail, 3, &run) && view_bench_run_text(&run, &text, &is_error));
        CHECK(test, is_error && memcmp(text.ptr, tail, 3) == 0);
        CHECK_EQ_U64(test, text.len, 4u);
    }
}

static void t_a_refusal_with_the_internal_failure_text_shows_it_as_given(ctest_t *test) {
    notify_answered refusal = view_bench_refusal(0, 1);
    view_bench_reply shown = {.is_error = true, .text = "the module failed\n"};
    CHECK(test, seeded());
    refusal.text_bytes = 17;
    CHECK(test, notify_view_bench_says(&refusal, "the module failed", &shown));
    refusal.text_bytes = 18;
    CHECK(test, notify_view_bench_says(&refusal, "the module failed\n", &shown));
}

CTEST_SUITE("notify_view_text",
            {"user_texts_are_written_as_alerttool_wrote_them", t_user_texts_are_written_as_alerttool_wrote_them},
            {"a_name_shows_in_the_unchanged_and_the_done_replies", t_a_name_shows_in_the_unchanged_and_the_done_replies},
            {"an_argument_error_is_shown_as_given_with_one_line_end",
             t_an_argument_error_is_shown_as_given_with_one_line_end},
            {"an_argument_error_with_every_byte_value_is_shown_as_given",
             t_an_argument_error_with_every_byte_value_is_shown_as_given},
            {"a_refusal_with_the_internal_failure_text_shows_it_as_given",
             t_a_refusal_with_the_internal_failure_text_shows_it_as_given})
