#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/fixture.h"

static fx_template rules_part;
static fx_template auth_part;
static char body[CRED_VALUE_MAX + 256];
static char long_value[CRED_VALUE_MAX + 2];

static core_str_t token_rules(void) {
    fx_template_begin(&rules_part);
    cred_put_name(&rules_part.writer, CRED_TAKEN, https_fx_text("access_token"));
    cred_put_plain(&rules_part.writer, CRED_PLAIN_NUMBER, 86400, https_fx_text("expires_in"));
    cred_put_plain(&rules_part.writer, CRED_PLAIN_TEXT, 8, https_fx_text("status"));
    return fx_template_end(&rules_part);
}

static fx_call token_call(uint64_t go_seq) {
    fx_call call = fx_get("alpha.example", go_seq);
    call.method = https_fx_text("POST");
    call.capture = token_rules();
    return call;
}

static core_str_t taken_token(const char *host) {
    return secrets_taken(&fx_secrets, https_fx_text("access_token"), https_fx_text(host));
}

static bool plain_fields_returned(void) {
    const outcall_answered *fixed = https_fx_answer(FIRST);
    if (fixed->plain_count != 2 || fixed->plain_state[0] != CRED_PLAIN_GIVEN || fixed->plain_state[1] != CRED_PLAIN_GIVEN) {
        return false;
    }
    if (fixed->plain_number[0] != 3600 || fixed->plain_bytes_1 != 0 || fixed->plain_bytes_2 != 1) return false;
    return fixed->body_bytes == 0 && core_str_eq(fx_answer_tail(FIRST), https_fx_text("1"));
}

static void t_a_met_capture_keeps_the_value_and_returns_the_plain_fields(ctest_t *test) {
    fx_call call;
    fx_script script = fx_ok(200, "{\"access_token\":\"tok-value-123456\",\"expires_in\":3600,\"status\":\"1\",\"x\":2}");
    CHECK(test, https_fx_start());
    call = token_call(1);
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->captured, 1);
    CHECK(test, plain_fields_returned());
    CHECK(test, core_str_eq(taken_token("alpha.example"), https_fx_text("tok-value-123456")));
    CHECK_EQ_U64(test, taken_token("beta.example").len, 0);
    CHECK(test, !fx_logged(https_fx_text("tok-value-123456")));
    CHECK(test, !fx_logged(https_fx_text("\"x\":2")));
    CHECK(test, fx_work_zero() && fx_index_zero());
}

static bool plain_fields_refused(void) {
    const outcall_answered *fixed = https_fx_answer(FIRST);
    if (fixed->plain_count != 2 || fixed->plain_state[0] != CRED_PLAIN_REFUSED) return false;
    return fixed->plain_state[1] == CRED_PLAIN_REFUSED && fx_books[FIRST].last.len == OUTCALL_ANSWERED_BYTES;
}

static bool fails_closed(const char *answer, const char *line, bool (*plain_check)(void)) {
    fx_call call = token_call(2);
    fx_script script = fx_ok(401, answer);
    const char *lines;
    fx_lines_begin();
    if (!https_fx_serve(&call, &script)) {
        (void)fx_lines_end();
        return false;
    }
    lines = fx_lines_end();
    if (!fx_answer_is(FIRST, HTTPS_ANSWERED, 1) || https_fx_answer(FIRST)->captured != 0 || !plain_check()) return false;
    return taken_token("alpha.example").len == 0 && strcmp(lines, line) == 0;
}

static void t_a_capture_not_met_fails_closed_with_the_plain_fields(ctest_t *test) {
    static const char twice[] = "{\"access_token\":\"tok-a-1234567\",\"access_token\":\"tok-b-1234567\","
                                "\"expires_in\":3600,\"status\":\"1\"}";
    static const char escaped[] = "{\"acc\\u0065ss_token\":\"tok-c-1234567\",\"expires_in\":3600,\"status\":\"1\"}";
    static const char error[] = "{\"error\":\"denied\",\"expires_in\":3600,\"status\":\"1\"}";
    CHECK(test, https_fx_start());
    CHECK(test, fails_closed(twice, "https: alpha.example: the capture rules were not met (twice); nothing captured\n",
                             plain_fields_returned));
    CHECK(test, fails_closed(escaped, "https: alpha.example: the capture rules were not met (malformed); nothing captured\n",
                             plain_fields_returned));
    CHECK(test, fails_closed(error, "https: alpha.example: the capture rules were not met (not found); nothing captured\n",
                             plain_fields_returned));
    memset(long_value, 'v', CRED_VALUE_MAX + 1u);
    long_value[CRED_VALUE_MAX + 1u] = '\0';
    (void)snprintf(body, sizeof body, "{\"access_token\":\"%s\",\"expires_in\":3600,\"status\":\"1\"}", long_value);
    CHECK(test, fails_closed(body, "https: alpha.example: the capture rules were not met (too long); nothing captured\n",
                             plain_fields_refused));
    CHECK(test, !fx_logged(https_fx_text("tok-a-1234567")) && !fx_logged(https_fx_text("tok-c-1234567")));
}

static void t_a_body_that_is_not_json_returns_no_plain_field(ctest_t *test) {
    fx_call call;
    fx_script script = fx_ok(502, "<html>bad gateway tok-z-12345678</html>");
    CHECK(test, https_fx_start());
    call = token_call(3);
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->captured, 0);
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->plain_count, 2);
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->plain_state[0], CRED_PLAIN_ABSENT);
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->plain_state[1], CRED_PLAIN_ABSENT);
    CHECK_EQ_U64(test, fx_books[FIRST].last.len, OUTCALL_ANSWERED_BYTES);
    CHECK(test, !fx_logged(https_fx_text("tok-z-12345678")));
}

static void t_a_take_that_finds_the_store_full_counts_nothing(ctest_t *test) {
    char name[16];
    fx_call call;
    fx_script script = fx_ok(200, "{\"access_token\":\"tok-value-123456\",\"expires_in\":3600,\"status\":\"1\"}");
    const char *lines;
    CHECK(test, https_fx_start());
    for (uint32_t index = 0; index < SECRETS_TAKEN; index++) {
        (void)snprintf(name, sizeof name, "other_%u", (unsigned)index);
        CHECK_EQ_I64(test, secrets_take(&fx_secrets, https_fx_text(name), https_fx_text("alpha.example"), https_fx_text("value-of-other")),
                     SECRETS_OK);
    }
    call = token_call(4);
    fx_lines_begin();
    CHECK(test, https_fx_serve(&call, &script));
    lines = fx_lines_end();
    CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->captured, 0);
    CHECK(test, plain_fields_returned());
    CHECK_EQ_STR(test, lines, "https: alpha.example: a captured value could not be kept (full); captured is 0\n");
}

static bool nowhere_but_the_store(const char *value) {
    return !fx_logged(https_fx_text(value)) && !fx_driver_holds(https_fx_text(value));
}

static void t_a_view_is_not_used_after_a_take(ctest_t *test) {
    fx_call call;
    fx_script script = fx_ok(200, "{\"access_token\":\"fresh-token-456789\",\"expires_in\":3600,\"status\":\"1\"}");
    CHECK(test, https_fx_start());
    CHECK_EQ_I64(test, secrets_take(&fx_secrets, https_fx_text("access_token"), https_fx_text("alpha.example"),
                                    https_fx_text("stale-token-123456")), SECRETS_OK);
    call = token_call(5);
    call.auth = fx_taken(&auth_part, "access_token");
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, core_str_eq(fx_wire.authorization, https_fx_text("stale-token-123456")));
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->captured, 1);
    CHECK(test, plain_fields_returned());
    CHECK(test, core_str_eq(taken_token("alpha.example"), https_fx_text("fresh-token-456789")));
    script = fx_ok(204, "");
    call.capture = (core_str_t){NULL, 0};
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, core_str_eq(fx_wire.authorization, https_fx_text("fresh-token-456789")));
    CHECK(test, nowhere_but_the_store("stale-token-123456"));
    CHECK(test, nowhere_but_the_store("fresh-token-456789"));
}

CTEST_SUITE("https_capture",
            {"a_met_capture_keeps_the_value_and_returns_the_plain_fields",
             t_a_met_capture_keeps_the_value_and_returns_the_plain_fields},
            {"a_capture_not_met_fails_closed_with_the_plain_fields", t_a_capture_not_met_fails_closed_with_the_plain_fields},
            {"a_body_that_is_not_json_returns_no_plain_field", t_a_body_that_is_not_json_returns_no_plain_field},
            {"a_take_that_finds_the_store_full_counts_nothing", t_a_take_that_finds_the_store_full_counts_nothing},
            {"a_view_is_not_used_after_a_take", t_a_view_is_not_used_after_a_take})
