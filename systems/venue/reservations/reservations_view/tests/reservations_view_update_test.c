#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/reservations_view/tests/reservations_view_bench.h"

static const char requested_party_and_arrival[] =
    "Requested; not yet on the website.\n"
    "Reservation 2b7e1516-28ae-4d2a-9f15-88094f3c4a01: change waiting.\n"
    "event: 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f \"Winter Opening\", starts 2026-12-05 22:00\n"
    "table: booth-1\n"
    "party: 5\n"
    "arrival: 22:00 local\n"
    "status: active\n"
    "name: Ana Example\n"
    "phone: +000 000 0101\n"
    "email: ana@example.com\n"
    "language: en\n"
    "notes: Window seat if possible.\n"
    "created: 2026-11-20 20:04\n"
    "updated: 2026-11-20 20:04\n"
    "cancelled: -\n"
    "waiting for the website: party, arrival\n"
    "changed on the website: -\n"
    "history: 1 change\n"
    "change 1 | 2026-11-29 12:00 | Teo Lazarov | update party, arrival | waiting\n";

static const char cyrillic_notes[] =
    "\xD0\x9C\xD0\xB0\xD1\x81\xD0\xB0 \xD0\xB4\xD0\xBE \xD0\xBF\xD1\x80\xD0\xBE\xD0\xB7\xD0\xBE\xD1\x80\xD0\xB5\xD1\x86\xD0\xB0, "
    "\xD0\xBC\xD0\xBE\xD0\xBB\xD1\x8F.";

static uint32_t update_one(uint32_t person, uint8_t fields, const char *table, uint8_t party) {
    view_bench_change change = view_bench_change_of(1, RESERVATIONS_KIND_UPDATE, fields, person);
    change.table = table;
    change.party = party;
    return view_bench_request(&change);
}

static bool requested_shows(unsigned resv, uint32_t change) {
    reservations_answered answered = view_bench_requested(RESERVATIONS_TOOL_UPDATE, resv, change);
    bool is_error = true;
    return view_bench_shows(&answered, &is_error) && !is_error;
}

static bool refused_shows(unsigned resv, uint8_t reason, bool *is_error) {
    reservations_answered answered = view_bench_refused(RESERVATIONS_TOOL_UPDATE, resv, reason);
    return view_bench_shows(&answered, is_error);
}

static void t_an_update_is_requested_and_shown_as_it_will_be(ctest_t *test) {
    view_bench_change change = view_bench_change_of(1, RESERVATIONS_KIND_UPDATE,
                                                    RESERVATIONS_CHANGE_PARTY | RESERVATIONS_CHANGE_ARRIVAL, VB_TEO);
    CHECK(test, reserve_view_bench_seed_pair());
    change.party = 5;
    change.arrival = 1320;
    CHECK_EQ_U64(test, view_bench_request(&change), 1);
    CHECK(test, requested_shows(1, 1));
    CHECK_EQ_STR(test, view_bench_text(), requested_party_and_arrival);
}

static const char *const applied_parts[] = {
    ": in sync.\n", "party: 5\n", "waiting for the website: -\n",
    "change 1 | 2026-11-29 12:00 | Mira Dobreva | update party | applied\n", NULL};

static const char *const failed_parts[] = {
    ": last change failed.\n", "party: 5\n",
    "change 2 | 2026-11-29 12:00 | Mira Dobreva | update party | failed: website: no such row\n", NULL};

static void t_an_applied_update_is_in_sync_and_a_failed_one_is_marked(ctest_t *test) {
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK_EQ_U64(test, update_one(VB_MIRA, RESERVATIONS_CHANGE_PARTY, NULL, 5), 1);
    CHECK(test, view_bench_apply(1));
    CHECK(test, view_bench_get_of(1));
    CHECK(test, view_bench_has_each(applied_parts));
    CHECK_EQ_U64(test, update_one(VB_MIRA, RESERVATIONS_CHANGE_PARTY, NULL, 6), 2);
    CHECK(test, view_bench_fail(2, "website: no such row"));
    CHECK(test, view_bench_get_of(1));
    CHECK(test, view_bench_has_each(failed_parts));
}

static const char *const queued_parts[] = {
    "table: booth-9\nparty: 3\n", "waiting for the website: table, party\n", "history: 2 changes\n",
    "change 2 | 2026-11-29 12:01 | Teo Lazarov | update table | waiting\n", NULL};

static void t_two_queued_changes_show_together_and_settle_in_order(ctest_t *test) {
    view_bench_change second = view_bench_change_of(1, RESERVATIONS_KIND_UPDATE, RESERVATIONS_CHANGE_TABLE, VB_TEO);
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK_EQ_U64(test, update_one(VB_MIRA, RESERVATIONS_CHANGE_PARTY, NULL, 3), 1);
    second.table = "booth-9";
    second.at_utc = VB_NOW + VB_MINUTE;
    CHECK_EQ_U64(test, view_bench_request(&second), 2);
    CHECK(test, requested_shows(1, 2));
    CHECK(test, view_bench_has_each(queued_parts));
    CHECK(test, view_bench_apply(1));
    CHECK(test, view_bench_get_of(1));
    CHECK(test, view_bench_has("waiting for the website: table\n"));
    CHECK(test, view_bench_apply(2));
    CHECK(test, view_bench_get_of(1));
    CHECK(test, view_bench_has("table: booth-9\nparty: 3\n"));
}

static void t_cyrillic_notes_in_several_parts_round_trip(ctest_t *test) {
    view_bench_change change = view_bench_change_of(1, RESERVATIONS_KIND_UPDATE, RESERVATIONS_CHANGE_NOTES, VB_MIRA);
    CHECK(test, reserve_view_bench_seed_pair());
    change.text[3] = cyrillic_notes;
    CHECK_EQ_U64(test, view_bench_request(&change), 1);
    CHECK(test, requested_shows(1, 1));
    CHECK(test, view_bench_has("notes: "));
    CHECK(test, view_bench_has(cyrillic_notes));
    CHECK(test, view_bench_apply(1));
    CHECK(test, view_bench_get_of(1));
    CHECK(test, view_bench_has(": in sync.\n"));
    CHECK(test, view_bench_has(cyrillic_notes));
}

static void t_empty_notes_remove_them(ctest_t *test) {
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK_EQ_U64(test, update_one(VB_MIRA, RESERVATIONS_CHANGE_NOTES, NULL, 0), 1);
    CHECK(test, requested_shows(1, 1));
    CHECK(test, view_bench_has("notes: -\n"));
    CHECK(test, view_bench_has("waiting for the website: notes\n"));
}

static void t_a_party_outside_the_rule_is_refused_here_without_a_command(ctest_t *test) {
    bool is_error = false;
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK(test, refused_shows(1, RESERVATIONS_REJECT_BAD_PARTY, &is_error));
    CHECK(test, is_error);
    CHECK(test, view_bench_starts("Refused: party size must be 2 to 6.\nReservation "));
    CHECK(test, view_bench_has(": in sync.\n"));
    CHECK(test, view_bench_has("party: 4\n"));
    CHECK_EQ_U64(test, view_bench_book()->last_change, 0);
}

static void t_an_arrival_after_midnight_is_refused_here(ctest_t *test) {
    bool is_error = false;
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK(test, refused_shows(1, RESERVATIONS_REJECT_BAD_ARRIVAL, &is_error));
    CHECK(test, is_error);
    CHECK(test, view_bench_starts("Refused: arrival must be between 00:00 and 23:59.\nReservation "));
}

static void t_a_taken_table_is_refused_with_the_record_unchanged(ctest_t *test) {
    reservations_answered answered = view_bench_refused(RESERVATIONS_TOOL_UPDATE, 1, RESERVATIONS_REJECT_TABLE_TAKEN);
    bool is_error = false;
    memcpy(answered.table, "terrace-3", 9);
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK(test, view_bench_shows(&answered, &is_error));
    CHECK(test, is_error);
    CHECK(test, view_bench_starts("Refused: table terrace-3 is taken at this event.\nReservation " "2b7e1516-28ae-4d2a-9f15-88094f3c4a01: in sync.\n"));
    CHECK(test, view_bench_has("table: booth-1\n"));
    CHECK(test, view_bench_has("history: none\n"));
}

static void t_tables_are_judged_in_the_view_with_waiting_changes(ctest_t *test) {
    view_bench_change other = view_bench_change_of(2, RESERVATIONS_KIND_UPDATE, RESERVATIONS_CHANGE_TABLE, VB_MIRA);
    reservations_answered answered = view_bench_refused(RESERVATIONS_TOOL_UPDATE, 2, RESERVATIONS_REJECT_TABLE_TAKEN);
    bool is_error = false;
    CHECK(test, reserve_view_bench_seed_pair());
    other.table = "booth-7";
    CHECK_EQ_U64(test, view_bench_request(&other), 1);
    CHECK_EQ_U64(test, update_one(VB_MIRA, RESERVATIONS_CHANGE_TABLE, "terrace-3", 0), 2);
    CHECK(test, view_bench_get_of(1));
    CHECK(test, view_bench_has("table: terrace-3\n"));
    memcpy(answered.table, "terrace-3", 9);
    CHECK(test, view_bench_shows(&answered, &is_error));
    CHECK(test, is_error);
    CHECK(test, view_bench_starts("Refused: table terrace-3 is taken at this event.\n"));
    CHECK(test, view_bench_has("table: booth-7\n"));
}

static void t_a_reservation_of_an_event_not_in_the_calendar_is_refused(ctest_t *test) {
    view_bench_row lost = view_bench_row_of(5, 0x70, "bar-2", 1380);
    lost.party = 2;
    bool is_error = false;
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK(test, view_bench_put(&lost));
    CHECK(test, refused_shows(5, RESERVATIONS_REJECT_NO_EVENT, &is_error));
    CHECK(test, is_error);
    CHECK(test, view_bench_starts("Refused: the event is not in the calendar.\nReservation "));
    CHECK(test, view_bench_has("(not in the calendar)\n"));
}

static void t_a_table_with_a_nul_byte_is_refused_as_not_valid(ctest_t *test) {
    bool is_error = false;
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK(test, refused_shows(1, RESERVATIONS_REJECT_BAD_TABLE, &is_error));
    CHECK(test, is_error);
    CHECK(test, view_bench_starts("Refused: the table id is not valid.\nReservation "));
}

static void t_all_change_slots_waiting_is_refused(ctest_t *test) {
    bool is_error = false;
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK(test, refused_shows(1, RESERVATIONS_REJECT_CHANGES_FULL, &is_error));
    CHECK(test, is_error);
    CHECK(test, view_bench_starts("Refused: too many changes are waiting for the website.\nReservation " "2b7e1516-28ae-4d2a-9f15-88094f3c4a01: in sync.\n"));
}

CTEST_SUITE("reservations_view_update",
            {"an_update_is_requested_and_shown_as_it_will_be", t_an_update_is_requested_and_shown_as_it_will_be},
            {"an_applied_update_is_in_sync_and_a_failed_one_is_marked",
             t_an_applied_update_is_in_sync_and_a_failed_one_is_marked},
            {"two_queued_changes_show_together_and_settle_in_order",
             t_two_queued_changes_show_together_and_settle_in_order},
            {"cyrillic_notes_in_several_parts_round_trip", t_cyrillic_notes_in_several_parts_round_trip},
            {"empty_notes_remove_them", t_empty_notes_remove_them},
            {"a_party_outside_the_rule_is_refused_here_without_a_command",
             t_a_party_outside_the_rule_is_refused_here_without_a_command},
            {"an_arrival_after_midnight_is_refused_here", t_an_arrival_after_midnight_is_refused_here},
            {"a_taken_table_is_refused_with_the_record_unchanged", t_a_taken_table_is_refused_with_the_record_unchanged},
            {"tables_are_judged_in_the_view_with_waiting_changes", t_tables_are_judged_in_the_view_with_waiting_changes},
            {"a_reservation_of_an_event_not_in_the_calendar_is_refused",
             t_a_reservation_of_an_event_not_in_the_calendar_is_refused},
            {"a_table_with_a_nul_byte_is_refused_as_not_valid", t_a_table_with_a_nul_byte_is_refused_as_not_valid},
            {"all_change_slots_waiting_is_refused", t_all_change_slots_waiting_is_refused})
