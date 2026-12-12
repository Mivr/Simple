#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/fixture.h"
#include "systems/outside/viva/viva_request/tests/viva_request_bench.h"

static const char CREDENTIALS[] = "VIVA_MERCHANT_ID=0b7e3c1a-6d2f-4e8a-9c5b-1a2b3c4d5e6f\n"
                                  "VIVA_MERCHANT_ID_HOSTS=www.vivapayments.com\n"
                                  "VIVA_API_KEY=Fake/ApiKey+Value-0001\n"
                                  "VIVA_API_KEY_HOSTS=www.vivapayments.com\n";
static const char MERCHANT_BASIC[] = "Basic MGI3ZTNjMWEtNmQyZi00ZThhLTljNWItMWEyYjNjNGQ1ZTZmOkZha2UvQXBpS2V5K1ZhbHVlLTAwMDE=";
static const char SALES_WITH_MERCHANT[] =
    "{\"Transactions\":[{\"TransactionId\":\"6a1f2e3d-4c5b-4a69-8778-000000000101\","
    "\"MerchantId\":\"0b7e3c1a-6d2f-4e8a-9c5b-1a2b3c4d5e6f\",\"StatusId\":\"F\",\"Amount\":12.5,"
    "\"SourceTerminalId\":16000001}],\"ErrorCode\":0,\"Success\":true}";
static const char SALES_WITH_UPPER_MERCHANT[] =
    "{\"Transactions\":[{\"MerchantId\":\"0B7E3C1A-6D2F-4E8A-9C5B-1A2B3C4D5E6F\",\"Amount\":3.0}]}";
static const char SALES_WITH_KEY[] =
    "{\"Transactions\":[{\"MerchantId\":\"0b7e3c1a-6d2f-4e8a-9c5b-1a2b3c4d5e6f\",\"Note\":\"ApiKey+Value\"}]}";
static const char SALES_WITH_FORM[] = "{\"Transactions\":[],\"Echo\":\"OkZha2UvQXBpS2V5\"}";

static bench_sent g_sent;

static bool built_for_the_driver(uint16_t operation, fx_call *call) {
    viva_arg arg = bench_window(BENCH_WINTER_NOW, BENCH_WINTER_FROM, BENCH_WINTER_TO);
    arg.page = 1;
    if (!viva_request_bench_open() || !viva_request_bench_built(operation, &arg, &g_sent)) return false;
    memset(call, 0, sizeof *call);
    call->go_seq = g_sent.fixed.go_seq;
    call->method = g_sent.parts.method;
    call->host = g_sent.parts.host;
    call->path = g_sent.parts.path;
    call->type = g_sent.parts.type;
    call->auth = g_sent.parts.auth;
    call->capture = g_sent.parts.capture;
    call->body = g_sent.parts.body;
    return fx_start_with(CREDENTIALS);
}

static bool served(uint16_t operation, const char *body, uint8_t outcome) {
    fx_call call;
    fx_script script = fx_ok(200, body);
    if (!built_for_the_driver(operation, &call) || !https_fx_serve(&call, &script)) return false;
    if (!core_str_eq(fx_wire.authorization, https_fx_text(MERCHANT_BASIC))) return false;
    return fx_answer_is(FIRST, outcome, 1);
}

static void t_an_answer_carrying_the_merchant_id_is_stored(ctest_t *test) {
    for (uint16_t operation = VIVA_OP_SALES; operation <= VIVA_OP_BENEFICIARIES; operation++) {
        CHECK(test, served(operation, SALES_WITH_MERCHANT, HTTPS_ANSWERED));
        CHECK(test, core_str_eq(fx_answer_tail(FIRST), https_fx_text(SALES_WITH_MERCHANT)));
    }
    CHECK(test, served(VIVA_OP_SALES, SALES_WITH_UPPER_MERCHANT, HTTPS_ANSWERED));
}

static void t_an_answer_echoing_the_api_key_is_refused(ctest_t *test) {
    for (uint16_t operation = VIVA_OP_SALES; operation <= VIVA_OP_BENEFICIARIES; operation++) {
        CHECK(test, served(operation, SALES_WITH_KEY, HTTPS_BAD_ANSWER));
        CHECK_EQ_U64(test, https_fx_answer(FIRST)->body_bytes, 0);
        CHECK(test, !fx_logged(https_fx_text("ApiKey+Value")));
    }
}

static void t_an_answer_echoing_the_basic_form_is_refused(ctest_t *test) {
    CHECK(test, served(VIVA_OP_SALES, SALES_WITH_FORM, HTTPS_BAD_ANSWER));
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->body_bytes, 0);
}

CTEST_SUITE("club_viva_echo",
            {"an_answer_carrying_the_merchant_id_is_stored", t_an_answer_carrying_the_merchant_id_is_stored},
            {"an_answer_echoing_the_api_key_is_refused", t_an_answer_echoing_the_api_key_is_refused},
            {"an_answer_echoing_the_basic_form_is_refused", t_an_answer_echoing_the_basic_form_is_refused})
