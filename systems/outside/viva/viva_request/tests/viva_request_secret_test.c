#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_request/tests/viva_request_bench.h"

enum { FORM_ROOM = 96 };

static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static char merchant_form[FORM_ROOM];
static char account_form[FORM_ROOM];
static const char other_token[] = "another-fake-token-goes-here";

static bool output_bytes(const unsigned char **payload, uint32_t *length) {
    ev_head head;
    if (bench_outputs() != 1 || !bench_output(0, &head, payload)) return false;
    *length = head.len;
    return head.kind == VIVA_OUTCALL_REQUEST;
}

static size_t put_chunk(const unsigned char *bytes, size_t count, char *out) {
    uint32_t bits = 0;
    size_t letters = count + 1;
    for (size_t index = 0; index < 3; index++) bits = bits << 8 | (index < count ? bytes[index] : 0u);
    for (size_t letter = 0; letter < letters; letter++) out[letter] = alphabet[bits >> (18 - 6 * letter) & 63];
    return letters;
}

static void basic_form(const char *user, const char *password, char out[FORM_ROOM]) {
    char joined[FORM_ROOM];
    size_t length = (size_t)snprintf(joined, sizeof joined, "%s:%s", user, password);
    size_t place = 0;
    for (size_t start = 0; start < length; start += 3) {
        size_t left = length - start;
        place += put_chunk((const unsigned char *)joined + start, left < 3 ? left : 3, out + place);
    }
    out[place] = '\0';
}

static bool holds_no_secret(const unsigned char *payload, uint32_t length) {
    const char *const secrets[] = {fx_merchant, fx_api_key, fx_client, fx_client_secret, fx_token, merchant_form,
                                   account_form};
    basic_form(fx_merchant, fx_api_key, merchant_form);
    basic_form(fx_client, fx_client_secret, account_form);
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
    CHECK(test, bench_open());
    arg.page = 1;
    for (uint16_t operation = VIVA_OP_SALES; operation <= VIVA_OP_TOKEN; operation++) {
        CHECK(test, bench_go(operation, &arg) == EVTEST_OK && output_bytes(&payload, &length));
        CHECK(test, holds_no_secret(payload, length));
        CHECK(test, bench_sent_of(&sent));
        CHECK(test, bench_is(sent.auth, operation == VIVA_OP_ACCOUNT_TXNS ? "Bearer tok.en-1"
                                        : operation == VIVA_OP_TOKEN      ? fx_account_basic
                                                                          : fx_merchant_basic));
    }
}

static bool bearer_fills_from_the_driver(core_str_t template_bytes) {
    bench_secrets secrets = *bench_default_secrets();
    core_str_t filled;
    secrets.value[4] = other_token;
    if (bench_fill(template_bytes, CRED_AUTHORIZATION_MAX, &secrets, &filled) != CRED_OK) return false;
    if (!bench_is(filled, "Bearer another-fake-token-goes-here")) return false;
    secrets.taken[4] = false;
    return bench_fill(template_bytes, CRED_AUTHORIZATION_MAX, &secrets, &filled) == CRED_NO_SECRET;
}

static void t_token_never_in_an_event(ctest_t *test) {
    viva_arg arg = bench_window(BENCH_WINTER_NOW, BENCH_WINTER_FROM, 0);
    const unsigned char *payload = NULL;
    uint32_t length = 0;
    static bench_sent sent;
    CHECK(test, bench_open());
    arg.page = 1;
    CHECK(test, bench_go(VIVA_OP_ACCOUNT_TXNS, &arg) == EVTEST_OK && output_bytes(&payload, &length));
    CHECK(test, !bench_holds(payload, length, fx_token));
    CHECK(test, bench_sent_of(&sent));
    CHECK(test, bench_holds(sent.parts.auth.ptr, sent.parts.auth.len, "access_token"));
    CHECK(test, bearer_fills_from_the_driver(sent.parts.auth));
}

static void t_the_token_call_holds_no_token_either(ctest_t *test) {
    viva_arg arg = bench_window(BENCH_WINTER_NOW, BENCH_WINTER_FROM, 0);
    const unsigned char *payload = NULL;
    uint32_t length = 0;
    CHECK(test, bench_open());
    arg.page = 1;
    CHECK(test, bench_go(VIVA_OP_TOKEN, &arg) == EVTEST_OK && output_bytes(&payload, &length));
    CHECK(test, !bench_holds(payload, length, fx_token));
    CHECK(test, bench_holds(payload, length, "access_token"));
}

static void t_the_token_capture_puts_the_lifetime_where_viva_parse_reads_it(ctest_t *test) {
    static const char answer[] = "{\"access_token\":\"fake-token-not-real-one\",\"expires_in\":3600,\"token_type\":\"Bearer\"}";
    static bench_sent sent;
    static cred_captured captured;
    viva_arg arg = bench_window(BENCH_WINTER_NOW, BENCH_WINTER_FROM, 0);
    CHECK(test, bench_open());
    arg.page = 1;
    CHECK(test, bench_built(VIVA_OP_TOKEN, &arg, &sent));
    CHECK(test, cred_capture(sent.parts.capture, core_str_from_cstr(answer), &captured) == CRED_OK);
    CHECK_EQ_U64(test, captured.count, 1);
    CHECK(test, bench_is(captured.names[0], "access_token"));
    CHECK(test, bench_is(captured.values[0], "fake-token-not-real-one"));
    CHECK_EQ_U64(test, captured.plain_count, VIVA_PARSE_PLAIN_EXPIRES_IN + 1);
    CHECK_EQ_U64(test, captured.plain_state[VIVA_PARSE_PLAIN_EXPIRES_IN], CRED_PLAIN_GIVEN);
    CHECK_EQ_U64(test, captured.plain_number[VIVA_PARSE_PLAIN_EXPIRES_IN], 3600);
}

static void t_a_lifetime_above_a_day_is_not_given(ctest_t *test) {
    static const char answer[] = "{\"access_token\":\"fake-token-not-real-one\",\"expires_in\":86401}";
    static bench_sent sent;
    static cred_captured captured;
    viva_arg arg = bench_window(BENCH_WINTER_NOW, BENCH_WINTER_FROM, 0);
    CHECK(test, bench_open());
    arg.page = 1;
    CHECK(test, bench_built(VIVA_OP_TOKEN, &arg, &sent));
    CHECK(test, cred_capture(sent.parts.capture, core_str_from_cstr(answer), &captured) == CRED_OK);
    CHECK_EQ_U64(test, captured.plain_state[VIVA_PARSE_PLAIN_EXPIRES_IN], CRED_PLAIN_REFUSED);
}

static void t_only_the_token_call_has_capture_rules(ctest_t *test) {
    static bench_sent sent;
    viva_arg arg = bench_window(BENCH_WINTER_NOW, BENCH_WINTER_FROM, BENCH_WINTER_TO);
    CHECK(test, bench_open());
    arg.page = 1;
    for (uint16_t operation = VIVA_OP_SALES; operation <= VIVA_OP_ACCOUNT_TXNS; operation++) {
        CHECK(test, bench_built(operation, &arg, &sent));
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
