#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_records/tests/view_records_bench.h"

enum { ROWS = 256, LIMIT = VIEW_RECORDS_TEXT_BUDGET - VIEW_RECORDS_NOT_SHOWN_RESERVE };

static const char kScheduleHeader[] = "person;contract;date;start;end;position;worked;night;converted;approved_on\n";

static size_t line_bytes(const char *text) {
    const char *end = strchr(text, '\n');
    return end == NULL ? 0u : (size_t)(end - text) + 1u;
}

static bool long_scene(void) {
    static staff_schedule_row rows[ROWS];
    char name[64];
    memset(name, 'x', 60);
    name[60] = 0;
    for (unsigned index = 0; index < ROWS; index++) rows[index] = rb_schedule_row("2026-12-04", 21, 360, RB_ALEX);
    return rb_scene() && (rb_person(RB_ALEX, name, "alex@example.com", true), true) &&
           rb_approval(rb_day("2026-12-01"), rows, ROWS) && rb_publish();
}

static void t_a_long_schedule_is_cut_before_the_budget_with_a_closing_line(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_SCHEDULE, "2026-12-01", 0);
    core_str_t shown;
    bool is_error = true;
    char closing[80];
    size_t header = strlen(kScheduleHeader);
    size_t row;
    size_t fit;
    CHECK(test, long_scene());
    CHECK(test, rb_deliver(&answered, "", rb_local("2026-12-20", 12, 0), false) == EVTEST_OK && rb_rendered(&shown, &is_error));
    row = line_bytes(shown.ptr + header);
    fit = (LIMIT - header) / row;
    (void)snprintf(closing, sizeof closing, "%u more rows not shown; call again with offset %u.\n", (unsigned)(ROWS - fit), (unsigned)fit);
    CHECK(test, fit < ROWS && fit > 10u);
    CHECK_EQ_U64(test, shown.len, header + fit * row + strlen(closing));
    CHECK(test, memcmp(shown.ptr + header + fit * row, closing, strlen(closing)) == 0);
    CHECK(test, header + (fit + 1u) * row > LIMIT);
}

static void t_the_next_page_starts_where_the_closing_line_says(ctest_t *test) {
    staff_answered_records first = rb_export_answer(STAFF_PART_SCHEDULE, "2026-12-01", 0);
    staff_answered_records second;
    core_str_t shown;
    bool is_error = true;
    size_t header = strlen(kScheduleHeader);
    size_t row;
    size_t fit;
    CHECK(test, long_scene());
    CHECK(test, rb_deliver(&first, "", rb_local("2026-12-20", 12, 0), false) == EVTEST_OK && rb_rendered(&shown, &is_error));
    row = line_bytes(shown.ptr + header);
    fit = (LIMIT - header) / row;
    second = rb_export_answer(STAFF_PART_SCHEDULE, "2026-12-01", (uint32_t)fit);
    CHECK(test, rb_deliver(&second, "", rb_local("2026-12-20", 12, 0), false) == EVTEST_OK && rb_rendered(&shown, &is_error));
    CHECK_EQ_U64(test, shown.len, header + (ROWS - fit) * row);
}

static void t_an_offset_past_the_rows_shows_the_header_alone(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_SCHEDULE, "2026-12-01", ROWS);
    CHECK(test, long_scene());
    CHECK(test, rb_says(&answered, "", kScheduleHeader));
}

static void t_an_offset_skips_that_many_rows(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_SCHEDULE, "2026-12-01", 2);
    staff_schedule_row rows[3];
    char expected[200];
    rows[0] = rb_schedule_row("2026-12-04", 21, 360, RB_ALEX);
    rows[1] = rb_schedule_row("2026-12-05", 21, 360, RB_SAM);
    rows[2] = rb_schedule_row("2026-12-06", 21, 360, RB_KIM);
    CHECK(test, rb_scene() && rb_approval(rb_day("2026-12-01"), rows, 3) && rb_publish());
    (void)snprintf(expected, sizeof expected, "%sKim Sample;;2026-12-06;21:00;03:00;barman;6:00;5:00;6:43;\n", kScheduleHeader);
    CHECK(test, rb_says(&answered, "", expected));
}

static void t_a_name_with_a_separator_or_a_quote_is_quoted(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_SCHEDULE, "2026-12-01", 0);
    staff_schedule_row rows[3];
    rows[0] = rb_schedule_row("2026-12-04", 21, 360, RB_ALEX);
    rows[1] = rb_schedule_row("2026-12-04", 21, 360, RB_SAM);
    rows[2] = rb_schedule_row("2026-12-04", 21, 360, RB_KIM);
    CHECK(test, rb_scene() && (rb_person(RB_ALEX, "Ann; \"Al\" Ex", "a@example.com", true), true));
    rb_person(RB_SAM, "Sam\nSample", "s@example.com", true);
    rb_person(RB_KIM, "\"", "k@example.com", true);
    CHECK(test, rb_approval(rb_day("2026-12-01"), rows, 3) && rb_publish());
    CHECK(test, rb_contains(&answered, "\n\"Ann; \"\"Al\"\" Ex\";;2026-12-04;"));
    CHECK(test, rb_contains(&answered, "\n\"Sam\nSample\";;2026-12-04;"));
    CHECK(test, rb_contains(&answered, "\n\"\"\"\";;2026-12-04;"));
}

static void t_a_person_nobody_knows_is_written_by_number(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_SCHEDULE, "2026-12-01", 0);
    staff_schedule_row row = rb_schedule_row("2026-12-04", 21, 360, 77);
    CHECK(test, rb_scene() && rb_approval(rb_day("2026-12-01"), &row, 1) && rb_publish());
    CHECK(test, rb_contains(&answered, "\nperson 77;;2026-12-04;21:00;03:00;barman;"));
}

static void t_a_separator_in_a_position_is_quoted_and_an_unset_one_numbered(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_SCHEDULE, "2026-12-01", 0);
    staff_schedule_row rows[2];
    rows[0] = rb_schedule_row("2026-12-04", 21, 360, RB_ALEX);
    rows[1] = rb_schedule_row("2026-12-04", 21, 360, RB_ALEX);
    rows[0].position = RB_DJ;
    rows[1].position = 21;
    CHECK(test, rb_scene() && rb_position(RB_DJ, "d;j", 100) && rb_approval(rb_day("2026-12-01"), rows, 2));
    CHECK(test, rb_publish());
    CHECK(test, rb_contains(&answered, ";21:00;03:00;\"d;j\";"));
    CHECK(test, rb_contains(&answered, ";21:00;03:00;position 21;"));
}

typedef struct {
    unsigned long_rows;
    unsigned short_rows;
    size_t short_name;
} exact_plan;

static exact_plan find_plan(void) {
    size_t total = (size_t)LIMIT - strlen(kScheduleHeader);
    exact_plan plan = {0, 0, 0};
    for (unsigned count = 200; count < 216u && plan.short_rows == 0u; count++) {
        size_t rest = total - (size_t)count * 111u;
        for (unsigned many = 1; many < 6u && plan.short_rows == 0u; many++) {
            if (rest % many != 0u || rest / many < 49u || rest / many > 111u) continue;
            plan = (exact_plan){count, many, rest / many - 48u};
        }
    }
    return plan;
}

static bool stage_exact(const exact_plan *plan, unsigned extra, staff_schedule_row *rows) {
    char name[64];
    unsigned count = plan->long_rows + plan->short_rows + extra;
    memset(name, 'x', 63);
    name[63] = 0;
    if (!rb_scene()) return false;
    rb_person(RB_ALEX, name, "alex@example.com", true);
    name[plan->short_name] = 0;
    rb_person(RB_SAM, name, "sam@example.com", true);
    for (unsigned index = 0; index < count; index++) {
        rows[index] = rb_schedule_row("2026-12-04", 21, 360, index < plan->long_rows ? RB_ALEX : RB_SAM);
    }
    return rb_approval(rb_day("2026-12-01"), rows, (uint16_t)count);
}

static void t_a_schedule_that_fills_the_budget_exactly_is_shown_whole(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_SCHEDULE, "2026-12-01", 0);
    static staff_schedule_row rows[ROWS];
    exact_plan plan = find_plan();
    core_str_t shown;
    bool is_error = true;
    CHECK(test, plan.short_rows > 0u && stage_exact(&plan, 0, rows) && rb_publish());
    CHECK(test, rb_deliver(&answered, "", rb_local("2026-12-20", 12, 0), false) == EVTEST_OK && rb_rendered(&shown, &is_error));
    CHECK_EQ_U64(test, shown.len, LIMIT);
    CHECK(test, strstr(shown.ptr, "more rows") == NULL);
}

static void t_one_row_past_the_budget_is_left_to_the_next_page(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_SCHEDULE, "2026-12-01", 0);
    static staff_schedule_row rows[ROWS];
    exact_plan plan = find_plan();
    char closing[80];
    CHECK(test, plan.short_rows > 0u && stage_exact(&plan, 1, rows) && rb_publish());
    (void)snprintf(closing, sizeof closing, "1 more rows not shown; call again with offset %u.\n", plan.long_rows + plan.short_rows);
    CHECK(test, rb_deliver(&answered, "", rb_local("2026-12-20", 12, 0), false) == EVTEST_OK && rb_last_ends_with(closing));
}

CTEST_SUITE("view_records_page",
            {"a_long_schedule_is_cut_before_the_budget_with_a_closing_line", t_a_long_schedule_is_cut_before_the_budget_with_a_closing_line},
            {"the_next_page_starts_where_the_closing_line_says", t_the_next_page_starts_where_the_closing_line_says},
            {"an_offset_past_the_rows_shows_the_header_alone", t_an_offset_past_the_rows_shows_the_header_alone},
            {"an_offset_skips_that_many_rows", t_an_offset_skips_that_many_rows},
            {"a_schedule_that_fills_the_budget_exactly_is_shown_whole", t_a_schedule_that_fills_the_budget_exactly_is_shown_whole},
            {"one_row_past_the_budget_is_left_to_the_next_page", t_one_row_past_the_budget_is_left_to_the_next_page},
            {"a_name_with_a_separator_or_a_quote_is_quoted", t_a_name_with_a_separator_or_a_quote_is_quoted},
            {"a_person_nobody_knows_is_written_by_number", t_a_person_nobody_knows_is_written_by_number},
            {"a_separator_in_a_position_is_quoted_and_an_unset_one_numbered",
             t_a_separator_in_a_position_is_quoted_and_an_unset_one_numbered})
