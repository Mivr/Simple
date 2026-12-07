#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_parse/tests/viva_parse_bench.h"

static const char sale_row[] =
    "{'TransactionId':'1f0e2d3c-4b5a-4968-8778-a6b5c4d3e2f1','InsDate':'2026-11-28T23:59:20.117+02:00',"
    "'StatusId':'F','TransactionType':{'TransactionTypeId':5,'Name':'CardCharge'},'Amount':3.0,'TipAmount':0.0,"
    "'Commission':0.03,'CurrencyCode':'978','SourceTerminalId':16000001,'ParentId':null}";

static bench_parsed parse_status(uint16_t operation, uint16_t http, const char *json) {
    viva_arg arg = bench_window_arg();
    arg.page = 1;
    return bench_parse(operation, &arg, http, fx_json(json));
}

static bool outcome_is(const bench_parsed *parsed, uint8_t outcome, uint8_t answer) {
    return parsed->ended && parsed->outcome == outcome && parsed->done.answer == answer && parsed->commands == 0 &&
           parsed->done.put == 0 && parsed->done.rows == 0 && viva_parse_bench_count(VIVA_OUTCALL_RESULT) == 1 &&
           viva_parse_bench_total() == 1;
}

static void t_a_429_without_a_body_is_limited(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    parsed = parse_status(VIVA_OP_SALES, 429, "");
    CHECK(test, outcome_is(&parsed, OUTCALL_OUTCOME_LIMITED, VIVA_ANSWER_HTTP_ERROR));
    CHECK_EQ_I64(test, parsed.done.from_utc, BENCH_WINTER_FROM);
    CHECK_EQ_I64(test, parsed.done.to_utc, BENCH_WINTER_TO);
    CHECK_EQ_U64(test, parsed.http_status, 429);
    parsed = parse_status(VIVA_OP_WALLETS, 429, "");
    CHECK(test, outcome_is(&parsed, OUTCALL_OUTCOME_LIMITED, VIVA_ANSWER_HTTP_ERROR));
    CHECK_EQ_I64(test, parsed.done.from_utc, 0);
}

static void t_401_and_403_are_unauthorized(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    parsed = parse_status(VIVA_OP_SALES, 401, "");
    CHECK(test, outcome_is(&parsed, OUTCALL_OUTCOME_UNAUTHORIZED, VIVA_ANSWER_HTTP_ERROR));
    parsed = parse_status(VIVA_OP_BENEFICIARIES, 403, "{'Success':false}");
    CHECK(test, outcome_is(&parsed, OUTCALL_OUTCOME_UNAUTHORIZED, VIVA_ANSWER_HTTP_ERROR));
    parsed = parse_status(VIVA_OP_ACCOUNT_TXNS, 403, "");
    CHECK(test, outcome_is(&parsed, OUTCALL_OUTCOME_UNAUTHORIZED, VIVA_ANSWER_HTTP_ERROR));
    parsed = parse_status(VIVA_OP_ACCOUNT_TXNS, 401, "");
    CHECK(test, outcome_is(&parsed, OUTCALL_OUTCOME_UNAUTHORIZED, VIVA_ANSWER_HTTP_ERROR));
}

static void t_a_204_ends_a_transaction_search_only(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    parsed = parse_status(VIVA_OP_ACCOUNT_TXNS, 204, "");
    CHECK(test, outcome_is(&parsed, OUTCALL_OUTCOME_OK, VIVA_ANSWER_END));
    parsed = parse_status(VIVA_OP_WALLETS, 204, "");
    CHECK(test, outcome_is(&parsed, OUTCALL_OUTCOME_BAD_ANSWER, VIVA_ANSWER_HTTP_ERROR));
}

static void t_other_statuses_are_bad_answers(ctest_t *test) {
    static const uint16_t statuses[] = {0, 201, 302, 400, 404, 500, 503, 599};
    CHECK(test, viva_parse_bench_open());
    for (size_t index = 0; index < sizeof statuses / sizeof statuses[0]; index++) {
        bench_parsed parsed = parse_status(VIVA_OP_SALES, statuses[index], "[]");
        CHECK(test, outcome_is(&parsed, OUTCALL_OUTCOME_BAD_ANSWER, VIVA_ANSWER_HTTP_ERROR));
        CHECK_EQ_U64(test, parsed.http_status, statuses[index]);
    }
}

static void t_a_document_that_is_not_one_json_value_is_malformed(ctest_t *test) {
    static const char *const bodies[] = {
        "", "{", "[] []", "[1,]", "nul", "{'Success':true,'Success':true,'Transactions':[]}"};
    CHECK(test, viva_parse_bench_open());
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        bench_parsed parsed = parse_status(VIVA_OP_SALES, 200, bodies[index]);
        CHECK(test, outcome_is(&parsed, OUTCALL_OUTCOME_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    }
}

static void t_the_wrong_top_level_shape_is_malformed(ctest_t *test) {
    static const struct {
        uint16_t operation;
        const char *body;
    } cases[] = {{VIVA_OP_SALES, "[]"},
                 {VIVA_OP_SALES, "{'Success':true}"},
                 {VIVA_OP_SALES, "{'Transactions':[]}"},
                 {VIVA_OP_SALES, "{'Success':true,'Transactions':{}}"},
                 {VIVA_OP_WALLETS, "{'Success':true}"},
                 {VIVA_OP_BENEFICIARIES, "17"},
                 {VIVA_OP_ACCOUNT_TXNS, "{}"}};
    CHECK(test, viva_parse_bench_open());
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        bench_parsed parsed = parse_status(cases[index].operation, 200, cases[index].body);
        CHECK(test, outcome_is(&parsed, OUTCALL_OUTCOME_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    }
}

static void t_success_false_with_http_200_is_an_api_error(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    parsed = parse_status(VIVA_OP_SALES, 200,
                          "{'Transactions':[],'ErrorCode':400,'ErrorText':'Date range exceeds max timespan of 72 hours',"
                          "'Success':false}");
    CHECK(test, outcome_is(&parsed, OUTCALL_OUTCOME_REFUSED, VIVA_ANSWER_API_ERROR));
    CHECK_EQ_U64(test, parsed.done.error_code, 400);
    parsed = parse_status(VIVA_OP_SALES, 200, "{'Success':true,'ErrorCode':'403','Transactions':[]}");
    CHECK(test, outcome_is(&parsed, OUTCALL_OUTCOME_REFUSED, VIVA_ANSWER_API_ERROR));
    CHECK_EQ_U64(test, parsed.done.error_code, 403);
    parsed = parse_status(VIVA_OP_WALLETS, 200, "{'Success':false,'ErrorCode':null}");
    CHECK(test, outcome_is(&parsed, OUTCALL_OUTCOME_REFUSED, VIVA_ANSWER_API_ERROR));
    CHECK_EQ_U64(test, parsed.done.error_code, 0);
    parsed = parse_status(VIVA_OP_BENEFICIARIES, 200, "{'ErrorCode':401}");
    CHECK(test, outcome_is(&parsed, OUTCALL_OUTCOME_REFUSED, VIVA_ANSWER_API_ERROR));
}

static void t_envelope_keys_are_found_in_any_order(ctest_t *test) {
    viva_arg arg = viva_parse_bench_arg();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    arg.from_utc = BENCH_WINTER_FROM;
    arg.to_utc = BENCH_WINTER_TO;
    viva_parse_fx_reset();
    fx_put("{'ErrorCode':0,'TimeStamp':'x','Transactions':[");
    fx_put(sale_row);
    fx_put("],'EventId':0,'Success':true}");
    parsed = bench_parse(VIVA_OP_SALES, &arg, 200, fx_doc());
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.done.answer, VIVA_ANSWER_DATA);
    CHECK_EQ_U64(test, parsed.commands, 1);
    CHECK_EQ_U64(test, bench_kind_at(0), OUTSIDE_FOREIGN_BANK_CARDPAY_PUT_SALE);
}

static void t_a_broken_document_after_valid_rows_issues_nothing(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    viva_parse_fx_reset();
    fx_put("{'Success':true,'Transactions':[");
    fx_put(sale_row);
    fx_put(",");
    fx_put(sale_row);
    fx_put(",{'TransactionId':");
    parsed = bench_parse(VIVA_OP_SALES, &(viva_arg){.now_utc = BENCH_NOW}, 200, fx_doc());
    CHECK(test, outcome_is(&parsed, OUTCALL_OUTCOME_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
}

static void t_a_failed_answer_carries_only_its_window_and_answer(ctest_t *test) {
    viva_done expected;
    outcall_result result;
    CHECK(test, viva_parse_bench_open());
    (void)parse_status(VIVA_OP_SALES, 200, "{'Success':true,'Transactions':[1,2,");
    CHECK(test, viva_parse_bench_result(&result));
    memset(&expected, 0, sizeof expected);
    expected.from_utc = BENCH_WINTER_FROM;
    expected.to_utc = BENCH_WINTER_TO;
    expected.answer = VIVA_ANSWER_MALFORMED;
    CHECK_EQ_MEM(test, result.done_arg, sizeof expected, &expected, sizeof expected);
    CHECK_EQ_U64(test, result.exchanged, 1);
    CHECK_EQ_U64(test, result.commands, 0);
}

static void t_an_inline_answer_is_read_from_the_tail(ctest_t *test) {
    viva_arg arg = bench_window_arg();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    viva_parse_fx_reset();
    fx_put("{'Success':true,'Transactions':[");
    fx_put(sale_row);
    fx_put("]}");
    parsed = bench_parse_inline(VIVA_OP_SALES, &arg, 200, fx_doc());
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.commands, 1);
    CHECK_EQ_U64(test, parsed.steps, 1);
    CHECK_EQ_U64(test, bench_blob_reads(), 0);
}

CTEST_SUITE("viva_parse_answer", {"a_429_without_a_body_is_limited", t_a_429_without_a_body_is_limited},
            {"401_and_403_are_unauthorized", t_401_and_403_are_unauthorized},
            {"a_204_ends_a_transaction_search_only", t_a_204_ends_a_transaction_search_only},
            {"other_statuses_are_bad_answers", t_other_statuses_are_bad_answers},
            {"a_document_that_is_not_one_json_value_is_malformed", t_a_document_that_is_not_one_json_value_is_malformed},
            {"the_wrong_top_level_shape_is_malformed", t_the_wrong_top_level_shape_is_malformed},
            {"success_false_with_http_200_is_an_api_error", t_success_false_with_http_200_is_an_api_error},
            {"envelope_keys_are_found_in_any_order", t_envelope_keys_are_found_in_any_order},
            {"a_broken_document_after_valid_rows_issues_nothing", t_a_broken_document_after_valid_rows_issues_nothing},
            {"a_failed_answer_carries_only_its_window_and_answer", t_a_failed_answer_carries_only_its_window_and_answer},
            {"an_inline_answer_is_read_from_the_tail", t_an_inline_answer_is_read_from_the_tail})
