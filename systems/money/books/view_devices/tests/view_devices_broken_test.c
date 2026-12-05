#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_devices/tests/view_devices_bench.h"

static bool replied_broken(const devices_capture *capture) {
    core_str_t text;
    bool is_error = false;
    if (capture->commits != 1u || capture->reserved_kind != BOOKS_CALL_REPLY) return false;
    if (!devices_render_payload(capture->bytes, capture->reserved_bytes, &text, &is_error)) return false;
    return is_error && text.len == strlen(devices_not_available) && memcmp(text.ptr, devices_not_available, text.len) == 0;
}

static void t_a_tool_outside_the_device_tools_is_answered_with_nothing(ctest_t *test) {
    CHECK(test, devices_november());
    for (uint16_t tool = 0; tool <= 40; tool++) {
        books_answered answered = devices_read(tool, "2026-11-01", true);
        bool owned = tool >= VIEW_DEVICES_TOOL_LIST && tool <= VIEW_DEVICES_TOOL_MONTH;
        CHECK(test, devices_deliver(&answered, "", 0, false) == EVTEST_OK);
        CHECK(test, devices_outputs() == (owned ? 1u : 0u));
    }
}

static void t_a_tool_outside_the_set_is_silent_for_every_outcome(ctest_t *test) {
    CHECK(test, devices_november());
    for (uint8_t outcome = BOOKS_OUTCOME_READ; outcome <= BOOKS_OUTCOME_BROKEN; outcome++) {
        books_answered answered = devices_answered(VIEW_DEVICES_TOOL_LIST - 1u, outcome);
        CHECK(test, devices_deliver(&answered, "text", 4, false) == EVTEST_OK && devices_outputs() == 0u);
        answered.call.ticket.tool = VIEW_DEVICES_TOOL_MONTH + 1u;
        CHECK(test, devices_deliver(&answered, "", 0, false) == EVTEST_OK && devices_outputs() == 0u);
    }
}

static void t_an_argument_error_is_the_tail_and_a_line_feed(ctest_t *test) {
    for (uint16_t tool = VIEW_DEVICES_TOOL_LIST; tool <= VIEW_DEVICES_TOOL_MONTH; tool++) {
        books_answered answered = devices_answered(tool, BOOKS_OUTCOME_BAD_ARGUMENTS);
        CHECK(test, devices_open());
        CHECK(test, devices_error_is(&answered, "month: give a month as YYYY-MM.", "month: give a month as YYYY-MM.\n"));
        answered.outcome = BOOKS_OUTCOME_BROKEN;
        CHECK(test, devices_error_is(&answered, "the month-end tools are not available.", devices_not_available));
    }
}

static void t_a_text_outcome_without_text_is_the_broken_text(ctest_t *test) {
    books_answered answered = devices_answered(VIEW_DEVICES_TOOL_SET, BOOKS_OUTCOME_BAD_ARGUMENTS);
    CHECK(test, devices_open());
    CHECK(test, devices_broken_reply(&answered, "", false));
    answered.outcome = BOOKS_OUTCOME_BROKEN;
    CHECK(test, devices_broken_reply(&answered, "", false));
}

static void t_a_missing_read_is_the_broken_text(ctest_t *test) {
    books_answered answered = devices_read(VIEW_DEVICES_TOOL_LIST, "2026-11-01", true);
    static devices_capture capture;
    devices_direct without[3] = {{.without_fiscal = true}, {.without_months = true}, {.without_sales = true}};
    CHECK(test, devices_november());
    for (size_t index = 0; index < 3; index++) {
        devices_direct_run(&answered, &without[index], &capture);
        CHECK(test, replied_broken(&capture));
    }
    devices_direct_run(&answered, &(devices_direct){0}, &capture);
    CHECK(test, !replied_broken(&capture) && capture.commits == 1u);
}

static void t_a_text_length_unlike_the_tail_is_the_broken_text(ctest_t *test) {
    books_answered answered = devices_answered(VIEW_DEVICES_TOOL_LIST, BOOKS_OUTCOME_BAD_ARGUMENTS);
    static devices_capture capture;
    devices_direct given = {.tail = (const unsigned char *)"abc", .tail_bytes = 3};
    CHECK(test, devices_open());
    answered.text_bytes = 2;
    devices_direct_run(&answered, &given, &capture);
    CHECK(test, replied_broken(&capture));
    answered = devices_read(VIEW_DEVICES_TOOL_LIST, "2026-11-01", true);
    answered.text_bytes = 3;
    devices_direct_run(&answered, &given, &capture);
    CHECK(test, replied_broken(&capture));
}

static bool combination_is_broken(uint16_t tool, uint8_t outcome, uint8_t refusal, const char *tail) {
    books_answered answered = devices_answered(tool, outcome);
    answered.refusal = refusal;
    return devices_broken_reply(&answered, tail, false);
}

static void t_a_combination_the_asks_do_not_send_is_the_broken_text(ctest_t *test) {
    CHECK(test, devices_november());
    CHECK(test, combination_is_broken(VIEW_DEVICES_TOOL_SET, BOOKS_OUTCOME_READ, 0, ""));
    CHECK(test, combination_is_broken(VIEW_DEVICES_TOOL_LIST, BOOKS_OUTCOME_DONE, 0, ""));
    CHECK(test, combination_is_broken(VIEW_DEVICES_TOOL_MONTH, BOOKS_OUTCOME_REFUSED, 0, ""));
    CHECK(test, combination_is_broken(VIEW_DEVICES_TOOL_SET, BOOKS_OUTCOME_REFUSED, VIEW_DEVICES_REFUSAL_LABEL_TAKEN, ""));
    CHECK(test, combination_is_broken(VIEW_DEVICES_TOOL_SET, BOOKS_OUTCOME_REFUSED, VIEW_DEVICES_REFUSAL_PRINTED_ONLY, "x"));
    CHECK(test, combination_is_broken(VIEW_DEVICES_TOOL_SET, BOOKS_OUTCOME_REFUSED, 0, "x"));
    CHECK(test, combination_is_broken(VIEW_DEVICES_TOOL_SET, BOOKS_OUTCOME_DONE, 0, "x"));
    CHECK(test, combination_is_broken(VIEW_DEVICES_TOOL_REPORT, BOOKS_OUTCOME_REFUSED, VIEW_DEVICES_REFUSAL_LABEL_TAKEN, "x"));
    CHECK(test, combination_is_broken(VIEW_DEVICES_TOOL_REPORT, BOOKS_OUTCOME_DONE, VIEW_DEVICES_REFUSAL_PRINTED_ONLY, ""));
    CHECK(test, combination_is_broken(VIEW_DEVICES_TOOL_REPORT, BOOKS_OUTCOME_DONE, 0, "x"));
    CHECK(test, combination_is_broken(VIEW_DEVICES_TOOL_MONTH, BOOKS_OUTCOME_READ, 0, "x"));
    CHECK(test, combination_is_broken(VIEW_DEVICES_TOOL_SET, BOOKS_OUTCOME_REFUSED, 7, ""));
}

static void t_a_month_outside_the_calendar_is_the_broken_text(ctest_t *test) {
    books_answered answered = devices_read(VIEW_DEVICES_TOOL_MONTH, "2026-11-01", true);
    static devices_capture capture;
    CHECK(test, devices_november());
    answered.month_day = -1;
    devices_direct_run(&answered, &(devices_direct){0}, &capture);
    CHECK(test, replied_broken(&capture));
    answered.call.ticket.tool = VIEW_DEVICES_TOOL_LIST;
    answered.month_day = BOOKS_DAY_MAX + 1;
    devices_direct_run(&answered, &(devices_direct){0}, &capture);
    CHECK(test, replied_broken(&capture));
}

static void t_a_read_is_not_an_error(ctest_t *test) {
    books_answered answered = devices_read(VIEW_DEVICES_TOOL_MONTH, "2026-11-01", true);
    bool is_error = true;
    CHECK(test, devices_november());
    CHECK(test, devices_text(&answered, &is_error) != NULL && !is_error);
}

CTEST_SUITE("view_devices_broken",
    {"a_tool_outside_the_device_tools_is_answered_with_nothing", t_a_tool_outside_the_device_tools_is_answered_with_nothing},
    {"a_tool_outside_the_set_is_silent_for_every_outcome", t_a_tool_outside_the_set_is_silent_for_every_outcome},
    {"an_argument_error_is_the_tail_and_a_line_feed", t_an_argument_error_is_the_tail_and_a_line_feed},
    {"a_text_outcome_without_text_is_the_broken_text", t_a_text_outcome_without_text_is_the_broken_text},
    {"a_missing_read_is_the_broken_text", t_a_missing_read_is_the_broken_text},
    {"a_text_length_unlike_the_tail_is_the_broken_text", t_a_text_length_unlike_the_tail_is_the_broken_text},
    {"a_combination_the_asks_do_not_send_is_the_broken_text", t_a_combination_the_asks_do_not_send_is_the_broken_text},
    {"a_month_outside_the_calendar_is_the_broken_text", t_a_month_outside_the_calendar_is_the_broken_text},
    {"a_read_is_not_an_error", t_a_read_is_not_an_error})
