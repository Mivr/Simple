#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_report/tests/view_report_bench.h"

enum { BUDGET = 24000, BUSY_NIGHTS = 120 };

static bool busy_world(void) {
    staff_contract contract = vr_contract(VR_BAR_A, STAFF_KIND_PART_TIME, "2026-10-01", 240);
    if (!vr_scene(vr_local("2027-03-02", 10, 0)) || !vr_person(VR_ANA, "Ana Petrova") || !vr_person(VR_BAR_A, "Bar A")) return false;
    if (!vr_put(&contract)) return false;
    for (unsigned night = 0; night < BUSY_NIGHTS; night++) {
        vr_shift_spec early = {1 + 2 * night, "2026-11-01", 12 + (int)night * 24, 0, 240, VR_BAR, VR_BAR_A, true};
        vr_shift_spec late = {2 + 2 * night, "2026-11-01", 18 + (int)night * 24, 0, 240, VR_BAR, VR_BAR_A, true};
        if (!vr_shift(&early) || !vr_shift(&late)) return false;
    }
    return true;
}

static size_t number_after(const char *text, const char *marker) {
    const char *found = strstr(text, marker);
    size_t value = 0;
    if (found == NULL) return 0;
    for (found += strlen(marker); *found >= '0' && *found <= '9'; found++) value = value * 10u + (size_t)(*found - '0');
    return value;
}

static void t_a_long_report_is_cut_at_the_budget_and_continues_with_offset(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", "2027-02", 0);
    size_t rows;
    size_t offset;
    size_t not_shown;
    const char *text;
    CHECK(test, busy_world());
    text = vr_text(&answered);
    rows = vr_rows(text);
    CHECK(test, strlen(text) <= BUDGET);
    CHECK(test, strstr(text, " more not shown; call again with offset ") != NULL);
    offset = number_after(text, "call again with offset ");
    not_shown = number_after(vr_row(text, rows - 1u), "");
    CHECK_EQ_U64(test, offset, rows - 2u);
    CHECK(test, not_shown > 0);
    CHECK_EQ_STR(test, vr_row(text, 0), "Labour report 2026-11 to 2027-02: 1 declared person.");
    answered.offset = 8192;
    CHECK(test, vr_rows(vr_text(&answered)) == 1);
}

static void t_the_next_page_starts_where_the_cut_was(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", "2027-02", 0);
    size_t rows;
    size_t offset;
    size_t not_shown;
    const char *text;
    CHECK(test, busy_world());
    text = vr_text(&answered);
    rows = vr_rows(text);
    offset = number_after(text, "call again with offset ");
    not_shown = number_after(vr_row(text, rows - 1u), "");
    CHECK(test, offset > 100u && offset < 1000u);
    answered.offset = (uint32_t)offset;
    text = vr_text(&answered);
    CHECK(test, strstr(text, "more not shown") == NULL);
    CHECK_EQ_U64(test, vr_rows(text), 1u + not_shown);
    CHECK_EQ_STR(test, vr_row(text, vr_rows(text) - 1u),
                 "Not declared in 2026-11 to 2027-02 (shifts by people without a labour contract): none.");
}

static void t_a_coverage_range_pages_its_nights_by_offset(ctest_t *test) {
    staff_answered_report answered = vr_coverage_range("2026-11-01", "2026-11-30");
    CHECK(test, busy_world());
    for (int32_t night = vr_day("2026-11-01"); night <= vr_day("2026-11-30"); night++) {
        CHECK(test, vr_figures(night, VENUE_MONEY_LANE_DOOR, VR_HOUR_2300, 5, 5000));
    }
    answered.offset = 28;
    CHECK_EQ_U64(test, vr_rows(vr_text(&answered)), 3);
    answered.offset = 30;
    CHECK_EQ_U64(test, vr_rows(vr_text(&answered)), 1);
}

CTEST_SUITE("view_report_budget",
            {"a_long_report_is_cut_at_the_budget_and_continues_with_offset",
             t_a_long_report_is_cut_at_the_budget_and_continues_with_offset},
            {"the_next_page_starts_where_the_cut_was", t_the_next_page_starts_where_the_cut_was},
            {"a_coverage_range_pages_its_nights_by_offset", t_a_coverage_range_pages_its_nights_by_offset})
