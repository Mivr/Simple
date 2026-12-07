#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/reservations_view/tests/reservations_view_bench.h"

static const char cancel_requested[] =
    "Requested; not yet on the website.\n"
    "Reservation 2b7e1516-28ae-4d2a-9f15-88094f3c4a02: change waiting.\n"
    "event: 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f \"Winter Opening\", starts 2026-12-05 22:00\n"
    "table: terrace-3\n"
    "party: 2\n"
    "arrival: 22:00 local\n"
    "status: cancelled\n"
    "name: Ben Sample\n"
    "phone: -\n"
    "email: ben@example.com\n"
    "language: en\n"
    "notes: -\n"
    "created: 2026-11-20 20:04\n"
    "updated: 2026-11-20 20:04\n"
    "cancelled: 2026-11-29 12:30 (Guest called to cancel)\n"
    "waiting for the website: status\n"
    "changed on the website: -\n"
    "history: 1 change\n"
    "change 1 | 2026-11-29 12:30 | Teo Lazarov | cancel | waiting\n";

static uint32_t cancel(unsigned resv, uint32_t person, int64_t at_utc, const char *reason) {
    view_bench_change change = view_bench_change_of(resv, RESERVATIONS_KIND_CANCEL, RESERVATIONS_CHANGE_STATUS, person);
    change.at_utc = at_utc;
    change.text[4] = reason;
    return view_bench_request(&change);
}

static uint32_t reinstate(unsigned resv) {
    view_bench_change change = view_bench_change_of(resv, RESERVATIONS_KIND_REINSTATE, RESERVATIONS_CHANGE_STATUS, VB_MIRA);
    return view_bench_request(&change);
}

static uint32_t move_table(unsigned resv, const char *table) {
    view_bench_change change = view_bench_change_of(resv, RESERVATIONS_KIND_UPDATE, RESERVATIONS_CHANGE_TABLE, VB_MIRA);
    change.table = table;
    return view_bench_request(&change);
}

static bool requested_shows(uint16_t tool, unsigned resv, uint32_t change) {
    reservations_answered answered = view_bench_requested(tool, resv, change);
    bool is_error = true;
    return view_bench_shows(&answered, &is_error) && !is_error;
}

static bool refused_shows(uint16_t tool, unsigned resv, const char *table, uint8_t reason) {
    reservations_answered answered = view_bench_refused(tool, resv, reason);
    bool is_error = false;
    if (table != NULL) memcpy(answered.table, table, strlen(table));
    return view_bench_shows(&answered, &is_error) && is_error;
}

static void t_a_cancellation_is_requested_with_its_reason(ctest_t *test) {
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK_EQ_U64(test, cancel(2, VB_TEO, VB_NOW + 30 * VB_MINUTE, "Guest called to cancel"), 1);
    CHECK(test, requested_shows(RESERVATIONS_TOOL_CANCEL, 2, 1));
    CHECK_EQ_STR(test, view_bench_text(), cancel_requested);
}

static void t_a_waiting_cancellation_frees_the_table_at_once(ctest_t *test) {
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK(test, refused_shows(RESERVATIONS_TOOL_UPDATE, 1, "terrace-3", RESERVATIONS_REJECT_TABLE_TAKEN));
    CHECK(test, view_bench_starts("Refused: table terrace-3 is taken at this event.\n"));
    CHECK_EQ_U64(test, cancel(2, VB_MIRA, VB_NOW, "No show"), 1);
    CHECK_EQ_U64(test, move_table(1, "terrace-3"), 2);
    CHECK(test, requested_shows(RESERVATIONS_TOOL_UPDATE, 1, 2));
    CHECK(test, view_bench_starts("Requested; not yet on the website.\n"));
    CHECK(test, view_bench_has("table: terrace-3\n"));
}

static void t_cancelling_a_cancelled_reservation_is_refused(ctest_t *test) {
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK_EQ_U64(test, cancel(2, VB_MIRA, VB_NOW, "No show"), 1);
    CHECK(test, refused_shows(RESERVATIONS_TOOL_CANCEL, 2, NULL, RESERVATIONS_REJECT_NOT_ACTIVE));
    CHECK(test, view_bench_starts("Refused: the reservation is cancelled.\nReservation " "2b7e1516-28ae-4d2a-9f15-88094f3c4a02: change waiting.\n"));
    CHECK(test, view_bench_has("cancelled: 2026-11-29 12:00 (No show)\n"));
    CHECK(test, view_bench_has("history: 1 change\n"));
    CHECK(test, !view_bench_has("Again"));
    CHECK(test, !view_bench_has("\nname: Ben Sample\nphone: -\nemail: -"));
}

static const char *const reinstated_parts[] = {
    "status: active\n", "cancelled: -\n", "waiting for the website: status\n",
    "change 1 | 2026-11-29 12:00 | Mira Dobreva | cancel | applied\n",
    "change 2 | 2026-11-29 12:00 | Mira Dobreva | reinstate | waiting\n", NULL};

static void t_an_applied_cancellation_can_be_reinstated(ctest_t *test) {
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK_EQ_U64(test, cancel(2, VB_MIRA, VB_NOW, "No show"), 1);
    CHECK(test, view_bench_apply(1));
    CHECK_EQ_U64(test, reinstate(2), 2);
    CHECK(test, requested_shows(RESERVATIONS_TOOL_REINSTATE, 2, 2));
    CHECK(test, view_bench_starts("Requested; not yet on the website.\n"));
    CHECK(test, view_bench_has_each(reinstated_parts));
    CHECK(test, view_bench_apply(2));
    CHECK(test, refused_shows(RESERVATIONS_TOOL_REINSTATE, 2, NULL, RESERVATIONS_REJECT_NOT_CANCELLED));
    CHECK(test, view_bench_starts("Refused: the reservation is not cancelled.\nReservation "));
}

static void t_reinstating_onto_a_table_now_taken_is_refused(ctest_t *test) {
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK_EQ_U64(test, cancel(2, VB_MIRA, VB_NOW, "No show"), 1);
    CHECK_EQ_U64(test, move_table(1, "terrace-3"), 2);
    CHECK(test, refused_shows(RESERVATIONS_TOOL_REINSTATE, 2, "terrace-3", RESERVATIONS_REJECT_TABLE_TAKEN));
    CHECK(test, view_bench_starts("Refused: table terrace-3 is taken at this event.\nReservation " "2b7e1516-28ae-4d2a-9f15-88094f3c4a02: change waiting.\n"));
    CHECK(test, view_bench_has("status: cancelled\n"));
}

static void t_a_booking_the_website_refused_cannot_be_changed(ctest_t *test) {
    view_bench_change made = view_bench_change_of(1000, RESERVATIONS_KIND_BOOK, RESERVATIONS_CHANGE_FIELDS_ALL, VB_MIRA);
    CHECK(test, reserve_view_bench_seed_pair());
    made.table = "booth-4";
    made.party = 2;
    made.arrival = 1380;
    made.text[0] = "Cleo Invented";
    CHECK_EQ_U64(test, view_bench_request(&made), 1);
    CHECK(test, view_bench_fail(1, "website: guest already booked"));
    CHECK(test, refused_shows(RESERVATIONS_TOOL_CANCEL, 1000, NULL, RESERVATIONS_REJECT_UNKNOWN));
    CHECK(test, view_bench_starts("Refused: the reservation is not booked.\nReservation "));
    CHECK(test, view_bench_has(": last change failed.\n"));
    CHECK(test, view_bench_has("status: not booked\n"));
    CHECK(test, view_bench_has("| book | failed: website: guest already booked\n"));
}

static void t_a_reservation_that_was_never_booked_is_refused_as_unknown(ctest_t *test) {
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK(test, refused_shows(RESERVATIONS_TOOL_CANCEL, 77, NULL, RESERVATIONS_REJECT_UNKNOWN));
    CHECK_EQ_STR(test, view_bench_text(), "Refused: no such reservation.\n");
}

CTEST_SUITE("reservations_view_cancel",
            {"a_cancellation_is_requested_with_its_reason", t_a_cancellation_is_requested_with_its_reason},
            {"a_waiting_cancellation_frees_the_table_at_once", t_a_waiting_cancellation_frees_the_table_at_once},
            {"cancelling_a_cancelled_reservation_is_refused", t_cancelling_a_cancelled_reservation_is_refused},
            {"an_applied_cancellation_can_be_reinstated", t_an_applied_cancellation_can_be_reinstated},
            {"reinstating_onto_a_table_now_taken_is_refused", t_reinstating_onto_a_table_now_taken_is_refused},
            {"a_booking_the_website_refused_cannot_be_changed", t_a_booking_the_website_refused_cannot_be_changed},
            {"a_reservation_that_was_never_booked_is_refused_as_unknown",
             t_a_reservation_that_was_never_booked_is_refused_as_unknown})
