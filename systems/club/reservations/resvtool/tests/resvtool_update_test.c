#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/reservations/resvtool/tests/rvtfx.h"

static const char k_requested_party_and_arrival[] =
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

static const char k_cyrillic_notes[] =
    "Маса до прозореца, моля. Гостът празнува рожден ден; да има свещи.";

static bool seeded(void) {
    rvtfx_row_t ana = rvtfx_ana(), ben = rvtfx_ben();
    return rvtfx_standard() && rvtfx_put(&ana) && rvtfx_put(&ben);
}

static void update_one(unsigned resv, const char *key, const char *json) {
    rvtfx_args_begin();
    rvtfx_args_str("reservation_id", rvtfx_resv_text(resv));
    rvtfx_args_raw(key, json);
    rvtfx_call("update_reservation", rvtfx_args_end());
}

static void get(unsigned resv) {
    rvtfx_args_begin();
    rvtfx_args_str("reservation_id", rvtfx_resv_text(resv));
    rvtfx_call("get_reservation", rvtfx_args_end());
}

static bool has(const char *part) {
    return strstr(rvtfx_text(), part) != NULL;
}

static const resv_request_t *requested_fact(size_t index) {
    static resv_request_t request;
    const ev_t *fact = rvtfx_new_fact(index);
    if (fact == NULL || fact->h.type != RESV_REQUESTED) return NULL;
    memcpy(&request, fact->p.b, sizeof request);
    return &request;
}

static void t_an_update_is_requested_and_shown_as_it_will_be(ctest_t *test) {
    const resv_request_t *request;
    CHECK(test, seeded());
    rvtfx_as(RVTFX_TEO, RVTFX_NOW);
    rvtfx_args_begin();
    rvtfx_args_str("reservation_id", rvtfx_resv_text(1));
    rvtfx_args_raw("party_size", "5");
    rvtfx_args_str("arrival", "22:00");
    CHECK(test, rvtfx_call("update_reservation", rvtfx_args_end()));
    CHECK_EQ_STR(test, rvtfx_text(), k_requested_party_and_arrival);
    CHECK(test, !rvtfx_is_error());
    CHECK_EQ_U64(test, rvtfx_new_facts(), 1);
    request = requested_fact(0);
    CHECK(test, request != NULL);
    if (request == NULL) return;
    CHECK_EQ_U64(test, request->kind, RESV_UPDATE);
    CHECK_EQ_U64(test, request->fields, RESV_F_PARTY | RESV_F_ARRIVAL);
    CHECK_EQ_U64(test, request->party, 5);
    CHECK_EQ_U64(test, request->arrival_min, 1320);
    CHECK_EQ_U64(test, request->person, RVTFX_TEO);
    CHECK_EQ_I64(test, request->at_utc, RVTFX_NOW);
    CHECK_EQ_U64(test, request->change, 1);
}

static void t_an_applied_update_is_in_sync_and_a_failed_one_is_marked(ctest_t *test) {
    CHECK(test, seeded());
    update_one(1, "party_size", "5");
    CHECK(test, rvtfx_apply(1));
    get(1);
    CHECK(test, has(": in sync.\n") && has("party: 5\n") && has("waiting for the website: -\n"));
    CHECK(test, has("change 1 | 2026-11-29 12:00 | Mira Dobreva | update party | applied\n"));
    update_one(1, "party_size", "6");
    CHECK(test, rvtfx_fail(2, "website: no such row"));
    get(1);
    CHECK(test, has(": last change failed.\n") && has("party: 5\n"));
    CHECK(test, has("change 2 | 2026-11-29 12:00 | Mira Dobreva | update party | failed: website: no such row\n"));
}

static void t_two_queued_changes_show_together_and_settle_in_order(ctest_t *test) {
    CHECK(test, seeded());
    update_one(1, "party_size", "3");
    rvtfx_as(RVTFX_TEO, RVTFX_NOW + RVTFX_MINUTE);
    update_one(1, "table", "\"booth-9\"");
    CHECK(test, has("table: booth-9\nparty: 3\n") && has("waiting for the website: table, party\n"));
    CHECK(test, has("history: 2 changes\n"));
    CHECK(test, has("change 2 | 2026-11-29 12:01 | Teo Lazarov | update table | waiting\n"));
    CHECK(test, !rvtfx_apply(2));
    CHECK(test, rvtfx_apply(1));
    get(1);
    CHECK(test, has(": change waiting.\n") && has("waiting for the website: table\n"));
    CHECK(test, rvtfx_apply(2));
    get(1);
    CHECK(test, has(": in sync.\n") && has("table: booth-9\nparty: 3\n"));
}

static void t_cyrillic_notes_in_several_parts_round_trip(ctest_t *test) {
    size_t at, parts = textparts_count(core_str_from_cstr(k_cyrillic_notes));
    uint8_t id[16];
    CHECK(test, seeded());
    CHECK(test, parts == 3);
    rvtfx_args_begin();
    rvtfx_args_str("reservation_id", rvtfx_resv_text(1));
    rvtfx_args_str("notes", k_cyrillic_notes);
    CHECK(test, rvtfx_call("update_reservation", rvtfx_args_end()));
    CHECK(test, !rvtfx_is_error() && has(rvtfx_repeat("notes: ", 1)) && has(k_cyrillic_notes));
    CHECK_EQ_U64(test, rvtfx_new_facts(), 1 + parts);
    CHECK_EQ_U64(test, rvtfx_new_fact_type(0), RESV_REQUESTED);
    for (at = 1; at <= parts; at++) CHECK_EQ_U64(test, rvtfx_new_fact_type(at), RESV_REQUEST_TEXT_SET);
    CHECK(test, rvtfx_apply(1));
    rvtfx_resv_id(id, 1);
    CHECK(test, core_str_eq(resv_view_text(rvtfx_core(), rvtfx_texts(), id, RESV_TEXT_NOTES),
                            core_str_from_cstr(k_cyrillic_notes)));
    get(1);
    CHECK(test, has(": in sync.\n") && has("notes: Маса до прозореца, моля.") && has("свещи.\n"));
}

static void t_empty_notes_remove_them(ctest_t *test) {
    CHECK(test, seeded());
    update_one(1, "notes", "\"\"");
    CHECK(test, has("notes: -\n") && has("waiting for the website: notes\n"));
    CHECK_EQ_U64(test, rvtfx_new_facts(), 1);
    CHECK_EQ_U64(test, requested_fact(0) != NULL ? requested_fact(0)->texts : 99, 0);
}

static void t_a_party_outside_the_rule_is_refused_here_without_a_command(ctest_t *test) {
    size_t before;
    CHECK(test, seeded());
    before = rvtfx_submits();
    update_one(1, "party_size", "7");
    CHECK(test, rvtfx_is_error());
    CHECK(test, strstr(rvtfx_text(), "Refused: party size must be 2 to 6.\nReservation ") == rvtfx_text());
    CHECK(test, has(": in sync.\n") && has("party: 4\n"));
    update_one(1, "party_size", "1");
    CHECK(test, strstr(rvtfx_text(), "Refused: party size must be 2 to 6.\n") == rvtfx_text());
    CHECK_EQ_U64(test, rvtfx_submits(), before);
}

static void t_an_arrival_after_midnight_is_refused_here(ctest_t *test) {
    CHECK(test, seeded());
    update_one(1, "arrival", "\"24:00\"");
    CHECK(test, rvtfx_is_error());
    CHECK(test, strstr(rvtfx_text(), "Refused: arrival must be between 00:00 and 23:59.\nReservation ") ==
                    rvtfx_text());
    CHECK_EQ_U64(test, rvtfx_new_facts(), 0);
}

static void t_a_taken_table_is_refused_with_the_record_unchanged(ctest_t *test) {
    CHECK(test, seeded());
    update_one(1, "table", "\"terrace-3\"");
    CHECK(test, rvtfx_is_error());
    CHECK(test, strstr(rvtfx_text(), "Refused: table terrace-3 is taken at this event.\nReservation "
                                     "2b7e1516-28ae-4d2a-9f15-88094f3c4a01: in sync.\n") == rvtfx_text());
    CHECK(test, has("table: booth-1\n") && has("history: none\n"));
    CHECK_EQ_U64(test, rvtfx_new_facts(), 1);
    CHECK_EQ_U64(test, rvtfx_new_fact_type(0), RESV_REJECTED);
    CHECK(test, !rvtfx_new_facts_carry("Ana"));
}

static void t_tables_are_judged_in_the_view_with_waiting_changes(ctest_t *test) {
    CHECK(test, seeded());
    update_one(2, "table", "\"booth-7\"");
    CHECK(test, !rvtfx_is_error());
    update_one(1, "table", "\"terrace-3\"");
    CHECK(test, !rvtfx_is_error() && has("table: terrace-3\n"));
    update_one(2, "table", "\"terrace-3\"");
    CHECK(test, strstr(rvtfx_text(), "Refused: table terrace-3 is taken at this event.\n") == rvtfx_text());
    CHECK(test, has("table: booth-7\n"));
}

static void t_a_reservation_of_an_event_not_in_the_calendar_is_refused(ctest_t *test) {
    rvtfx_row_t lost = rvtfx_row(5, 0x70, "bar-2", 2, 1380);
    CHECK(test, seeded() && rvtfx_put(&lost));
    update_one(5, "party_size", "3");
    CHECK(test, rvtfx_is_error());
    CHECK(test, strstr(rvtfx_text(), "Refused: the event is not in the calendar.\nReservation ") == rvtfx_text());
    CHECK(test, has("(not in the calendar)\n"));
}

static void t_a_table_with_a_nul_byte_is_refused_as_not_valid(ctest_t *test) {
    CHECK(test, seeded());
    update_one(1, "table", "\"a\\u0000b\"");
    CHECK(test, strstr(rvtfx_text(), "Refused: the table id is not valid.\nReservation ") == rvtfx_text());
}

static void fill_waiting_changes(ctest_t *test) {
    resv_request_t request;
    size_t at;
    memset(&request, 0, sizeof request);
    rvtfx_resv_id(request.resv, 2);
    request.kind = RESV_UPDATE;
    request.fields = RESV_F_PARTY;
    request.at_utc = RVTFX_NOW;
    request.person = RVTFX_TEO;
    for (at = 0; at < RESV_CHANGES_CAP; at++) {
        request.party = (uint8_t)(2 + at % 4);
        CHECK(test, rvtfx_request(&request));
    }
}

static void t_all_change_slots_waiting_is_refused(ctest_t *test) {
    CHECK(test, seeded());
    fill_waiting_changes(test);
    update_one(1, "party_size", "3");
    CHECK(test, rvtfx_is_error());
    CHECK(test, strstr(rvtfx_text(), "Refused: too many changes are waiting for the website.\nReservation "
                                     "2b7e1516-28ae-4d2a-9f15-88094f3c4a01: in sync.\n") == rvtfx_text());
}

CTEST_SUITE("resvtool_update",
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
            {"a_taken_table_is_refused_with_the_record_unchanged",
             t_a_taken_table_is_refused_with_the_record_unchanged},
            {"tables_are_judged_in_the_view_with_waiting_changes",
             t_tables_are_judged_in_the_view_with_waiting_changes},
            {"a_reservation_of_an_event_not_in_the_calendar_is_refused",
             t_a_reservation_of_an_event_not_in_the_calendar_is_refused},
            {"a_table_with_a_nul_byte_is_refused_as_not_valid", t_a_table_with_a_nul_byte_is_refused_as_not_valid},
            {"all_change_slots_waiting_is_refused", t_all_change_slots_waiting_is_refused})
