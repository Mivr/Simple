#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/venue/tests/venue_staff_kit.h"

enum { SERIES = 5, OTHER = 6 };

static void start(ctest_t *test) {
    CHECK(test, convert_venue_kit_reset());
    st_use();
}

static void stops(ctest_t *test, uint16_t old_type) {
    convert_report report;
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_U64(test, report.old_type, old_type);
}

static void lines_are(ctest_t *test, int index, uint16_t count) {
    for (uint16_t line = 0; line < count; line++) {
        staff_default_line shape;
        memcpy(&shape, st_tail(index, sizeof(staff_defaults)) + line * sizeof shape, sizeof shape);
        CHECK_EQ_U64(test, shape.position, line + 1u);
        CHECK_EQ_U64(test, shape.count, 1);
        CHECK_EQ_I64(test, shape.start_offset, -60);
    }
}

static void t_staged_lines_join_into_one_defaults_set(ctest_t *test) {
    st_stage_shape first = {SERIES, 0, 2, 3};
    st_stage_shape second = {SERIES, 2, 1, 3};
    staff_defaults event;
    int index;
    start(test);
    st_stage(0, &first);
    st_stage(0, &second);
    st_commit(0, SERIES, 3);
    CHECK(test, st_converted());
    CHECK_EQ_I64(test, kit_count(STAFF_SHIFTS_DEFAULTS_SET), 1);
    index = kit_find(STAFF_SHIFTS_DEFAULTS_SET, 0);
    CHECK(test, index >= 0);
    if (index < 0) return;
    memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
    CHECK_EQ_U64(test, event.line_count, 3);
    CHECK_EQ_U64(test, convert_venue_kit_records[index].bytes, sizeof event + 3 * sizeof(staff_default_line));
    lines_are(test, index, 3);
}

static void t_staged_defaults_fit_one_tail(ctest_t *test) {
    st_stage_shape first = {SERIES, 0, 8, 12};
    st_stage_shape second = {SERIES, 8, 4, 12};
    int index;
    start(test);
    st_stage(0, &first);
    st_stage(0, &second);
    st_commit(0, SERIES, 12);
    CHECK(test, st_converted());
    index = kit_find(STAFF_SHIFTS_DEFAULTS_SET, 0);
    CHECK(test, index >= 0);
    if (index < 0) return;
    CHECK_EQ_U64(test, convert_venue_kit_records[index].bytes, sizeof(staff_defaults) + STAFF_DEFAULTS_TAIL_MAX);
    lines_are(test, index, 12);
}

static void t_the_set_takes_since_utc_as_its_time(ctest_t *test) {
    st_stage_shape shape = {SERIES, 0, 1, 1};
    int index;
    start(test);
    st_stage(0, &shape);
    st_commit(0, SERIES, 1);
    CHECK(test, st_converted());
    index = kit_find(STAFF_SHIFTS_DEFAULTS_SET, 0);
    CHECK(test, index >= 0);
    if (index >= 0) CHECK_EQ_I64(test, convert_venue_kit_records[index].head.time_us, (int64_t)ST_SINCE * 1000000);
}

static void t_staged_lines_alone_write_nothing(ctest_t *test) {
    st_stage_shape shape = {SERIES, 0, 2, 2};
    start(test);
    st_stage(0, &shape);
    st_converted();
    CHECK_EQ_I64(test, kit_count(STAFF_SHIFTS_DEFAULTS_SET), 0);
}

static void t_an_empty_commit_clears_the_defaults(ctest_t *test) {
    staff_defaults event;
    int index;
    start(test);
    st_commit(0, SERIES, 0);
    CHECK(test, st_converted());
    index = kit_find(STAFF_SHIFTS_DEFAULTS_SET, 0);
    CHECK(test, index >= 0);
    if (index < 0) return;
    memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
    CHECK_EQ_U64(test, event.line_count, 0);
    CHECK_EQ_U64(test, convert_venue_kit_records[index].bytes, sizeof event);
}

static void t_staging_survives_the_end_of_a_group(ctest_t *test) {
    st_stage_shape shape = {SERIES, 0, 2, 2};
    uint32_t first;
    uint32_t second;
    start(test);
    first = kit_log_called(3, ST_NOW);
    st_stage(first, &shape);
    second = kit_log_called(3, ST_NOW + 5);
    st_commit(second, SERIES, 2);
    CHECK(test, st_converted());
    CHECK_EQ_I64(test, kit_count(STAFF_SHIFTS_DEFAULTS_SET), 1);
}

static void t_a_first_stage_restarts_the_staging(ctest_t *test) {
    st_stage_shape three = {SERIES, 0, 3, 3};
    st_stage_shape two = {SERIES, 0, 2, 2};
    start(test);
    st_stage(0, &three);
    st_stage(0, &two);
    st_commit(0, SERIES, 3);
    stops(test, OLD_SHIFTS_DEFAULTS_SET);
    start(test);
    st_stage(0, &three);
    st_stage(0, &two);
    st_commit(0, SERIES, 2);
    CHECK(test, st_converted());
}

static void t_a_commit_for_another_series_stops(ctest_t *test) {
    st_stage_shape shape = {SERIES, 0, 2, 2};
    start(test);
    st_stage(0, &shape);
    st_commit(0, OTHER, 2);
    stops(test, OLD_SHIFTS_DEFAULTS_SET);
}

static void t_a_commit_of_lines_not_all_staged_stops(ctest_t *test) {
    st_stage_shape shape = {SERIES, 0, 2, 3};
    start(test);
    st_stage(0, &shape);
    st_commit(0, SERIES, 3);
    stops(test, OLD_SHIFTS_DEFAULTS_SET);
}

static void t_more_than_twelve_heads_stop(ctest_t *test) {
    old_shifts_stage_t old;
    start(test);
    memset(&old, 0, sizeof old);
    st_event(old.series, SERIES);
    old.count = 2;
    old.total = 2;
    old.line[0] = (old_shifts_line_t){1, 7, 0, 60};
    old.line[1] = (old_shifts_line_t){2, 6, 0, 60};
    kit_log(OLD_SHIFTS_DEFAULTS_STAGED, 0, &old, sizeof old);
    st_commit(0, SERIES, 2);
    stops(test, OLD_SHIFTS_DEFAULTS_SET);
}

static void t_a_stage_the_old_fold_refused_stops(ctest_t *test) {
    st_stage_shape past = {SERIES, 2, 2, 3};
    st_stage_shape none = {SERIES, 0, 0, 3};
    st_stage_shape big = {SERIES, 0, 2, 13};
    start(test);
    st_stage(0, &past);
    stops(test, OLD_SHIFTS_DEFAULTS_STAGED);
    start(test);
    st_stage(0, &none);
    stops(test, OLD_SHIFTS_DEFAULTS_STAGED);
    start(test);
    st_stage(0, &big);
    stops(test, OLD_SHIFTS_DEFAULTS_STAGED);
}

CTEST_SUITE("venue_defaults", {"staged_lines_join_into_one_defaults_set", t_staged_lines_join_into_one_defaults_set},
            {"staged_defaults_fit_one_tail", t_staged_defaults_fit_one_tail},
            {"the_set_takes_since_utc_as_its_time", t_the_set_takes_since_utc_as_its_time},
            {"staged_lines_alone_write_nothing", t_staged_lines_alone_write_nothing},
            {"an_empty_commit_clears_the_defaults", t_an_empty_commit_clears_the_defaults},
            {"staging_survives_the_end_of_a_group", t_staging_survives_the_end_of_a_group},
            {"a_first_stage_restarts_the_staging", t_a_first_stage_restarts_the_staging},
            {"a_commit_for_another_series_stops", t_a_commit_for_another_series_stops},
            {"a_commit_of_lines_not_all_staged_stops", t_a_commit_of_lines_not_all_staged_stops},
            {"more_than_twelve_heads_stop", t_more_than_twelve_heads_stop},
            {"a_stage_the_old_fold_refused_stops", t_a_stage_the_old_fold_refused_stops})
