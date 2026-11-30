#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/notify/alerttool/tests/atfx.h"

enum { NEARLY_FULL_FREE = 204, LOW_ROOM = 13107, FULL_NOTES = 737 };

static const char full_warning[] = "Warning: the notification list is full (2048); new notifications are not recorded.";

static bool open_with(size_t count) {
    return atfx_open(atfx_local("2026-12-10", 12, 0)) &&
           atfx_raise_many(count, atfx_local("2026-12-01", 8, 0)) == (uint32_t)count;
}

static const char *last_line(void) {
    const char *text = atfx_ok("list_notifications", "{\"offset\":2048}");
    return atfx_line(text, atfx_lines(text) - 1u);
}

static bool reserve_notes(size_t full, uint16_t rest) {
    size_t at;
    for (at = 1; at <= full; at++) {
        if (!atfx_close_reserving((uint32_t)at, 160)) return false;
    }
    return rest == 0 || atfx_close_reserving((uint32_t)full + 1u, rest);
}

static void t_no_warning_while_a_tenth_of_the_list_is_free(ctest_t *t) {
    CHECK(t, open_with(NOTIFY_CAP - NEARLY_FULL_FREE - 1));
    CHECK_EQ_U64(t, atfx_lines(atfx_ok("list_notifications", "{\"offset\":2048}")), 1);
    CHECK(t, strstr(atfx_ok("list_notifications", "{}"), "Warning:") == NULL);
}

static void t_the_list_warns_below_a_tenth_free(ctest_t *t) {
    CHECK(t, open_with(NOTIFY_CAP - NEARLY_FULL_FREE));
    CHECK_EQ_STR(t, last_line(),
                 "Warning: room for 204 more notifications; when the list is full, new ones are not recorded.");
    CHECK_EQ_U64(t, atfx_raise_many(NEARLY_FULL_FREE - 1, atfx_local("2026-12-01", 8, 0)), NOTIFY_CAP - 1);
    CHECK_EQ_STR(t, last_line(),
                 "Warning: room for 1 more notification; when the list is full, new ones are not recorded.");
}

static void t_a_full_list_says_so_after_the_paging_line(ctest_t *t) {
    const char *text;
    size_t lines;
    CHECK(t, open_with(NOTIFY_CAP));
    CHECK_EQ_STR(t, last_line(), full_warning);
    text = atfx_ok("list_notifications", "{}");
    lines = atfx_lines(text);
    CHECK(t, atfx_text_len() <= 24000);
    CHECK_EQ_STR(t, atfx_line(text, lines - 1u), full_warning);
    CHECK(t, strstr(atfx_line(text, lines - 2u), " more notifications not shown; call again with offset ") != NULL);
}

static void t_no_note_warning_while_a_tenth_of_the_pool_is_free(ctest_t *t) {
    CHECK(t, open_with(FULL_NOTES + 1));
    CHECK(t, reserve_notes(FULL_NOTES, 44));
    CHECK_EQ_U64(t, notify_note_room(atfx_ctx()->notes), LOW_ROOM + 1);
    CHECK(t, strstr(atfx_ok("list_notifications", "{\"status\":\"all\"}"), "Warning:") == NULL);
}

static void t_the_note_pool_warns_below_a_tenth_free(ctest_t *t) {
    CHECK(t, open_with(FULL_NOTES + 1));
    CHECK(t, reserve_notes(FULL_NOTES, 45));
    CHECK_EQ_U64(t, notify_note_room(atfx_ctx()->notes), LOW_ROOM);
    CHECK_EQ_STR(t, last_line(), "Warning: room for 13107 more bytes of notes.");
    CHECK(t, open_with(820));
    CHECK(t, reserve_notes(819, 31));
    CHECK_EQ_STR(t, last_line(), "Warning: room for 1 more byte of notes.");
}

static void t_both_warnings_can_show_together(ctest_t *t) {
    const char *text;
    CHECK(t, open_with(NOTIFY_CAP));
    CHECK(t, reserve_notes(819, 32));
    CHECK_EQ_U64(t, notify_note_room(atfx_ctx()->notes), 0);
    text = atfx_ok("list_notifications", "{\"offset\":2048}");
    CHECK_EQ_U64(t, atfx_lines(text), 3);
    CHECK_EQ_STR(t, atfx_line(text, 1), full_warning);
    CHECK_EQ_STR(t, atfx_line(text, 2), "Warning: room for 0 more bytes of notes.");
}

CTEST_SUITE("alerttool_warning",
            {"no_warning_while_a_tenth_of_the_list_is_free", t_no_warning_while_a_tenth_of_the_list_is_free},
            {"the_list_warns_below_a_tenth_free", t_the_list_warns_below_a_tenth_free},
            {"a_full_list_says_so_after_the_paging_line", t_a_full_list_says_so_after_the_paging_line},
            {"no_note_warning_while_a_tenth_of_the_pool_is_free",
             t_no_note_warning_while_a_tenth_of_the_pool_is_free},
            {"the_note_pool_warns_below_a_tenth_free", t_the_note_pool_warns_below_a_tenth_free},
            {"both_warnings_can_show_together", t_both_warnings_can_show_together})
