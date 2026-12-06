#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_status/tests/view_status_bench.h"

static const uint16_t owned[] = {VIEW_STATUS_TOOL_STATUS, VIEW_STATUS_TOOL_CONFIRM, VIEW_STATUS_TOOL_CLOSE, VIEW_STATUS_TOOL_REOPEN};

static bool world(void) {
    status_account_seed wallet = {.label = "wallet-eur", .opened = "2026-10-01", .currency = STATUS_EUR};
    if (!status_open()) return false;
    status_set_now("2026-12-06", 36000);
    status_person(STATUS_PERSON, "Example Person");
    return status_account(&wallet) == 1;
}

static bool owns(uint16_t tool) {
    return tool == VIEW_STATUS_TOOL_STATUS || tool == VIEW_STATUS_TOOL_CONFIRM || tool == VIEW_STATUS_TOOL_CLOSE ||
           tool == VIEW_STATUS_TOOL_REOPEN;
}

static bool silent(uint16_t tool, uint8_t outcome, bool stored) {
    books_answered answered = status_answered(tool, outcome);
    return status_deliver(&answered, "", 0, stored) == EVTEST_OK && status_outputs() == 0u;
}

static void t_a_tool_outside_this_set_gets_no_reply(ctest_t *test) {
    CHECK(test, world());
    for (uint16_t tool = 1; tool < BOOKS_TOOLS; tool++) {
        if (owns(tool)) continue;
        for (uint8_t outcome = BOOKS_OUTCOME_READ; outcome <= BOOKS_OUTCOME_BROKEN; outcome++) CHECK(test, silent(tool, outcome, false));
    }
    CHECK(test, silent(VIEW_STATUS_TOOL_STATUS - 1, BOOKS_OUTCOME_READ, true));
    CHECK(test, silent(VIEW_STATUS_TOOL_REOPEN + 1, BOOKS_OUTCOME_BROKEN, true));
}

static void t_a_direct_call_for_a_tool_outside_this_set_is_silent(ctest_t *test) {
    static status_capture capture;
    status_direct given = {.tail = (const unsigned char *)"abc", .tail_bytes = 3};
    CHECK(test, world());
    for (uint16_t tool = 12; tool <= 18; tool++) {
        books_answered answered = status_answered(tool, BOOKS_OUTCOME_BAD_ARGUMENTS);
        answered.text_bytes = 3;
        status_direct_run(&answered, &given, &capture);
        CHECK_EQ_U64(test, capture.reserves, 0);
        CHECK_EQ_U64(test, capture.commits, 0);
    }
}

static void t_an_argument_text_is_the_reply_for_every_tool_of_the_set(ctest_t *test) {
    CHECK(test, world());
    for (size_t place = 0; place < sizeof owned / sizeof owned[0]; place++) {
        books_answered answered = status_answered(owned[place], BOOKS_OUTCOME_BAD_ARGUMENTS);
        CHECK(test, status_error_is(&answered, "month: give a month as YYYY-MM.", "month: give a month as YYYY-MM.\n"));
        answered.outcome = BOOKS_OUTCOME_BROKEN;
        CHECK(test, status_error_is(&answered, "the month-end tools are not available.", status_not_available));
    }
}

static void t_a_text_answer_without_text_is_the_broken_text(ctest_t *test) {
    CHECK(test, world());
    for (size_t place = 0; place < sizeof owned / sizeof owned[0]; place++) {
        books_answered answered = status_answered(owned[place], BOOKS_OUTCOME_BAD_ARGUMENTS);
        if (owned[place] == VIEW_STATUS_TOOL_CLOSE) continue;
        CHECK(test, status_broken_reply(&answered, "", false));
        answered.outcome = BOOKS_OUTCOME_BROKEN;
        CHECK(test, status_broken_reply(&answered, "", true));
    }
}

static void t_a_length_that_is_not_the_text_is_the_broken_text(ctest_t *test) {
    static status_capture capture;
    status_direct given = {.tail = (const unsigned char *)"abc", .tail_bytes = 3};
    books_answered answered = status_answered(VIEW_STATUS_TOOL_STATUS, BOOKS_OUTCOME_BAD_ARGUMENTS);
    core_str_t text;
    bool is_error = false;
    CHECK(test, world());
    answered.text_bytes = 2;
    status_direct_run(&answered, &given, &capture);
    CHECK(test, status_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error));
    CHECK(test, is_error && text.len == strlen(status_not_available) && memcmp(text.ptr, status_not_available, text.len) == 0);
}

static void t_an_outcome_the_tool_never_gives_is_the_broken_text(ctest_t *test) {
    CHECK(test, world());
    books_answered read = status_answered(VIEW_STATUS_TOOL_CONFIRM, BOOKS_OUTCOME_READ);
    books_answered done = status_answered(VIEW_STATUS_TOOL_STATUS, BOOKS_OUTCOME_DONE);
    books_answered unchanged = status_answered(VIEW_STATUS_TOOL_CLOSE, BOOKS_OUTCOME_UNCHANGED);
    CHECK(test, status_broken_reply(&read, "", false));
    CHECK(test, status_broken_reply(&done, "", false));
    CHECK(test, status_broken_reply(&unchanged, "", false));
}

static void t_a_tail_that_does_not_belong_is_the_broken_text(ctest_t *test) {
    static char long_note[80];
    static books_answered status, closing, reopened, confirmed;
    status = status_read("2026-11-01");
    closing = status_answered(VIEW_STATUS_TOOL_CLOSE, BOOKS_OUTCOME_REFUSED);
    reopened = status_answered(VIEW_STATUS_TOOL_REOPEN, BOOKS_OUTCOME_DONE);
    confirmed = status_answered(VIEW_STATUS_TOOL_CONFIRM, BOOKS_OUTCOME_UNCHANGED);
    memset(long_note, 'x', sizeof long_note);
    long_note[sizeof long_note - 1u] = 0;
    CHECK(test, world());
    CHECK(test, status_broken_reply(&status, "tail", false));
    CHECK(test, status_broken_reply(&closing, "tail", false));
    CHECK(test, status_broken_reply(&reopened, "", false));
    long_note[VIEW_STATUS_NOTE_MAX + 1] = 0;
    CHECK(test, status_broken_reply(&reopened, long_note, false));
    long_note[VIEW_STATUS_NOTE_MAX] = 0;
    reopened.month_day = status_day("2026-11-01");
    CHECK(test, strstr(status_says(&reopened, long_note), "Reopened 2026-11 (reopen 0): xxxx") != NULL);
    long_note[BOOKS_MARK_NOTE_MAX + 1] = 0;
    CHECK(test, status_broken_reply(&confirmed, long_note, false));
}

static bool direct_broken(const books_answered *answered, const status_direct *given) {
    static status_capture capture;
    core_str_t text;
    bool is_error = false;
    status_direct_run(answered, given, &capture);
    if (capture.reserves != 1u || capture.commits != 1u || capture.reserved_kind != BOOKS_CALL_REPLY) return false;
    if (!status_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error)) return false;
    return is_error && text.len == strlen(status_not_available) && memcmp(text.ptr, status_not_available, text.len) == 0;
}

static void t_a_missing_selector_is_the_broken_text(ctest_t *test) {
    status_direct plain = {.tail = (const unsigned char *)""};
    status_direct without[5];
    CHECK(test, world());
    for (size_t index = 0; index < 5u; index++) without[index] = plain;
    without[0].without_scratch = true;
    without[1].without_book = true;
    without[2].without_months = true;
    without[3].without_venue = true;
    without[4].without_fiscal = true;
    for (size_t place = 0; place < sizeof owned / sizeof owned[0]; place++) {
        books_answered answered = status_answered(owned[place], owned[place] == VIEW_STATUS_TOOL_STATUS ? BOOKS_OUTCOME_READ : BOOKS_OUTCOME_DONE);
        answered.month_day = status_day("2026-11-01");
        for (size_t index = 0; index < 5u; index++) CHECK(test, direct_broken(&answered, &without[index]));
    }
}

static void t_the_kit_and_a_direct_call_give_the_same_reply(ctest_t *test) {
    static status_capture capture;
    books_answered answered = status_read("2026-11-01");
    status_direct given = {.tail = (const unsigned char *)""};
    core_str_t text;
    bool is_error = false;
    CHECK(test, world());
    status_direct_run(&answered, &given, &capture);
    CHECK(test, status_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error));
    CHECK_EQ_U64(test, status_deliver(&answered, "", 0, true), EVTEST_OK);
    CHECK_EQ_U64(test, status_outputs(), 1);
    CHECK(test, strncmp(status_says(&answered, ""), text.ptr, text.len) == 0);
}

CTEST_SUITE("view_status_text", {"a_tool_outside_this_set_gets_no_reply", t_a_tool_outside_this_set_gets_no_reply},
            {"a_direct_call_for_a_tool_outside_this_set_is_silent", t_a_direct_call_for_a_tool_outside_this_set_is_silent},
            {"an_argument_text_is_the_reply_for_every_tool_of_the_set", t_an_argument_text_is_the_reply_for_every_tool_of_the_set},
            {"a_text_answer_without_text_is_the_broken_text", t_a_text_answer_without_text_is_the_broken_text},
            {"a_length_that_is_not_the_text_is_the_broken_text", t_a_length_that_is_not_the_text_is_the_broken_text},
            {"an_outcome_the_tool_never_gives_is_the_broken_text", t_an_outcome_the_tool_never_gives_is_the_broken_text},
            {"a_tail_that_does_not_belong_is_the_broken_text", t_a_tail_that_does_not_belong_is_the_broken_text},
            {"a_missing_selector_is_the_broken_text", t_a_missing_selector_is_the_broken_text},
            {"the_kit_and_a_direct_call_give_the_same_reply", t_the_kit_and_a_direct_call_give_the_same_reply})
