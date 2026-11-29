#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/reservations/resvtool/tests/rvtfx.h"

static const char k_cancel_requested[] =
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

static bool seeded(void) {
    rvtfx_row_t ana = rvtfx_ana(), ben = rvtfx_ben();
    return rvtfx_standard() && rvtfx_put(&ana) && rvtfx_put(&ben);
}

static bool has(const char *part) {
    return strstr(rvtfx_text(), part) != NULL;
}

static bool starts(const char *part) {
    return strncmp(rvtfx_text(), part, strlen(part)) == 0;
}

static void cancel(unsigned resv, const char *reason) {
    rvtfx_args_begin();
    rvtfx_args_str("reservation_id", rvtfx_resv_text(resv));
    rvtfx_args_str("reason", reason);
    rvtfx_call("cancel_reservation", rvtfx_args_end());
}

static void reinstate(unsigned resv) {
    rvtfx_args_begin();
    rvtfx_args_str("reservation_id", rvtfx_resv_text(resv));
    rvtfx_call("reinstate_reservation", rvtfx_args_end());
}

static void move_table(unsigned resv, const char *table) {
    rvtfx_args_begin();
    rvtfx_args_str("reservation_id", rvtfx_resv_text(resv));
    rvtfx_args_str("table", table);
    rvtfx_call("update_reservation", rvtfx_args_end());
}

static void t_a_cancellation_is_requested_with_its_reason(ctest_t *test) {
    CHECK(test, seeded());
    rvtfx_as(RVTFX_TEO, RVTFX_NOW + 30 * RVTFX_MINUTE);
    cancel(2, "Guest called to cancel");
    CHECK_EQ_STR(test, rvtfx_text(), k_cancel_requested);
    CHECK(test, !rvtfx_is_error());
    CHECK_EQ_U64(test, rvtfx_new_facts(), 2);
    CHECK_EQ_U64(test, rvtfx_new_fact_type(0), RESV_REQUESTED);
    CHECK_EQ_U64(test, rvtfx_new_fact_type(1), RESV_REQUEST_TEXT_SET);
}

static void t_a_waiting_cancellation_frees_the_table_at_once(ctest_t *test) {
    CHECK(test, seeded());
    move_table(1, "terrace-3");
    CHECK(test, starts("Refused: table terrace-3 is taken at this event.\n"));
    cancel(2, "No show");
    move_table(1, "terrace-3");
    CHECK(test, starts("Requested; not yet on the website.\n") && has("table: terrace-3\n"));
}

static void t_cancelling_a_cancelled_reservation_is_refused(ctest_t *test) {
    CHECK(test, seeded());
    cancel(2, "No show");
    cancel(2, "Again");
    CHECK(test, rvtfx_is_error());
    CHECK(test, starts("Refused: the reservation is cancelled.\nReservation 2b7e1516-28ae-4d2a-9f15-88094f3c4a02: "
                       "change waiting.\n"));
    CHECK(test, has("cancelled: 2026-11-29 12:00 (No show)\n") && has("history: 1 change\n"));
    CHECK(test, !rvtfx_new_facts_carry("Again") && !rvtfx_new_facts_carry("Ben"));
}

static void t_an_applied_cancellation_can_be_reinstated(ctest_t *test) {
    CHECK(test, seeded());
    cancel(2, "No show");
    CHECK(test, rvtfx_apply(1));
    reinstate(2);
    CHECK(test, !rvtfx_is_error() && starts("Requested; not yet on the website.\n"));
    CHECK(test, has("status: active\n") && has("cancelled: -\n") && has("waiting for the website: status\n"));
    CHECK(test, has("change 1 | 2026-11-29 12:00 | Mira Dobreva | cancel | applied\n"));
    CHECK(test, has("change 2 | 2026-11-29 12:00 | Mira Dobreva | reinstate | waiting\n"));
    CHECK_EQ_U64(test, rvtfx_new_facts(), 1);
    CHECK(test, rvtfx_apply(2));
    reinstate(2);
    CHECK(test, starts("Refused: the reservation is not cancelled.\nReservation "));
    CHECK(test, has(": in sync.\n"));
}

static void t_reinstating_onto_a_table_now_taken_is_refused(ctest_t *test) {
    CHECK(test, seeded());
    cancel(2, "No show");
    move_table(1, "terrace-3");
    reinstate(2);
    CHECK(test, rvtfx_is_error());
    CHECK(test, starts("Refused: table terrace-3 is taken at this event.\nReservation "
                       "2b7e1516-28ae-4d2a-9f15-88094f3c4a02: change waiting.\n"));
    CHECK(test, has("status: cancelled\n"));
}

static void t_a_booking_the_website_refused_cannot_be_changed(ctest_t *test) {
    const ev_t *fact;
    resv_request_t made;
    CHECK(test, seeded());
    rvtfx_args_begin();
    rvtfx_args_str("event_id", rvtfx_event_text(RVTFX_WINTER));
    rvtfx_args_str("table", "booth-4");
    rvtfx_args_raw("party_size", "2");
    rvtfx_args_str("arrival", "23:00");
    rvtfx_args_str("guest_name", "Cleo Invented");
    CHECK(test, rvtfx_call("book_reservation", rvtfx_args_end()) && !rvtfx_is_error());
    fact = rvtfx_new_fact(0);
    CHECK(test, fact != NULL);
    if (fact == NULL) return;
    memcpy(&made, fact->p.b, sizeof made);
    CHECK(test, rvtfx_fail(made.change, "website: guest already booked"));
    rvtfx_args_begin();
    rvtfx_args_str("reservation_id", rvtfx_uuid(made.resv));
    rvtfx_args_str("reason", "No show");
    rvtfx_call("cancel_reservation", rvtfx_args_end());
    CHECK(test, starts("Refused: the reservation is not booked.\nReservation "));
    CHECK(test, has(": last change failed.\n") && has("status: not booked\n"));
    CHECK(test, has("| book | failed: website: guest already booked\n"));
}

CTEST_SUITE("resvtool_cancel",
            {"a_cancellation_is_requested_with_its_reason", t_a_cancellation_is_requested_with_its_reason},
            {"a_waiting_cancellation_frees_the_table_at_once", t_a_waiting_cancellation_frees_the_table_at_once},
            {"cancelling_a_cancelled_reservation_is_refused", t_cancelling_a_cancelled_reservation_is_refused},
            {"an_applied_cancellation_can_be_reinstated", t_an_applied_cancellation_can_be_reinstated},
            {"reinstating_onto_a_table_now_taken_is_refused", t_reinstating_onto_a_table_now_taken_is_refused},
            {"a_booking_the_website_refused_cannot_be_changed", t_a_booking_the_website_refused_cannot_be_changed})
