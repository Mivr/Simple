#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/fixture.h"

static const char TOKENS[] = "MIX_TOKEN=quo\"te/Token-Va9\nMIX_TOKEN_HOSTS=alpha.example\n"
                             "DIGIT_ID=987654321098765432\nDIGIT_ID_HOSTS=alpha.example\n";

static fx_template first_part;
static fx_template second_part;
static char learned[512];
static size_t learned_len;

static bool hit_stores_nothing(void) {
    if (!fx_answer_is(FIRST, HTTPS_BAD_ANSWER, 1) || fx_books[FIRST].last.len != OUTCALL_ANSWERED_BYTES) return false;
    return https_fx_answer(FIRST)->captured == 0 && https_fx_answer(FIRST)->in_blob == 0 && https_fx_answer(FIRST)->plain_count == 0;
}

static void t_a_hit_in_a_body_bound_for_a_blob_stores_no_blob(ctest_t *test) {
    fx_call call;
    fx_script script = fx_ok(200, "{\"rows\":[\"Token-Va\"]}");
    CHECK(test, fx_start_with(TOKENS));
    call = fx_get("alpha.example", 1);
    call.to_blob = 1;
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, hit_stores_nothing());
    CHECK_EQ_U64(test, fx_blob_files(), 0);
    CHECK_EQ_U64(test, fx_books[FIRST].stored, 0);
    script = fx_ok(200, "{\"rows\":[\"Token-V\"]}");
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->in_blob, 1);
    CHECK_EQ_U64(test, fx_blob_files(), 1);
    CHECK_EQ_U64(test, fx_books[FIRST].stored, 1);
}

static core_str_t session_rules(fx_template *built) {
    fx_template_begin(built);
    cred_put_name(&built->writer, CRED_TAKEN, https_fx_text("access_token"));
    cred_put_plain(&built->writer, CRED_PLAIN_TEXT, 256, https_fx_text("error_message"));
    cred_put_plain(&built->writer, CRED_PLAIN_NUMBER, 86400, https_fx_text("expires_in"));
    return fx_template_end(built);
}

static void t_a_hit_in_a_plain_field_takes_nothing(ctest_t *test) {
    fx_call call;
    fx_script script = fx_ok(200, "{\"access_token\":\"new-session-value-1\",\"error_message\":\"bad Token-Va\"}");
    CHECK(test, fx_start_with(TOKENS));
    call = fx_get("alpha.example", 2);
    call.capture = session_rules(&first_part);
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, hit_stores_nothing());
    CHECK_EQ_U64(test, secrets_taken(&fx_secrets, https_fx_text("access_token"), https_fx_text("alpha.example")).len, 0);
    CHECK(test, !fx_logged(https_fx_text("new-session-value-1")));
    script = fx_ok(200, "{\"access_token\":\"new-session-value-1\",\"error_message\":\"bad Token-V\",\"expires_in\":3600}");
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->captured, 1);
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->plain_number[1], 3600);
    CHECK(test, core_str_eq(fx_answer_tail(FIRST), https_fx_text("bad Token-V")));
}

static void t_the_hit_line_names_the_host_and_the_length_only(ctest_t *test) {
    static const char body[] = "{\"echo\":\"Token-Va9\"}";
    char expected[256];
    fx_call call;
    fx_script script = fx_ok(200, body);
    const char *lines;
    CHECK(test, fx_start_with(TOKENS));
    call = fx_get("alpha.example", 3);
    fx_lines_begin();
    CHECK(test, https_fx_serve(&call, &script));
    lines = fx_lines_end();
    (void)snprintf(expected, sizeof expected,
                   "https: alpha.example: answer refused (%u bytes): it shares a run with a secret held for the host\n",
                   (unsigned)strlen(body));
    CHECK_EQ_STR(test, lines, expected);
    CHECK(test, hit_stores_nothing());
}

static core_str_t signature_form(fx_template *built) {
    fx_template_begin(built);
    cred_open(&built->writer, CRED_HEX_UPPER, 0);
    cred_open(&built->writer, CRED_HMAC_SHA256, 0);
    cred_put_name(&built->writer, CRED_SECRET, https_fx_text("SIGN_SECRET"));
    cred_open(&built->writer, CRED_GROUP, 0);
    cred_put_literal(&built->writer, https_fx_text("1700000000123"));
    cred_put_name(&built->writer, CRED_SECRET, https_fx_text("SIGN_KEY"));
    cred_close(&built->writer);
    cred_close(&built->writer);
    cred_close(&built->writer);
    return fx_template_end(built);
}

static core_str_t manage_form(fx_template *built) {
    fx_template_begin(built);
    cred_open(&built->writer, CRED_JSON_STRING, 0);
    cred_open(&built->writer, CRED_BASE64URL, 0);
    cred_open(&built->writer, CRED_TRUNCATE, 18);
    cred_open(&built->writer, CRED_HMAC_SHA256, 0);
    cred_open(&built->writer, CRED_HEX_DECODE, 0);
    cred_put_name(&built->writer, CRED_SECRET, https_fx_text("MANAGE_KEY"));
    cred_close(&built->writer);
    cred_put_literal(&built->writer, https_fx_text("3f2a6c1e-8d4b-4e7a-9c5d-1a2b3c4d5e6f"));
    for (uint32_t index = 0; index < 4; index++) cred_close(&built->writer);
    return fx_template_end(built);
}

static bool learn_then_echo(fx_call *call) {
    fx_script quiet = fx_ok(204, "");
    if (!https_fx_serve(call, &quiet) || fx_wire.body.len == 0 || fx_wire.body.len >= sizeof learned) return false;
    learned_len = fx_wire.body.len;
    memcpy(learned, fx_wire.body.ptr, learned_len);
    learned[learned_len] = '\0';
    quiet = fx_ok(200, learned);
    return https_fx_serve(call, &quiet) && fx_answer_is(FIRST, HTTPS_ANSWERED, 1);
}

static void t_an_echo_of_a_mac_is_stored(ctest_t *test) {
    fx_call call;
    CHECK(test, fx_start_with("SIGN_SECRET=sign-secret-value-1\nSIGN_SECRET_HOSTS=alpha.example\n"
                              "SIGN_KEY=sign-key-value-22\nSIGN_KEY_HOSTS=alpha.example\n"
                              "MANAGE_KEY=00112233445566778899aabbccddeeff\nMANAGE_KEY_HOSTS=alpha.example\n"));
    call = fx_get("alpha.example", 4);
    call.method = https_fx_text("POST");
    call.body = signature_form(&first_part);
    CHECK(test, learn_then_echo(&call));
    CHECK_EQ_U64(test, learned_len, 64);
    CHECK(test, core_str_eq(fx_answer_tail(FIRST), (core_str_t){learned, learned_len}));
    call.body = manage_form(&second_part);
    CHECK(test, learn_then_echo(&call));
    CHECK_EQ_U64(test, learned_len, 26);
    CHECK(test, core_str_eq(fx_answer_tail(FIRST), (core_str_t){learned, learned_len}));
}

CTEST_SUITE("https_hit",
            {"a_hit_in_a_body_bound_for_a_blob_stores_no_blob", t_a_hit_in_a_body_bound_for_a_blob_stores_no_blob},
            {"a_hit_in_a_plain_field_takes_nothing", t_a_hit_in_a_plain_field_takes_nothing},
            {"the_hit_line_names_the_host_and_the_length_only", t_the_hit_line_names_the_host_and_the_length_only},
            {"an_echo_of_a_mac_is_stored", t_an_echo_of_a_mac_is_stored})
