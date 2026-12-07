#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/reservations_view/tests/reservations_view_bench.h"

enum { QUIET = 0x63, QUIET_START = VB_OPENING + 7 * VB_DAY, COLD = 1000 };

static const char booked_tail[] =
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

static char booked_text[1024];

static bool seeded(void) {
    view_bench_row ana = view_bench_ana();
    return reserve_view_bench_standard() && view_bench_put(&ana) && view_bench_event(QUIET, QUIET_START, QUIET_START + VB_DAY, "Quiet");
}

static view_bench_change booking(unsigned resv, unsigned event, const char *table, const char *name) {
    view_bench_change change = view_bench_change_of(resv, RESERVATIONS_KIND_BOOK, RESERVATIONS_CHANGE_FIELDS_ALL, VB_MIRA);
    change.event = event;
    change.table = table;
    change.party = 3;
    change.arrival = 1395;
    change.text[0] = name;
    return change;
}

static bool booked_shows(unsigned resv, uint32_t change) {
    reservations_answered answered = view_bench_requested(RESERVATIONS_TOOL_BOOK, resv, change);
    bool is_error = true;
    return view_bench_shows(&answered, &is_error) && !is_error;
}

static bool book_cleo(unsigned resv) {
    view_bench_change change = booking(resv, VB_WINTER, "booth-4", "Cleo Invented");
    change.text[1] = "+000 000 0303";
    change.text[2] = "cleo@example.com";
    change.lang = "bg";
    return view_bench_request(&change) == 1;
}

static void t_a_booking_gets_its_id_at_once_and_waits(ctest_t *test) {
    CHECK(test, seeded());
    CHECK(test, book_cleo(COLD));
    CHECK(test, booked_shows(COLD, 1));
    (void)strcpy(booked_text, "Requested; not yet on the website.\nReservation ");
    (void)strcat(booked_text, view_bench_resv_text(COLD));
    (void)strcat(booked_text, booked_tail);
    CHECK_EQ_STR(test, view_bench_text(), booked_text);
}

static const char *const applied_parts[] = {
    ": in sync.\n", "status: active\n", "name: Cleo Invented\n", "| book | applied\n", "waiting for the website: -\n", NULL};

static const char *const refused_parts[] = {": last change failed.\n", "status: not booked\n", "name: Cleo Invented\n", NULL};

static void t_an_applied_booking_is_in_sync_and_a_refused_one_is_not_booked(ctest_t *test) {
    view_bench_change second = booking(COLD + 1, VB_WINTER, "booth-6", "Cleo Invented");
    CHECK(test, seeded());
    CHECK(test, book_cleo(COLD));
    CHECK(test, view_bench_apply(1));
    CHECK(test, view_bench_get_of(COLD));
    CHECK(test, view_bench_has_each(applied_parts));
    second.person = VB_TEO;
    second.at_utc = VB_NOW + VB_HOUR;
    CHECK_EQ_U64(test, view_bench_request(&second), 2);
    CHECK(test, view_bench_fail(2, "website: guest already booked"));
    CHECK(test, view_bench_get_of(COLD + 1));
    CHECK(test, view_bench_has_each(refused_parts));
}

static void t_a_night_with_one_event_can_be_booked_by_date(ctest_t *test) {
    view_bench_change change = booking(COLD, QUIET, "booth-1", "Cleo Invented");
    CHECK(test, seeded());
    CHECK_EQ_U64(test, view_bench_request(&change), 1);
    CHECK(test, booked_shows(COLD, 1));
    CHECK(test, view_bench_has("event: 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e63 \"Quiet\", starts 2026-12-12 22:00\n"));
    CHECK(test, view_bench_has("language: en\n"));
}

static bool says_error(const char *tail) {
    reservations_answered answered = reserve_view_bench_answered(RESERVATIONS_TOOL_BOOK, RESERVATIONS_OUTCOME_BAD_ARGUMENTS, 0);
    view_bench_reply reply = {.is_error = true, .text = tail};
    char line[128];
    (void)strcpy(line, tail);
    (void)strcat(line, "\n");
    reply.text = line;
    return reserve_view_bench_reply_is(&answered, tail, &reply);
}

static void t_a_night_with_two_events_or_none_names_the_date(ctest_t *test) {
    CHECK(test, seeded());
    CHECK(test, says_error("date: 2026-12-05 has 2 events; give event_id"));
    CHECK(test, says_error("date: no event on 2026-12-20"));
    CHECK_EQ_U64(test, view_bench_book()->last_change, 0);
}

static bool refused_line(uint8_t reason, const char *table, const char *expected) {
    reservations_answered answered = view_bench_refused(RESERVATIONS_TOOL_BOOK, 0, reason);
    view_bench_reply reply = {.is_error = true, .text = expected};
    if (table != NULL) memcpy(answered.table, table, strlen(table));
    return reserve_view_bench_reply_is(&answered, "", &reply);
}

static void t_a_taken_table_refuses_the_booking_with_the_line_only(ctest_t *test) {
    CHECK(test, seeded());
    CHECK(test, refused_line(RESERVATIONS_REJECT_TABLE_TAKEN, "booth-1", "Refused: table booth-1 is taken at this event.\n"));
    CHECK_EQ_U64(test, view_bench_book()->last_change, 0);
}

static void t_a_waiting_booking_holds_its_table(ctest_t *test) {
    CHECK(test, seeded());
    CHECK(test, book_cleo(COLD));
    CHECK(test, refused_line(RESERVATIONS_REJECT_TABLE_TAKEN, "booth-4", "Refused: table booth-4 is taken at this event.\n"));
}

static void t_an_ended_event_refuses_the_booking(ctest_t *test) {
    CHECK(test, seeded());
    CHECK(test, refused_line(RESERVATIONS_REJECT_EVENT_ENDED, NULL, "Refused: the event has ended.\n"));
}

static void t_party_and_arrival_rules_refuse_the_booking_here(ctest_t *test) {
    CHECK(test, seeded());
    CHECK(test, refused_line(RESERVATIONS_REJECT_BAD_PARTY, NULL, "Refused: party size must be 2 to 6.\n"));
    CHECK(test, refused_line(RESERVATIONS_REJECT_BAD_ARRIVAL, NULL, "Refused: arrival must be between 00:00 and 23:59.\n"));
    CHECK_EQ_U64(test, view_bench_book()->last_change, 0);
}

static void t_cyrillic_names_and_long_notes_round_trip(ctest_t *test) {
    const char *notes = reserve_view_bench_repeat("\xD0\x91\xD0\xB5\xD0\xBB\xD0\xB5\xD0\xB6\xD0\xBA\xD0\xB0 \xD0\xB7\xD0\xB0 "
                                          "\xD0\xBC\xD0\xB0\xD1\x81\xD0\xB0\xD1\x82\xD0\xB0. ", 20);
    view_bench_change change = booking(COLD, VB_WINTER, "\xD1\x81\xD0\xB5\xD0\xBF\xD0\xB0\xD1\x80\xD0\xB5-2",
                                       "\xD0\x9A\xD0\xBB\xD0\xB5\xD0\xBE \xD0\x98\xD0\xB7\xD0\xBC\xD0\xB8\xD1\x81\xD0\xBB\xD0\xB5\xD0\xBD\xD0\xB0");
    CHECK(test, seeded());
    change.party = 4;
    change.arrival = 30;
    change.text[3] = notes;
    CHECK(test, strlen(notes) > 6 * 52);
    CHECK(test, strlen(notes) <= RESERVATIONS_NOTES_MAX);
    CHECK_EQ_U64(test, view_bench_request(&change), 1);
    CHECK(test, booked_shows(COLD, 1));
    CHECK(test, view_bench_has("table: \xD1\x81\xD0\xB5\xD0\xBF\xD0\xB0\xD1\x80\xD0\xB5-2\n"));
    CHECK(test, view_bench_has("arrival: 00:30 local\n"));
    CHECK(test, view_bench_has("name: \xD0\x9A\xD0\xBB\xD0\xB5\xD0\xBE \xD0\x98\xD0\xB7\xD0\xBC\xD0\xB8\xD1\x81\xD0\xBB\xD0\xB5\xD0\xBD\xD0\xB0\n"));
    CHECK(test, view_bench_has(notes));
}

CTEST_SUITE("reservations_view_book",
            {"a_booking_gets_its_id_at_once_and_waits", t_a_booking_gets_its_id_at_once_and_waits},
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
