#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/feedback_ask/tests/feedback_ask_bench.h"

static const char list_keys_text[] = "; the arguments are status, kind, mine and offset\n";

static void t_arguments_must_be_an_object_when_a_tool_needs_one(ctest_t *test) {
    feedback_answered listed = {.word = FEEDBACK_WORD_ANY};
    CHECK(test, ask_bench_one_request());
    for (uint16_t tool = 0; tool < FEEDBACK_TOOLS; tool++) {
        if (tool == FEEDBACK_TOOL_LIST_REQUESTS) continue;
        CHECK(test, ask_bench_broken(tool, ""));
        CHECK(test, ask_bench_broken(tool, "[]"));
    }
    CHECK(test, ask_bench_broken(FEEDBACK_TOOL_LIST_REQUESTS, "\"open\""));
    CHECK(test, ask_bench_read_is(FEEDBACK_TOOL_LIST_REQUESTS, "{}", &listed));
}

static void t_an_unknown_argument_is_named_with_the_known_ones(ctest_t *test) {
    CHECK(test, ask_bench_one_request());
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_REQUEST_FEATURE, "{\"title\":\"x\",\"colour\":1}",
                                  "unknown argument colour; the arguments are title and body\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_REPORT_BUG, "{\"kind\":\"bug\"}",
                                  "unknown argument kind; the arguments are title and body\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_LIST_REQUESTS, "{\"page\":2}",
                                  "unknown argument page; the arguments are status, kind, mine and offset\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_GET_REQUEST, "{\"id\":1,\"comment_page\":2}",
                                  "unknown argument comment_page; the arguments are id and comments_from\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_COMMENT_ON_REQUEST, "{\"id\":1,\"body\":\"x\"}",
                                  "unknown argument body; the arguments are id and text\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_EDIT_REQUEST, "{\"id\":1,\"note\":\"x\"}",
                                  "unknown argument note; the arguments are id, title and body\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_WITHDRAW_REQUEST, "{\"id\":1,\"status\":\"x\"}",
                                  "unknown argument status; the arguments are id and note\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_SET_REQUEST_STATUS, "{\"id\":1,\"status\":\"planned\",\"text\":\"x\"}",
                                  "unknown argument text; the arguments are id, status, duplicate_of and note\n"));
}

static void t_an_unknown_argument_is_shown_on_one_line_and_cut(ctest_t *test) {
    const char *key = ask_bench_join(ask_bench_repeat("k", 63), "жж");
    const char *arguments = ask_bench_join(ask_bench_join("{", ask_bench_quoted(key)), ":1}");
    const char *shown = ask_bench_join(ask_bench_join("unknown argument ", ask_bench_repeat("k", 63)), "...");
    CHECK(test, ask_bench_one_request());
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_LIST_REQUESTS, "{\"a\\nb\\u0000c\\u007f\":1}",
                                  ask_bench_join("unknown argument a?b?c?", list_keys_text)));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_LIST_REQUESTS, arguments, ask_bench_join(shown, list_keys_text)));
}

typedef struct {
    uint16_t tool;
    const char *arguments;
    const char *text;
} refusal_case;

static bool all_refused(const refusal_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (!ask_bench_refused(cases[index].tool, cases[index].arguments, cases[index].text)) return false;
    }
    return true;
}

static const refusal_case text_cases[] = {
    {FEEDBACK_TOOL_REQUEST_FEATURE, "{}", "title is required\n"},
    {FEEDBACK_TOOL_REQUEST_FEATURE, "{\"body\":\"x\"}", "title is required\n"},
    {FEEDBACK_TOOL_REQUEST_FEATURE, "{\"title\":7}", "title must be a string\n"},
    {FEEDBACK_TOOL_REQUEST_FEATURE, "{\"title\":\"a\\tb\"}", "title must be one line without control characters\n"},
    {FEEDBACK_TOOL_REQUEST_FEATURE, "{\"title\":\"a\\nb\"}", "title must be one line without control characters\n"},
    {FEEDBACK_TOOL_REQUEST_FEATURE, "{\"title\":\"a\\u0000\"}", "title must be one line without control characters\n"},
    {FEEDBACK_TOOL_REQUEST_FEATURE, "{\"title\":\" \\r\\n \"}", "title must not be empty\n"},
    {FEEDBACK_TOOL_REPORT_BUG, "{\"title\":\"x\",\"body\":null}", "body must be a string\n"},
    {FEEDBACK_TOOL_REPORT_BUG, "{\"title\":\"x\",\"body\":\"a\\u0001\"}",
     "body may contain line breaks and tabs but no other control characters\n"},
    {FEEDBACK_TOOL_REPORT_BUG, "{\"title\":\"x\",\"body\":\"a\\u007fb\"}",
     "body may contain line breaks and tabs but no other control characters\n"},
    {FEEDBACK_TOOL_REPORT_BUG, "{\"title\":\"\",\"body\":\"a\\u0001\"}", "title must not be empty\n"},
};

static void t_text_arguments_are_checked_in_order(ctest_t *test) {
    feedback_open bug = {.title_bytes = 1, .body_bytes = 3, .kind = FEEDBACK_KIND_BUG};
    ask_bench_request added = {.kind = FEEDBACK_OPEN, .fixed = &bug, .fixed_bytes = sizeof bug, .tail = "xa\nb"};
    CHECK(test, ask_bench_one_request());
    CHECK(test, all_refused(text_cases, sizeof text_cases / sizeof text_cases[0]));
    CHECK(test, ask_bench_request_is(FEEDBACK_TOOL_REPORT_BUG, "{\"title\":\"x\",\"body\":\"\\ta\\nb\"}", &added));
}

static void t_argument_errors_come_before_the_signed_in_check(ctest_t *test) {
    static const char unsigned_text[] = "Refused: you are not signed in as a person; nothing was changed.\n";
    feedback_answered shown = {.request = 1};
    CHECK(test, ask_bench_one_request());
    ask_bench_as(0);
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_REQUEST_FEATURE, "{}", "title is required\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_COMMENT_ON_REQUEST, "{\"id\":\"R-9\",\"text\":\"x\"}",
                                  "id: there is no request R-9\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_COMMENT_ON_REQUEST, "{\"id\":\"R-1\",\"text\":\"x\"}", unsigned_text));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_EDIT_REQUEST, "{\"id\":\"R-1\",\"title\":\"x\"}", unsigned_text));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_WITHDRAW_REQUEST, "{\"id\":\"R-1\"}", unsigned_text));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_SET_REQUEST_STATUS, "{\"id\":\"R-1\",\"status\":\"planned\"}",
                                  unsigned_text));
    CHECK(test, ask_bench_read_is(FEEDBACK_TOOL_GET_REQUEST, "{\"id\":\"R-1\"}", &shown));
}

static const char list_status_text[] = "status must be open or one of idea, reported, accepted, confirmed, planned, "
                                       "in_progress, implemented, fixed, declined, duplicate, withdrawn\n";

static const refusal_case filter_cases[] = {
    {FEEDBACK_TOOL_LIST_REQUESTS, "{\"status\":\"done\"}", list_status_text},
    {FEEDBACK_TOOL_LIST_REQUESTS, "{\"status\":3}", list_status_text},
    {FEEDBACK_TOOL_LIST_REQUESTS, "{\"kind\":\"wish\"}", "kind must be feature or bug\n"},
    {FEEDBACK_TOOL_LIST_REQUESTS, "{\"kind\":[]}", "kind must be feature or bug\n"},
    {FEEDBACK_TOOL_LIST_REQUESTS, "{\"mine\":\"yes\"}", "mine must be true or false\n"},
    {FEEDBACK_TOOL_LIST_REQUESTS, "{\"offset\":\"1\"}", "offset must be an integer from 0 to 0\n"},
    {FEEDBACK_TOOL_LIST_REQUESTS, "{\"offset\":0.5}", "offset must be an integer from 0 to 0\n"},
};

static void t_list_filters_are_checked(ctest_t *test) {
    feedback_answered listed = {.word = FEEDBACK_WORD_ANY};
    CHECK(test, ask_bench_one_request());
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, all_refused(filter_cases, sizeof filter_cases / sizeof filter_cases[0]));
    ask_bench_as(0);
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_LIST_REQUESTS, "{\"mine\":true}", "mine needs a signed-in person\n"));
    CHECK(test, ask_bench_read_is(FEEDBACK_TOOL_LIST_REQUESTS, "{\"mine\":false}", &listed));
}

static void t_edit_needs_something_to_change(ctest_t *test) {
    CHECK(test, ask_bench_one_request());
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_EDIT_REQUEST, "{\"id\":\"R-1\"}", "give title, body or both\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_EDIT_REQUEST, "{\"id\":\"R-1\",\"title\":\"  \"}",
                                  "title must not be empty\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_EDIT_REQUEST, "{\"title\":\"x\"}", "id is required\n"));
}

static void t_comment_text_is_checked(ctest_t *test) {
    CHECK(test, ask_bench_one_request());
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_COMMENT_ON_REQUEST, "{\"id\":\"R-1\"}", "text is required\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_COMMENT_ON_REQUEST, "{\"id\":\"R-1\",\"text\":\"\\n\\n\"}",
                                  "text must not be empty\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_COMMENT_ON_REQUEST, "{\"id\":\"R-1\",\"text\":\"a\\u001bb\"}",
                                  "text may contain line breaks and tabs but no other control characters\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_COMMENT_ON_REQUEST, "{\"text\":\"a\"}", "id is required\n"));
}

static void t_a_comment_text_that_is_not_a_string_is_named(ctest_t *test) {
    CHECK(test, ask_bench_one_request());
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_COMMENT_ON_REQUEST, "{\"id\":\"R-1\",\"text\":7}",
                                  "text must be a string\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_COMMENT_ON_REQUEST, "{\"id\":\"R-1\",\"text\":null}",
                                  "text must be a string\n"));
}

static void t_withdraw_note_is_one_line(ctest_t *test) {
    feedback_set_status withdrawn = {.request = 1, .status = FEEDBACK_STATUS_WITHDRAWN};
    ask_bench_request sent = {.kind = FEEDBACK_SET_STATUS, .fixed = &withdrawn, .fixed_bytes = sizeof withdrawn};
    CHECK(test, ask_bench_one_request());
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_WITHDRAW_REQUEST, "{\"id\":\"R-1\",\"note\":\"a\\nb\"}",
                                  "note must be one line without control characters\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_WITHDRAW_REQUEST, "{\"id\":\"R-1\",\"note\":false}",
                                  "note must be a string\n"));
    CHECK(test, ask_bench_request_is(FEEDBACK_TOOL_WITHDRAW_REQUEST, "{\"id\":\"R-1\",\"note\":\"  \"}", &sent));
}

static void t_set_status_arguments_are_checked_in_order(ctest_t *test) {
    static const char status_text[] = "status must be one of idea, reported, accepted, confirmed, planned, "
                                      "in_progress, implemented, fixed, declined, duplicate\n";
    CHECK(test, ask_bench_one_request());
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_SET_REQUEST_STATUS, "{\"id\":\"R-1\"}", "status is required\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_SET_REQUEST_STATUS, "{\"id\":\"R-1\",\"status\":\"Withdrawn\"}",
                                  "status withdrawn is set with withdraw_request\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_SET_REQUEST_STATUS, "{\"id\":\"R-1\",\"status\":\"open\"}", status_text));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_SET_REQUEST_STATUS, "{\"id\":\"R-1\",\"status\":5}", status_text));
}

static void t_duplicate_of_is_checked_against_the_status_and_the_id(ctest_t *test) {
    static const char head[] = "{\"id\":\"R-1\",\"status\":\"duplicate\",\"duplicate_of\":";
    CHECK(test, ask_bench_one_request());
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_SET_REQUEST_STATUS, "{\"id\":\"R-1\",\"status\":\"duplicate\"}",
                                  "duplicate_of is required when status is duplicate\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_SET_REQUEST_STATUS,
                                  "{\"id\":\"R-1\",\"status\":\"planned\",\"duplicate_of\":1}",
                                  "duplicate_of is allowed only with status duplicate\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_SET_REQUEST_STATUS, ask_bench_join(head, "\"first\"}"),
                                  "duplicate_of must be a request id such as R-12\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_SET_REQUEST_STATUS, ask_bench_join(head, "9}"),
                                  "duplicate_of: there is no request R-9\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_SET_REQUEST_STATUS, ask_bench_join(head, "\"R-1\"}"),
                                  "duplicate_of must name another request, not R-1 itself\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_SET_REQUEST_STATUS,
                                  "{\"id\":\"R-1\",\"status\":\"planned\",\"note\":\"a\\tb\"}",
                                  "note must be one line without control characters\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_SET_REQUEST_STATUS, "{\"status\":\"planned\"}", "id is required\n"));
}

CTEST_SUITE("feedback_ask_args",
            {"arguments_must_be_an_object_when_a_tool_needs_one", t_arguments_must_be_an_object_when_a_tool_needs_one},
            {"an_unknown_argument_is_named_with_the_known_ones", t_an_unknown_argument_is_named_with_the_known_ones},
            {"an_unknown_argument_is_shown_on_one_line_and_cut", t_an_unknown_argument_is_shown_on_one_line_and_cut},
            {"text_arguments_are_checked_in_order", t_text_arguments_are_checked_in_order},
            {"argument_errors_come_before_the_signed_in_check", t_argument_errors_come_before_the_signed_in_check},
            {"list_filters_are_checked", t_list_filters_are_checked},
            {"edit_needs_something_to_change", t_edit_needs_something_to_change},
            {"comment_text_is_checked", t_comment_text_is_checked},
            {"a_comment_text_that_is_not_a_string_is_named", t_a_comment_text_that_is_not_a_string_is_named},
            {"withdraw_note_is_one_line", t_withdraw_note_is_one_line},
            {"set_status_arguments_are_checked_in_order", t_set_status_arguments_are_checked_in_order},
            {"duplicate_of_is_checked_against_the_status_and_the_id",
             t_duplicate_of_is_checked_against_the_status_and_the_id})
