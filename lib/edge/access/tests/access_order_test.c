#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/access/tests/edgekit.h"

enum { ENFORCE = EDGEKIT_MODE_ENFORCE, LOG = EDGEKIT_MODE_LOG };

static edgekit_outcome g_outcome;

static const edgekit_outcome *run(const char *form, edgekit_token token, edgekit_variant variant, uint8_t mode) {
    edgekit_case item = edgekit_named(form, token, variant, mode);
    if (!edgekit_run_case(&item, &g_outcome)) {
        memset(&g_outcome, 0, sizeof g_outcome);
        g_outcome.returned = (edge_rc)3;
    }
    return &g_outcome;
}

static bool refused(const edgekit_outcome *outcome, uint8_t reason, uint16_t status) {
    return outcome->returned == EDGE_REFUSED && outcome->refused.reason == reason && outcome->refused.status == status;
}

static void t_a_framing_status_comes_before_the_clock_and_the_token(ctest_t *test) {
    CHECK(test, refused(run("mcp_headers_past_cap", EDGEKIT_PERSON_BAD, EDGEKIT_UNSYNCED, ENFORCE), 1, 431));
    CHECK(test, refused(run("body_past_cap", EDGEKIT_PERSON_BAD, EDGEKIT_NORMAL, ENFORCE), 1, 413));
    CHECK(test, refused(run("no_host", EDGEKIT_PERSON, EDGEKIT_UNSYNCED, LOG), 1, 400));
    CHECK_EQ_U64(test, g_outcome.refused.verb, 0);
    CHECK(test, edgekit_zero((const unsigned char *)&g_outcome.check, sizeof g_outcome.check));
    CHECK_EQ_U64(test, g_outcome.kid.len, 0);
}

static void t_an_unknown_clock_is_503_and_no_token_is_checked(ctest_t *test) {
    const edgekit_outcome *outcome = run("origin_bad_get", EDGEKIT_PERSON_BAD, EDGEKIT_UNSYNCED, ENFORCE);
    CHECK(test, refused(outcome, HTTP_REFUSED_UNSYNCED, 503));
    CHECK_EQ_U64(test, outcome->check.present, 1);
    CHECK_EQ_U64(test, outcome->check.checked, 0);
    CHECK_EQ_U64(test, outcome->check.mode, ENFORCE);
    CHECK_EQ_U64(test, outcome->kid.len, 0);
    CHECK_EQ_U64(test, outcome->refused.verb, 2);
    CHECK_EQ_U64(test, outcome->path.len, 0);
}

static void t_a_forged_token_is_refused_before_the_origin_in_enforce_mode(ctest_t *test) {
    const edgekit_outcome *outcome = run("origin_bad_get", EDGEKIT_PERSON_BAD, EDGEKIT_NORMAL, ENFORCE);
    CHECK(test, refused(outcome, HTTP_REFUSED_FORGED, 403));
    CHECK_EQ_U64(test, outcome->check.checked, 1);
    CHECK_EQ_U64(test, outcome->check.verdict, 8);
    CHECK_EQ_U64(test, outcome->check.verdict_class, 1);
    CHECK(test, core_str_eq(outcome->kid, core_str_from_cstr(edgekit_kid)));
    CHECK_EQ_U64(test, outcome->path.len, 0);
}

static void t_log_mode_sends_a_forged_token_on_to_the_origin(ctest_t *test) {
    const edgekit_outcome *outcome = run("origin_bad_get", EDGEKIT_PERSON_BAD, EDGEKIT_NORMAL, LOG);
    CHECK(test, refused(outcome, HTTP_REFUSED_ORIGIN, 403));
    CHECK_EQ_U64(test, outcome->check.verdict, 8);
    CHECK_EQ_U64(test, outcome->check.mode, LOG);
    outcome = run("post_mcp", EDGEKIT_PERSON_BAD, EDGEKIT_NORMAL, LOG);
    CHECK_EQ_U64(test, outcome->returned, EDGE_RECEIVED);
    CHECK(test, core_str_eq(outcome->claim, core_str_from_cstr(edgekit_email)));
    CHECK_EQ_U64(test, outcome->email.len, 0);
    CHECK_EQ_U64(test, outcome->admission.kind, CALLER_ADMIT_EMAIL);
}

static void t_the_origin_comes_before_the_path_and_the_method(ctest_t *test) {
    CHECK(test, refused(run("origin_bad_other_path", EDGEKIT_PERSON, EDGEKIT_NORMAL, ENFORCE), HTTP_REFUSED_ORIGIN, 403));
    CHECK(test, refused(run("origin_bad_get", EDGEKIT_NONE, EDGEKIT_NORMAL, ENFORCE), HTTP_REFUSED_ORIGIN, 403));
    CHECK(test, refused(run("origin_good_other_path", EDGEKIT_NONE, EDGEKIT_NORMAL, ENFORCE), HTTP_REFUSED_ENDPOINT, 0));
    CHECK_EQ_U64(test, run("origin_good_then_bad", EDGEKIT_NONE, EDGEKIT_NORMAL, ENFORCE)->returned, EDGE_RECEIVED);
    CHECK(test, refused(run("origin_bad_then_good", EDGEKIT_NONE, EDGEKIT_NORMAL, ENFORCE), HTTP_REFUSED_ORIGIN, 403));
    CHECK(test, refused(run("origin_empty", EDGEKIT_NONE, EDGEKIT_NORMAL, ENFORCE), HTTP_REFUSED_ORIGIN, 403));
}

static void t_an_unknown_path_is_endpoint_with_its_path_and_no_body(ctest_t *test) {
    const edgekit_outcome *outcome = run("post_other", EDGEKIT_PERSON, EDGEKIT_NORMAL, ENFORCE);
    CHECK(test, refused(outcome, HTTP_REFUSED_ENDPOINT, 0));
    CHECK(test, core_str_eq(outcome->path, core_str_from_cstr("/other")));
    CHECK_EQ_U64(test, outcome->refused.verb, 1);
    CHECK_EQ_U64(test, outcome->refused.body_bytes, 40);
    CHECK_EQ_U64(test, outcome->len, HTTP_REFUSED_BYTES + 6 + strlen(edgekit_kid));
    CHECK(test, strstr(outcome->answer, "404 Not Found") != NULL);
    outcome = run("post_long_path", EDGEKIT_NONE, EDGEKIT_NORMAL, ENFORCE);
    CHECK_EQ_U64(test, outcome->path.len, HTTP_PATH_MAX);
}

static void t_a_method_the_row_refuses_is_endpoint_with_its_code(ctest_t *test) {
    const edgekit_outcome *outcome = run("get_mcp", EDGEKIT_NONE, EDGEKIT_NORMAL, ENFORCE);
    CHECK(test, refused(outcome, HTTP_REFUSED_ENDPOINT, 0));
    CHECK_EQ_U64(test, outcome->refused.verb, 2);
    CHECK(test, strstr(outcome->answer, "405 Method Not Allowed\r\nAllow: POST\r\n") != NULL);
    CHECK_EQ_U64(test, run("brew_mcp", EDGEKIT_NONE, EDGEKIT_NORMAL, ENFORCE)->refused.verb, HTTPROUTE_OTHER);
    CHECK_EQ_U64(test, run("post_lower_case", EDGEKIT_NONE, EDGEKIT_NORMAL, ENFORCE)->refused.verb, HTTPROUTE_OTHER);
    CHECK_EQ_U64(test, run("patch_mcp", EDGEKIT_NONE, EDGEKIT_NORMAL, ENFORCE)->refused.verb, HTTPROUTE_PATCH);
}

static void t_the_query_string_is_not_stored(ctest_t *test) {
    const edgekit_outcome *outcome = run("post_query", EDGEKIT_NONE, EDGEKIT_NORMAL, ENFORCE);
    CHECK_EQ_U64(test, outcome->returned, EDGE_RECEIVED);
    CHECK(test, core_str_eq(outcome->path, core_str_from_cstr("/mcp")));
    CHECK(test, !edgekit_contains(edgekit_event(), outcome->len, core_str_from_cstr("session")));
}

static void t_an_incomplete_request_needs_more_and_keeps_its_bytes(ctest_t *test) {
    const edgekit_outcome *outcome = run("cut", EDGEKIT_PERSON, EDGEKIT_NORMAL, ENFORCE);
    CHECK_EQ_U64(test, outcome->returned, EDGE_NEED_MORE);
    CHECK_EQ_U64(test, outcome->len, 0);
    CHECK(test, edgekit_contains(edgekit_frame()->bytes, edgekit_frame()->len, edgekit_token_text(EDGEKIT_PERSON)));
    CHECK(test, edgekit_zero(edgekit_event(), EDGEKIT_EVENT_BYTES));
    CHECK(test, refused(run("cut_and_done", EDGEKIT_PERSON, EDGEKIT_NORMAL, ENFORCE), 1, 400));
    CHECK(test, refused(run("full_buffer", EDGEKIT_PERSON, EDGEKIT_NORMAL, ENFORCE), 1, 413));
    CHECK(test, refused(run("nothing_and_done", EDGEKIT_NONE, EDGEKIT_NORMAL, ENFORCE), 1, 400));
}

CTEST_SUITE("access_order",
            {"a_framing_status_comes_before_the_clock_and_the_token",
             t_a_framing_status_comes_before_the_clock_and_the_token},
            {"an_unknown_clock_is_503_and_no_token_is_checked", t_an_unknown_clock_is_503_and_no_token_is_checked},
            {"a_forged_token_is_refused_before_the_origin_in_enforce_mode",
             t_a_forged_token_is_refused_before_the_origin_in_enforce_mode},
            {"log_mode_sends_a_forged_token_on_to_the_origin", t_log_mode_sends_a_forged_token_on_to_the_origin},
            {"the_origin_comes_before_the_path_and_the_method", t_the_origin_comes_before_the_path_and_the_method},
            {"an_unknown_path_is_endpoint_with_its_path_and_no_body",
             t_an_unknown_path_is_endpoint_with_its_path_and_no_body},
            {"a_method_the_row_refuses_is_endpoint_with_its_code", t_a_method_the_row_refuses_is_endpoint_with_its_code},
            {"the_query_string_is_not_stored", t_the_query_string_is_not_stored},
            {"an_incomplete_request_needs_more_and_keeps_its_bytes",
             t_an_incomplete_request_needs_more_and_keeps_its_bytes})
