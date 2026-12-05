#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_report/tests/view_report_bench.h"

enum { BUDGET = 24000, CUT_OFFSET = 281, CUT_NOT_SHOWN = 2 };

static void t_a_long_report_is_cut_at_the_budget_and_continues_with_offset(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", "2027-02", 0);
    size_t rows;
    const char *text;
    CHECK(test, vr_busy_world());
    text = vr_text(&answered);
    rows = vr_rows(text);
    CHECK(test, strlen(text) <= BUDGET);
    CHECK(test, strstr(text, " more not shown; call again with offset ") != NULL);
    CHECK_EQ_U64(test, vr_number_after(text, "call again with offset "), rows - 2u);
    CHECK_EQ_U64(test, vr_number_after(vr_row(text, rows - 1u), ""), CUT_NOT_SHOWN);
    CHECK_EQ_U64(test, vr_number_after(text, "call again with offset "), CUT_OFFSET);
    CHECK_EQ_STR(test, vr_row(text, 0), "Labour report 2026-11 to 2027-02: 1 declared person.");
}

CTEST_SUITE("view_report_budget",
            {"a_long_report_is_cut_at_the_budget_and_continues_with_offset",
             t_a_long_report_is_cut_at_the_budget_and_continues_with_offset})
