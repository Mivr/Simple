#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_request/tests/viva_request_bench.h"

static const char merchant_form[] = "ZXhhbXBsZS1tZXJjaGFudDpleGFtcGxlLWtleQ";
static const char account_form[] = "YWNjdC1jbGllbnQ6YWNjdC1zM2NyZXQ";
static const char other_token[] = "another-fake-token-0002";

static bool output_bytes(const unsigned char **payload, uint32_t *length) {
    ev_head head;
    if (viva_request_bench_outputs() != 1 || !viva_request_bench_output(0, &head, payload)) return false;
    *length = head.len;
    return head.kind == VIVA_OUTCALL_REQUEST;
}

static bool holds_no_secret(const unsigned char *payload, uint32_t length) {
    const char *const secrets[] = {fx_merchant, fx_api_key, fx_client, fx_client_secret, fx_token, merchant_form,
                                   account_form};
    for (size_t index = 0; index < sizeof secrets / sizeof secrets[0]; index++) {
        if (bench_holds(payload, length, secrets[index])) return false;
    }
    return true;
}

static void t_no_secret_in_any_event(ctest_t *test) {
    viva_arg arg = bench_window(BENCH_WINTER_NOW, BENCH_WINTER_FROM, BENCH_WINTER_TO);
    const unsigned char *payload = NULL;
    uint32_t length = 0;
    static bench_sent sent;
    CHECK(test, viva_request_bench_open());
    arg.page = 1;
    for (uint16_t operation = VIVA_OP_SALES; operation <= VIVA_OP_TOKEN; operation++) {
        CHECK(test, viva_request_bench_go(operation, &arg) == EVTEST_OK && output_bytes(&payload, &length));
        CHECK(test, holds_no_secret(payload, length));
        CHECK(test, bench_sent_of(&sent));
        CHECK(test, viva_request_bench_is(sent.auth, operation == VIVA_OP_ACCOUNT_TXNS ? "Bearer tok.en-1"
                                        : operation == VIVA_OP_TOKEN      ? fx_account_basic
                                                                          : fx_merchant_basic));
    }
}

static bool bearer_fills_from_the_driver(core_str_t template_bytes) {
    bench_secrets secrets = *viva_request_bench_default_secrets();
    core_str_t filled;
    secrets.value[4] = other_token;
    if (viva_request_bench_fill(template_bytes, CRED_AUTHORIZATION_MAX, &secrets, &filled) != CRED_OK) return false;
    if (!viva_request_bench_is(filled, "Bearer another-fake-token-0002")) return false;
    secrets.taken[4] = false;
    return viva_request_bench_fill(template_bytes, CRED_AUTHORIZATION_MAX, &secrets, &filled) == CRED_NO_SECRET;
}

static void t_token_never_in_an_event(ctest_t *test) {
    viva_arg arg = bench_window(BENCH_WINTER_NOW, BENCH_WINTER_FROM, 0);
    const unsigned char *payload = NULL;
    uint32_t length = 0;
    static bench_sent sent;
    CHECK(test, viva_request_bench_open());
    arg.page = 1;
    CHECK(test, viva_request_bench_go(VIVA_OP_ACCOUNT_TXNS, &arg) == EVTEST_OK && output_bytes(&payload, &length));
    CHECK(test, !bench_holds(payload, length, fx_token));
    CHECK(test, bench_sent_of(&sent));
    CHECK(test, bench_holds(sent.parts.auth.ptr, sent.parts.auth.len, "access_token"));
    CHECK(test, bearer_fills_from_the_driver(sent.parts.auth));
}

static void t_the_token_call_holds_no_token_either(ctest_t *test) {
    viva_arg arg = bench_window(BENCH_WINTER_NOW, BENCH_WINTER_FROM, 0);
    const unsigned char *payload = NULL;
    uint32_t length = 0;
    CHECK(test, viva_request_bench_open());
    arg.page = 1;
    CHECK(test, viva_request_bench_go(VIVA_OP_TOKEN, &arg) == EVTEST_OK && output_bytes(&payload, &length));
    CHECK(test, !bench_holds(payload, length, fx_token));
    CHECK(test, bench_holds(payload, length, "access_token"));
}

static void t_the_token_capture_puts_the_lifetime_where_viva_parse_reads_it(ctest_t *test) {
    static const char answer[] = "{\"access_token\":\"fake-token-not-real-01\",\"expires_in\":3600,\"token_type\":\"Bearer\"}";
    static bench_sent sent;
    static cred_captured captured;
    viva_arg arg = bench_window(BENCH_WINTER_NOW, BENCH_WINTER_FROM, 0);
    CHECK(test, viva_request_bench_open());
    arg.page = 1;
    CHECK(test, viva_request_bench_built(VIVA_OP_TOKEN, &arg, &sent));
    CHECK(test, cred_capture(sent.parts.capture, core_str_from_cstr(answer), &captured) == CRED_OK);
    CHECK_EQ_U64(test, captured.count, 1);
    CHECK(test, viva_request_bench_is(captured.names[0], "access_token"));
    CHECK(test, viva_request_bench_is(captured.values[0], "fake-token-not-real-01"));
    CHECK_EQ_U64(test, captured.plain_count, VIVA_PARSE_PLAIN_EXPIRES_IN + 1);
    CHECK_EQ_U64(test, captured.plain_state[VIVA_PARSE_PLAIN_EXPIRES_IN], CRED_PLAIN_GIVEN);
    CHECK_EQ_U64(test, captured.plain_number[VIVA_PARSE_PLAIN_EXPIRES_IN], 3600);
}

static void t_a_lifetime_above_a_day_is_not_given(ctest_t *test) {
    static const char answer[] = "{\"access_token\":\"fake-token-not-real-01\",\"expires_in\":86401}";
    static bench_sent sent;
    static cred_captured captured;
    viva_arg arg = bench_window(BENCH_WINTER_NOW, BENCH_WINTER_FROM, 0);
    CHECK(test, viva_request_bench_open());
    arg.page = 1;
    CHECK(test, viva_request_bench_built(VIVA_OP_TOKEN, &arg, &sent));
    CHECK(test, cred_capture(sent.parts.capture, core_str_from_cstr(answer), &captured) == CRED_OK);
    CHECK_EQ_U64(test, captured.plain_state[VIVA_PARSE_PLAIN_EXPIRES_IN], CRED_PLAIN_REFUSED);
}

static void t_only_the_token_call_has_capture_rules(ctest_t *test) {
    static bench_sent sent;
    viva_arg arg = bench_window(BENCH_WINTER_NOW, BENCH_WINTER_FROM, BENCH_WINTER_TO);
    CHECK(test, viva_request_bench_open());
    arg.page = 1;
    for (uint16_t operation = VIVA_OP_SALES; operation <= VIVA_OP_ACCOUNT_TXNS; operation++) {
        CHECK(test, viva_request_bench_built(operation, &arg, &sent));
        CHECK_EQ_U64(test, sent.fixed.capture_bytes, 0);
    }
}

CTEST_SUITE("viva_request_secret", {"no_secret_in_any_event", t_no_secret_in_any_event},
            {"token_never_in_an_event", t_token_never_in_an_event},
            {"the_token_call_holds_no_token_either", t_the_token_call_holds_no_token_either},
            {"the_token_capture_puts_the_lifetime_where_viva_parse_reads_it",
             t_the_token_capture_puts_the_lifetime_where_viva_parse_reads_it},
            {"a_lifetime_above_a_day_is_not_given", t_a_lifetime_above_a_day_is_not_given},
            {"only_the_token_call_has_capture_rules", t_only_the_token_call_has_capture_rules})
