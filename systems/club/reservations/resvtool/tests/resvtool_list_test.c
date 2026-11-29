#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/reservations/resvtool/tests/rvtfx.h"

enum { CROWD_EVENTS = 8, CROWD_PER_EVENT = 60, MANY = 70, LONG_NAME = 128 };

static const char k_two_lines[] =
    "2 reservations for event 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f \"Winter Opening\", starts 2026-12-05 22:00.\n"
    "2b7e1516-28ae-4d2a-9f15-88094f3c4a01 | 21:30 | table booth-1 | party 5 | Ana Example | active | change "
    "waiting\n"
    "2b7e1516-28ae-4d2a-9f15-88094f3c4a02 | 22:00 | table terrace-3 | party 2 | Ben Sample | active | in sync\n";

static bool seeded(void) {
    rvtfx_row_t ana = rvtfx_ana(), ben = rvtfx_ben();
    return rvtfx_standard() && rvtfx_put(&ana) && rvtfx_put(&ben);
}

static bool has(const char *part) {
    return strstr(rvtfx_text(), part) != NULL;
}

static void list(const char *key, const char *value, const char *more) {
    rvtfx_args_begin();
    rvtfx_args_str(key, value);
    if (more != NULL) rvtfx_args_raw("include_cancelled", more);
    rvtfx_call("list_reservations", rvtfx_args_end());
}

static void list_at(const char *key, const char *value, uint64_t offset) {
    rvtfx_args_begin();
    rvtfx_args_str(key, value);
    rvtfx_args_raw("offset", rvtfx_number(offset));
    rvtfx_call("list_reservations", rvtfx_args_end());
}

static void update_party(unsigned resv, const char *party) {
    rvtfx_args_begin();
    rvtfx_args_str("reservation_id", rvtfx_resv_text(resv));
    rvtfx_args_raw("party_size", party);
    rvtfx_call("update_reservation", rvtfx_args_end());
}

static void t_one_event_lists_each_reservation_with_its_sync_mark(ctest_t *test) {
    CHECK(test, seeded());
    update_party(1, "5");
    list("event_id", rvtfx_event_text(RVTFX_WINTER), NULL);
    CHECK_EQ_STR(test, rvtfx_text(), k_two_lines);
    CHECK(test, !rvtfx_is_error());
    CHECK_EQ_U64(test, rvtfx_new_facts(), 0);
}

static void t_cancelled_reservations_are_hidden_unless_asked_for(ctest_t *test) {
    rvtfx_row_t gone = rvtfx_row(3, RVTFX_WINTER, "booth-2", 3, 1200);
    gone.status = RESV_CANCELLED;
    gone.text[RESV_TEXT_NAME - 1] = "Dan Placeholder";
    CHECK(test, seeded() && rvtfx_put(&gone));
    list("event_id", rvtfx_event_text(RVTFX_WINTER), "false");
    CHECK(test, has("2 reservations for event ") && !has("Dan Placeholder"));
    list("event_id", rvtfx_event_text(RVTFX_WINTER), "true");
    CHECK(test, has("3 reservations for event "));
    CHECK(test, has(".\n2b7e1516-28ae-4d2a-9f15-88094f3c4a03 | 20:00 | table booth-2 | party 3 | Dan Placeholder | "
                    "cancelled | in sync\n2b7e1516-28ae-4d2a-9f15-88094f3c4a01 | 21:30 "));
}

static void t_a_night_lists_its_events_in_order(ctest_t *test) {
    rvtfx_row_t late = rvtfx_row(4, RVTFX_AFTER, "bar-1", 2, 200);
    late.text[RESV_TEXT_NAME - 1] = "Eve Fictional";
    CHECK(test, seeded() && rvtfx_put(&late));
    update_party(1, "5");
    list("date", "2026-12-05", NULL);
    rvtfx_expect_begin("3 reservations on 2026-12-05 in 2 events.\n");
    rvtfx_expect_add(k_two_lines);
    rvtfx_expect_add("1 reservation for event 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e60 \"Late Set\", starts 2026-12-06 03:00.\n"
                     "2b7e1516-28ae-4d2a-9f15-88094f3c4a04 | 03:20 | table bar-1 | party 2 | Eve Fictional | active | "
                     "in sync\n");
    CHECK_EQ_STR(test, rvtfx_text(), rvtfx_expected());
}

static void t_a_night_without_events_says_so(ctest_t *test) {
    CHECK(test, seeded());
    list("date", "2026-12-20", NULL);
    CHECK_EQ_STR(test, rvtfx_text(), "No events on 2026-12-20.\n");
    CHECK(test, !rvtfx_is_error());
}

static void t_an_event_not_in_the_calendar_still_lists_its_reservations(ctest_t *test) {
    rvtfx_row_t lost = rvtfx_row(5, 0x70, "bar-2", 2, 1380);
    CHECK(test, seeded() && rvtfx_put(&lost));
    list("event_id", rvtfx_event_text(0x70), NULL);
    CHECK_EQ_STR(test, rvtfx_text(),
                 "1 reservation for event 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e70 (not in the calendar).\n"
                 "2b7e1516-28ae-4d2a-9f15-88094f3c4a05 | 23:00 | table bar-2 | party 2 | - | active | in sync\n");
    list("event_id", rvtfx_event_text(0x71), NULL);
    CHECK_EQ_STR(test, rvtfx_text(),
                 "0 reservations for event 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e71 (not in the calendar).\n");
}

static void t_a_booking_the_website_refused_is_listed_as_not_booked(ctest_t *test) {
    resv_request_t made;
    CHECK(test, seeded());
    rvtfx_args_begin();
    rvtfx_args_str("event_id", rvtfx_event_text(RVTFX_WINTER));
    rvtfx_args_str("table", "booth-4");
    rvtfx_args_raw("party_size", "2");
    rvtfx_args_str("arrival", "23:45");
    rvtfx_args_str("guest_name", "Cleo Invented");
    CHECK(test, rvtfx_call("book_reservation", rvtfx_args_end()) && rvtfx_new_fact(0) != NULL);
    if (rvtfx_new_fact(0) == NULL) return;
    memcpy(&made, rvtfx_new_fact(0)->p.b, sizeof made);
    CHECK(test, rvtfx_fail(made.change, "website: guest already booked"));
    list("event_id", rvtfx_event_text(RVTFX_WINTER), NULL);
    CHECK(test, has("3 reservations for event "));
    CHECK(test, has(" | 23:45 | table booth-4 | party 2 | Cleo Invented | not booked | last change failed\n"));
}

static bool put_many(unsigned event, unsigned first, unsigned count, const char *name) {
    static char tables[MANY * CROWD_EVENTS][8];
    unsigned at;
    for (at = 0; at < count; at++) {
        unsigned n = first + at;
        rvtfx_row_t row;
        memcpy(tables[n], "t-", 2);
        tables[n][2] = (char)('0' + n / 100 % 10);
        tables[n][3] = (char)('0' + n / 10 % 10);
        tables[n][4] = (char)('0' + n % 10);
        tables[n][5] = '\0';
        row = rvtfx_row(n + 1, event, tables[n], 2, (uint16_t)(1200 + at));
        row.text[RESV_TEXT_NAME - 1] = name;
        if (!rvtfx_put(&row)) return false;
    }
    return true;
}

static size_t lines_with(const char *part) {
    const char *at = rvtfx_text();
    size_t n = 0;
    while ((at = strstr(at, part)) != NULL) {
        n++;
        at += strlen(part);
    }
    return n;
}

static void t_more_than_a_page_of_one_event_ends_with_the_offset_to_use(ctest_t *test) {
    CHECK(test, rvtfx_standard() && put_many(RVTFX_WINTER, 0, MANY, "Guest Example"));
    list("event_id", rvtfx_event_text(RVTFX_WINTER), NULL);
    CHECK(test, has("70 reservations for event "));
    CHECK_EQ_U64(test, lines_with(" | table t-"), RESVTOOL_LIST_CAP);
    CHECK(test, has("| table t-063 |") && !has("| table t-064 |"));
    CHECK(test, has("\n6 more reservations not shown; call list_reservations with offset 64 and the same other "
                    "arguments to see them.\n"));
    list_at("event_id", rvtfx_event_text(RVTFX_WINTER), 64);
    CHECK_EQ_U64(test, lines_with(" | table t-"), 6);
    CHECK(test, has("70 reservations for event ") && has("| table t-064 |") && !has("not shown"));
    list_at("event_id", rvtfx_event_text(RVTFX_WINTER), 70);
    CHECK(test, rvtfx_is_error());
    CHECK_EQ_STR(test, rvtfx_text(), "offset: expected an integer from 0 to 69\n");
}

static bool crowded_night(void) {
    char name[LONG_NAME + 1];
    unsigned event;
    memset(name, 'x', LONG_NAME);
    name[LONG_NAME] = '\0';
    if (!rvtfx_standard()) return false;
    for (event = 0; event < CROWD_EVENTS; event++) {
        int64_t start = RVTFX_OPENING + 14 * RVTFX_DAY + (int64_t)event * 30 * RVTFX_MINUTE;
        if (!rvtfx_event(0x80 + event, start, start + RVTFX_HOUR, "Crowded")) return false;
        if (!put_many(0x80 + event, event * CROWD_PER_EVENT, CROWD_PER_EVENT, name)) return false;
    }
    return true;
}

static uint64_t next_offset(void) {
    const char *at = strstr(rvtfx_text(), "call list_reservations with offset ");
    uint64_t offset = 0;
    if (at == NULL) return 0;
    for (at += strlen("call list_reservations with offset "); *at >= '0' && *at <= '9'; at++) {
        offset = offset * 10 + (uint64_t)(*at - '0');
    }
    return offset;
}

static void t_a_busy_night_is_cut_under_the_budget_and_continues_by_offset(ctest_t *test) {
    uint64_t offset = 0, seen = 0, pages = 0;
    CHECK(test, crowded_night());
    do {
        list_at("date", "2026-12-19", offset);
        CHECK(test, !rvtfx_is_error() && rvtfx_text_len() <= RVTFX_TEXT_BUDGET);
        CHECK(test, has("480 reservations on 2026-12-19 in 8 events.\n"));
        seen += lines_with(" | table ");
        offset = next_offset();
        CHECK(test, offset == 0 || offset == seen);
        pages++;
    } while (offset != 0 && pages < 40);
    CHECK_EQ_U64(test, seen, CROWD_EVENTS * CROWD_PER_EVENT);
    CHECK(test, pages > 4);
}

CTEST_SUITE("resvtool_list",
            {"one_event_lists_each_reservation_with_its_sync_mark",
             t_one_event_lists_each_reservation_with_its_sync_mark},
            {"cancelled_reservations_are_hidden_unless_asked_for",
             t_cancelled_reservations_are_hidden_unless_asked_for},
            {"a_night_lists_its_events_in_order", t_a_night_lists_its_events_in_order},
            {"a_night_without_events_says_so", t_a_night_without_events_says_so},
            {"an_event_not_in_the_calendar_still_lists_its_reservations",
             t_an_event_not_in_the_calendar_still_lists_its_reservations},
            {"a_booking_the_website_refused_is_listed_as_not_booked",
             t_a_booking_the_website_refused_is_listed_as_not_booked},
            {"more_than_a_page_of_one_event_ends_with_the_offset_to_use",
             t_more_than_a_page_of_one_event_ends_with_the_offset_to_use},
            {"a_busy_night_is_cut_under_the_budget_and_continues_by_offset",
             t_a_busy_night_is_cut_under_the_budget_and_continues_by_offset})
