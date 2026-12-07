#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/notify_view/tests/notify_view_bench.h"

static const char unavailable[] = "notifications are not available.\n";
static const char not_marked[] = "Not marked: the change could not be recorded.\n";

static bool seeded(void) {
    view_bench_raise raise = view_bench_numbered(NOTIFY_KIND_INVOICE_UNPAID, 31, view_bench_local("2026-12-03", 9, 15), "Unpaid");
    return view_bench_open() && view_bench_raise_one(&raise) == 1;
}

static bool says_error(const notify_answered *answered, const char *text) {
    view_bench_reply reply = {.is_error = true, .text = text};
    return notify_view_bench_says(answered, "", &reply);
}

static bool says_error_without(const notify_answered *answered, uint32_t reads, const char *text) {
    static view_bench_run run;
    core_str_t shown;
    bool is_error = false;
    run.reads = reads;
    if (!view_bench_run_is(answered, "", 0, &run) || !view_bench_run_text(&run, &shown, &is_error)) return false;
    return is_error && shown.len == strlen(text) && memcmp(shown.ptr, text, shown.len) == 0;
}

static void t_a_missing_selector_is_not_available_for_both_tools(ctest_t *test) {
    notify_answered list = view_bench_open_list(0);
    notify_answered changed = view_bench_marked(NOTIFY_OUTCOME_CHANGED, 1, 0);
    CHECK(test, seeded());
    CHECK(test, says_error_without(&list, 0, unavailable));
    CHECK(test, says_error_without(&list, 1, unavailable));
    CHECK(test, says_error_without(&changed, 0, unavailable));
    CHECK(test, says_error_without(&changed, 1, unavailable));
}

static void t_an_argument_error_does_not_need_the_selectors(ctest_t *test) {
    static view_bench_run run;
    notify_answered bad = view_bench_marked(NOTIFY_OUTCOME_BAD_ARGUMENTS, 0, 0);
    core_str_t shown;
    bool is_error = false;
    CHECK(test, seeded());
    bad.text_bytes = 3;
    run.reads = 0;
    CHECK(test, view_bench_run_is(&bad, "bad", 3, &run) && view_bench_run_text(&run, &shown, &is_error));
    CHECK(test, is_error && shown.len == 4u && memcmp(shown.ptr, "bad\n", 4) == 0);
}

static bool broken_with_tail(uint16_t declared, const char *tail, uint32_t tail_bytes) {
    static view_bench_run run;
    notify_answered bad = view_bench_marked(NOTIFY_OUTCOME_BAD_ARGUMENTS, 0, 0);
    core_str_t shown;
    bool is_error = false;
    bad.text_bytes = declared;
    run.reads = 2;
    if (!view_bench_run_is(&bad, tail, tail_bytes, &run) || !view_bench_run_text(&run, &shown, &is_error)) return false;
    return is_error && shown.len == strlen(not_marked) && memcmp(shown.ptr, not_marked, shown.len) == 0;
}

static void t_a_text_length_unlike_the_tail_is_broken(ctest_t *test) {
    CHECK(test, seeded());
    CHECK(test, broken_with_tail(0, "abc", 3));
    CHECK(test, broken_with_tail(3, "", 0));
}

static void t_a_tool_past_the_table_is_broken(ctest_t *test) {
    notify_answered answered = view_bench_marked(NOTIFY_OUTCOME_CHANGED, 1, 0);
    CHECK(test, seeded());
    answered.call.ticket.tool = NOTIFY_VIEW_TOOL_COUNT;
    CHECK(test, says_error(&answered, not_marked));
    answered.call.ticket.tool = UINT16_MAX;
    CHECK(test, says_error(&answered, not_marked));
}

static void t_an_outcome_a_tool_cannot_give_is_broken(ctest_t *test) {
    notify_answered list = view_bench_open_list(0);
    notify_answered answered = view_bench_marked(NOTIFY_OUTCOME_READ, 1, 0);
    CHECK(test, seeded());
    CHECK(test, says_error(&answered, not_marked));
    for (uint8_t outcome = 0; outcome < UINT8_MAX; outcome += 1u) {
        if (outcome == NOTIFY_OUTCOME_READ || outcome == NOTIFY_OUTCOME_BAD_ARGUMENTS) continue;
        list.outcome = outcome;
        CHECK(test, says_error(&list, unavailable));
    }
}

static void t_a_list_shape_no_tool_gives_is_broken(ctest_t *test) {
    notify_answered list = view_bench_open_list(0);
    CHECK(test, seeded());
    list.show = NOTIFY_SHOW_NONE;
    CHECK(test, says_error(&list, unavailable));
    list.show = NOTIFY_SHOW_ALL + 1u;
    CHECK(test, says_error(&list, unavailable));
    list.show = UINT8_MAX;
    CHECK(test, says_error(&list, unavailable));
    list = view_bench_listing(NOTIFY_SHOW_OPEN, 20000, 19999, 0);
    CHECK(test, says_error(&list, unavailable));
    list = view_bench_listing(NOTIFY_SHOW_OPEN, 20000, 20000, 0);
    CHECK(test, strncmp(view_bench_ok(&list), "0 open notifications raised 2024-", 33) == 0);
}

static void t_a_change_for_a_notification_the_list_lacks_is_broken(ctest_t *test) {
    CHECK(test, seeded());
    for (uint8_t outcome = NOTIFY_OUTCOME_CHANGED; outcome <= NOTIFY_OUTCOME_UNCHANGED; outcome++) {
        notify_answered zero = view_bench_marked(outcome, 0, 0);
        notify_answered past = view_bench_marked(outcome, 2, 0);
        notify_answered cap = view_bench_marked(outcome, NOTIFY_CAP + 1u, 0);
        notify_answered wide = view_bench_marked(outcome, UINT32_MAX, 0);
        CHECK(test, says_error(&zero, not_marked));
        CHECK(test, says_error(&past, not_marked));
        CHECK(test, says_error(&cap, not_marked));
        CHECK(test, says_error(&wide, not_marked));
    }
}

static void t_a_refusal_needs_no_notification_in_the_list(ctest_t *test) {
    notify_answered refusal = view_bench_refusal(NOTIFY_REJECT_UNKNOWN, 2000);
    CHECK(test, seeded());
    CHECK_EQ_STR(test, view_bench_error(&refusal), "Refused: the change is not valid (reason 2); nothing changed.\n");
    refusal = view_bench_refusal(NOTIFY_REJECT_UNKNOWN, UINT32_MAX);
    CHECK_EQ_STR(test, view_bench_error(&refusal), "Refused: the change is not valid (reason 2); nothing changed.\n");
}

static void t_a_refusal_with_no_reason_and_no_text_is_not_marked(ctest_t *test) {
    notify_answered refusal = view_bench_refusal(0, 1);
    CHECK(test, seeded());
    CHECK(test, says_error(&refusal, not_marked));
    refusal.call.ticket.tool = NOTIFY_VIEW_TOOL_LIST_NOTIFICATIONS;
    CHECK(test, says_error(&refusal, unavailable));
}

CTEST_SUITE("notify_view_broken",
            {"a_missing_selector_is_not_available_for_both_tools", t_a_missing_selector_is_not_available_for_both_tools},
            {"an_argument_error_does_not_need_the_selectors", t_an_argument_error_does_not_need_the_selectors},
            {"a_text_length_unlike_the_tail_is_broken", t_a_text_length_unlike_the_tail_is_broken},
            {"a_tool_past_the_table_is_broken", t_a_tool_past_the_table_is_broken},
            {"an_outcome_a_tool_cannot_give_is_broken", t_an_outcome_a_tool_cannot_give_is_broken},
            {"a_list_shape_no_tool_gives_is_broken", t_a_list_shape_no_tool_gives_is_broken},
            {"a_change_for_a_notification_the_list_lacks_is_broken",
             t_a_change_for_a_notification_the_list_lacks_is_broken},
            {"a_refusal_needs_no_notification_in_the_list", t_a_refusal_needs_no_notification_in_the_list},
            {"a_refusal_with_no_reason_and_no_text_is_not_marked", t_a_refusal_with_no_reason_and_no_text_is_not_marked})
