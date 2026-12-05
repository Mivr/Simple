#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_report/tests/view_report_bench.h"

enum { CUT_OFFSET = 281, CUT_NOT_SHOWN = 2 };

static void t_the_next_page_starts_where_the_cut_was(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", "2027-02", 0);
    const char *text;
    CHECK(test, vr_busy_world());
    answered.offset = CUT_OFFSET;
    text = vr_text(&answered);
    CHECK(test, strstr(text, "more not shown") == NULL);
    CHECK_EQ_U64(test, vr_rows(text), 1u + CUT_NOT_SHOWN);
    CHECK_EQ_STR(test, vr_row(text, vr_rows(text) - 1u),
                 "Not declared in 2026-11 to 2027-02 (shifts by people without a labour contract): none.");
}

static void t_an_offset_past_every_line_shows_only_the_head(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", "2027-02", 0);
    CHECK(test, vr_busy_world());
    answered.offset = 8192;
    CHECK_EQ_U64(test, vr_rows(vr_text(&answered)), 1);
}

CTEST_SUITE("view_report_offset",
            {"the_next_page_starts_where_the_cut_was", t_the_next_page_starts_where_the_cut_was},
            {"an_offset_past_every_line_shows_only_the_head", t_an_offset_past_every_line_shows_only_the_head})
