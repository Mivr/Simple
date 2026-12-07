#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/fixture.h"

static fx_template body_part;

static bool served_with(const fx_call *call, const char *body, uint8_t outcome) {
    fx_script script = fx_ok(200, body);
    return https_fx_serve(call, &script) && fx_answer_is(FIRST, outcome, 1) && fx_index_zero() && fx_work_zero();
}

static void t_a_value_below_its_minimum_adds_no_window(ctest_t *test) {
    fx_call call;
    CHECK(test, fx_start_with("SHORT_MIX=Ab1-x2y\nSHORT_MIX_HOSTS=alpha.example\n"
                              "SHORT_HEX=abc123def\nSHORT_HEX_HOSTS=alpha.example\n"
                              "SHORT_DIGITS=12345678901\nSHORT_DIGITS_HOSTS=alpha.example\n"));
    call = fx_get("alpha.example", 1);
    CHECK(test, served_with(&call, "{\"a\":\"Ab1-x2y\",\"b\":\"abc123def\",\"c\":12345678901}", HTTPS_ANSWERED));
    CHECK_EQ_U64(test, fx_wire.index_keys, 0);
    CHECK_EQ_U64(test, fx_wire.index_state, CRED_INDEX_SEALED);
}

static void t_the_same_values_one_byte_longer_add_a_window(ctest_t *test) {
    fx_call call;
    CHECK(test, fx_start_with("LONG_MIX=Ab1-x2yz\nLONG_MIX_HOSTS=alpha.example\n"
                              "LONG_HEX=abc123def0\nLONG_HEX_HOSTS=alpha.example\n"
                              "LONG_DIGITS=123456789012\nLONG_DIGITS_HOSTS=alpha.example\n"));
    call = fx_get("alpha.example", 2);
    CHECK(test, served_with(&call, "{\"a\":\"Ab1-x2yz\"}", HTTPS_BAD_ANSWER));
    CHECK_EQ_U64(test, fx_wire.index_keys, 3);
    CHECK(test, served_with(&call, "{\"b\":\"abc123def0\"}", HTTPS_BAD_ANSWER));
    CHECK(test, served_with(&call, "{\"c\":123456789012}", HTTPS_BAD_ANSWER));
    CHECK(test, served_with(&call, "{\"a\":\"Ab1-x2y\",\"b\":\"abc123def\",\"c\":12345678901}", HTTPS_ANSWERED));
}

static core_str_t group_form(fx_template *built) {
    fx_template_begin(built);
    cred_open(&built->writer, CRED_BASE64, 0);
    cred_open(&built->writer, CRED_GROUP, 0);
    cred_put_name(&built->writer, CRED_SECRET, https_fx_text("WAREHOUSE"));
    cred_put_literal(&built->writer, https_fx_text(":"));
    cred_put_name(&built->writer, CRED_SECRET, https_fx_text("USER"));
    cred_close(&built->writer);
    cred_close(&built->writer);
    return fx_template_end(built);
}

static void t_short_secret_is_not_searched_its_encoded_form_is(ctest_t *test) {
    fx_call call;
    CHECK(test, fx_start_with("WAREHOUSE=4821\nWAREHOUSE_HOSTS=alpha.example\nUSER=77\nUSER_HOSTS=alpha.example\n"));
    call = fx_get("alpha.example", 3);
    call.method = https_fx_text("POST");
    call.body = group_form(&body_part);
    CHECK(test, served_with(&call, "{\"warehouse\":4821,\"rows\":[4821,77]}", HTTPS_ANSWERED));
    CHECK(test, core_str_eq(fx_wire.body, https_fx_text("NDgyMTo3Nw==")));
    CHECK(test, served_with(&call, "{\"echo\":\"NDgyMTo3\"}", HTTPS_BAD_ANSWER));
    CHECK(test, !fx_logged(https_fx_text("NDgyMTo3Nw==")));
}

static void t_an_answer_from_a_host_without_secrets_is_not_searched(ctest_t *test) {
    fx_call call;
    CHECK(test, https_fx_start());
    call = fx_get("gamma.example", 4);
    CHECK(test, served_with(&call, "{\"echo\":\"alpha-token-with-some-words\"}", HTTPS_ANSWERED));
    CHECK_EQ_U64(test, fx_wire.index_keys, 0);
    CHECK_EQ_U64(test, fx_wire.index_state, CRED_INDEX_SEALED);
    call = fx_get("alpha.example", 5);
    CHECK(test, served_with(&call, "{\"echo\":\"alpha-token-with-some-words\"}", HTTPS_BAD_ANSWER));
    CHECK(test, fx_wire.index_keys > 0);
}

static void t_the_index_is_zero_after_every_turn(ctest_t *test) {
    fx_call call;
    CHECK(test, https_fx_start());
    call = fx_get("alpha.example", 6);
    CHECK(test, served_with(&call, "{\"echo\":\"alpha-to\"}", HTTPS_BAD_ANSWER));
    CHECK(test, served_with(&call, "{\"echo\":\"alpha-t\"}", HTTPS_ANSWERED));
    CHECK(test, https_fx_serve(&call, &(fx_script){.outcome = HTTPS_TLS}));
    CHECK(test, fx_index_zero());
    CHECK(test, fx_work_zero());
}

static void t_the_index_is_zero_after_a_turn_that_sent_nothing(ctest_t *test) {
    fx_call call;
    CHECK(test, https_fx_start());
    call = fx_get("alpha.example", 7);
    call.auth = fx_secret(&body_part, "NOT_THERE");
    CHECK(test, https_fx_serve(&call, &(fx_script){.outcome = HTTPS_ANSWERED, .status = 200, .exchanged = 1}));
    CHECK(test, fx_answer_is(FIRST, HTTPS_NO_SECRET, 0));
    CHECK(test, fx_index_zero());
    CHECK(test, fx_work_zero());
    CHECK(test, fx_take(FIRST_REQUEST, &call, false));
    simclock_advance(&https_fx_clock, 6000);
    https_fx_turn();
    CHECK(test, https_fx_run());
    CHECK(test, fx_answer_is(FIRST, HTTPS_TIMEOUT, 0));
    CHECK(test, fx_index_zero());
}

CTEST_SUITE("https_short",
            {"a_value_below_its_minimum_adds_no_window", t_a_value_below_its_minimum_adds_no_window},
            {"the_same_values_one_byte_longer_add_a_window", t_the_same_values_one_byte_longer_add_a_window},
            {"short_secret_is_not_searched_its_encoded_form_is", t_short_secret_is_not_searched_its_encoded_form_is},
            {"an_answer_from_a_host_without_secrets_is_not_searched",
             t_an_answer_from_a_host_without_secrets_is_not_searched},
            {"the_index_is_zero_after_every_turn", t_the_index_is_zero_after_every_turn},
            {"the_index_is_zero_after_a_turn_that_sent_nothing", t_the_index_is_zero_after_a_turn_that_sent_nothing})
