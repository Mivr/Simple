#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/feedback/reqtool/tests/rtfx.h"

static bool opened(void) {
    return rtfx_open() && rtfx_people() &&
           rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, RTFX_NOW, "Export sales by weekday", NULL) == 1;
}

static bool refused_with(size_t tool, const char *args, const char *expected) {
    size_t facts = rtfx_all_facts();
    rtfx_call(tool, args);
    return strcmp(rtfx_text(), expected) == 0 && rtfx_is_error() && rtfx_all_facts() == facts;
}

static bool answered_with(size_t tool, const char *args, const char *start) {
    rtfx_call(tool, args);
    return strstr(rtfx_text(), start) == rtfx_text();
}

static void t_arguments_must_be_an_object_when_a_tool_needs_one(ctest_t *test) {
    size_t tool;
    CHECK(test, opened());
    rtfx_as(RTFX_MIRA, RTFX_NOW);
    for (tool = 0; tool < REQTOOL_N_TOOLS; tool++) {
        if (tool == REQTOOL_LIST_REQUESTS) continue;
        CHECK(test, refused_with(tool, NULL, "arguments must be an object\n"));
        CHECK(test, refused_with(tool, "[]", "arguments must be an object\n"));
    }
    CHECK(test, refused_with(REQTOOL_LIST_REQUESTS, "\"open\"", "arguments must be an object\n"));
    CHECK(test, answered_with(REQTOOL_LIST_REQUESTS, NULL, "1 request matches"));
}

static void t_an_unknown_argument_is_named_with_the_known_ones(ctest_t *test) {
    CHECK(test, opened());
    rtfx_as(RTFX_MIRA, RTFX_NOW);
    CHECK(test, refused_with(REQTOOL_REQUEST_FEATURE, "{\"title\":\"x\",\"colour\":1}",
                             "unknown argument colour; the arguments are title and body\n"));
    CHECK(test, refused_with(REQTOOL_REPORT_BUG, "{\"kind\":\"bug\"}",
                             "unknown argument kind; the arguments are title and body\n"));
    CHECK(test, refused_with(REQTOOL_LIST_REQUESTS, "{\"page\":2}",
                             "unknown argument page; the arguments are status, kind, mine and offset\n"));
    CHECK(test, refused_with(REQTOOL_GET_REQUEST, "{\"id\":1,\"comment_page\":2}",
                             "unknown argument comment_page; the arguments are id and comments_from\n"));
    CHECK(test, refused_with(REQTOOL_COMMENT_ON_REQUEST, "{\"id\":1,\"body\":\"x\"}",
                             "unknown argument body; the arguments are id and text\n"));
    CHECK(test, refused_with(REQTOOL_EDIT_REQUEST, "{\"id\":1,\"note\":\"x\"}",
                             "unknown argument note; the arguments are id, title and body\n"));
    CHECK(test, refused_with(REQTOOL_WITHDRAW_REQUEST, "{\"id\":1,\"status\":\"x\"}",
                             "unknown argument status; the arguments are id and note\n"));
    CHECK(test, refused_with(REQTOOL_SET_REQUEST_STATUS, "{\"id\":1,\"status\":\"planned\",\"text\":\"x\"}",
                             "unknown argument text; the arguments are id, status, duplicate_of and note\n"));
}

static void t_an_unknown_argument_is_shown_on_one_line_and_cut(ctest_t *test) {
    CHECK(test, opened());
    rtfx_as(RTFX_MIRA, RTFX_NOW);
    CHECK(test, refused_with(REQTOOL_LIST_REQUESTS, "{\"a\\nb\\u0000c\\u007f\":1}",
                             "unknown argument a?b?c?; the arguments are status, kind, mine and offset\n"));
    rtfx_args_begin();
    rtfx_args_number(rtfx_join(rtfx_repeat("k", 63), "жж"), "1");
    CHECK(test, refused_with(REQTOOL_LIST_REQUESTS, rtfx_args_end(),
                             rtfx_join(rtfx_join("unknown argument ", rtfx_repeat("k", 63)),
                                       "...; the arguments are status, kind, mine and offset\n")));
}

static void t_text_arguments_are_checked_in_order(ctest_t *test) {
    CHECK(test, opened());
    rtfx_as(RTFX_MIRA, RTFX_NOW);
    CHECK(test, refused_with(REQTOOL_REQUEST_FEATURE, "{}", "title is required\n"));
    CHECK(test, refused_with(REQTOOL_REQUEST_FEATURE, "{\"body\":\"x\"}", "title is required\n"));
    CHECK(test, refused_with(REQTOOL_REQUEST_FEATURE, "{\"title\":7}", "title must be a string\n"));
    CHECK(test, refused_with(REQTOOL_REQUEST_FEATURE, "{\"title\":\"a\\tb\"}",
                             "title must be one line without control characters\n"));
    CHECK(test, refused_with(REQTOOL_REQUEST_FEATURE, "{\"title\":\"a\\nb\"}",
                             "title must be one line without control characters\n"));
    CHECK(test, refused_with(REQTOOL_REQUEST_FEATURE, "{\"title\":\"a\\u0000\"}",
                             "title must be one line without control characters\n"));
    CHECK(test, refused_with(REQTOOL_REQUEST_FEATURE, "{\"title\":\" \\r\\n \"}", "title must not be empty\n"));
    CHECK(test, refused_with(REQTOOL_REPORT_BUG, "{\"title\":\"x\",\"body\":null}", "body must be a string\n"));
    CHECK(test, refused_with(REQTOOL_REPORT_BUG, "{\"title\":\"x\",\"body\":\"a\\u0001\"}",
                             "body may contain line breaks and tabs but no other control characters\n"));
    CHECK(test, refused_with(REQTOOL_REPORT_BUG, "{\"title\":\"x\",\"body\":\"a\\u007fb\"}",
                             "body may contain line breaks and tabs but no other control characters\n"));
    CHECK(test, refused_with(REQTOOL_REPORT_BUG, "{\"title\":\"\",\"body\":\"a\\u0001\"}",
                             "title must not be empty\n"));
    CHECK(test, answered_with(REQTOOL_REPORT_BUG, "{\"title\":\"x\",\"body\":\"\\ta\\nb\"}", "Added R-2.\n"));
}

static void t_argument_errors_come_before_the_signed_in_check(ctest_t *test) {
    CHECK(test, opened());
    rtfx_as(0, RTFX_NOW);
    CHECK(test, refused_with(REQTOOL_REQUEST_FEATURE, "{}", "title is required\n"));
    CHECK(test, refused_with(REQTOOL_COMMENT_ON_REQUEST, "{\"id\":\"R-9\",\"text\":\"x\"}",
                             "id: there is no request R-9\n"));
    CHECK(test, refused_with(REQTOOL_COMMENT_ON_REQUEST, "{\"id\":\"R-1\",\"text\":\"x\"}",
                             "Refused: you are not signed in as a person; nothing was changed.\n"));
    CHECK(test, refused_with(REQTOOL_EDIT_REQUEST, "{\"id\":\"R-1\",\"title\":\"x\"}",
                             "Refused: you are not signed in as a person; nothing was changed.\n"));
    CHECK(test, refused_with(REQTOOL_WITHDRAW_REQUEST, "{\"id\":\"R-1\"}",
                             "Refused: you are not signed in as a person; nothing was changed.\n"));
    CHECK(test, refused_with(REQTOOL_SET_REQUEST_STATUS, "{\"id\":\"R-1\",\"status\":\"planned\"}",
                             "Refused: you are not signed in as a person; nothing was changed.\n"));
    CHECK(test, answered_with(REQTOOL_GET_REQUEST, "{\"id\":\"R-1\"}", "R-1 feature: Export sales by weekday\n"));
}

static void t_ids_are_read_in_every_accepted_form(ctest_t *test) {
    CHECK(test, opened());
    rtfx_as(RTFX_TEO, RTFX_NOW);
    CHECK(test, answered_with(REQTOOL_GET_REQUEST, "{\"id\":\"R-1\"}", "R-1 feature:"));
    CHECK(test, answered_with(REQTOOL_GET_REQUEST, "{\"id\":\"r-1\"}", "R-1 feature:"));
    CHECK(test, answered_with(REQTOOL_GET_REQUEST, "{\"id\":\" 1 \"}", "R-1 feature:"));
    CHECK(test, answered_with(REQTOOL_GET_REQUEST, "{\"id\":\"\\tR-0001\\n\"}", "R-1 feature:"));
    CHECK(test, answered_with(REQTOOL_GET_REQUEST, "{\"id\":1}", "R-1 feature:"));
}

static void t_a_bad_id_is_named(ctest_t *test) {
    static const char *const bad[] = {"\"R-\"", "\"X-1\"", "\"R-0\"", "\"R 1\"", "\"R-1a\"", "\"4294967296\"",
                                      "\"\"", "0", "-1", "1.5", "4294967296", "true", "null", "[1]"};
    size_t at;
    CHECK(test, opened());
    rtfx_as(RTFX_TEO, RTFX_NOW);
    for (at = 0; at < sizeof bad / sizeof bad[0]; at++) {
        CHECK(test, refused_with(REQTOOL_GET_REQUEST, rtfx_join(rtfx_join("{\"id\":", bad[at]), "}"),
                                 "id must be a request id such as R-12\n"));
    }
    CHECK(test, refused_with(REQTOOL_GET_REQUEST, "{}", "id is required\n"));
    CHECK(test, refused_with(REQTOOL_GET_REQUEST, "{\"id\":\"R-4294967295\"}",
                             "id: there is no request R-4294967295\n"));
    CHECK(test, refused_with(REQTOOL_WITHDRAW_REQUEST, "{\"id\":2}", "id: there is no request R-2\n"));
}

static void t_list_filters_are_checked(ctest_t *test) {
    CHECK(test, opened());
    rtfx_as(RTFX_TEO, RTFX_NOW);
    CHECK(test, refused_with(REQTOOL_LIST_REQUESTS, "{\"status\":\"done\"}",
                             "status must be open or one of idea, reported, accepted, confirmed, planned, in_progress, "
                             "implemented, fixed, declined, duplicate, withdrawn\n"));
    CHECK(test, refused_with(REQTOOL_LIST_REQUESTS, "{\"status\":3}",
                             "status must be open or one of idea, reported, accepted, confirmed, planned, in_progress, "
                             "implemented, fixed, declined, duplicate, withdrawn\n"));
    CHECK(test, refused_with(REQTOOL_LIST_REQUESTS, "{\"kind\":\"wish\"}", "kind must be feature or bug\n"));
    CHECK(test, refused_with(REQTOOL_LIST_REQUESTS, "{\"kind\":[]}", "kind must be feature or bug\n"));
    CHECK(test, refused_with(REQTOOL_LIST_REQUESTS, "{\"mine\":\"yes\"}", "mine must be true or false\n"));
    CHECK(test, refused_with(REQTOOL_LIST_REQUESTS, "{\"offset\":\"1\"}", "offset must be an integer from 0 to 0\n"));
    CHECK(test, refused_with(REQTOOL_LIST_REQUESTS, "{\"offset\":0.5}", "offset must be an integer from 0 to 0\n"));
    rtfx_as(0, RTFX_NOW);
    CHECK(test, refused_with(REQTOOL_LIST_REQUESTS, "{\"mine\":true}", "mine needs a signed-in person\n"));
    CHECK(test, answered_with(REQTOOL_LIST_REQUESTS, "{\"mine\":false}", "1 request matches"));
}

static void t_edit_needs_something_to_change(ctest_t *test) {
    CHECK(test, opened());
    rtfx_as(RTFX_MIRA, RTFX_NOW);
    CHECK(test, refused_with(REQTOOL_EDIT_REQUEST, "{\"id\":\"R-1\"}", "give title, body or both\n"));
    CHECK(test, refused_with(REQTOOL_EDIT_REQUEST, "{\"id\":\"R-1\",\"title\":\"  \"}", "title must not be empty\n"));
    CHECK(test, refused_with(REQTOOL_EDIT_REQUEST, "{\"title\":\"x\"}", "id is required\n"));
}

static void t_comment_text_is_checked(ctest_t *test) {
    CHECK(test, opened());
    rtfx_as(RTFX_TEO, RTFX_NOW);
    CHECK(test, refused_with(REQTOOL_COMMENT_ON_REQUEST, "{\"id\":\"R-1\"}", "text is required\n"));
    CHECK(test, refused_with(REQTOOL_COMMENT_ON_REQUEST, "{\"id\":\"R-1\",\"text\":\"\\n\\n\"}",
                             "text must not be empty\n"));
    CHECK(test, refused_with(REQTOOL_COMMENT_ON_REQUEST, "{\"id\":\"R-1\",\"text\":\"a\\u001bb\"}",
                             "text may contain line breaks and tabs but no other control characters\n"));
    CHECK(test, refused_with(REQTOOL_COMMENT_ON_REQUEST, "{\"text\":\"a\"}", "id is required\n"));
}

static void t_withdraw_note_is_one_line(ctest_t *test) {
    CHECK(test, opened());
    rtfx_as(RTFX_MIRA, RTFX_NOW);
    CHECK(test, refused_with(REQTOOL_WITHDRAW_REQUEST, "{\"id\":\"R-1\",\"note\":\"a\\nb\"}",
                             "note must be one line without control characters\n"));
    CHECK(test, refused_with(REQTOOL_WITHDRAW_REQUEST, "{\"id\":\"R-1\",\"note\":false}", "note must be a string\n"));
    CHECK(test, answered_with(REQTOOL_WITHDRAW_REQUEST, "{\"id\":\"R-1\",\"note\":\"  \"}", "Withdrawn R-1.\n"));
}

static void t_set_status_arguments_are_checked_in_order(ctest_t *test) {
    CHECK(test, opened());
    rtfx_as(RTFX_TEO, RTFX_NOW);
    CHECK(test, refused_with(REQTOOL_SET_REQUEST_STATUS, "{\"id\":\"R-1\"}", "status is required\n"));
    CHECK(test, refused_with(REQTOOL_SET_REQUEST_STATUS, "{\"id\":\"R-1\",\"status\":\"Withdrawn\"}",
                             "status withdrawn is set with withdraw_request\n"));
    CHECK(test, refused_with(REQTOOL_SET_REQUEST_STATUS, "{\"id\":\"R-1\",\"status\":\"open\"}",
                             "status must be one of idea, reported, accepted, confirmed, planned, in_progress, "
                             "implemented, fixed, declined, duplicate\n"));
    CHECK(test, refused_with(REQTOOL_SET_REQUEST_STATUS, "{\"id\":\"R-1\",\"status\":5}",
                             "status must be one of idea, reported, accepted, confirmed, planned, in_progress, "
                             "implemented, fixed, declined, duplicate\n"));
}

static void t_duplicate_of_is_checked_against_the_status_and_the_id(ctest_t *test) {
    CHECK(test, opened());
    rtfx_as(RTFX_TEO, RTFX_NOW);
    CHECK(test, refused_with(REQTOOL_SET_REQUEST_STATUS, "{\"id\":\"R-1\",\"status\":\"duplicate\"}",
                             "duplicate_of is required when status is duplicate\n"));
    CHECK(test, refused_with(REQTOOL_SET_REQUEST_STATUS, "{\"id\":\"R-1\",\"status\":\"planned\",\"duplicate_of\":1}",
                             "duplicate_of is allowed only with status duplicate\n"));
    CHECK(test, refused_with(REQTOOL_SET_REQUEST_STATUS, "{\"id\":\"R-1\",\"status\":\"duplicate\",\"duplicate_of\":"
                                                         "\"first\"}",
                             "duplicate_of must be a request id such as R-12\n"));
    CHECK(test, refused_with(REQTOOL_SET_REQUEST_STATUS, "{\"id\":\"R-1\",\"status\":\"duplicate\",\"duplicate_of\":9}",
                             "duplicate_of: there is no request R-9\n"));
    CHECK(test, refused_with(REQTOOL_SET_REQUEST_STATUS, "{\"id\":\"R-1\",\"status\":\"duplicate\",\"duplicate_of\":"
                                                         "\"R-1\"}",
                             "duplicate_of must name another request, not R-1 itself\n"));
    CHECK(test, refused_with(REQTOOL_SET_REQUEST_STATUS, "{\"id\":\"R-1\",\"status\":\"planned\",\"note\":\"a\\tb\"}",
                             "note must be one line without control characters\n"));
    CHECK(test, refused_with(REQTOOL_SET_REQUEST_STATUS, "{\"status\":\"planned\"}", "id is required\n"));
}

CTEST_SUITE("reqtool_args",
            {"arguments_must_be_an_object_when_a_tool_needs_one", t_arguments_must_be_an_object_when_a_tool_needs_one},
            {"an_unknown_argument_is_named_with_the_known_ones", t_an_unknown_argument_is_named_with_the_known_ones},
            {"an_unknown_argument_is_shown_on_one_line_and_cut", t_an_unknown_argument_is_shown_on_one_line_and_cut},
            {"text_arguments_are_checked_in_order", t_text_arguments_are_checked_in_order},
            {"argument_errors_come_before_the_signed_in_check", t_argument_errors_come_before_the_signed_in_check},
            {"ids_are_read_in_every_accepted_form", t_ids_are_read_in_every_accepted_form},
            {"a_bad_id_is_named", t_a_bad_id_is_named}, {"list_filters_are_checked", t_list_filters_are_checked},
            {"edit_needs_something_to_change", t_edit_needs_something_to_change},
            {"comment_text_is_checked", t_comment_text_is_checked},
            {"withdraw_note_is_one_line", t_withdraw_note_is_one_line},
            {"set_status_arguments_are_checked_in_order", t_set_status_arguments_are_checked_in_order},
            {"duplicate_of_is_checked_against_the_status_and_the_id",
             t_duplicate_of_is_checked_against_the_status_and_the_id})
