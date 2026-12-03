#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/notify_view/tests/notify_view_bench.h"

enum { BUDGET = 24000, RESERVE = 128, MANY = 400 };

static bool open_many(size_t count) {
    return view_bench_open() && view_bench_raise_many(count, view_bench_local("2026-12-01", 8, 0)) == (uint32_t)count;
}

static size_t lines_before_the_more_line(const char *text) {
    size_t lines = view_bench_lines(text);
    for (size_t place = 1; place < lines; place++) {
        if (strstr(view_bench_line(text, place), " not shown; call again with offset ") != NULL) return place - 1u;
    }
    return lines;
}

static void t_the_budget_line_appears_at_the_old_place(ctest_t *test) {
    notify_answered list = view_bench_open_list(0);
    const char *text;
    size_t shown;
    CHECK(test, open_many(MANY));
    text = view_bench_ok(&list);
    shown = lines_before_the_more_line(text);
    CHECK(test, shown > 100 && shown < MANY);
    CHECK(test, strstr(view_bench_line(text, shown + 1u), " not shown; call again with offset ") != NULL);
    CHECK_EQ_U64(test, view_bench_lines(text), shown + 2u);
    CHECK(test, view_bench_text_len() <= BUDGET);
}

static void t_the_warnings_are_kept_out_of_the_lines_budget(ctest_t *test) {
    notify_answered list = view_bench_open_list(0);
    const char *text;
    size_t plain;
    CHECK(test, open_many(MANY));
    plain = lines_before_the_more_line(view_bench_ok(&list));
    view_bench_note_room(10);
    text = view_bench_ok(&list);
    CHECK(test, lines_before_the_more_line(text) <= plain);
    CHECK(test, view_bench_text_len() <= BUDGET);
    CHECK_EQ_STR(test, view_bench_line(text, view_bench_lines(text) - 1u), "Warning: room for 10 more bytes of notes.");
}

static size_t first_lines_bytes(const char *text, size_t count) {
    size_t bytes = 0;
    for (size_t place = 0; place <= count; place++) bytes += strlen(view_bench_line(text, place)) + 1u;
    return bytes;
}

static void shorten_titles(size_t bytes) {
    for (uint32_t place = MANY; place >= 1u && bytes > 0u; place--) {
        alerts_record *record = &view_bench_list_mut()->records[place - 1u];
        size_t cut = bytes < record->title_bytes ? bytes : record->title_bytes;
        record->title_bytes = (uint8_t)(record->title_bytes - cut);
        bytes -= cut;
    }
}

static void t_a_line_ending_exactly_at_the_limit_is_still_shown(ctest_t *test) {
    notify_answered list = view_bench_open_list(0);
    const char *text;
    size_t shown;
    size_t overshoot;
    CHECK(test, open_many(MANY));
    text = view_bench_ok(&list);
    shown = lines_before_the_more_line(text);
    overshoot = first_lines_bytes(text, shown) + strlen(view_bench_line(text, shown)) + 1u - (BUDGET - RESERVE);
    shorten_titles(overshoot);
    text = view_bench_ok(&list);
    CHECK_EQ_U64(test, lines_before_the_more_line(text), shown + 1u);
}

static void t_the_largest_page_stays_within_the_text_budget(ctest_t *test) {
    notify_answered list = view_bench_listing(NOTIFY_SHOW_ALL, 0, NOTIFY_VIEW_NO_UPPER_DAY, 0);
    static view_bench_run run;
    core_str_t text;
    bool is_error = true;
    CHECK(test, open_many(NOTIFY_CAP));
    for (uint32_t place = 0; place < NOTIFY_CAP; place++) {
        alerts_record *record = &view_bench_list_mut()->records[place];
        memset(record->title, 'x', NOTIFY_TITLE_MAX);
        record->title_bytes = NOTIFY_TITLE_MAX;
        record->amount_cents = INT64_MIN;
        record->night = INT32_MAX;
        record->kind = place % 2u == 0u ? NOTIFY_KIND_LABOUR_FINDING : NOTIFY_KIND_CLOSED_CHANGED;
    }
    run.reads = 2;
    CHECK(test, view_bench_run_is(&list, "", 0, &run) && view_bench_run_text(&run, &text, &is_error));
    CHECK(test, !is_error && text.len <= BUDGET && text.len > BUDGET - 2 * RESERVE - 600);
    CHECK(test, run.reserved_bytes <= CALL_REPLY_BYTES + ROWS_TAIL_MAX);
}

CTEST_SUITE("notify_view_budget",
            {"the_budget_line_appears_at_the_old_place", t_the_budget_line_appears_at_the_old_place},
            {"the_warnings_are_kept_out_of_the_lines_budget", t_the_warnings_are_kept_out_of_the_lines_budget},
            {"the_largest_page_stays_within_the_text_budget", t_the_largest_page_stays_within_the_text_budget},
            {"a_line_ending_exactly_at_the_limit_is_still_shown", t_a_line_ending_exactly_at_the_limit_is_still_shown})
