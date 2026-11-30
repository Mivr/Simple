#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/viva/vivawire/tests/vivafx.h"

static void token_sent(viva_session_t *session) {
    memset(session, 0, sizeof *session);
    vivafx_session_token(session, "old.token", VIVAFX_WINTER_NOW - 10);
    session->token_state = VIVA_TOKEN_NONE;
    session->sent = VIVA_SENT_TOKEN;
}

static vivafx_parsed_t token_answer(viva_session_t *session, uint16_t http, core_str_t body) {
    viva_arg_t arg = vivafx_arg(VIVAFX_WINTER_NOW);
    arg.page = 2;
    return vivafx_parse_body(session, VIVA_OP_ACCOUNT_TXNS, &arg, http, body);
}

static bool token_failure(uint16_t http, const char *json, club_net_outcome_t outcome, uint8_t answer) {
    static viva_session_t session;
    vivafx_parsed_t parsed;
    token_sent(&session);
    session.token_state = VIVA_TOKEN_OPEN;
    parsed = token_answer(&session, http, vivafx_json(json));
    return parsed.outcome == outcome && parsed.done.answer == answer && parsed.commands == 0 &&
           session.token_state == VIVA_TOKEN_NONE && session.token_len == 0 && !vivafx_session_has(&session, "old.token");
}

static void t_a_valid_token_answer_opens_the_token(ctest_t *t) {
    static viva_session_t session;
    vivafx_parsed_t parsed;
    token_sent(&session);
    parsed = token_answer(&session, 200,
                          vivafx_json("{'access_token':'eyJ.fake-token_1','expires_in':3600,'token_type':'Bearer',"
                                      "'scope':'urn:example'}"));
    CHECK_EQ_U64(t, parsed.outcome, CLUB_NET_OK);
    CHECK_EQ_U64(t, parsed.done.answer, VIVA_ANSWER_TOKEN);
    CHECK_EQ_U64(t, parsed.commands, 0);
    CHECK_EQ_U64(t, session.token_state, VIVA_TOKEN_OPEN);
    CHECK_EQ_U64(t, session.token_len, 16);
    CHECK_EQ_MEM(t, session.token, 16, "eyJ.fake-token_1", 16);
    CHECK_EQ_U64(t, (uint8_t)session.token[16], 0);
    CHECK_EQ_I64(t, session.token_expires_utc, VIVAFX_WINTER_NOW + 3600);
}

static void t_keys_in_any_order_and_a_string_lifetime_are_read(ctest_t *t) {
    static viva_session_t session;
    vivafx_parsed_t parsed;
    token_sent(&session);
    parsed = token_answer(&session, 200, vivafx_json("{'expires_in':'300','extra':[1,{}],'access_token':'abc'}"));
    CHECK_EQ_U64(t, parsed.done.answer, VIVA_ANSWER_TOKEN);
    CHECK_EQ_I64(t, session.token_expires_utc, VIVAFX_WINTER_NOW + 300);
}

static void t_a_token_of_the_full_size_is_kept(ctest_t *t) {
    static char body[VIVA_TOKEN_MAX_BYTES + 64];
    static viva_session_t session;
    vivafx_parsed_t parsed;
    size_t len;
    strcpy(body, "{\"expires_in\":86400,\"access_token\":\"");
    len = strlen(body);
    memset(body + len, 'z', VIVA_TOKEN_MAX_BYTES);
    strcpy(body + len + VIVA_TOKEN_MAX_BYTES, "\"}");
    token_sent(&session);
    parsed = token_answer(&session, 200, core_str_from_cstr(body));
    CHECK_EQ_U64(t, parsed.done.answer, VIVA_ANSWER_TOKEN);
    CHECK_EQ_U64(t, session.token_len, VIVA_TOKEN_MAX_BYTES);
    body[len + VIVA_TOKEN_MAX_BYTES] = 'z';
    strcpy(body + len + VIVA_TOKEN_MAX_BYTES + 1, "\"}");
    token_sent(&session);
    parsed = token_answer(&session, 200, core_str_from_cstr(body));
    CHECK_EQ_U64(t, parsed.done.answer, VIVA_ANSWER_MALFORMED);
}

static void t_refused_credentials_are_token_refused(ctest_t *t) {
    CHECK(t, token_failure(400, "{'error':'invalid_client'}", CLUB_NET_UNAUTHORIZED, VIVA_ANSWER_TOKEN_REFUSED));
    CHECK(t, token_failure(401, "", CLUB_NET_UNAUTHORIZED, VIVA_ANSWER_TOKEN_REFUSED));
}

static void t_every_other_token_answer_is_malformed(ctest_t *t) {
    CHECK(t, token_failure(403, "", CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    CHECK(t, token_failure(500, "", CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    CHECK(t, token_failure(204, "", CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    CHECK(t, token_failure(200, "{'expires_in':3600}", CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    CHECK(t, token_failure(200, "{'access_token':'abc'}", CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    CHECK(t, token_failure(200, "{'access_token':'abc','expires_in':299}", CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    CHECK(t, token_failure(200, "{'access_token':'abc','expires_in':86401}", CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    CHECK(t, token_failure(200, "{'access_token':'abc','expires_in':3600.5}", CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    CHECK(t, token_failure(200, "{'access_token':'a b','expires_in':3600}", CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    CHECK(t, token_failure(200, "{'access_token':'','expires_in':3600}", CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    CHECK(t, token_failure(200, "{'access_token':7,'expires_in':3600}", CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    CHECK(t, token_failure(200, "[{'access_token':'abc','expires_in':3600}]", CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    CHECK(t, token_failure(200, "{'access_token':'abc','expires_in':3600", CLUB_NET_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
}

static void t_a_limited_token_call_is_limited_and_drops_the_token(ctest_t *t) {
    CHECK(t, token_failure(429, "", CLUB_NET_LIMITED, VIVA_ANSWER_HTTP_ERROR));
}

static void t_a_token_answer_only_counts_for_the_search(ctest_t *t) {
    static viva_session_t session;
    viva_arg_t arg = vivafx_arg(VIVAFX_WINTER_NOW);
    vivafx_parsed_t parsed;
    token_sent(&session);
    parsed = vivafx_parse(&session, VIVA_OP_WALLETS, &arg, "{'access_token':'abc','expires_in':3600}");
    CHECK_EQ_U64(t, parsed.done.answer, VIVA_ANSWER_MALFORMED);
    CHECK_EQ_U64(t, session.token_state, VIVA_TOKEN_NONE);
}

CTEST_SUITE("vivawire_token", {"a_valid_token_answer_opens_the_token", t_a_valid_token_answer_opens_the_token},
            {"keys_in_any_order_and_a_string_lifetime_are_read", t_keys_in_any_order_and_a_string_lifetime_are_read},
            {"a_token_of_the_full_size_is_kept", t_a_token_of_the_full_size_is_kept},
            {"refused_credentials_are_token_refused", t_refused_credentials_are_token_refused},
            {"every_other_token_answer_is_malformed", t_every_other_token_answer_is_malformed},
            {"a_limited_token_call_is_limited_and_drops_the_token", t_a_limited_token_call_is_limited_and_drops_the_token},
            {"a_token_answer_only_counts_for_the_search", t_a_token_answer_only_counts_for_the_search})
