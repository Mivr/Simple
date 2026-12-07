#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/reservations_view/tests/reservations_view_bench.h"

enum { CROWD_EVENTS = 8, CROWD_PER_EVENT = 60, MANY = 70, LONG_NAME = 128, CROWD_NIGHT = 20806, TABLE_BYTES = 8 };

static char tables[MANY * CROWD_EVENTS][TABLE_BYTES];
static char long_name[LONG_NAME + 1];

static bool put_many(unsigned event, unsigned first, unsigned count, const char *name) {
    for (unsigned index = 0; index < count; index++) {
        unsigned number = first + index;
        view_bench_row row;
        memcpy(tables[number], "t-", 2);
        tables[number][2] = (char)('0' + number / 100 % 10);
        tables[number][3] = (char)('0' + number / 10 % 10);
        tables[number][4] = (char)('0' + number % 10);
        row = view_bench_row_of(number + 1, event, tables[number], (uint16_t)(1200 + index));
        row.party = 2;
        row.text[0] = name;
        if (!view_bench_put(&row)) return false;
    }
    return true;
}

static bool listed(const reservations_answered *answered, bool *is_error) {
    core_str_t text;
    return view_bench_deliver(answered, "", false) == EVTEST_OK && reserve_view_bench_rendered(&text, is_error);
}

static bool page_at(uint32_t offset, bool *is_error) {
    reservations_answered answered = view_bench_list_event(VB_WINTER, false, offset);
    return listed(&answered, is_error);
}

static bool first_page_is_cut(void) {
    bool is_error = true;
    return page_at(0, &is_error) && !is_error && view_bench_has("70 reservations for event ") &&
           view_bench_lines_with(" | table t-") == RESERVATIONS_VIEW_LIST_CAP && view_bench_has("| table t-063 |") &&
           !view_bench_has("| table t-064 |") &&
           view_bench_has("\n6 more reservations not shown; call list_reservations with offset 64 and the same other "
                          "arguments to see them.\n");
}

static bool second_page_is_the_rest(void) {
    bool is_error = true;
    return page_at(64, &is_error) && !is_error && view_bench_lines_with(" | table t-") == 6 &&
           view_bench_has("70 reservations for event ") && view_bench_has("| table t-064 |") && !view_bench_has("not shown");
}

static bool an_offset_past_the_end_is_an_error(void) {
    bool is_error = false;
    return page_at(70, &is_error) && is_error && strcmp(view_bench_text(), "offset: expected an integer from 0 to 69\n") == 0;
}

static void t_more_than_a_page_of_one_event_ends_with_the_offset_to_use(ctest_t *test) {
    CHECK(test, reserve_view_bench_standard());
    CHECK(test, put_many(VB_WINTER, 0, MANY, "Guest Example"));
    CHECK(test, first_page_is_cut());
    CHECK(test, second_page_is_the_rest());
    CHECK(test, an_offset_past_the_end_is_an_error());
}

static bool crowded_night(void) {
    memset(long_name, 'x', LONG_NAME);
    if (!reserve_view_bench_standard()) return false;
    for (unsigned event = 0; event < CROWD_EVENTS; event++) {
        int64_t start = VB_OPENING + 14 * VB_DAY + (int64_t)event * 30 * VB_MINUTE;
        if (!view_bench_event(0x80 + event, start, start + VB_HOUR, "Crowded")) return false;
        if (!put_many(0x80 + event, event * CROWD_PER_EVENT, CROWD_PER_EVENT, long_name)) return false;
    }
    return true;
}

static uint64_t next_offset(void) {
    const char *marker = "call list_reservations with offset ";
    const char *cursor = strstr(view_bench_text(), marker);
    uint64_t offset = 0;
    if (cursor == NULL) return 0;
    for (cursor += strlen(marker); *cursor >= '0' && *cursor <= '9'; cursor++) offset = offset * 10 + (uint64_t)(*cursor - '0');
    return offset;
}

static bool night_page(uint64_t offset, uint64_t *seen) {
    reservations_answered answered = view_bench_list_night(CROWD_NIGHT, (uint32_t)offset);
    bool is_error = true;
    if (!listed(&answered, &is_error) || is_error) return false;
    if (strlen(view_bench_text()) > RESERVATIONS_VIEW_TEXT_BUDGET) return false;
    if (!view_bench_has("480 reservations on 2026-12-19 in 8 events.\n")) return false;
    *seen += view_bench_lines_with(" | table ");
    return true;
}

static void t_a_busy_night_is_cut_under_the_budget_and_continues_by_offset(ctest_t *test) {
    uint64_t offset = 0;
    uint64_t seen = 0;
    uint64_t pages = 0;
    CHECK(test, crowded_night());
    do {
        CHECK(test, night_page(offset, &seen));
        offset = next_offset();
        CHECK(test, offset == 0 || offset == seen);
        pages++;
    } while (offset != 0 && pages < 40);
    CHECK_EQ_U64(test, seen, CROWD_EVENTS * CROWD_PER_EVENT);
    CHECK(test, pages > 4);
}

CTEST_SUITE("reservations_view_page",
            {"more_than_a_page_of_one_event_ends_with_the_offset_to_use",
             t_more_than_a_page_of_one_event_ends_with_the_offset_to_use},
            {"a_busy_night_is_cut_under_the_budget_and_continues_by_offset",
             t_a_busy_night_is_cut_under_the_budget_and_continues_by_offset})
