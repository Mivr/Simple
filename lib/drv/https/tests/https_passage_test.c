#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/fixture.h"

static const char PASSAGE_FILE[] = "LOGIN_ID=fake-login-id-0123456789\nLOGIN_ID_HOSTS=login.example\n"
                                   "VENDOR_TAKEN_HOSTS=login.example,api.example\n";
static const char PLAIN_FILE[] = "LOGIN_ID=fake-login-id-0123456789\nLOGIN_ID_HOSTS=login.example\n";
static const char TOKEN[] = "fake-bearer-Token-9876";

static fx_template rules_part;
static fx_template auth_part;

static bool token_taken(void) {
    fx_call call = fx_get("login.example", 1);
    fx_script script = fx_ok(200, "{\"access_token\":\"fake-bearer-Token-9876\",\"expires_in\":3600}");
    fx_template_begin(&rules_part);
    cred_put_name(&rules_part.writer, CRED_TAKEN, https_fx_text("access_token"));
    cred_put_plain(&rules_part.writer, CRED_PLAIN_NUMBER, 86400, https_fx_text("expires_in"));
    call.method = https_fx_text("POST");
    call.capture = fx_template_end(&rules_part);
    return https_fx_serve(&call, &script) && fx_answer_is(FIRST, HTTPS_ANSWERED, 1) && https_fx_answer(FIRST)->captured == 1;
}

static fx_call bearer_call(const char *host, uint64_t go_seq) {
    fx_call call = fx_get(host, go_seq);
    call.auth = fx_taken(&auth_part, "access_token");
    return call;
}

static bool sent_with_token(const char *host, uint64_t go_seq) {
    fx_call call = bearer_call(host, go_seq);
    fx_script script = fx_ok(200, "{\"rows\":[]}");
    uint32_t before = fx_wire.exchanges;
    if (!https_fx_serve(&call, &script) || fx_wire.exchanges != before + 1u) return false;
    return fx_answer_is(FIRST, HTTPS_ANSWERED, 1) && core_str_eq(fx_wire.authorization, https_fx_text(TOKEN));
}

static bool refused_unsent(const char *host, uint64_t go_seq) {
    fx_call call = bearer_call(host, go_seq);
    fx_script script = fx_ok(200, "{}");
    uint32_t before = fx_wire.exchanges;
    if (!https_fx_serve(&call, &script) || fx_wire.exchanges != before) return false;
    return fx_answer_is(FIRST, HTTPS_NO_SECRET, 0) && fx_work_zero() && fx_index_zero();
}

static void t_a_taken_value_reaches_a_host_the_file_names(ctest_t *test) {
    CHECK(test, fx_start_with(PASSAGE_FILE));
    CHECK(test, token_taken());
    CHECK(test, sent_with_token("api.example", 2));
    CHECK(test, core_str_eq(fx_wire.host, https_fx_text("api.example")));
    CHECK(test, sent_with_token("login.example", 3));
    CHECK(test, sent_with_token("API.Example", 4));
    CHECK(test, !fx_logged(https_fx_text(TOKEN)) && !fx_driver_holds(https_fx_text(TOKEN)));
}

static void t_a_taken_value_is_not_sent_to_an_unnamed_host(ctest_t *test) {
    const char *lines;
    CHECK(test, fx_start_with(PASSAGE_FILE));
    CHECK(test, token_taken());
    fx_lines_begin();
    CHECK(test, refused_unsent("other.example", 5));
    lines = fx_lines_end();
    CHECK_EQ_STR(test, lines, "https: other.example: the authorization could not be filled (no secret); last secret asked: "
                              "access_token\n");
    CHECK(test, refused_unsent("x.api.example", 6));
    CHECK(test, fx_start_with(PLAIN_FILE));
    CHECK(test, token_taken());
    CHECK(test, refused_unsent("api.example", 7));
    CHECK(test, sent_with_token("login.example", 8));
    CHECK(test, !fx_logged(https_fx_text(TOKEN)));
}

static void t_the_passage_is_one_way_from_the_taking_host(ctest_t *test) {
    CHECK(test, fx_start_with(PASSAGE_FILE));
    CHECK_EQ_I64(test, secrets_take(&fx_secrets, https_fx_text("access_token"), https_fx_text("api.example"), https_fx_text(TOKEN)), SECRETS_OK);
    CHECK(test, refused_unsent("login.example", 9));
    CHECK(test, sent_with_token("api.example", 10));
}

static bool echo_refused(const char *host, uint64_t go_seq, const char *body) {
    fx_call call = bearer_call(host, go_seq);
    fx_script script = fx_ok(200, body);
    if (!https_fx_serve(&call, &script) || !fx_answer_is(FIRST, HTTPS_BAD_ANSWER, 1)) return false;
    return https_fx_answer(FIRST)->body_bytes == 0 && fx_books[FIRST].last.len == OUTCALL_ANSWERED_BYTES && fx_index_zero();
}

static bool plain_call_ends(const char *host, uint64_t go_seq, const char *body, uint8_t outcome) {
    fx_call call = fx_get(host, go_seq);
    fx_script script = fx_ok(200, body);
    return https_fx_serve(&call, &script) && fx_answer_is(FIRST, outcome, 1);
}

static void t_the_echo_search_covers_a_value_filled_at_the_second_host(ctest_t *test) {
    CHECK(test, fx_start_with(PASSAGE_FILE));
    CHECK(test, token_taken());
    CHECK(test, echo_refused("api.example", 11, "{\"note\":\"x bearer-To y\"}"));
    CHECK(test, !echo_refused("api.example", 12, "{\"note\":\"x Bearer-to y\"}"));
    CHECK(test, plain_call_ends("api.example", 13, "{\"note\":\"x bearer- y\"}", HTTPS_ANSWERED));
    CHECK(test, plain_call_ends("api.example", 14, "{\"note\":\"x bearer-To y\"}", HTTPS_BAD_ANSWER));
    CHECK(test, !fx_logged(https_fx_text(TOKEN)));
    CHECK(test, plain_call_ends("other.example", 15, "{\"note\":\"x bearer-To y\"}", HTTPS_ANSWERED));
}

CTEST_SUITE("https_passage",
            {"a_taken_value_reaches_a_host_the_file_names", t_a_taken_value_reaches_a_host_the_file_names},
            {"a_taken_value_is_not_sent_to_an_unnamed_host", t_a_taken_value_is_not_sent_to_an_unnamed_host},
            {"the_passage_is_one_way_from_the_taking_host", t_the_passage_is_one_way_from_the_taking_host},
            {"the_echo_search_covers_a_value_filled_at_the_second_host",
             t_the_echo_search_covers_a_value_filled_at_the_second_host})
