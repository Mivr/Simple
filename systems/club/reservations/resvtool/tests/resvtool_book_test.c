#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/reservations/resvtool/tests/rvtfx.h"

enum { QUIET = 0x63, QUIET_START = RVTFX_OPENING + 7 * RVTFX_DAY };

static const char k_booked_tail[] =
    ": change waiting.\n"
    "event: 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f \"Winter Opening\", starts 2026-12-05 22:00\n"
    "table: booth-4\n"
    "party: 3\n"
    "arrival: 23:15 local\n"
    "status: active\n"
    "name: Cleo Invented\n"
    "phone: +000 000 0303\n"
    "email: cleo@example.com\n"
    "language: bg\n"
    "notes: -\n"
    "created: 2026-11-29 12:00\n"
    "updated: 2026-11-29 12:00\n"
    "cancelled: -\n"
    "waiting for the website: event, table, party, arrival, notes, status, guest\n"
    "changed on the website: -\n"
    "history: 1 change\n"
    "change 1 | 2026-11-29 12:00 | Mira Dobreva | book | waiting\n";

static resv_request_t g_made;

static bool seeded(void) {
    rvtfx_row_t ana = rvtfx_ana();
    return rvtfx_standard() && rvtfx_put(&ana) && rvtfx_event(QUIET, QUIET_START, QUIET_START + RVTFX_DAY, "Quiet");
}

static bool has(const char *part) {
    return strstr(rvtfx_text(), part) != NULL;
}

static void begin_booking(const char *where_key, const char *where, const char *table) {
    rvtfx_args_begin();
    rvtfx_args_str(where_key, where);
    rvtfx_args_str("table", table);
    rvtfx_args_raw("party_size", "3");
    rvtfx_args_str("arrival", "23:15");
    rvtfx_args_str("guest_name", "Cleo Invented");
}

static bool book_cleo(void) {
    const ev_t *fact;
    begin_booking("event_id", rvtfx_event_text(RVTFX_WINTER), "booth-4");
    rvtfx_args_str("phone", "+000 000 0303");
    rvtfx_args_str("email", "cleo@example.com");
    rvtfx_args_str("language", "bg");
    if (!rvtfx_call("book_reservation", rvtfx_args_end()) || rvtfx_is_error()) return false;
    fact = rvtfx_new_fact(0);
    if (fact == NULL || fact->h.type != RESV_REQUESTED) return false;
    memcpy(&g_made, fact->p.b, sizeof g_made);
    return true;
}

static void get_made(void) {
    rvtfx_args_begin();
    rvtfx_args_str("reservation_id", rvtfx_uuid(g_made.resv));
    rvtfx_call("get_reservation", rvtfx_args_end());
}

static void t_a_booking_gets_its_id_at_once_and_waits(ctest_t *test) {
    CHECK(test, seeded());
    CHECK(test, book_cleo());
    rvtfx_expect_begin("Requested; not yet on the website.\nReservation ");
    rvtfx_expect_add(rvtfx_uuid(g_made.resv));
    rvtfx_expect_add(k_booked_tail);
    CHECK_EQ_STR(test, rvtfx_text(), rvtfx_expected());
    CHECK_EQ_U64(test, rvtfx_new_facts(), 4);
    CHECK_EQ_U64(test, rvtfx_new_fact_type(1), RESV_REQUEST_TEXT_SET);
    CHECK_EQ_U64(test, rvtfx_new_fact_type(3), RESV_REQUEST_TEXT_SET);
    CHECK_EQ_U64(test, g_made.kind, RESV_BOOK);
    CHECK_EQ_U64(test, g_made.texts, RESV_T_NAME | RESV_T_PHONE | RESV_T_EMAIL);
    CHECK_EQ_U64(test, g_made.resv[6] >> 4, 8);
    CHECK_EQ_U64(test, g_made.resv[8] & 0xC0, 0x80);
}

static void t_an_applied_booking_is_in_sync_and_a_refused_one_is_not_booked(ctest_t *test) {
    CHECK(test, seeded());
    CHECK(test, book_cleo());
    CHECK(test, rvtfx_apply(g_made.change));
    get_made();
    CHECK(test, has(": in sync.\n") && has("status: active\n") && has("name: Cleo Invented\n"));
    CHECK(test, has("| book | applied\n") && has("waiting for the website: -\n"));
    rvtfx_as(RVTFX_TEO, RVTFX_NOW + RVTFX_HOUR);
    begin_booking("event_id", rvtfx_event_text(RVTFX_WINTER), "booth-6");
    CHECK(test, rvtfx_call("book_reservation", rvtfx_args_end()) && !rvtfx_is_error());
    memcpy(&g_made, rvtfx_new_fact(0)->p.b, sizeof g_made);
    CHECK(test, rvtfx_fail(g_made.change, "website: guest already booked"));
    get_made();
    CHECK(test, has(": last change failed.\n") && has("status: not booked\n") && has("name: Cleo Invented\n"));
}

static void t_a_night_with_one_event_can_be_booked_by_date(ctest_t *test) {
    CHECK(test, seeded());
    begin_booking("date", "2026-12-12", "booth-1");
    CHECK(test, rvtfx_call("book_reservation", rvtfx_args_end()) && !rvtfx_is_error());
    CHECK(test, has("event: 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e63 \"Quiet\", starts 2026-12-12 22:00\n"));
    CHECK(test, has("language: en\n"));
}

static void t_a_night_with_two_events_or_none_names_the_date(ctest_t *test) {
    CHECK(test, seeded());
    begin_booking("date", "2026-12-05", "booth-4");
    CHECK(test, rvtfx_call("book_reservation", rvtfx_args_end()) && rvtfx_is_error());
    CHECK_EQ_STR(test, rvtfx_text(), "date: 2026-12-05 has 2 events; give event_id\n");
    begin_booking("date", "2026-12-20", "booth-4");
    CHECK(test, rvtfx_call("book_reservation", rvtfx_args_end()) && rvtfx_is_error());
    CHECK_EQ_STR(test, rvtfx_text(), "date: no event on 2026-12-20\n");
    CHECK_EQ_U64(test, rvtfx_new_facts(), 0);
}

static void t_a_taken_table_refuses_the_booking_with_the_line_only(ctest_t *test) {
    CHECK(test, seeded());
    begin_booking("event_id", rvtfx_event_text(RVTFX_WINTER), "booth-1");
    CHECK(test, rvtfx_call("book_reservation", rvtfx_args_end()) && rvtfx_is_error());
    CHECK_EQ_STR(test, rvtfx_text(), "Refused: table booth-1 is taken at this event.\n");
    CHECK_EQ_U64(test, rvtfx_new_facts(), 1);
    CHECK_EQ_U64(test, rvtfx_new_fact_type(0), RESV_REJECTED);
    CHECK(test, !rvtfx_new_facts_carry("Cleo"));
}

static void t_a_waiting_booking_holds_its_table(ctest_t *test) {
    CHECK(test, seeded());
    CHECK(test, book_cleo());
    begin_booking("event_id", rvtfx_event_text(RVTFX_WINTER), "booth-4");
    CHECK(test, rvtfx_call("book_reservation", rvtfx_args_end()));
    CHECK_EQ_STR(test, rvtfx_text(), "Refused: table booth-4 is taken at this event.\n");
}

static void t_an_ended_event_refuses_the_booking(ctest_t *test) {
    CHECK(test, seeded());
    begin_booking("event_id", rvtfx_event_text(RVTFX_GONE), "booth-1");
    CHECK(test, rvtfx_call("book_reservation", rvtfx_args_end()) && rvtfx_is_error());
    CHECK_EQ_STR(test, rvtfx_text(), "Refused: the event has ended.\n");
    begin_booking("date", "2026-11-21", "booth-1");
    CHECK(test, rvtfx_call("book_reservation", rvtfx_args_end()));
    CHECK_EQ_STR(test, rvtfx_text(), "Refused: the event has ended.\n");
}

static void t_party_and_arrival_rules_refuse_the_booking_here(ctest_t *test) {
    size_t before;
    CHECK(test, seeded());
    before = rvtfx_submits();
    rvtfx_args_begin();
    rvtfx_args_str("event_id", rvtfx_event_text(RVTFX_WINTER));
    rvtfx_args_str("table", "booth-4");
    rvtfx_args_raw("party_size", "9");
    rvtfx_args_str("arrival", "23:15");
    rvtfx_args_str("guest_name", "Cleo Invented");
    CHECK(test, rvtfx_call("book_reservation", rvtfx_args_end()) && rvtfx_is_error());
    CHECK_EQ_STR(test, rvtfx_text(), "Refused: party size must be 2 to 6.\n");
    rvtfx_args_begin();
    rvtfx_args_str("event_id", rvtfx_event_text(RVTFX_WINTER));
    rvtfx_args_str("table", "booth-4");
    rvtfx_args_raw("party_size", "2");
    rvtfx_args_str("arrival", "25:00");
    rvtfx_args_str("guest_name", "Cleo Invented");
    CHECK(test, rvtfx_call("book_reservation", rvtfx_args_end()) && rvtfx_is_error());
    CHECK_EQ_STR(test, rvtfx_text(), "Refused: arrival must be between 00:00 and 23:59.\n");
    CHECK_EQ_U64(test, rvtfx_submits(), before);
}

static void t_cyrillic_names_and_long_notes_round_trip(ctest_t *test) {
    const char *notes;
    CHECK(test, seeded());
    notes = rvtfx_repeat("Бележка за масата. ", 20);
    rvtfx_args_begin();
    rvtfx_args_str("event_id", rvtfx_event_text(RVTFX_WINTER));
    rvtfx_args_str("table", "сепаре-2");
    rvtfx_args_raw("party_size", "4");
    rvtfx_args_str("arrival", "00:30");
    rvtfx_args_str("guest_name", "Клео Измислена");
    rvtfx_args_str("notes", notes);
    CHECK(test, rvtfx_call("book_reservation", rvtfx_args_end()) && !rvtfx_is_error());
    CHECK(test, strlen(notes) > 6 * 52 && strlen(notes) <= RESV_NOTES_MAX);
    CHECK_EQ_U64(test, rvtfx_new_facts(), 2 + textparts_count(core_str_from_cstr(notes)));
    CHECK(test, has("table: сепаре-2\n") && has("arrival: 00:30 local\n") && has("name: Клео Измислена\n"));
    CHECK(test, has(notes));
}

CTEST_SUITE("resvtool_book", {"a_booking_gets_its_id_at_once_and_waits", t_a_booking_gets_its_id_at_once_and_waits},
            {"an_applied_booking_is_in_sync_and_a_refused_one_is_not_booked",
             t_an_applied_booking_is_in_sync_and_a_refused_one_is_not_booked},
            {"a_night_with_one_event_can_be_booked_by_date", t_a_night_with_one_event_can_be_booked_by_date},
            {"a_night_with_two_events_or_none_names_the_date", t_a_night_with_two_events_or_none_names_the_date},
            {"a_taken_table_refuses_the_booking_with_the_line_only",
             t_a_taken_table_refuses_the_booking_with_the_line_only},
            {"a_waiting_booking_holds_its_table", t_a_waiting_booking_holds_its_table},
            {"an_ended_event_refuses_the_booking", t_an_ended_event_refuses_the_booking},
            {"party_and_arrival_rules_refuse_the_booking_here", t_party_and_arrival_rules_refuse_the_booking_here},
            {"cyrillic_names_and_long_notes_round_trip", t_cyrillic_names_and_long_notes_round_trip})
