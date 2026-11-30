#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/viva/vivawire/tests/vivafx.h"

static const char sale_row[] =
    "{'TransactionId':'1f0e2d3c-4b5a-4968-8778-a6b5c4d3e2f1','InsDate':'2026-11-28T23:59:20.117+02:00',"
    "'StatusId':'F','TransactionType':{'TransactionTypeId':5,'Name':'CardCharge'},'Amount':3.0,'TipAmount':0.0,"
    "'Commission':0.03,'CurrencyCode':'978','SourceTerminalId':16000001,'ParentId':null}";

static void sent_session(viva_session_t *session) {
    memset(session, 0, sizeof *session);
    session->sent = VIVA_SENT_OP;
    session->window_from_utc = VIVAFX_WINTER_FROM;
    session->window_to_utc = VIVAFX_WINTER_TO;
}

static vivafx_parsed_t parse_status(viva_session_t *session, uint16_t operation, uint16_t http, const char *json) {
    viva_arg_t arg = vivafx_arg(VIVAFX_WINTER_NOW);
    return vivafx_parse_body(session, operation, &arg, http, vivafx_json(json));
}

static bool outcome_is(const vivafx_parsed_t *parsed, club_net_outcome_t outcome, uint8_t answer) {
    return parsed->outcome == outcome && parsed->done.answer == answer && parsed->commands == 0;
}

static void t_a_429_without_a_body_is_limited(ctest_t *t) {
    static viva_session_t session;
    vivafx_parsed_t parsed;
    sent_session(&session);
    parsed = parse_status(&session, VIVA_OP_SALES, 429, "");
    CHECK(t, outcome_is(&parsed, CLUB_NET_LIMITED, VIVA_ANSWER_HTTP_ERROR));
    CHECK_EQ_I64(t, parsed.done.from_utc, VIVAFX_WINTER_FROM);
    CHECK_EQ_I64(t, parsed.done.to_utc, VIVAFX_WINTER_TO);
    vivafx_arena_cap(16);
    parsed = parse_status(&session, VIVA_OP_WALLETS, 429, "");
    CHECK(t, outcome_is(&parsed, CLUB_NET_LIMITED, VIVA_ANSWER_HTTP_ERROR));
}

static void t_401_and_403_are_unauthorized(ctest_t *t) {
    static viva_session_t session;
    vivafx_parsed_t parsed;
    sent_session(&session);
    parsed = parse_status(&session, VIVA_OP_SALES, 401, "");
    CHECK(t, outcome_is(&parsed, CLUB_NET_UNAUTHORIZED, VIVA_ANSWER_HTTP_ERROR));
    parsed = parse_status(&session, VIVA_OP_BENEFICIARIES, 403, "{'Success':false}");
    CHECK(t, outcome_is(&parsed, CLUB_NET_UNAUTHORIZED, VIVA_ANSWER_HTTP_ERROR));
}

static void t_a_401_on_the_search_drops_the_token_and_a_403_keeps_it(ctest_t *t) {
    static viva_session_t session;
    vivafx_parsed_t parsed;
    sent_session(&session);
    vivafx_session_token(&session, "tok.en-1", VIVAFX_WINTER_NOW + 3600);
    parsed = parse_status(&session, VIVA_OP_ACCOUNT_TXNS, 403, "");
    CHECK(t, outcome_is(&parsed, CLUB_NET_UNAUTHORIZED, VIVA_ANSWER_HTTP_ERROR));
    CHECK_EQ_U64(t, session.token_state, VIVA_TOKEN_OPEN);
    parsed = parse_status(&session, VIVA_OP_ACCOUNT_TXNS, 401, "");
    CHECK(t, outcome_is(&parsed, CLUB_NET_UNAUTHORIZED, VIVA_ANSWER_HTTP_ERROR));
    CHECK_EQ_U64(t, session.token_state, VIVA_TOKEN_NONE);
    CHECK_EQ_U64(t, session.token_len, 0);
    CHECK(t, !vivafx_session_has(&session, "tok.en-1"));
}

static void t_a_204_ends_a_transaction_search_only(ctest_t *t) {
    static viva_session_t session;
    vivafx_parsed_t parsed;
    sent_session(&session);
    parsed = parse_status(&session, VIVA_OP_ACCOUNT_TXNS, 204, "");
    CHECK(t, outcome_is(&parsed, CLUB_NET_OK, VIVA_ANSWER_END));
    parsed = parse_status(&session, VIVA_OP_WALLETS, 204, "");
    CHECK(t, outcome_is(&parsed, CLUB_NET_BAD_ANSWER, VIVA_ANSWER_HTTP_ERROR));
}

static void t_other_statuses_are_bad_answers(ctest_t *t) {
    static const uint16_t statuses[] = {0, 201, 302, 400, 404, 500, 503};
    static viva_session_t session;
    size_t index;
    sent_session(&session);
    for (index = 0; index < sizeof statuses / sizeof statuses[0]; index++) {
        vivafx_parsed_t parsed = parse_status(&session, VIVA_OP_SALES, statuses[index], "[]");
        CHECK(t, outcome_is(&parsed, CLUB_NET_BAD_ANSWER, VIVA_ANSWER_HTTP_ERROR));
    }
}

static void t_a_document_that_is_not_one_json_value_is_malformed(ctest_t *t) {
    static const char *const bodies[] = {"", "{", "[] []", "[1,]", "nul", "{'Success':true,'Success':true,'Transactions':[]}"};
    static viva_session_t session;
    size_t index;
    sent_session(&session);
    for (index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        vivafx_parsed_t parsed = parse_status(&session, VIVA_OP_SALES, 200, bodies[index]);
        CHECK(t, outcome_is(&parsed, CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    }
}

static void t_the_wrong_top_level_shape_is_malformed(ctest_t *t) {
    static viva_session_t session;
    vivafx_parsed_t parsed;
    sent_session(&session);
    parsed = parse_status(&session, VIVA_OP_SALES, 200, "[]");
    CHECK(t, outcome_is(&parsed, CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    parsed = parse_status(&session, VIVA_OP_SALES, 200, "{'Success':true}");
    CHECK(t, outcome_is(&parsed, CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    parsed = parse_status(&session, VIVA_OP_SALES, 200, "{'Transactions':[]}");
    CHECK(t, outcome_is(&parsed, CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    parsed = parse_status(&session, VIVA_OP_SALES, 200, "{'Success':true,'Transactions':{}}");
    CHECK(t, outcome_is(&parsed, CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    parsed = parse_status(&session, VIVA_OP_WALLETS, 200, "{'Success':true}");
    CHECK(t, outcome_is(&parsed, CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    parsed = parse_status(&session, VIVA_OP_BENEFICIARIES, 200, "17");
    CHECK(t, outcome_is(&parsed, CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
}

static void t_success_false_with_http_200_is_an_api_error(ctest_t *t) {
    static viva_session_t session;
    vivafx_parsed_t parsed;
    sent_session(&session);
    parsed = parse_status(&session, VIVA_OP_SALES, 200,
                          "{'Transactions':[],'ErrorCode':400,'ErrorText':'Date range exceeds max timespan of 72 hours',"
                          "'Success':false}");
    CHECK(t, outcome_is(&parsed, CLUB_NET_REFUSED, VIVA_ANSWER_API_ERROR));
    CHECK_EQ_U64(t, parsed.done.error_code, 400);
    parsed = parse_status(&session, VIVA_OP_SALES, 200, "{'Success':true,'ErrorCode':'403','Transactions':[]}");
    CHECK(t, outcome_is(&parsed, CLUB_NET_REFUSED, VIVA_ANSWER_API_ERROR));
    CHECK_EQ_U64(t, parsed.done.error_code, 403);
    parsed = parse_status(&session, VIVA_OP_WALLETS, 200, "{'Success':false,'ErrorCode':null}");
    CHECK(t, outcome_is(&parsed, CLUB_NET_REFUSED, VIVA_ANSWER_API_ERROR));
    CHECK_EQ_U64(t, parsed.done.error_code, 0);
    parsed = parse_status(&session, VIVA_OP_BENEFICIARIES, 200, "{'ErrorCode':401}");
    CHECK(t, outcome_is(&parsed, CLUB_NET_REFUSED, VIVA_ANSWER_API_ERROR));
}

static void t_envelope_keys_are_found_in_any_order(ctest_t *t) {
    static viva_session_t session;
    vivafx_parsed_t parsed;
    sent_session(&session);
    vivafx_text_reset();
    vivafx_text_add("{'ErrorCode':0,'TimeStamp':'x','Transactions':[");
    vivafx_text_add(sale_row);
    vivafx_text_add("],'EventId':0,'Success':true}");
    parsed = vivafx_parse_body(&session, VIVA_OP_SALES, &(viva_arg_t){.now_utc = VIVAFX_WINTER_NOW, .from_utc = 1}, 200,
                               vivafx_text());
    CHECK_EQ_U64(t, parsed.outcome, CLUB_NET_OK);
    CHECK_EQ_U64(t, parsed.done.answer, VIVA_ANSWER_DATA);
    CHECK_EQ_U64(t, parsed.commands, 1);
    CHECK_EQ_U64(t, vivafx_type_at(0), CARDPAY_PUT_SALE);
}

static void t_a_broken_document_after_valid_rows_issues_nothing(ctest_t *t) {
    static viva_session_t session;
    vivafx_parsed_t parsed;
    sent_session(&session);
    vivafx_text_reset();
    vivafx_text_add("{'Success':true,'Transactions':[");
    vivafx_text_add(sale_row);
    vivafx_text_add(",");
    vivafx_text_add(sale_row);
    vivafx_text_add(",{'TransactionId':");
    parsed = vivafx_parse_body(&session, VIVA_OP_SALES, &(viva_arg_t){.now_utc = VIVAFX_WINTER_NOW}, 200, vivafx_text());
    CHECK(t, outcome_is(&parsed, CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
}

static void t_a_refused_command_or_a_small_arena_is_malformed(ctest_t *t) {
    static viva_session_t session;
    vivafx_parsed_t parsed;
    sent_session(&session);
    vivafx_text_reset();
    vivafx_text_add("{'Success':true,'Transactions':[");
    vivafx_text_add(sale_row);
    vivafx_text_add("]}");
    vivafx_fail_at(0);
    parsed = vivafx_parse_body(&session, VIVA_OP_SALES, &(viva_arg_t){.now_utc = VIVAFX_WINTER_NOW, .from_utc = 1}, 200,
                               vivafx_text());
    CHECK(t, outcome_is(&parsed, CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    vivafx_fail_at(VIVAFX_NO_FAILURE);
    vivafx_arena_cap(4096);
    parsed = vivafx_parse_body(&session, VIVA_OP_SALES, &(viva_arg_t){.now_utc = VIVAFX_WINTER_NOW, .from_utc = 1}, 200,
                               vivafx_text());
    CHECK(t, outcome_is(&parsed, CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
}

static void t_done_bytes_are_written_even_for_bad_arguments(ctest_t *t) {
    static viva_session_t session;
    viva_arg_t arg = vivafx_arg(VIVAFX_WINTER_NOW);
    club_net_wanted_t wanted = vivafx_wanted(VIVA_OP_WALLETS, &arg);
    club_commands_t out = {NULL, NULL};
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    uint8_t expected[CLUB_NET_DONE_ARG_BYTES];
    core_str_t body = {"[]", 2};
    sent_session(&session);
    memset(done, 0xAB, sizeof done);
    memset(expected, 0, sizeof expected);
    expected[offsetof(viva_done_t, answer)] = VIVA_ANSWER_MALFORMED;
    CHECK_EQ_U64(t, viva_parse(&session, &wanted, 200, body, NULL, &out, done), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_MEM(t, done, sizeof done, expected, sizeof expected);
    CHECK_EQ_U64(t, viva_parse(&session, &wanted, 200, body, NULL, &out, NULL), CLUB_NET_BAD_ANSWER);
    wanted.adapter = CLUB_ADAPTER_D1;
    memset(done, 0xAB, sizeof done);
    CHECK_EQ_U64(t, viva_parse(NULL, &wanted, 200, body, NULL, &out, done), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_MEM(t, done, sizeof done, expected, sizeof expected);
}

CTEST_SUITE("vivawire_answer", {"a_429_without_a_body_is_limited", t_a_429_without_a_body_is_limited},
            {"401_and_403_are_unauthorized", t_401_and_403_are_unauthorized},
            {"a_401_on_the_search_drops_the_token_and_a_403_keeps_it",
             t_a_401_on_the_search_drops_the_token_and_a_403_keeps_it},
            {"a_204_ends_a_transaction_search_only", t_a_204_ends_a_transaction_search_only},
            {"other_statuses_are_bad_answers", t_other_statuses_are_bad_answers},
            {"a_document_that_is_not_one_json_value_is_malformed", t_a_document_that_is_not_one_json_value_is_malformed},
            {"the_wrong_top_level_shape_is_malformed", t_the_wrong_top_level_shape_is_malformed},
            {"success_false_with_http_200_is_an_api_error", t_success_false_with_http_200_is_an_api_error},
            {"envelope_keys_are_found_in_any_order", t_envelope_keys_are_found_in_any_order},
            {"a_broken_document_after_valid_rows_issues_nothing", t_a_broken_document_after_valid_rows_issues_nothing},
            {"a_refused_command_or_a_small_arena_is_malformed", t_a_refused_command_or_a_small_arena_is_malformed},
            {"done_bytes_are_written_even_for_bad_arguments", t_done_bytes_are_written_even_for_bad_arguments})
