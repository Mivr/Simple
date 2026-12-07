#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/notify_view/tests/notify_view_bench.h"

enum { NEARLY_FULL_FREE = 204, LOW_ROOM = 13107, FULL_NOTES = 737 };

static const char full_warning[] = "Warning: the notification list is full (2048); new notifications are not recorded.";

static bool open_with(size_t count) {
    return view_bench_open() && view_bench_raise_many(count, view_bench_local("2026-12-01", 8, 0)) == (uint32_t)count;
}

static const char *listing_from(uint16_t offset, uint8_t show) {
    notify_answered list = view_bench_listing(show, 0, NOTIFY_VIEW_NO_UPPER_DAY, offset);
    return view_bench_ok(&list);
}

static const char *last_line(void) {
    const char *text = listing_from(2048, NOTIFY_SHOW_OPEN);
    return view_bench_line(text, view_bench_lines(text) - 1u);
}

static bool reserve_notes(size_t full, uint16_t rest) {
    for (size_t place = 1; place <= full; place++) {
        if (!view_bench_close_reserving((uint32_t)place, 160)) return false;
    }
    return rest == 0 || view_bench_close_reserving((uint32_t)full + 1u, rest);
}

static void t_no_warning_while_a_tenth_of_the_list_is_free(ctest_t *test) {
    CHECK(test, open_with(NOTIFY_CAP - NEARLY_FULL_FREE - 1));
    CHECK_EQ_U64(test, view_bench_lines(listing_from(2048, NOTIFY_SHOW_OPEN)), 1);
    CHECK(test, strstr(listing_from(0, NOTIFY_SHOW_OPEN), "Warning:") == NULL);
}

static void t_the_list_warns_below_a_tenth_free(ctest_t *test) {
    CHECK(test, open_with(NOTIFY_CAP - NEARLY_FULL_FREE));
    CHECK_EQ_STR(test, last_line(), "Warning: room for 204 more notifications; when the list is full, new ones are not recorded.");
    CHECK_EQ_U64(test, view_bench_raise_many(NEARLY_FULL_FREE - 1, view_bench_local("2026-12-01", 8, 0)), NOTIFY_CAP - 1);
    CHECK_EQ_STR(test, last_line(), "Warning: room for 1 more notification; when the list is full, new ones are not recorded.");
}

static void t_a_full_list_says_so_after_the_paging_line(ctest_t *test) {
    const char *text;
    size_t lines;
    CHECK(test, open_with(NOTIFY_CAP));
    CHECK_EQ_STR(test, last_line(), full_warning);
    text = listing_from(0, NOTIFY_SHOW_OPEN);
    lines = view_bench_lines(text);
    CHECK(test, view_bench_text_len() <= 24000);
    CHECK_EQ_STR(test, view_bench_line(text, lines - 1u), full_warning);
    CHECK(test, strstr(view_bench_line(text, lines - 2u), " more notifications not shown; call again with offset ") != NULL);
}

static void t_no_note_warning_while_a_tenth_of_the_pool_is_free(ctest_t *test) {
    CHECK(test, open_with(FULL_NOTES + 1));
    CHECK(test, reserve_notes(FULL_NOTES, 44));
    CHECK_EQ_U64(test, alerts_note_room(notify_view_bench_list()), LOW_ROOM + 1);
    CHECK(test, strstr(listing_from(0, NOTIFY_SHOW_ALL), "Warning:") == NULL);
}

static void t_the_note_pool_warns_below_a_tenth_free(ctest_t *test) {
    CHECK(test, open_with(FULL_NOTES + 1));
    CHECK(test, reserve_notes(FULL_NOTES, 45));
    CHECK_EQ_U64(test, alerts_note_room(notify_view_bench_list()), LOW_ROOM);
    CHECK_EQ_STR(test, last_line(), "Warning: room for 13107 more bytes of notes.");
    CHECK(test, open_with(820));
    CHECK(test, reserve_notes(819, 31));
    CHECK_EQ_STR(test, last_line(), "Warning: room for 1 more byte of notes.");
}

static void t_both_warnings_can_show_together(ctest_t *test) {
    const char *text;
    CHECK(test, open_with(NOTIFY_CAP));
    CHECK(test, reserve_notes(819, 32));
    CHECK_EQ_U64(test, alerts_note_room(notify_view_bench_list()), 0);
    text = listing_from(2048, NOTIFY_SHOW_OPEN);
    CHECK_EQ_U64(test, view_bench_lines(text), 3);
    CHECK_EQ_STR(test, view_bench_line(text, 1), full_warning);
    CHECK_EQ_STR(test, view_bench_line(text, 2), "Warning: room for 0 more bytes of notes.");
}

CTEST_SUITE("notify_view_warning",
            {"no_warning_while_a_tenth_of_the_list_is_free", t_no_warning_while_a_tenth_of_the_list_is_free},
            {"the_list_warns_below_a_tenth_free", t_the_list_warns_below_a_tenth_free},
            {"a_full_list_says_so_after_the_paging_line", t_a_full_list_says_so_after_the_paging_line},
            {"no_note_warning_while_a_tenth_of_the_pool_is_free",
             t_no_note_warning_while_a_tenth_of_the_pool_is_free},
            {"the_note_pool_warns_below_a_tenth_free", t_the_note_pool_warns_below_a_tenth_free},
            {"both_warnings_can_show_together", t_both_warnings_can_show_together})
