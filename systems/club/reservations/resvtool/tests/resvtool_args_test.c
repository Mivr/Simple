#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/reservations/resvtool/tests/rvtfx.h"

typedef struct {
    const char *tool;
    const char *args;
    const char *answer;
} arg_case_t;

enum { CASES = 40 };

static const char k_resv[] = "\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\"";
static const char k_bad_resv[] = "reservation_id: expected a UUID such as 2b7e1516-28ae-4d2a-9f15-88094f3c4a01\n";
static const char k_bad_event[] = "event_id: expected a UUID such as 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\n";
static const char k_winter[] = "\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\"";
static const char k_booking[] = "\"table\":\"booth-4\",\"party_size\":3,\"arrival\":\"23:15\",\"guest_name\":\"Cleo\"";

static char g_json[CASES][512];

static const char *with(size_t slot, const char *first, const char *second, const char *third) {
    char *out = g_json[slot];
    out[0] = '\0';
    strcat(out, "{");
    strcat(out, first);
    if (second != NULL) strcat(strcat(out, ","), second);
    if (third != NULL) strcat(strcat(out, ","), third);
    strcat(out, "}");
    return out;
}

static void check_case(ctest_t *test, const arg_case_t *one) {
    size_t before = rvtfx_submits();
    CHECK(test, rvtfx_call(one->tool, one->args));
    CHECK_EQ_STR(test, rvtfx_text(), one->answer);
    CHECK(test, rvtfx_is_error());
    CHECK_EQ_U64(test, rvtfx_submits(), before);
}

static void t_listing_arguments_are_checked_by_name(ctest_t *test) {
    const arg_case_t cases[] = {
        {"list_reservations", "{}", "give event_id or date\n"},
        {"list_reservations", NULL, "give event_id or date\n"},
        {"list_reservations", "[]", "arguments must be an object\n"},
        {"list_reservations", "{\"event_id\":\"6f1c2d3e\"}", k_bad_event},
        {"list_reservations", "{\"event_id\":5}", k_bad_event},
        {"list_reservations", "{\"date\":\"2026-13-01\"}", "date: expected YYYY-MM-DD\n"},
        {"list_reservations", "{\"date\":20261205}", "date: expected YYYY-MM-DD\n"},
        {"list_reservations", with(0, k_winter, "\"date\":\"2026-12-05\"", NULL), "give event_id or date, not both\n"},
        {"list_reservations", with(1, k_winter, "\"include_cancelled\":\"yes\"", NULL),
         "include_cancelled: expected true or false\n"},
        {"list_reservations", with(2, k_winter, "\"offset\":-1", NULL), "offset: expected an integer of 0 or more\n"},
        {"list_reservations", with(3, k_winter, "\"offset\":\"3\"", NULL), "offset: expected an integer of 0 or more\n"},
        {"list_reservations", with(4, k_winter, "\"colour\":1", NULL), "unknown argument colour\n"},
        {"list_reservations", "{\"a\\tb\":1}", "unknown argument a b\n"},
    };
    size_t at;
    CHECK(test, rvtfx_standard());
    for (at = 0; at < sizeof cases / sizeof cases[0]; at++) check_case(test, &cases[at]);
}

static void t_a_long_unknown_argument_is_cut_on_a_character(ctest_t *test) {
    const char *key;
    CHECK(test, rvtfx_standard());
    key = rvtfx_repeat("ж", 40);
    rvtfx_args_begin();
    rvtfx_args_raw(key, "1");
    CHECK(test, rvtfx_call("get_reservation", rvtfx_args_end()));
    rvtfx_expect_begin("unknown argument ");
    rvtfx_expect_add(rvtfx_repeat("ж", 32));
    rvtfx_expect_add("...\n");
    CHECK_EQ_STR(test, rvtfx_text(), rvtfx_expected());
}

static void t_reservation_ids_are_checked_by_every_tool(ctest_t *test) {
    const char *tools[] = {"get_reservation", "update_reservation", "cancel_reservation", "reinstate_reservation"};
    rvtfx_row_t ana = rvtfx_ana();
    size_t at;
    CHECK(test, rvtfx_standard() && rvtfx_put(&ana));
    for (at = 0; at < 4; at++) {
        arg_case_t missing = {tools[at], "{}", k_bad_resv};
        arg_case_t shaped = {tools[at], "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a0\"}", k_bad_resv};
        arg_case_t braces = {tools[at], "{\"reservation_id\":\"{2b7e1516-28ae-4d2a-9f15-88094f3c4a01}\"}", k_bad_resv};
        arg_case_t unknown = {tools[at], "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a09\"}",
                              "reservation_id: no reservation with this id\n"};
        arg_case_t extra = {tools[at], with(at, k_resv, "\"guest\":1", NULL), "unknown argument guest\n"};
        check_case(test, &missing);
        check_case(test, &shaped);
        check_case(test, &braces);
        check_case(test, &unknown);
        check_case(test, &extra);
    }
}

static void t_update_values_are_checked_by_name(ctest_t *test) {
    const arg_case_t cases[] = {
        {"update_reservation", with(0, k_resv, NULL, NULL), "give at least one of table, party_size, arrival, notes\n"},
        {"update_reservation", with(1, k_resv, "\"table\":\"\"", NULL), "table: 1 to 16 bytes\n"},
        {"update_reservation", with(2, k_resv, "\"table\":\"booth-12345678901\"", NULL), "table: 1 to 16 bytes\n"},
        {"update_reservation", with(3, k_resv, "\"table\":7", NULL), "table: 1 to 16 bytes\n"},
        {"update_reservation", with(4, k_resv, "\"party_size\":\"4\"", NULL), "party_size: an integer from 2 to 6\n"},
        {"update_reservation", with(5, k_resv, "\"party_size\":4.5", NULL), "party_size: an integer from 2 to 6\n"},
        {"update_reservation", with(6, k_resv, "\"arrival\":\"7:30\"", NULL),
         "arrival: expected HH:MM from 00:00 to 23:59\n"},
        {"update_reservation", with(7, k_resv, "\"arrival\":\"12:60\"", NULL),
         "arrival: expected HH:MM from 00:00 to 23:59\n"},
        {"update_reservation", with(8, k_resv, "\"arrival\":1230", NULL), "arrival: expected HH:MM from 00:00 to 23:59\n"},
        {"update_reservation", with(9, k_resv, "\"notes\":null", NULL), "notes: at most 1024 bytes\n"},
        {"update_reservation", with(10, k_resv, "\"table\":\"b\",\"party_size\":true", NULL),
         "party_size: an integer from 2 to 6\n"},
    };
    rvtfx_row_t ana = rvtfx_ana();
    size_t at;
    CHECK(test, rvtfx_standard() && rvtfx_put(&ana));
    for (at = 0; at < sizeof cases / sizeof cases[0]; at++) check_case(test, &cases[at]);
}

static size_t g_tables;

static void call_with_text(const char *tool, const char *first, const char *key, size_t bytes) {
    rvtfx_args_begin();
    if (strcmp(tool, "book_reservation") == 0) {
        rvtfx_args_str("event_id", rvtfx_event_text(RVTFX_WINTER));
        rvtfx_args_str("table", rvtfx_number(++g_tables));
        rvtfx_args_raw("party_size", "3");
        rvtfx_args_str("arrival", "23:15");
        if (strcmp(key, "guest_name") != 0) rvtfx_args_str("guest_name", "Cleo");
    } else {
        rvtfx_args_str("reservation_id", first);
    }
    rvtfx_args_str(key, rvtfx_repeat("a", bytes));
    rvtfx_call(tool, rvtfx_args_end());
}

static void check_limit(ctest_t *test, const char *tool, const char *key, size_t limit, const char *answer) {
    call_with_text(tool, rvtfx_resv_text(1), key, limit);
    CHECK(test, !rvtfx_is_error());
    call_with_text(tool, rvtfx_resv_text(2), key, limit + 1);
    CHECK_EQ_STR(test, rvtfx_text(), answer);
    CHECK(test, rvtfx_is_error());
}

static void t_text_limits_take_the_limit_and_refuse_one_byte_more(ctest_t *test) {
    rvtfx_row_t ana = rvtfx_ana(), ben = rvtfx_ben();
    CHECK(test, rvtfx_standard() && rvtfx_put(&ana) && rvtfx_put(&ben));
    check_limit(test, "update_reservation", "notes", RESV_NOTES_MAX, "notes: at most 1024 bytes\n");
    check_limit(test, "cancel_reservation", "reason", RESV_CANCEL_REASON_MAX, "reason: 1 to 128 bytes\n");
    check_limit(test, "book_reservation", "guest_name", RESV_NAME_MAX, "guest_name: 1 to 128 bytes\n");
    check_limit(test, "book_reservation", "phone", RESV_PHONE_MAX, "phone: at most 32 bytes\n");
    check_limit(test, "book_reservation", "email", RESV_EMAIL_MAX, "email: at most 128 bytes\n");
    check_limit(test, "book_reservation", "notes", RESV_NOTES_MAX, "notes: at most 1024 bytes\n");
}

static void t_a_cancellation_needs_a_reason(ctest_t *test) {
    const arg_case_t cases[] = {
        {"cancel_reservation", with(0, k_resv, NULL, NULL), "reason: 1 to 128 bytes\n"},
        {"cancel_reservation", with(1, k_resv, "\"reason\":\"\"", NULL), "reason: 1 to 128 bytes\n"},
        {"cancel_reservation", with(2, k_resv, "\"reason\":3", NULL), "reason: 1 to 128 bytes\n"},
    };
    rvtfx_row_t ana = rvtfx_ana();
    size_t at;
    CHECK(test, rvtfx_standard() && rvtfx_put(&ana));
    for (at = 0; at < sizeof cases / sizeof cases[0]; at++) check_case(test, &cases[at]);
}

static void t_booking_arguments_are_checked_by_name(ctest_t *test) {
    const arg_case_t cases[] = {
        {"book_reservation", with(0, k_booking, NULL, NULL), "give event_id or date\n"},
        {"book_reservation", with(1, k_booking, k_winter, "\"date\":\"2026-12-05\""),
         "give event_id or date, not both\n"},
        {"book_reservation", with(2, k_booking, "\"event_id\":\"x\"", NULL), k_bad_event},
        {"book_reservation", with(3, k_booking, "\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e70\"", NULL),
         "event_id: no event with this id\n"},
        {"book_reservation", with(4, k_booking, "\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e62\"", NULL),
         "event_id: no event with this id\n"},
        {"book_reservation", with(5, k_booking, "\"date\":\"5.12.2026\"", NULL), "date: expected YYYY-MM-DD\n"},
        {"book_reservation", with(6, k_winter, "\"party_size\":3,\"arrival\":\"23:15\",\"guest_name\":\"C\"", NULL),
         "table: 1 to 16 bytes\n"},
        {"book_reservation", with(7, k_winter, "\"table\":\"b\",\"arrival\":\"23:15\",\"guest_name\":\"C\"", NULL),
         "party_size: an integer from 2 to 6\n"},
        {"book_reservation", with(8, k_winter, "\"table\":\"b\",\"party_size\":3,\"guest_name\":\"C\"", NULL),
         "arrival: expected HH:MM from 00:00 to 23:59\n"},
        {"book_reservation", with(9, k_winter, "\"table\":\"b\",\"party_size\":3,\"arrival\":\"23:15\"", NULL),
         "guest_name: 1 to 128 bytes\n"},
        {"book_reservation", with(10, k_booking, k_winter, "\"language\":\"EN\""),
         "language: two lowercase letters such as en\n"},
        {"book_reservation", with(11, k_booking, k_winter, "\"language\":\"eng\""),
         "language: two lowercase letters such as en\n"},
        {"book_reservation", with(12, k_booking, k_winter, "\"language\":7"),
         "language: two lowercase letters such as en\n"},
        {"book_reservation", with(13, k_booking, k_winter, "\"seats\":2"), "unknown argument seats\n"},
    };
    size_t at;
    CHECK(test, rvtfx_standard() && rvtfx_named_draft(RVTFX_DRAFT, "Only A Name"));
    for (at = 0; at < sizeof cases / sizeof cases[0]; at++) check_case(test, &cases[at]);
}

static void t_missing_slices_and_bind_problems_are_reported(ctest_t *test) {
    const uint8_t slices[] = {RESV_SLICE_CORE, RESV_SLICE_TEXTS, CLUB_SLICE_CALENDAR};
    club_env_t env;
    size_t at;
    for (at = 0; at < 3; at++) {
        CHECK(test, rvtfx_open_without(slices[at]));
        CHECK(test, rvtfx_call("list_reservations", "{\"date\":\"2026-12-05\"}"));
        CHECK_EQ_STR(test, rvtfx_text(), "the reservations are not available\n");
        CHECK(test, rvtfx_is_error());
    }
    CHECK(test, rvtfx_open());
    env = *rvtfx_env();
    CHECK(test, resvtool_toolset.bind(rvtfx_spare_ctx(), &env));
    CHECK(test, !resvtool_toolset.bind(NULL, &env));
    CHECK(test, !resvtool_toolset.bind(rvtfx_spare_ctx(), NULL));
    env.call = NULL;
    CHECK(test, !resvtool_toolset.bind(rvtfx_spare_ctx(), &env));
    env = *rvtfx_env();
    env.slices.slice = NULL;
    CHECK(test, !resvtool_toolset.bind(rvtfx_spare_ctx(), &env));
    env = *rvtfx_env();
    env.sink.submit = NULL;
    CHECK(test, !resvtool_toolset.bind(rvtfx_spare_ctx(), &env));
}

CTEST_SUITE("resvtool_args", {"listing_arguments_are_checked_by_name", t_listing_arguments_are_checked_by_name},
            {"a_long_unknown_argument_is_cut_on_a_character", t_a_long_unknown_argument_is_cut_on_a_character},
            {"reservation_ids_are_checked_by_every_tool", t_reservation_ids_are_checked_by_every_tool},
            {"update_values_are_checked_by_name", t_update_values_are_checked_by_name},
            {"text_limits_take_the_limit_and_refuse_one_byte_more",
             t_text_limits_take_the_limit_and_refuse_one_byte_more},
            {"a_cancellation_needs_a_reason", t_a_cancellation_needs_a_reason},
            {"booking_arguments_are_checked_by_name", t_booking_arguments_are_checked_by_name},
            {"missing_slices_and_bind_problems_are_reported", t_missing_slices_and_bind_problems_are_reported})
