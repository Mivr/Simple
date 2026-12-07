#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/reservations_ask/tests/reservations_ask_bench.h"

enum { JSON_BYTES = 4096 };

static const char winter[] = "\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\"";

static reservations_book booking_of(unsigned event, const char *table, uint8_t party, uint16_t arrival) {
    reservations_book request;
    memset(&request, 0, sizeof request);
    ask_bench_event_id(request.event, event);
    memcpy(request.table, table, strlen(table));
    request.party = party;
    request.arrival_min = arrival;
    memcpy(request.lang, "en", 2);
    return request;
}

static bool booked(const char *arguments, const reservations_book *request, const char *tail) {
    ask_bench_request expected = {.kind = RESERVATIONS_BOOK, .fixed = request, .fixed_bytes = sizeof *request,
                                  .tail = tail};
    return reserve_ask_bench_request_is(RESERVATIONS_TOOL_BOOK, arguments, &expected);
}

static bool refused_late(const char *arguments, unsigned event, uint8_t reason) {
    reservations_answered answered = {.outcome = RESERVATIONS_OUTCOME_REFUSED, .reason = reason};
    ask_bench_event_id(answered.event, event);
    return ask_bench_late(RESERVATIONS_TOOL_BOOK, arguments, &answered);
}

static void t_a_booking_gets_its_id_at_once_and_waits(ctest_t *test) {
    reservations_book request = booking_of(ASK_BENCH_WINTER, "booth-4", 3, 1395);
    memcpy(request.lang, "bg", 2);
    request.name_bytes = 13;
    request.phone_bytes = 13;
    request.email_bytes = 16;
    CHECK(test, ask_bench_seeded());
    CHECK(test, booked("{\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\",\"table\":\"booth-4\",\"party_size\":3,"
                       "\"arrival\":\"23:15\",\"guest_name\":\"Cleo Invented\",\"phone\":\"+000 000 0303\","
                       "\"email\":\"cleo@example.com\",\"language\":\"bg\"}",
                       &request, "Cleo Invented+000 000 0303cleo@example.com"));
}

static void t_a_night_with_one_event_can_be_booked_by_date(ctest_t *test) {
    reservations_book request = booking_of(ASK_BENCH_QUIET, "booth-1", 3, 1395);
    request.name_bytes = 13;
    CHECK(test, reserve_ask_bench_open());
    ask_bench_event(ASK_BENCH_WINTER, ASK_BENCH_OPENING, ASK_BENCH_OPENING + 6 * ASK_BENCH_HOUR);
    ask_bench_event(ASK_BENCH_QUIET, ASK_BENCH_OPENING + 7 * ASK_BENCH_DAY, ASK_BENCH_OPENING + 8 * ASK_BENCH_DAY);
    CHECK_EQ_I64(test, ask_bench_publish_calendar(), EVTEST_OK);
    CHECK(test, booked("{\"date\":\"2026-12-12\",\"table\":\"booth-1\",\"party_size\":3,\"arrival\":\"23:15\","
                       "\"guest_name\":\"Cleo Invented\"}",
                       &request, "Cleo Invented"));
}

static void t_a_night_with_two_events_or_none_names_the_date(ctest_t *test) {
    CHECK(test, ask_bench_seeded());
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_BOOK,
                                  "{\"date\":\"2026-12-05\",\"table\":\"booth-4\",\"party_size\":3,\"arrival\":\"23:15\","
                                  "\"guest_name\":\"Cleo Invented\"}",
                                  "date: 2026-12-05 has 2 events; give event_id\n"));
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_BOOK,
                                  "{\"date\":\"2026-12-20\",\"table\":\"booth-4\",\"party_size\":3,\"arrival\":\"23:15\","
                                  "\"guest_name\":\"Cleo Invented\"}",
                                  "date: no event on 2026-12-20\n"));
}

static void t_a_draft_on_the_night_is_not_counted(ctest_t *test) {
    CHECK(test, reserve_ask_bench_open());
    ask_bench_event(ASK_BENCH_WINTER, ASK_BENCH_OPENING, ASK_BENCH_OPENING + 6 * ASK_BENCH_HOUR);
    ask_bench_draft(ASK_BENCH_DRAFT);
    CHECK_EQ_I64(test, ask_bench_publish_calendar(), EVTEST_OK);
    CHECK(test, ask_bench_ask(RESERVATIONS_TOOL_BOOK, "{\"date\":\"2026-12-05\",\"table\":\"b\",\"party_size\":3,"
                                                      "\"arrival\":\"23:15\",\"guest_name\":\"C\"}") == EVTEST_OK);
    CHECK_EQ_U64(test, ask_bench_output_kind(0), RESERVATIONS_BOOK);
}

static void t_a_ninth_event_of_a_night_is_not_seen(ctest_t *test) {
    CHECK(test, reserve_ask_bench_open());
    for (unsigned index = 0; index < 9; index++) {
        ask_bench_event(0x80u + index, ASK_BENCH_OPENING + (int64_t)index * 60, ASK_BENCH_OPENING + 7200);
    }
    CHECK_EQ_I64(test, ask_bench_publish_calendar(), EVTEST_OK);
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_BOOK,
                                  "{\"date\":\"2026-12-05\",\"table\":\"b\",\"party_size\":3,\"arrival\":\"23:15\","
                                  "\"guest_name\":\"C\"}",
                                  "date: 2026-12-05 has 8 events; give event_id\n"));
}

static void t_party_and_arrival_rules_refuse_the_booking_here(ctest_t *test) {
    CHECK(test, ask_bench_seeded());
    CHECK(test, refused_late("{\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\",\"table\":\"booth-4\","
                             "\"party_size\":9,\"arrival\":\"23:15\",\"guest_name\":\"Cleo Invented\"}",
                             ASK_BENCH_WINTER, RESERVATIONS_REJECT_BAD_PARTY));
    CHECK(test, refused_late("{\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\",\"table\":\"booth-4\","
                             "\"party_size\":2,\"arrival\":\"25:00\",\"guest_name\":\"Cleo Invented\"}",
                             ASK_BENCH_WINTER, RESERVATIONS_REJECT_BAD_ARRIVAL));
}

static const char *party_call(char *json, const char *party, const char *arrival) {
    snprintf(json, JSON_BYTES, "{%s,\"table\":\"b\",\"party_size\":%s,\"arrival\":\"%s\",\"guest_name\":\"C\"}", winter,
             party, arrival);
    return json;
}

static void t_party_and_arrival_take_their_ends(ctest_t *test) {
    static char json[JSON_BYTES];
    reservations_book two = booking_of(ASK_BENCH_WINTER, "b", 2, 1439);
    reservations_book six = booking_of(ASK_BENCH_WINTER, "b", 6, 0);
    two.name_bytes = 1;
    six.name_bytes = 1;
    CHECK(test, ask_bench_standard());
    CHECK(test, booked(party_call(json, "2", "23:59"), &two, "C"));
    CHECK(test, booked(party_call(json, "6", "00:00"), &six, "C"));
}

static void t_party_and_arrival_past_their_ends_are_refused(ctest_t *test) {
    static char json[JSON_BYTES];
    CHECK(test, ask_bench_standard());
    CHECK(test, refused_late(party_call(json, "1", "23:59"), ASK_BENCH_WINTER, RESERVATIONS_REJECT_BAD_PARTY));
    CHECK(test, refused_late(party_call(json, "7", "23:59"), ASK_BENCH_WINTER, RESERVATIONS_REJECT_BAD_PARTY));
    CHECK(test, refused_late(party_call(json, "-9223372036854775808", "00:00"), ASK_BENCH_WINTER,
                             RESERVATIONS_REJECT_BAD_PARTY));
    CHECK(test, refused_late(party_call(json, "9223372036854775807", "99:59"), ASK_BENCH_WINTER,
                             RESERVATIONS_REJECT_BAD_PARTY));
    CHECK(test, refused_late(party_call(json, "3", "24:00"), ASK_BENCH_WINTER, RESERVATIONS_REJECT_BAD_ARRIVAL));
    CHECK(test, refused_late(party_call(json, "3", "99:59"), ASK_BENCH_WINTER, RESERVATIONS_REJECT_BAD_ARRIVAL));
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_BOOK, party_call(json, "9223372036854775808", "00:00"),
                                  "party_size: an integer from 2 to 6\n"));
}

static void t_late_rules_run_after_every_other_field(ctest_t *test) {
    CHECK(test, ask_bench_standard());
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_BOOK,
                                  "{\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\",\"table\":\"b\",\"party_size\":9,"
                                  "\"arrival\":\"25:00\",\"guest_name\":\"C\",\"language\":\"EN\"}",
                                  "language: two lowercase letters such as en\n"));
}

static void t_event_lookup_runs_before_other_fields(ctest_t *test) {
    CHECK(test, ask_bench_standard());
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_BOOK,
                                  "{\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e70\",\"table\":\"\",\"party_size\":\"x\"}",
                                  "event_id: no event with this id\n"));
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_BOOK, "{\"date\":\"2026-12-20\",\"table\":7}",
                                  "date: no event on 2026-12-20\n"));
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_BOOK, "{\"date\":\"2026-12-05\"}",
                                  "date: 2026-12-05 has 2 events; give event_id\n"));
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_BOOK,
                                  "{\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\",\"table\":\"\"}",
                                  "table: 1 to 16 bytes\n"));
}

static void t_an_ended_event_is_not_refused_by_the_ask(ctest_t *test) {
    reservations_book request = booking_of(ASK_BENCH_GONE, "booth-1", 3, 1395);
    request.name_bytes = 1;
    CHECK(test, ask_bench_standard());
    CHECK(test, booked("{\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e61\",\"table\":\"booth-1\",\"party_size\":3,"
                       "\"arrival\":\"23:15\",\"guest_name\":\"C\"}",
                       &request, "C"));
}

static void t_cyrillic_names_and_long_notes_round_trip(ctest_t *test) {
    static char json[JSON_BYTES];
    static char notes[JSON_BYTES];
    reservations_book request = booking_of(ASK_BENCH_WINTER, "\xD1\x81\xD0\xB5\xD0\xBF\xD0\xB0\xD1\x80\xD0\xB5-2", 4, 30);
    static char tail[JSON_BYTES];
    notes[0] = '\0';
    for (size_t index = 0; index < 20; index++) strcat(notes, "\xD0\x91\xD0\xB5\xD0\xBB\xD0\xB5\xD0\xB6\xD0\xBA\xD0\xB0 a. ");
    snprintf(json, sizeof json, "{%s,\"table\":\"%s\",\"party_size\":4,\"arrival\":\"00:30\",\"guest_name\":\"%s\","
             "\"notes\":\"%s\"}", winter, request.table, "\xD0\x9A\xD0\xBB\xD0\xB5\xD0\xBE", notes);
    snprintf(tail, sizeof tail, "%s%s", "\xD0\x9A\xD0\xBB\xD0\xB5\xD0\xBE", notes);
    request.name_bytes = 8;
    request.notes_bytes = (uint16_t)strlen(notes);
    CHECK(test, ask_bench_standard());
    CHECK(test, strlen(notes) > 6 * 52 && strlen(notes) <= RESERVATIONS_NOTES_MAX);
    CHECK(test, booked(json, &request, tail));
}

static void t_empty_phone_email_and_notes_are_not_sent(ctest_t *test) {
    reservations_book request = booking_of(ASK_BENCH_WINTER, "booth-16-chars-x", 2, 0);
    request.name_bytes = 1;
    CHECK(test, ask_bench_standard());
    CHECK_EQ_U64(test, strlen("booth-16-chars-x"), RESERVATIONS_TABLE_BYTES);
    CHECK(test, booked("{\"event_id\":\"6F1C2D3E-4A5B-4C6D-8E7F-0A1B2C3D4E5F\",\"table\":\"booth-16-chars-x\","
                       "\"party_size\":2,\"arrival\":\"00:00\",\"guest_name\":\"C\",\"phone\":\"\",\"email\":\"\","
                       "\"notes\":\"\",\"language\":\"en\"}",
                       &request, "C"));
}

static void t_a_text_of_one_to_max_bytes_names_its_field_and_limit(ctest_t *test) {
    CHECK(test, ask_bench_seeded());
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_BOOK, "{\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\"}",
                                  "table: 1 to 16 bytes\n"));
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_BOOK,
                                  "{\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\",\"table\":\"b\",\"party_size\":3,"
                                  "\"arrival\":\"23:15\",\"guest_name\":\"\"}",
                                  "guest_name: 1 to 128 bytes\n"));
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_CANCEL,
                                  "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\",\"reason\":null}",
                                  "reason: 1 to 128 bytes\n"));
}

CTEST_SUITE("reservations_ask_book",
            {"a_booking_gets_its_id_at_once_and_waits", t_a_booking_gets_its_id_at_once_and_waits},
            {"a_night_with_one_event_can_be_booked_by_date", t_a_night_with_one_event_can_be_booked_by_date},
            {"a_night_with_two_events_or_none_names_the_date", t_a_night_with_two_events_or_none_names_the_date},
            {"a_draft_on_the_night_is_not_counted", t_a_draft_on_the_night_is_not_counted},
            {"a_ninth_event_of_a_night_is_not_seen", t_a_ninth_event_of_a_night_is_not_seen},
            {"party_and_arrival_rules_refuse_the_booking_here", t_party_and_arrival_rules_refuse_the_booking_here},
            {"party_and_arrival_take_their_ends", t_party_and_arrival_take_their_ends},
            {"party_and_arrival_past_their_ends_are_refused", t_party_and_arrival_past_their_ends_are_refused},
            {"late_rules_run_after_every_other_field", t_late_rules_run_after_every_other_field},
            {"event_lookup_runs_before_other_fields", t_event_lookup_runs_before_other_fields},
            {"an_ended_event_is_not_refused_by_the_ask", t_an_ended_event_is_not_refused_by_the_ask},
            {"cyrillic_names_and_long_notes_round_trip", t_cyrillic_names_and_long_notes_round_trip},
            {"empty_phone_email_and_notes_are_not_sent", t_empty_phone_email_and_notes_are_not_sent},
            {"a_text_of_one_to_max_bytes_names_its_field_and_limit",
             t_a_text_of_one_to_max_bytes_names_its_field_and_limit})
