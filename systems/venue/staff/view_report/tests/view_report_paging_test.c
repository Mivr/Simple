#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_report/tests/view_report_bench.h"

static void t_a_coverage_range_pages_its_nights_by_offset(ctest_t *test) {
    staff_answered_report answered = vr_coverage_range("2026-11-01", "2026-11-30");
    CHECK(test, vr_scene(vr_local("2027-03-02", 10, 0)));
    for (int32_t night = vr_day("2026-11-01"); night <= vr_day("2026-11-30"); night++) {
        CHECK(test, vr_figures(night, (vr_cell){VENUE_MONEY_LANE_DOOR, VR_HOUR_2300}, 5, 5000));
    }
    answered.offset = 28;
    CHECK_EQ_U64(test, vr_rows(vr_text(&answered)), 3);
    answered.offset = 30;
    CHECK_EQ_U64(test, vr_rows(vr_text(&answered)), 1);
}

CTEST_SUITE("view_report_paging", {"a_coverage_range_pages_its_nights_by_offset", t_a_coverage_range_pages_its_nights_by_offset})
