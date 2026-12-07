#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/fixture.h"

static const char CLASSES[] = "MIX_TOKEN=quo\"te/Token-Va9\nMIX_TOKEN_HOSTS=alpha.example\n"
                              "HEX_KEY=abcdef0123456789abcd\nHEX_KEY_HOSTS=alpha.example\n"
                              "DIGIT_ID=987654321098765432\nDIGIT_ID_HOSTS=alpha.example\n";

static fx_template auth_part;
static char text[2048];

static bool echo_refused(const fx_call *call, const char *body) {
    fx_script script = fx_ok(418, body);
    script.retry_after_s = 30;
    if (!https_fx_serve(call, &script) || !fx_answer_is(FIRST, HTTPS_BAD_ANSWER, 1)) return false;
    if (https_fx_answer(FIRST)->status != 418 || https_fx_answer(FIRST)->retry_after_s != 0) return false;
    if (https_fx_answer(FIRST)->body_bytes != 0 || https_fx_answer(FIRST)->in_blob != 0 || https_fx_answer(FIRST)->captured != 0) return false;
    return https_fx_answer(FIRST)->plain_count == 0 && fx_books[FIRST].last.len == OUTCALL_ANSWERED_BYTES && fx_work_zero();
}

static bool echo_stored(const fx_call *call, const char *body) {
    fx_script script = fx_ok(200, body);
    if (!https_fx_serve(call, &script) || !fx_answer_is(FIRST, HTTPS_ANSWERED, 1)) return false;
    return core_str_eq(fx_answer_tail(FIRST), https_fx_text(body)) && fx_index_zero();
}

static const char *wrapped(const char *inside) {
    (void)snprintf(text, sizeof text, "{\"note\":\"x %s y\",\"n\":1}", inside);
    return text;
}

static void t_a_run_at_each_class_minimum_is_refused(ctest_t *test) {
    fx_call call;
    CHECK(test, fx_start_with(CLASSES));
    call = fx_get("alpha.example", 1);
    CHECK(test, echo_refused(&call, wrapped("Token-Va")));
    CHECK(test, echo_refused(&call, wrapped("ef01234567")));
    CHECK(test, echo_refused(&call, wrapped("765432109876")));
    CHECK(test, !fx_logged(https_fx_text("Token-Va")) && !fx_logged(https_fx_text("ef01234567")));
    CHECK(test, !fx_logged(https_fx_text("765432109876")));
}

static void t_a_run_one_byte_below_each_class_minimum_is_stored(ctest_t *test) {
    fx_call call;
    CHECK(test, fx_start_with(CLASSES));
    call = fx_get("alpha.example", 2);
    CHECK(test, echo_stored(&call, wrapped("Token-V")));
    CHECK(test, echo_stored(&call, wrapped("ef0123456")));
    CHECK(test, echo_stored(&call, wrapped("76543210987")));
    CHECK(test, echo_stored(&call, wrapped("abcdef012")));
}

static void t_an_escaped_echo_is_refused(ctest_t *test) {
    fx_call call;
    CHECK(test, fx_start_with(CLASSES));
    call = fx_get("alpha.example", 3);
    CHECK(test, echo_refused(&call, "{\"m\":\"Tok\\u0065n-Va\"}"));
    CHECK(test, echo_refused(&call, "{\"m\":\"quo\\\"te\\/Tok\"}"));
    CHECK(test, echo_refused(&call, "not json at all: te\\/Token- and more"));
    CHECK(test, echo_stored(&call, "{\"m\":\"Tok\\u0065n-V\"}"));
}

static void t_hex_in_the_other_case_is_refused(ctest_t *test) {
    fx_call call;
    CHECK(test, fx_start_with(CLASSES));
    call = fx_get("alpha.example", 4);
    CHECK(test, echo_refused(&call, wrapped("ABCDEF0123")));
    CHECK(test, echo_refused(&call, wrapped("456789ABCD")));
    CHECK(test, echo_stored(&call, wrapped("89ABC")));
}

static void t_a_captured_secret_is_searched(ctest_t *test) {
    fx_call call;
    CHECK(test, fx_start_with(CLASSES));
    CHECK_EQ_I64(test, secrets_take(&fx_secrets, https_fx_text("access_token"), https_fx_text("alpha.example"),
                                    https_fx_text("captured-Session-Zq")), SECRETS_OK);
    call = fx_get("alpha.example", 5);
    CHECK(test, echo_refused(&call, wrapped("ed-Sessi")));
    CHECK(test, echo_stored(&call, wrapped("ed-Sess")));
}

static core_str_t basic_form(fx_template *built) {
    fx_template_begin(built);
    cred_open(&built->writer, CRED_GROUP, 0);
    cred_put_literal(&built->writer, https_fx_text("Basic "));
    cred_open(&built->writer, CRED_BASE64, 0);
    cred_open(&built->writer, CRED_GROUP, 0);
    cred_put_name(&built->writer, CRED_SECRET, https_fx_text("CLIENT_ID"));
    cred_put_literal(&built->writer, https_fx_text(":"));
    cred_put_name(&built->writer, CRED_SECRET, https_fx_text("CLIENT_SECRET"));
    cred_close(&built->writer);
    cred_close(&built->writer);
    cred_close(&built->writer);
    return fx_template_end(built);
}

static void t_the_base64_form_of_a_basic_value_is_searched(ctest_t *test) {
    fx_call call;
    CHECK(test, fx_start_with("CLIENT_ID=client-one\nCLIENT_ID_HOSTS=alpha.example\n"
                              "CLIENT_SECRET=s3cr3t-two-x\nCLIENT_SECRET_HOSTS=alpha.example\n"));
    call = fx_get("alpha.example", 6);
    call.auth = basic_form(&auth_part);
    CHECK(test, echo_stored(&call, wrapped("LW9uZTp")));
    CHECK(test, core_str_eq(fx_wire.authorization, https_fx_text("Basic Y2xpZW50LW9uZTpzM2NyM3QtdHdvLXg=")));
    CHECK(test, echo_refused(&call, wrapped("LW9uZTpz")));
    CHECK(test, !fx_logged(https_fx_text("Y2xpZW50LW9uZTpzM2NyM3QtdHdvLXg=")));
}

static core_str_t percent_form(fx_template *built, const char *name) {
    fx_template_begin(built);
    cred_put_literal(&built->writer, https_fx_text("api_key="));
    cred_open(&built->writer, CRED_PERCENT, 0);
    cred_put_name(&built->writer, CRED_SECRET, https_fx_text(name));
    cred_close(&built->writer);
    return fx_template_end(built);
}

static void t_a_percent_form_is_searched(ctest_t *test) {
    fx_call call;
    CHECK(test, fx_start_with("FORM_KEY=key/with+chars=1\nFORM_KEY_HOSTS=alpha.example\n"));
    call = fx_get("alpha.example", 7);
    call.method = https_fx_text("POST");
    call.body = percent_form(&auth_part, "FORM_KEY");
    CHECK(test, echo_stored(&call, wrapped("y%2Fwit")));
    CHECK(test, core_str_eq(fx_wire.body, https_fx_text("api_key=key%2Fwith%2Bchars%3D1")));
    CHECK(test, echo_refused(&call, wrapped("y%2Fwith")));
}

CTEST_SUITE("https_echo",
            {"a_run_at_each_class_minimum_is_refused", t_a_run_at_each_class_minimum_is_refused},
            {"a_run_one_byte_below_each_class_minimum_is_stored", t_a_run_one_byte_below_each_class_minimum_is_stored},
            {"an_escaped_echo_is_refused", t_an_escaped_echo_is_refused},
            {"hex_in_the_other_case_is_refused", t_hex_in_the_other_case_is_refused},
            {"a_captured_secret_is_searched", t_a_captured_secret_is_searched},
            {"the_base64_form_of_a_basic_value_is_searched", t_the_base64_form_of_a_basic_value_is_searched},
            {"a_percent_form_is_searched", t_a_percent_form_is_searched})
