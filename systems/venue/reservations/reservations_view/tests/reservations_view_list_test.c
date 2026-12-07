#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/reservations_view/tests/reservations_view_bench.h"

static const char two_lines[] =
    "2 reservations for event 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f \"Winter Opening\", starts 2026-12-05 22:00.\n"
    "2b7e1516-28ae-4d2a-9f15-88094f3c4a01 | 21:30 | table booth-1 | party 5 | Ana Example | active | change "
    "waiting\n"
    "2b7e1516-28ae-4d2a-9f15-88094f3c4a02 | 22:00 | table terrace-3 | party 2 | Ben Sample | active | in sync\n";

static char expected[1024];

static bool seeded(void) {
    view_bench_row ana = view_bench_ana();
    view_bench_row ben = view_bench_ben();
    return reserve_view_bench_standard() && view_bench_put(&ana) && view_bench_put(&ben);
}

static bool party_five(void) {
    view_bench_change change = view_bench_change_of(1, RESERVATIONS_KIND_UPDATE, RESERVATIONS_CHANGE_PARTY, VB_MIRA);
    change.party = 5;
    return view_bench_request(&change) == 1;
}

static bool listed(const reservations_answered *answered, bool *is_error) {
    core_str_t text;
    return view_bench_deliver(answered, "", false) == EVTEST_OK && reserve_view_bench_rendered(&text, is_error);
}

static void t_one_event_lists_each_reservation_with_its_sync_mark(ctest_t *test) {
    reservations_answered answered = view_bench_list_event(VB_WINTER, false, 0);
    bool is_error = true;
    CHECK(test, seeded());
    CHECK(test, party_five());
    CHECK(test, listed(&answered, &is_error));
    CHECK(test, !is_error);
    CHECK_EQ_STR(test, view_bench_text(), two_lines);
}

static bool put_dan_cancelled(void) {
    view_bench_row gone = view_bench_row_of(3, VB_WINTER, "booth-2", 1200);
    gone.party = 3;
    gone.status = RESERVATIONS_STATUS_CANCELLED;
    gone.text[0] = "Dan Placeholder";
    return view_bench_put(&gone);
}

static void t_cancelled_reservations_are_hidden_unless_asked_for(ctest_t *test) {
    reservations_answered hidden = view_bench_list_event(VB_WINTER, false, 0);
    reservations_answered shown = view_bench_list_event(VB_WINTER, true, 0);
    bool is_error = false;
    CHECK(test, seeded());
    CHECK(test, put_dan_cancelled());
    CHECK(test, party_five());
    CHECK(test, listed(&hidden, &is_error));
    CHECK(test, view_bench_has("2 reservations for event "));
    CHECK(test, !view_bench_has("Dan Placeholder"));
    CHECK(test, listed(&shown, &is_error));
    CHECK(test, view_bench_has("3 reservations for event "));
    CHECK(test, view_bench_has(".\n2b7e1516-28ae-4d2a-9f15-88094f3c4a03 | 20:00 | table booth-2 | party 3 | Dan Placeholder | "
          "cancelled | in sync\n2b7e1516-28ae-4d2a-9f15-88094f3c4a01 | 21:30 "));
}

static void t_a_night_lists_its_events_in_order(ctest_t *test) {
    view_bench_row late = view_bench_row_of(4, VB_AFTER, "bar-1", 200);
    late.party = 2;
    reservations_answered answered = view_bench_list_night(20792, 0);
    bool is_error = true;
    late.text[0] = "Eve Fictional";
    CHECK(test, seeded());
    CHECK(test, view_bench_put(&late));
    CHECK(test, party_five());
    CHECK(test, listed(&answered, &is_error));
    CHECK(test, !is_error);
    memset(expected, 0, sizeof expected);
    strcat(expected, "3 reservations on 2026-12-05 in 2 events.\n");
    strcat(expected, two_lines);
    strcat(expected, "1 reservation for event 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e60 \"Late Set\", starts 2026-12-06 03:00.\n"
                     "2b7e1516-28ae-4d2a-9f15-88094f3c4a04 | 03:20 | table bar-1 | party 2 | Eve Fictional | active | "
                     "in sync\n");
    CHECK_EQ_STR(test, view_bench_text(), expected);
}

static void t_a_night_without_events_says_so(ctest_t *test) {
    reservations_answered answered = view_bench_list_night(20808, 0);
    bool is_error = true;
    CHECK(test, seeded());
    CHECK(test, listed(&answered, &is_error));
    CHECK(test, !is_error);
    CHECK_EQ_STR(test, view_bench_text(), "No events on 2026-12-21.\n");
}

static bool lists_as(unsigned event, const char *expected_text) {
    reservations_answered answered = view_bench_list_event(event, false, 0);
    bool is_error = true;
    return listed(&answered, &is_error) && !is_error && strcmp(view_bench_text(), expected_text) == 0;
}

static void t_an_event_not_in_the_calendar_still_lists_its_reservations(ctest_t *test) {
    view_bench_row lost = view_bench_row_of(5, 0x70, "bar-2", 1380);
    lost.party = 2;
    CHECK(test, seeded());
    CHECK(test, view_bench_put(&lost));
    CHECK(test, lists_as(0x70, "1 reservation for event 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e70 (not in the calendar).\n"
          "2b7e1516-28ae-4d2a-9f15-88094f3c4a05 | 23:00 | table bar-2 | party 2 | - | active | in sync\n"));
    CHECK(test, lists_as(0x71, "0 reservations for event 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e71 (not in the calendar).\n"));
}

static void t_a_booking_the_website_refused_is_listed_as_not_booked(ctest_t *test) {
    view_bench_change made = view_bench_change_of(1000, RESERVATIONS_KIND_BOOK, RESERVATIONS_CHANGE_FIELDS_ALL, VB_MIRA);
    reservations_answered answered = view_bench_list_event(VB_WINTER, false, 0);
    bool is_error = true;
    CHECK(test, seeded());
    made.table = "booth-4";
    made.party = 2;
    made.arrival = 1425;
    made.text[0] = "Cleo Invented";
    CHECK_EQ_U64(test, view_bench_request(&made), 1);
    CHECK(test, view_bench_fail(1, "website: guest already booked"));
    CHECK(test, listed(&answered, &is_error));
    CHECK(test, view_bench_has("3 reservations for event "));
    CHECK(test, view_bench_has(" | 23:45 | table booth-4 | party 2 | Cleo Invented | not booked | last change failed\n"));
}

static void t_a_stored_offset_past_the_list_is_an_argument_error(ctest_t *test) {
    reservations_answered answered = view_bench_list_event(VB_WINTER, false, 2);
    reservations_answered night = view_bench_list_night(20808, 1);
    bool is_error = false;
    CHECK(test, seeded());
    CHECK(test, listed(&answered, &is_error));
    CHECK(test, is_error);
    CHECK_EQ_STR(test, view_bench_text(), "offset: expected an integer from 0 to 1\n");
    CHECK(test, listed(&night, &is_error));
    CHECK(test, is_error);
    CHECK_EQ_STR(test, view_bench_text(), "offset: expected an integer from 0 to 0\n");
}

static void t_a_list_without_a_target_is_not_available(ctest_t *test) {
    reservations_answered answered = view_bench_list_event(VB_WINTER, false, 0);
    view_bench_reply reply = {.is_error = true, .text = "the reservations are not available\n"};
    answered.target = RESERVATIONS_TARGET_NONE;
    CHECK(test, seeded());
    CHECK(test, reserve_view_bench_stored_reply_is(&answered, "", &reply));
}

CTEST_SUITE("reservations_view_list",
            {"one_event_lists_each_reservation_with_its_sync_mark",
             t_one_event_lists_each_reservation_with_its_sync_mark},
            {"cancelled_reservations_are_hidden_unless_asked_for", t_cancelled_reservations_are_hidden_unless_asked_for},
            {"a_night_lists_its_events_in_order", t_a_night_lists_its_events_in_order},
            {"a_night_without_events_says_so", t_a_night_without_events_says_so},
            {"an_event_not_in_the_calendar_still_lists_its_reservations",
             t_an_event_not_in_the_calendar_still_lists_its_reservations},
            {"a_booking_the_website_refused_is_listed_as_not_booked",
             t_a_booking_the_website_refused_is_listed_as_not_booked},
            {"a_stored_offset_past_the_list_is_an_argument_error", t_a_stored_offset_past_the_list_is_an_argument_error},
            {"a_list_without_a_target_is_not_available", t_a_list_without_a_target_is_not_available})
