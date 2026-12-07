#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/reservations_ask/tests/reservations_ask_bench.h"

typedef struct arg_case {
    uint16_t tool;
    const char *args;
    const char *answer;
} arg_case;

enum { CASES = 40, JSON_BYTES = 2048 };

static const char resv_one[] = "\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\"";
static const char bad_resv[] = "reservation_id: expected a UUID such as 2b7e1516-28ae-4d2a-9f15-88094f3c4a01\n";
static const char bad_event[] = "event_id: expected a UUID such as 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\n";
static const char winter[] = "\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\"";
static const char booking[] = "\"table\":\"booth-4\",\"party_size\":3,\"arrival\":\"23:15\",\"guest_name\":\"Cleo\"";

static char json_cases[CASES][512];

static const char *with(size_t slot, const char *first, const char *second, const char *third) {
    char *json = json_cases[slot];
    json[0] = '\0';
    strcat(json, "{");
    strcat(json, first);
    if (second != NULL) strcat(strcat(json, ","), second);
    if (third != NULL) strcat(strcat(json, ","), third);
    strcat(json, "}");
    return json;
}

static void check_case(ctest_t *test, const arg_case *one) {
    CHECK(test, reserve_ask_bench_refused(one->tool, one->args, one->answer));
}

static void check_cases(ctest_t *test, const arg_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) check_case(test, &cases[index]);
}

static void t_listing_arguments_are_checked_by_name(ctest_t *test) {
    const arg_case cases[] = {
        {RESERVATIONS_TOOL_LIST, "{}", "give event_id or date\n"},
        {RESERVATIONS_TOOL_LIST, "{\"event_id\":\"6f1c2d3e\"}", bad_event},
        {RESERVATIONS_TOOL_LIST, "{\"event_id\":5}", bad_event},
        {RESERVATIONS_TOOL_LIST, "{\"date\":\"2026-13-01\"}", "date: expected YYYY-MM-DD\n"},
        {RESERVATIONS_TOOL_LIST, "{\"date\":20261205}", "date: expected YYYY-MM-DD\n"},
        {RESERVATIONS_TOOL_LIST, with(0, winter, "\"date\":\"2026-12-05\"", NULL), "give event_id or date, not both\n"},
        {RESERVATIONS_TOOL_LIST, with(1, winter, "\"include_cancelled\":\"yes\"", NULL),
         "include_cancelled: expected true or false\n"},
        {RESERVATIONS_TOOL_LIST, with(2, winter, "\"offset\":-1", NULL), "offset: expected an integer of 0 or more\n"},
        {RESERVATIONS_TOOL_LIST, with(3, winter, "\"offset\":\"3\"", NULL), "offset: expected an integer of 0 or more\n"},
        {RESERVATIONS_TOOL_LIST, with(4, winter, "\"colour\":1", NULL), "unknown argument colour\n"},
        {RESERVATIONS_TOOL_LIST, "{\"a\\tb\":1}", "unknown argument a b\n"},
    };
    CHECK(test, ask_bench_standard());
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_long_unknown_argument_is_cut_on_a_character(ctest_t *test) {
    static char arguments[JSON_BYTES];
    static char answer[JSON_BYTES];
    strcpy(arguments, "{\"");
    strcpy(answer, "unknown argument ");
    for (size_t index = 0; index < 40; index++) strcat(arguments, "\xD0\xB6");
    for (size_t index = 0; index < 32; index++) strcat(answer, "\xD0\xB6");
    strcat(arguments, "\":1}");
    strcat(answer, "...\n");
    CHECK(test, ask_bench_standard());
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_GET, arguments, answer));
}

static void t_reservation_ids_are_checked_by_every_tool(ctest_t *test) {
    const uint16_t tools[] = {RESERVATIONS_TOOL_GET, RESERVATIONS_TOOL_UPDATE, RESERVATIONS_TOOL_CANCEL,
                              RESERVATIONS_TOOL_REINSTATE};
    CHECK(test, ask_bench_seeded());
    for (size_t index = 0; index < 4; index++) {
        const arg_case cases[] = {
            {tools[index], "{}", bad_resv},
            {tools[index], "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a0\"}", bad_resv},
            {tools[index], "{\"reservation_id\":\"{2b7e1516-28ae-4d2a-9f15-88094f3c4a01}\"}", bad_resv},
            {tools[index], "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a09\"}",
             "reservation_id: no reservation with this id\n"},
            {tools[index], with(index, resv_one, "\"guest\":1", NULL), "unknown argument guest\n"},
        };
        check_cases(test, cases, sizeof cases / sizeof cases[0]);
    }
}

static void t_update_values_are_checked_by_name(ctest_t *test) {
    const arg_case cases[] = {
        {RESERVATIONS_TOOL_UPDATE, with(0, resv_one, NULL, NULL), "give at least one of table, party_size, arrival, notes\n"},
        {RESERVATIONS_TOOL_UPDATE, with(1, resv_one, "\"table\":\"\"", NULL), "table: 1 to 16 bytes\n"},
        {RESERVATIONS_TOOL_UPDATE, with(2, resv_one, "\"table\":\"booth-12345678901\"", NULL), "table: 1 to 16 bytes\n"},
        {RESERVATIONS_TOOL_UPDATE, with(3, resv_one, "\"table\":7", NULL), "table: 1 to 16 bytes\n"},
        {RESERVATIONS_TOOL_UPDATE, with(4, resv_one, "\"party_size\":\"4\"", NULL), "party_size: an integer from 2 to 6\n"},
        {RESERVATIONS_TOOL_UPDATE, with(5, resv_one, "\"party_size\":4.5", NULL), "party_size: an integer from 2 to 6\n"},
        {RESERVATIONS_TOOL_UPDATE, with(6, resv_one, "\"arrival\":\"7:30\"", NULL),
         "arrival: expected HH:MM from 00:00 to 23:59\n"},
        {RESERVATIONS_TOOL_UPDATE, with(7, resv_one, "\"arrival\":\"12:60\"", NULL),
         "arrival: expected HH:MM from 00:00 to 23:59\n"},
        {RESERVATIONS_TOOL_UPDATE, with(8, resv_one, "\"arrival\":1230", NULL),
         "arrival: expected HH:MM from 00:00 to 23:59\n"},
        {RESERVATIONS_TOOL_UPDATE, with(9, resv_one, "\"notes\":null", NULL), "notes: at most 1024 bytes\n"},
        {RESERVATIONS_TOOL_UPDATE, with(10, resv_one, "\"table\":\"b\",\"party_size\":true", NULL),
         "party_size: an integer from 2 to 6\n"},
    };
    CHECK(test, ask_bench_seeded());
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static const char *text_call(char *json, uint16_t tool, const char *key, size_t bytes) {
    static char value[JSON_BYTES];
    memset(value, 0, sizeof value);
    memset(value, 'a', bytes);
    if (tool == RESERVATIONS_TOOL_BOOK) {
        snprintf(json, JSON_BYTES, "{%s,\"table\":\"t-%zu\",\"party_size\":3,\"arrival\":\"23:15\"%s,\"%s\":\"%s\"}",
                 winter, bytes, strcmp(key, "guest_name") == 0 ? "" : ",\"guest_name\":\"Cleo\"", key, value);
        return json;
    }
    snprintf(json, JSON_BYTES, "{%s,\"%s\":\"%s\"}", resv_one, key, value);
    return json;
}

typedef struct text_limit {
    uint16_t tool;
    const char *key;
    size_t limit;
    const char *answer;
} text_limit;

static void check_limit(ctest_t *test, const text_limit *row) {
    static char json[JSON_BYTES];
    CHECK_EQ_I64(test, ask_bench_ask(row->tool, text_call(json, row->tool, row->key, row->limit)), EVTEST_OK);
    CHECK_EQ_U64(test, ask_bench_outputs(), 1);
    CHECK(test, ask_bench_output_kind(0) != RESERVATIONS_ANSWERED);
    CHECK(test, reserve_ask_bench_refused(row->tool, text_call(json, row->tool, row->key, row->limit + 1u), row->answer));
}

static void t_text_limits_take_the_limit_and_refuse_one_byte_more(ctest_t *test) {
    CHECK(test, ask_bench_seeded());
    static const text_limit rows[] = {
        {RESERVATIONS_TOOL_UPDATE, "notes", RESERVATIONS_NOTES_MAX, "notes: at most 1024 bytes\n"},
        {RESERVATIONS_TOOL_CANCEL, "reason", RESERVATIONS_REASON_MAX, "reason: 1 to 128 bytes\n"},
        {RESERVATIONS_TOOL_BOOK, "guest_name", RESERVATIONS_NAME_MAX, "guest_name: 1 to 128 bytes\n"},
        {RESERVATIONS_TOOL_BOOK, "phone", RESERVATIONS_PHONE_MAX, "phone: at most 32 bytes\n"},
        {RESERVATIONS_TOOL_BOOK, "email", RESERVATIONS_EMAIL_MAX, "email: at most 128 bytes\n"},
        {RESERVATIONS_TOOL_BOOK, "notes", RESERVATIONS_NOTES_MAX, "notes: at most 1024 bytes\n"},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) check_limit(test, &rows[index]);
}

static void t_a_cancellation_needs_a_reason(ctest_t *test) {
    const arg_case cases[] = {
        {RESERVATIONS_TOOL_CANCEL, with(0, resv_one, NULL, NULL), "reason: 1 to 128 bytes\n"},
        {RESERVATIONS_TOOL_CANCEL, with(1, resv_one, "\"reason\":\"\"", NULL), "reason: 1 to 128 bytes\n"},
        {RESERVATIONS_TOOL_CANCEL, with(2, resv_one, "\"reason\":3", NULL), "reason: 1 to 128 bytes\n"},
    };
    CHECK(test, ask_bench_seeded());
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_booking_arguments_are_checked_by_name(ctest_t *test) {
    const arg_case cases[] = {
        {RESERVATIONS_TOOL_BOOK, with(0, booking, NULL, NULL), "give event_id or date\n"},
        {RESERVATIONS_TOOL_BOOK, with(1, booking, winter, "\"date\":\"2026-12-05\""), "give event_id or date, not both\n"},
        {RESERVATIONS_TOOL_BOOK, with(2, booking, "\"event_id\":\"x\"", NULL), bad_event},
        {RESERVATIONS_TOOL_BOOK, with(3, booking, "\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e70\"", NULL),
         "event_id: no event with this id\n"},
        {RESERVATIONS_TOOL_BOOK, with(4, booking, "\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e62\"", NULL),
         "event_id: no event with this id\n"},
        {RESERVATIONS_TOOL_BOOK, with(5, booking, "\"date\":\"5.12.2026\"", NULL), "date: expected YYYY-MM-DD\n"},
        {RESERVATIONS_TOOL_BOOK, with(6, winter, "\"party_size\":3,\"arrival\":\"23:15\",\"guest_name\":\"C\"", NULL),
         "table: 1 to 16 bytes\n"},
        {RESERVATIONS_TOOL_BOOK, with(7, winter, "\"table\":\"b\",\"arrival\":\"23:15\",\"guest_name\":\"C\"", NULL),
         "party_size: an integer from 2 to 6\n"},
        {RESERVATIONS_TOOL_BOOK, with(8, winter, "\"table\":\"b\",\"party_size\":3,\"guest_name\":\"C\"", NULL),
         "arrival: expected HH:MM from 00:00 to 23:59\n"},
        {RESERVATIONS_TOOL_BOOK, with(9, winter, "\"table\":\"b\",\"party_size\":3,\"arrival\":\"23:15\"", NULL),
         "guest_name: 1 to 128 bytes\n"},
        {RESERVATIONS_TOOL_BOOK, with(10, booking, winter, "\"language\":\"EN\""),
         "language: two lowercase letters such as en\n"},
        {RESERVATIONS_TOOL_BOOK, with(11, booking, winter, "\"language\":\"eng\""),
         "language: two lowercase letters such as en\n"},
        {RESERVATIONS_TOOL_BOOK, with(12, booking, winter, "\"language\":7"), "language: two lowercase letters such as en\n"},
        {RESERVATIONS_TOOL_BOOK, with(13, booking, winter, "\"seats\":2"), "unknown argument seats\n"},
    };
    CHECK(test, ask_bench_standard());
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

CTEST_SUITE("reservations_ask_args",
            {"listing_arguments_are_checked_by_name", t_listing_arguments_are_checked_by_name},
            {"a_long_unknown_argument_is_cut_on_a_character", t_a_long_unknown_argument_is_cut_on_a_character},
            {"reservation_ids_are_checked_by_every_tool", t_reservation_ids_are_checked_by_every_tool},
            {"update_values_are_checked_by_name", t_update_values_are_checked_by_name},
            {"text_limits_take_the_limit_and_refuse_one_byte_more",
             t_text_limits_take_the_limit_and_refuse_one_byte_more},
            {"a_cancellation_needs_a_reason", t_a_cancellation_needs_a_reason},
            {"booking_arguments_are_checked_by_name", t_booking_arguments_are_checked_by_name})
