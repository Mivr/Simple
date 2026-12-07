#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_pnl/tests/view_pnl_bench.h"

static bool silent(uint16_t tool, uint8_t outcome) {
    books_answered answered = view_pnl_vp_answered(tool, outcome);
    return view_pnl_vp_deliver(&answered, "", 0, false) == EVTEST_OK && vp_outputs() == 0u;
}

static void t_a_tool_outside_sixteen_and_seventeen_gets_no_reply(ctest_t *test) {
    static const uint16_t tools[] = {0, 4, 5, 9, 10, 11, 12, 15, 18, 19, 20, 21, 100, CALL_TOOL_MAX};
    CHECK(test, vp_open());
    for (size_t place = 0; place < sizeof tools / sizeof tools[0]; place++) {
        for (uint8_t outcome = BOOKS_OUTCOME_READ; outcome <= BOOKS_OUTCOME_BROKEN; outcome++) {
            CHECK(test, silent(tools[place], outcome));
        }
    }
}

static void t_a_text_outcome_prints_its_text_as_an_error(ctest_t *test) {
    books_answered answered = view_pnl_vp_answered(VIEW_PNL_TOOL_PNL, BOOKS_OUTCOME_BAD_ARGUMENTS);
    CHECK(test, vp_open());
    CHECK(test, vp_error_is(&answered, "view: give accounting, real or both.", "view: give accounting, real or both.\n"));
    answered = view_pnl_vp_answered(VIEW_PNL_TOOL_CLASS, BOOKS_OUTCOME_BAD_ARGUMENTS);
    CHECK(test, vp_error_is(&answered, "eik: give 9 or 13 digits of a valid EIK.", "eik: give 9 or 13 digits of a valid EIK.\n"));
    answered = view_pnl_vp_answered(VIEW_PNL_TOOL_CLASS, BOOKS_OUTCOME_BROKEN);
    CHECK(test, vp_error_is(&answered, "the books are broken", "the books are broken\n"));
}

static void t_a_text_outcome_without_a_text_is_not_available(ctest_t *test) {
    CHECK(test, vp_open());
    for (uint16_t tool = VIEW_PNL_TOOL_CLASS; tool <= VIEW_PNL_TOOL_PNL; tool++) {
        books_answered answered = view_pnl_vp_answered(tool, BOOKS_OUTCOME_BROKEN);
        CHECK(test, vp_broken_reply(&answered, "", false));
        answered = view_pnl_vp_answered(tool, BOOKS_OUTCOME_BAD_ARGUMENTS);
        CHECK(test, vp_broken_reply(&answered, "", true));
    }
}

static void t_an_outcome_that_does_not_fit_the_tool_is_not_available(ctest_t *test) {
    books_answered answered = view_pnl_vp_answered(VIEW_PNL_TOOL_PNL, BOOKS_OUTCOME_DONE);
    CHECK(test, vp_open());
    CHECK(test, vp_broken_reply(&answered, "", false));
    answered = view_pnl_vp_answered(VIEW_PNL_TOOL_PNL, BOOKS_OUTCOME_REFUSED);
    CHECK(test, vp_broken_reply(&answered, "", false));
    answered = vp_class_answer(BOOKS_OUTCOME_READ, 1);
    CHECK(test, vp_broken_reply(&answered, "204000028", false));
}

static void t_a_pnl_query_that_is_not_valid_is_not_available(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_BOTH);
    CHECK(test, vp_open());
    CHECK(test, vp_broken_reply(&answered, "tail", false));
    answered = vp_pnl("2026-11-01", 0);
    CHECK(test, vp_broken_reply(&answered, "", false));
    answered = vp_pnl("2026-11-02", BOOKS_VIEW_REAL);
    CHECK(test, vp_broken_reply(&answered, "", false));
}

static bool direct_broken(const books_answered *answered, const vp_direct *given) {
    static vp_capture capture;
    core_str_t text;
    bool is_error = false;
    vp_direct_run(answered, given, &capture);
    if (capture.commits != 1u || capture.reserved_kind != BOOKS_CALL_REPLY) return false;
    return vp_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error) && is_error &&
           text.len == strlen(vp_not_available) && memcmp(text.ptr, vp_not_available, text.len) == 0;
}

static void t_a_missing_read_or_scratch_is_not_available(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_BOTH);
    books_answered class_answer = vp_class_answer(BOOKS_OUTCOME_DONE, BOOKS_CLASS_STOCK);
    vp_direct given = {0};
    CHECK(test, vp_open());
    for (size_t place = 0; place < VP_READS; place++) {
        memset(&given, 0, sizeof given);
        given.without[place] = true;
        CHECK(test, direct_broken(&answered, &given));
        given.tail = (const unsigned char *)"204000028";
        given.tail_bytes = 9;
        class_answer.text_bytes = 9;
        CHECK(test, direct_broken(&class_answer, &given));
    }
    memset(&given, 0, sizeof given);
    given.without_scratch = true;
    CHECK(test, direct_broken(&answered, &given));
}

static void t_a_month_outside_the_books_years_is_not_available(ctest_t *test) {
    books_answered answered = vp_pnl("2099-12-01", BOOKS_VIEW_REAL);
    vp_direct given = {0};
    CHECK(test, vp_open());
    answered.month_day = BOOKS_DAY_MAX + 31;
    CHECK(test, direct_broken(&answered, &given));
    answered.month_day = 0;
    CHECK(test, direct_broken(&answered, &given));
    answered.month_day = BOOKS_DAY_MIN - 1;
    CHECK(test, direct_broken(&answered, &given));
    answered = vp_pnl("2026-11-01", BOOKS_VIEW_BOTH + 1);
    CHECK(test, direct_broken(&answered, &given));
}

static void t_a_text_length_that_is_not_the_tail_is_not_available(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_BOTH);
    vp_direct given = {0};
    CHECK(test, vp_open());
    answered.text_bytes = 3;
    CHECK(test, direct_broken(&answered, &given));
    answered = view_pnl_vp_answered(VIEW_PNL_TOOL_PNL, BOOKS_OUTCOME_BAD_ARGUMENTS);
    answered.text_bytes = 2;
    given.tail = (const unsigned char *)"abc";
    given.tail_bytes = 3;
    CHECK(test, direct_broken(&answered, &given));
}

CTEST_SUITE("view_pnl_basic", {"a_tool_outside_sixteen_and_seventeen_gets_no_reply", t_a_tool_outside_sixteen_and_seventeen_gets_no_reply},
            {"a_text_outcome_prints_its_text_as_an_error", t_a_text_outcome_prints_its_text_as_an_error},
            {"a_text_outcome_without_a_text_is_not_available", t_a_text_outcome_without_a_text_is_not_available},
            {"an_outcome_that_does_not_fit_the_tool_is_not_available", t_an_outcome_that_does_not_fit_the_tool_is_not_available},
            {"a_pnl_query_that_is_not_valid_is_not_available", t_a_pnl_query_that_is_not_valid_is_not_available},
            {"a_missing_read_or_scratch_is_not_available", t_a_missing_read_or_scratch_is_not_available},
            {"a_month_outside_the_books_years_is_not_available", t_a_month_outside_the_books_years_is_not_available},
            {"a_text_length_that_is_not_the_tail_is_not_available", t_a_text_length_that_is_not_the_tail_is_not_available})
