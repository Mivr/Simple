#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/notify/alerttool/tests/atfx.h"

static const char not_object[] = "arguments: give a JSON object.\n";
static const char bad_status[] = "status: give open, done or all.\n";
static const char bad_from[] = "from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n";
static const char bad_to[] = "to_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n";
static const char reversed[] = "to_date: must not be before from_date.\n";
static const char bad_offset[] = "offset: give a whole number from 0 to 2048.\n";
static const char id_required[] = "notification_id: required.\n";
static const char bad_id[] = "notification_id: give a whole number from 1 to 2048.\n";
static const char bad_note[] = "note: give 1 to 160 bytes of text without line breaks.\n";
static const char unavailable[] = "notifications are not available.\n";
static char g_args[1024];

static bool open_one(void) {
    atfx_raise_t raise;
    if (!atfx_open(1796000000)) return false;
    raise = atfx_numbered(NOTIFY_KIND_INVOICE_UNPAID, 31, 1795990000, "Invoice not paid");
    return atfx_raise(&raise) == 1;
}

static const char *list_error(const char *arguments) {
    return atfx_error("list_notifications", arguments);
}

static const char *mark_error(const char *arguments) {
    return atfx_error("mark_notification_done", arguments);
}

static const char *note_args(const char *unit, size_t times) {
    size_t at;
    strcpy(g_args, "{\"notification_id\":1,\"note\":\"");
    for (at = 0; at < times; at++) strcat(g_args, unit);
    strcat(g_args, "\"}");
    return g_args;
}

static void t_list_refuses_what_is_not_an_object(ctest_t *t) {
    CHECK(t, open_one());
    CHECK_EQ_STR(t, list_error("[]"), not_object);
    CHECK_EQ_STR(t, list_error("\"open\""), not_object);
    CHECK_EQ_STR(t, list_error("3"), not_object);
    CHECK_EQ_STR(t, list_error("null"), not_object);
}

static void t_unknown_arguments_are_named_and_cut_at_64_bytes(ctest_t *t) {
    CHECK(t, open_one());
    CHECK_EQ_STR(t, list_error("{\"bogus\":1}"), "unknown argument: bogus.\n");
    CHECK_EQ_STR(t, list_error("{\"status\":\"x\",\"action\":\"list\"}"), "unknown argument: action.\n");
    CHECK_EQ_STR(t, list_error("{\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\":1}"),
                 "unknown argument: aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa.\n");
    CHECK_EQ_STR(t, mark_error("{\"aжжжжжжжжжжжжжжжжжжжжжжжжжжжжжжжжжжжж\":1}"),
                 "unknown argument: aжжжжжжжжжжжжжжжжжжжжжжжжжжжжжжж.\n");
    CHECK_EQ_STR(t, mark_error("{\"a\\nb\":1}"), "unknown argument: a?b.\n");
    CHECK_EQ_STR(t, mark_error("{\"note\":\"\",\"action\":1}"), "unknown argument: action.\n");
}

static void t_status_must_be_one_of_three_words(ctest_t *t) {
    CHECK(t, open_one());
    CHECK_EQ_STR(t, list_error("{\"status\":\"closed\"}"), bad_status);
    CHECK_EQ_STR(t, list_error("{\"status\":\"Open\"}"), bad_status);
    CHECK_EQ_STR(t, list_error("{\"status\":1}"), bad_status);
    CHECK_EQ_STR(t, list_error("{\"status\":\"\"}"), bad_status);
    CHECK_EQ_STR(t, list_error("{\"from_date\":\"x\",\"status\":\"x\"}"), bad_status);
    CHECK(t, strncmp(atfx_ok("list_notifications", "{\"status\":\"all\"}"), "1 notification,", 15) == 0);
}

static void t_dates_must_be_real_days_this_century(ctest_t *t) {
    CHECK(t, open_one());
    CHECK_EQ_STR(t, list_error("{\"from_date\":\"2026-13-01\"}"), bad_from);
    CHECK_EQ_STR(t, list_error("{\"from_date\":\"1999-12-31\"}"), bad_from);
    CHECK_EQ_STR(t, list_error("{\"from_date\":20261201}"), bad_from);
    CHECK_EQ_STR(t, list_error("{\"to_date\":\"2100-01-01\"}"), bad_to);
    CHECK_EQ_STR(t, list_error("{\"to_date\":\"2026-02-30\"}"), bad_to);
    CHECK_EQ_STR(t, list_error("{\"to_date\":\"x\",\"from_date\":\"y\"}"), bad_from);
    CHECK_EQ_STR(t, list_error("{\"from_date\":\"2026-12-02\",\"to_date\":\"2026-12-01\"}"), reversed);
    CHECK_EQ_STR(t, list_error("{\"offset\":-1,\"from_date\":\"2026-12-02\",\"to_date\":\"2026-12-01\"}"), reversed);
    CHECK(t, strncmp(atfx_ok("list_notifications", "{\"from_date\":\"2000-01-01\",\"to_date\":\"2099-12-31\"}"),
                     "1 open notification raised 2000-01-01 to 2099-12-31", 51) == 0);
    CHECK(t, strncmp(atfx_ok("list_notifications", "{\"from_date\":\"2026-12-01\",\"to_date\":\"2026-12-01\"}"),
                     "0 open notifications raised 2026-12-01 to 2026-12-01.", 53) == 0);
}

static void t_offset_is_a_whole_number_up_to_2048(ctest_t *t) {
    CHECK(t, open_one());
    CHECK_EQ_STR(t, list_error("{\"offset\":-1}"), bad_offset);
    CHECK_EQ_STR(t, list_error("{\"offset\":1.5}"), bad_offset);
    CHECK_EQ_STR(t, list_error("{\"offset\":1.0}"), bad_offset);
    CHECK_EQ_STR(t, list_error("{\"offset\":1e2}"), bad_offset);
    CHECK_EQ_STR(t, list_error("{\"offset\":\"3\"}"), bad_offset);
    CHECK_EQ_STR(t, list_error("{\"offset\":2049}"), bad_offset);
    CHECK_EQ_STR(t, list_error("{\"offset\":99999999999}"), bad_offset);
    CHECK_EQ_STR(t, atfx_ok("list_notifications", "{\"offset\":2048}"), "1 open notification, newest first.\n");
}

static void t_an_unbound_list_answers_not_available_after_the_argument_checks(ctest_t *t) {
    CHECK(t, open_one());
    CHECK(t, !atfx_bind_without(NOTIFY_SLICE));
    CHECK_EQ_STR(t, list_error("{\"status\":\"x\"}"), bad_status);
    CHECK_EQ_STR(t, list_error("{\"offset\":3000}"), bad_offset);
    CHECK_EQ_STR(t, list_error("{}"), unavailable);
    CHECK_EQ_STR(t, list_error(NULL), unavailable);
}

static void t_mark_needs_an_object_and_the_id(ctest_t *t) {
    CHECK(t, open_one());
    CHECK_EQ_STR(t, mark_error("[1]"), not_object);
    CHECK_EQ_STR(t, mark_error(NULL), id_required);
    CHECK_EQ_STR(t, mark_error("{}"), id_required);
    CHECK_EQ_STR(t, mark_error("{\"note\":\"x\"}"), id_required);
    CHECK_EQ_STR(t, mark_error("{\"note\":\"\"}"), id_required);
}

static void t_the_id_is_a_whole_number_from_1_to_2048_that_exists(ctest_t *t) {
    CHECK(t, open_one());
    CHECK_EQ_STR(t, mark_error("{\"notification_id\":0}"), bad_id);
    CHECK_EQ_STR(t, mark_error("{\"notification_id\":2049}"), bad_id);
    CHECK_EQ_STR(t, mark_error("{\"notification_id\":-1}"), bad_id);
    CHECK_EQ_STR(t, mark_error("{\"notification_id\":1.0}"), bad_id);
    CHECK_EQ_STR(t, mark_error("{\"notification_id\":1e0}"), bad_id);
    CHECK_EQ_STR(t, mark_error("{\"notification_id\":\"1\"}"), bad_id);
    CHECK_EQ_STR(t, mark_error("{\"notification_id\":true}"), bad_id);
    CHECK_EQ_STR(t, mark_error("{\"notification_id\":2}"), "notification_id: no notification 2.\n");
    CHECK_EQ_STR(t, mark_error("{\"notification_id\":2048}"), "notification_id: no notification 2048.\n");
    CHECK_EQ_STR(t, mark_error("{\"notification_id\":2,\"note\":\"\"}"), "notification_id: no notification 2.\n");
}

static void t_the_note_is_1_to_160_bytes_of_one_line_text(ctest_t *t) {
    CHECK(t, open_one());
    CHECK_EQ_STR(t, mark_error("{\"notification_id\":1,\"note\":\"\"}"), bad_note);
    CHECK_EQ_STR(t, mark_error("{\"notification_id\":1,\"note\":\"a\\nb\"}"), bad_note);
    CHECK_EQ_STR(t, mark_error("{\"notification_id\":1,\"note\":\"a\\rb\"}"), bad_note);
    CHECK_EQ_STR(t, mark_error("{\"notification_id\":1,\"note\":\"a\\tb\"}"), bad_note);
    CHECK_EQ_STR(t, mark_error("{\"notification_id\":1,\"note\":\"a\\u007fb\"}"), bad_note);
    CHECK_EQ_STR(t, mark_error("{\"notification_id\":1,\"note\":5}"), bad_note);
    CHECK_EQ_STR(t, mark_error(note_args("x", 161)), bad_note);
    CHECK_EQ_STR(t, mark_error(note_args("ж", 81)), bad_note);
    CHECK_EQ_U64(t, atfx_submits(), 0);
    CHECK(t, strncmp(atfx_ok("mark_notification_done", note_args("ж", 80)), "Done: notification 1.\n", 22) == 0);
}

static void t_the_longest_ascii_note_is_accepted(ctest_t *t) {
    CHECK(t, open_one());
    CHECK(t, strncmp(atfx_ok("mark_notification_done", note_args("x", 160)), "Done: notification 1.\n", 22) == 0);
}

static void t_an_unbound_mark_answers_not_available_after_the_argument_checks(ctest_t *t) {
    CHECK(t, open_one());
    CHECK(t, !atfx_bind_without(CLUB_SLICE_PEOPLE));
    CHECK_EQ_STR(t, mark_error("{\"notification_id\":0}"), bad_id);
    CHECK_EQ_STR(t, mark_error("{\"notification_id\":1,\"note\":\"\"}"), bad_note);
    CHECK_EQ_STR(t, mark_error("{\"notification_id\":7}"), unavailable);
    CHECK_EQ_U64(t, atfx_submits(), 0);
}

CTEST_SUITE("alerttool_args", {"list_refuses_what_is_not_an_object", t_list_refuses_what_is_not_an_object},
            {"unknown_arguments_are_named_and_cut_at_64_bytes", t_unknown_arguments_are_named_and_cut_at_64_bytes},
            {"status_must_be_one_of_three_words", t_status_must_be_one_of_three_words},
            {"dates_must_be_real_days_this_century", t_dates_must_be_real_days_this_century},
            {"offset_is_a_whole_number_up_to_2048", t_offset_is_a_whole_number_up_to_2048},
            {"an_unbound_list_answers_not_available_after_the_argument_checks",
             t_an_unbound_list_answers_not_available_after_the_argument_checks},
            {"mark_needs_an_object_and_the_id", t_mark_needs_an_object_and_the_id},
            {"the_id_is_a_whole_number_from_1_to_2048_that_exists",
             t_the_id_is_a_whole_number_from_1_to_2048_that_exists},
            {"the_note_is_1_to_160_bytes_of_one_line_text", t_the_note_is_1_to_160_bytes_of_one_line_text},
            {"the_longest_ascii_note_is_accepted", t_the_longest_ascii_note_is_accepted},
            {"an_unbound_mark_answers_not_available_after_the_argument_checks",
             t_an_unbound_mark_answers_not_available_after_the_argument_checks})
