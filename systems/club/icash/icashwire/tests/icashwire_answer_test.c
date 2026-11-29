#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashwire/tests/icashfx.h"

static icash_session_t g_session;

static icash_done_t done_with(uint8_t answer) {
    icash_done_t done;
    memset(&done, 0, sizeof done);
    done.answer = answer;
    return done;
}

static bool done_is(const icashfx_parsed_t *parsed, const icash_done_t *expected) {
    return memcmp(&parsed->done, expected, sizeof *expected) == 0;
}

static icashfx_parsed_t answer(uint16_t operation, const char *json) {
    icash_arg_t arg = icashfx_arg();
    arg.id = 7;
    arg.rev = 2;
    return icashfx_parse(&g_session, operation, &arg, json);
}

static icashfx_parsed_t http(uint16_t operation, uint16_t status, const char *json) {
    icash_arg_t arg = icashfx_arg();
    return icashfx_parse_body(&g_session, operation, &arg, status, icashfx_json(json));
}

static bool judged(uint16_t operation, const char *json, club_net_outcome_t outcome, uint8_t answer_code) {
    icashfx_parsed_t parsed = answer(operation, json);
    icash_done_t expected = done_with(answer_code);
    return parsed.outcome == outcome && done_is(&parsed, &expected) && parsed.commands == 0;
}

static void t_a_429_without_a_body_is_limited_and_keeps_the_session(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    core_str_t empty = {NULL, 0};
    icashfx_parsed_t parsed;
    icash_done_t expected = done_with(ICASH_ANSWER_HTTP_ERROR);
    icashfx_session_open(&g_session);
    parsed = icashfx_parse_body(&g_session, ICASH_OP_RECEIPT, &arg, 429, empty);
    CHECK_EQ_U64(t, parsed.outcome, CLUB_NET_LIMITED);
    CHECK(t, done_is(&parsed, &expected));
    CHECK_EQ_U64(t, parsed.commands, 0);
    CHECK_EQ_U64(t, g_session.state, ICASH_SESSION_OPEN);
}

static void t_other_http_statuses_are_judged_before_the_body(ctest_t *t) {
    icashfx_session_open(&g_session);
    CHECK_EQ_U64(t, http(ICASH_OP_ITEMS, 401, "{'status':1}").outcome, CLUB_NET_UNAUTHORIZED);
    CHECK_EQ_U64(t, http(ICASH_OP_ITEMS, 403, "{'status':1}").outcome, CLUB_NET_UNAUTHORIZED);
    CHECK_EQ_U64(t, http(ICASH_OP_ITEMS, 500, "{'status':1}").outcome, CLUB_NET_BAD_ANSWER);
    CHECK_EQ_U64(t, http(ICASH_OP_ITEMS, 204, "").done.answer, ICASH_ANSWER_HTTP_ERROR);
    CHECK_EQ_U64(t, http(ICASH_OP_ITEMS, 200, "{'status':1,'data':{'Data':[]}}").done.answer, ICASH_ANSWER_DATA);
}

static void t_what_is_not_one_object_with_a_status_is_malformed(ctest_t *t) {
    icashfx_session_open(&g_session);
    CHECK(t, judged(ICASH_OP_OPEN, "", CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
    CHECK(t, judged(ICASH_OP_OPEN, "<html>busy</html>", CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
    CHECK(t, judged(ICASH_OP_OPEN, "[{'status':1}]", CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
    CHECK(t, judged(ICASH_OP_OPEN, "{'nonce':'1'}", CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
    CHECK(t, judged(ICASH_OP_OPEN, "{'status':2}", CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
    CHECK(t, judged(ICASH_OP_OPEN, "{'status':true}", CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
    CHECK(t, judged(ICASH_OP_OPEN, "{'status':1.0}", CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
    CHECK(t, judged(ICASH_OP_OPEN, "{'status':0,'status':1}", CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
    CHECK(t, judged(ICASH_OP_OPEN, "{'status':1} x", CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
    CHECK(t, judged(ICASH_OP_OPEN, "{'status':1,'data':{'Data':{}}}", CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
    CHECK(t, judged(ICASH_OP_OPEN, "{'status':1,'data':[]}", CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
    CHECK(t, judged(ICASH_OP_OPEN, "{'status':1,'data':{'Data':[],'Data':[]}}", CLUB_NET_BAD_ANSWER,
                    ICASH_ANSWER_MALFORMED));
}

static void t_status_as_a_string_and_keys_in_any_order(ctest_t *t) {
    icashfx_parsed_t parsed;
    uint32_t none[1] = {0};
    icash_listed_t end = icashfx_listed(ICASH_PASS_OPEN, 0, ICASH_LISTED_END, none, 0);
    icashfx_session_open(&g_session);
    parsed = answer(ICASH_OP_OPEN, "{'data':{'TotalRecords':'0','Data':[]},'nonce':'17','status':'1'}");
    CHECK_EQ_U64(t, parsed.outcome, CLUB_NET_OK);
    CHECK_EQ_U64(t, parsed.done.answer, ICASH_ANSWER_DATA);
    CHECK_EQ_U64(t, parsed.done.flags, ICASH_DONE_END);
    CHECK_EQ_U64(t, parsed.commands, 1);
    CHECK(t, icashfx_command_is(0, ICASH_LISTED, &end, sizeof end));
}

static void t_a_broken_document_after_valid_rows_issues_nothing(ctest_t *t) {
    icashfx_session_open(&g_session);
    CHECK(t, judged(ICASH_OP_DELETED,
                    "{'status':1,'data':{'Data':[{'OperationID':8,'OperationStatus':'DELETED','OperationType':'Sell',"
                    "'OperationCreateDate':'2025-12-05 21:00:00'},{'OperationID':9,'OperationStatus':'DELETED',",
                    CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
    CHECK(t, judged(ICASH_OP_DELETED,
                    "{'status':1,'data':{'Data':[{'OperationID':8,'OperationStatus':'DELETED','OperationType':'Sell',"
                    "'OperationCreateDate':'2025-12-05 21:00:00'}]}},",
                    CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
}

static void t_a_login_answer_opens_the_session(ctest_t *t) {
    icashfx_parsed_t parsed;
    memset(&g_session, 0, sizeof g_session);
    g_session.state = ICASH_SESSION_LOGIN_SENT;
    parsed = answer(ICASH_OP_ITEMS, "{'nonce':'1','status':1,'data':{'session_id':'00ff00ff00ff00ff00ff00ff00ff00Aa'}}");
    CHECK_EQ_U64(t, parsed.outcome, CLUB_NET_OK);
    CHECK_EQ_U64(t, parsed.done.answer, ICASH_ANSWER_LOGGED_IN);
    CHECK_EQ_U64(t, parsed.commands, 0);
    CHECK_EQ_U64(t, g_session.state, ICASH_SESSION_OPEN);
    CHECK_EQ_MEM(t, g_session.ses, g_session.ses_len, "00ff00ff00ff00ff00ff00ff00ff00Aa", 32);
}

static bool login_fails(const char *json, uint8_t answer_code) {
    icashfx_parsed_t parsed;
    memset(&g_session, 0, sizeof g_session);
    g_session.state = ICASH_SESSION_LOGIN_SENT;
    parsed = answer(ICASH_OP_ADD, json);
    return parsed.done.answer == answer_code && g_session.state == ICASH_SESSION_NONE && g_session.ses_len == 0 &&
           parsed.commands == 0;
}

static void t_every_other_login_answer_drops_the_login(ctest_t *t) {
    CHECK(t, login_fails("{'status':0,'error_message':'Authentication Error'}", ICASH_ANSWER_ACCESS_DENIED));
    CHECK(t, login_fails("{'status':0,'error_message':'Internal error'}", ICASH_ANSWER_API_ERROR));
    CHECK(t, login_fails("{'status':0,'error_message':'Session expired'}", ICASH_ANSWER_SESSION_LOST));
    CHECK(t, login_fails("{'status':1,'data':{'session_id':'ab-cd'}}", ICASH_ANSWER_MALFORMED));
    CHECK(t, login_fails("{'status':1,'data':{'session_id':''}}", ICASH_ANSWER_MALFORMED));
    CHECK(t, login_fails("{'status':1,'data':{'session_id':12345}}", ICASH_ANSWER_MALFORMED));
    CHECK(t, login_fails("{'status':1,'data':{'session_id':'0123456789012345678901234567890123456789012345678901234567"
                         "8901234'}}",
                         ICASH_ANSWER_MALFORMED));
    CHECK(t, login_fails("{'status':1,'data':'OK'}", ICASH_ANSWER_MALFORMED));
    CHECK(t, login_fails("{'status':1", ICASH_ANSWER_MALFORMED));
    memset(&g_session, 0, sizeof g_session);
    g_session.state = ICASH_SESSION_LOGIN_SENT;
    CHECK_EQ_U64(t, http(ICASH_OP_ITEMS, 429, "").outcome, CLUB_NET_LIMITED);
    CHECK_EQ_U64(t, g_session.state, ICASH_SESSION_NONE);
}

static void t_a_lost_session_is_refused_and_forgotten(ctest_t *t) {
    icashfx_session_open(&g_session);
    CHECK(t, judged(ICASH_OP_RECEIPT, "{'status':0,'error_message':'Session expired'}", CLUB_NET_REFUSED,
                    ICASH_ANSWER_SESSION_LOST));
    CHECK_EQ_U64(t, g_session.state, ICASH_SESSION_NONE);
    icashfx_session_open(&g_session);
    CHECK(t, judged(ICASH_OP_UPDATE, "{'status':'0','error_message':'Missing value for ses'}", CLUB_NET_REFUSED,
                    ICASH_ANSWER_SESSION_LOST));
    CHECK_EQ_U64(t, g_session.state, ICASH_SESSION_NONE);
    icashfx_session_open(&g_session);
    CHECK(t, judged(ICASH_OP_OPEN, "{'status':0,'error_message':'Session expired!'}", CLUB_NET_REFUSED,
                    ICASH_ANSWER_API_ERROR));
    CHECK_EQ_U64(t, g_session.state, ICASH_SESSION_OPEN);
}

static void t_access_denied_keeps_the_session_and_refuses_no_change(ctest_t *t) {
    icashfx_session_open(&g_session);
    CHECK(t, judged(ICASH_OP_ITEMS, "{'status':0,'error_message':'Access denied!'}", CLUB_NET_UNAUTHORIZED,
                    ICASH_ANSWER_ACCESS_DENIED));
    CHECK(t, judged(ICASH_OP_ADD, "{'status':0,'error_message':'Access denied for this key'}", CLUB_NET_UNAUTHORIZED,
                    ICASH_ANSWER_ACCESS_DENIED));
    CHECK(t, judged(ICASH_OP_UPDATE, "{'error_message':'Authentication Error','status':0}", CLUB_NET_UNAUTHORIZED,
                    ICASH_ANSWER_ACCESS_DENIED));
    CHECK_EQ_U64(t, g_session.state, ICASH_SESSION_OPEN);
    CHECK_EQ_U64(t, g_session.ses_len, 32);
}

static void t_a_bad_signature_is_unauthorized(ctest_t *t) {
    icashfx_session_open(&g_session);
    g_session.last_nonce = 100;
    CHECK(t, judged(ICASH_OP_OPEN, "{'status':0,'error_message':'Bad signature or nonce'}", CLUB_NET_UNAUTHORIZED,
                    ICASH_ANSWER_BAD_SIGNATURE));
    CHECK_EQ_I64(t, g_session.last_nonce, 3700);
    CHECK_EQ_U64(t, g_session.state, ICASH_SESSION_OPEN);
}

static void t_sort_refused_only_for_items(ctest_t *t) {
    icashfx_session_open(&g_session);
    CHECK(t, judged(ICASH_OP_ITEMS, "{'status':0,'error_message':'sort must be in list: SaleItemName, SaleItemCode'}",
                    CLUB_NET_REFUSED, ICASH_ANSWER_SORT_REFUSED));
    CHECK(t, judged(ICASH_OP_OPEN, "{'status':0,'error_message':'sort must be in list: OperationID'}", CLUB_NET_REFUSED,
                    ICASH_ANSWER_API_ERROR));
    CHECK(t, judged(ICASH_OP_RECEIPT, "{'status':0,'error_message':'Wrong value for OperationID'}", CLUB_NET_REFUSED,
                    ICASH_ANSWER_API_ERROR));
    CHECK(t, judged(ICASH_OP_COMPLETED, "{'status':0}", CLUB_NET_REFUSED, ICASH_ANSWER_API_ERROR));
}

static pos_failure_t failure(const char *reason) {
    pos_failure_t result;
    memset(&result, 0, sizeof result);
    result.change = 7;
    result.rev = 2;
    memcpy(result.reason, reason, strlen(reason));
    return result;
}

static void t_a_refused_push_issues_change_refused_with_a_clean_reason(ctest_t *t) {
    icashfx_parsed_t parsed;
    pos_failure_t plain = failure("SaleItemInventoryID is mandatory");
    pos_failure_t cleaned = failure("bad  value here");
    icashfx_session_open(&g_session);
    parsed = answer(ICASH_OP_ADD, "{'status':0,'error_message':'SaleItemInventoryID is mandatory'}");
    CHECK_EQ_U64(t, parsed.outcome, CLUB_NET_REFUSED);
    CHECK_EQ_U64(t, parsed.done.answer, ICASH_ANSWER_CHANGE_REFUSED);
    CHECK_EQ_U64(t, parsed.commands, 1);
    CHECK(t, icashfx_command_is(0, POS_CHANGE_REFUSED, &plain, sizeof plain));
    parsed = answer(ICASH_OP_UPDATE, "{'status':0,'error_message':'bad\\t\\u0000value\\nhere'}");
    CHECK(t, icashfx_command_is(0, POS_CHANGE_REFUSED, &cleaned, sizeof cleaned));
}

static void t_a_long_reason_is_cut_on_a_character_boundary(ctest_t *t) {
    icashfx_parsed_t parsed;
    pos_failure_t cut = failure("Грешка: артикулът не може да бъде з");
    icashfx_session_open(&g_session);
    parsed = answer(ICASH_OP_UPDATE, "{'status':0,'error_message':'Грешка: артикулът не може да бъде записан сега'}");
    CHECK_EQ_U64(t, parsed.done.answer, ICASH_ANSWER_CHANGE_REFUSED);
    CHECK_EQ_U64(t, strlen("Грешка: артикулът не може да бъде з"), 63);
    CHECK(t, icashfx_command_is(0, POS_CHANGE_REFUSED, &cut, sizeof cut));
}

static void t_a_done_push_issues_change_done(ctest_t *t) {
    icashfx_parsed_t parsed;
    pos_change_done_t added = {7, 2, 977, 0};
    pos_change_done_t updated = {7, 2, 0, 0};
    icash_done_t expected = done_with(ICASH_ANSWER_CHANGE_DONE);
    icashfx_session_open(&g_session);
    parsed = answer(ICASH_OP_ADD, "{'status':1,'data':{'SaleItemID':977,'SaleItemInventoryID':'CLUB-3'}}");
    expected.pos_id = 977;
    CHECK_EQ_U64(t, parsed.outcome, CLUB_NET_OK);
    CHECK(t, done_is(&parsed, &expected));
    CHECK(t, icashfx_command_is(0, POS_CHANGE_DONE, &added, sizeof added));
    parsed = answer(ICASH_OP_ADD, "{'status':1,'data':{'SaleItemID':'977'}}");
    CHECK(t, icashfx_command_is(0, POS_CHANGE_DONE, &added, sizeof added));
    parsed = answer(ICASH_OP_UPDATE, "{'status':1,'data':'OK'}");
    CHECK_EQ_U64(t, parsed.done.answer, ICASH_ANSWER_CHANGE_DONE);
    CHECK(t, icashfx_command_is(0, POS_CHANGE_DONE, &updated, sizeof updated));
}

static void t_an_add_without_a_new_id_or_a_refused_command_is_malformed(ctest_t *t) {
    icashfx_session_open(&g_session);
    CHECK(t, judged(ICASH_OP_ADD, "{'status':1,'data':'OK'}", CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
    CHECK(t, judged(ICASH_OP_ADD, "{'status':1,'data':{'SaleItemID':0}}", CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
    icashfx_fail_at(0);
    CHECK(t, judged(ICASH_OP_UPDATE, "{'status':1,'data':'OK'}", CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
    CHECK(t, judged(ICASH_OP_ADD, "{'status':0,'error_message':'No.'}", CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
}

static void t_missing_arguments_and_another_adapter_are_malformed(ctest_t *t) {
    club_net_wanted_t wanted;
    icash_arg_t arg = icashfx_arg();
    club_commands_t out = {NULL, NULL};
    core_arena_t arena;
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    static unsigned char bytes[8192];
    icashfx_session_open(&g_session);
    wanted = icashfx_wanted(ICASH_OP_ITEMS, &arg);
    CHECK(t, core_arena_init(&arena, bytes, sizeof bytes));
    CHECK_EQ_U64(t, icash_parse(&g_session, &wanted, 200, icashfx_json("{'status':1}"), &arena, &out, NULL),
                 CLUB_NET_BAD_ANSWER);
    memset(done, 0xCC, sizeof done);
    CHECK_EQ_U64(t, icash_parse(&g_session, &wanted, 200, icashfx_json("{'status':1}"), &arena, &out, done),
                 CLUB_NET_BAD_ANSWER);
    CHECK_EQ_U64(t, done[offsetof(icash_done_t, answer)], ICASH_ANSWER_MALFORMED);
    CHECK_EQ_U64(t, done[0], 0);
    CHECK_EQ_U64(t, icash_parse(NULL, &wanted, 200, icashfx_json("{'status':1}"), &arena, &out, done),
                 CLUB_NET_BAD_ANSWER);
    CHECK(t, judged(0, "{'status':1}", CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
    CHECK(t, judged(9, "{'status':1}", CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
}

static void t_an_arena_too_small_for_the_work_is_malformed(ctest_t *t) {
    icashfx_session_open(&g_session);
    icashfx_arena_cap(4096);
    CHECK(t, judged(ICASH_OP_OPEN, "{'status':1,'data':{'Data':[]}}", CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
    icashfx_arena_cap(ICASHFX_ARENA_BYTES);
    CHECK(t, !judged(ICASH_OP_OPEN, "{'status':1,'data':{'Data':[]}}", CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED));
}

CTEST_SUITE("icashwire_answer",
            {"a_429_without_a_body_is_limited_and_keeps_the_session", t_a_429_without_a_body_is_limited_and_keeps_the_session},
            {"other_http_statuses_are_judged_before_the_body", t_other_http_statuses_are_judged_before_the_body},
            {"what_is_not_one_object_with_a_status_is_malformed", t_what_is_not_one_object_with_a_status_is_malformed},
            {"status_as_a_string_and_keys_in_any_order", t_status_as_a_string_and_keys_in_any_order},
            {"a_broken_document_after_valid_rows_issues_nothing", t_a_broken_document_after_valid_rows_issues_nothing},
            {"a_login_answer_opens_the_session", t_a_login_answer_opens_the_session},
            {"every_other_login_answer_drops_the_login", t_every_other_login_answer_drops_the_login},
            {"a_lost_session_is_refused_and_forgotten", t_a_lost_session_is_refused_and_forgotten},
            {"access_denied_keeps_the_session_and_refuses_no_change", t_access_denied_keeps_the_session_and_refuses_no_change},
            {"a_bad_signature_is_unauthorized", t_a_bad_signature_is_unauthorized},
            {"sort_refused_only_for_items", t_sort_refused_only_for_items},
            {"a_refused_push_issues_change_refused_with_a_clean_reason",
             t_a_refused_push_issues_change_refused_with_a_clean_reason},
            {"a_long_reason_is_cut_on_a_character_boundary", t_a_long_reason_is_cut_on_a_character_boundary},
            {"a_done_push_issues_change_done", t_a_done_push_issues_change_done},
            {"an_add_without_a_new_id_or_a_refused_command_is_malformed",
             t_an_add_without_a_new_id_or_a_refused_command_is_malformed},
            {"missing_arguments_and_another_adapter_are_malformed", t_missing_arguments_and_another_adapter_are_malformed},
            {"an_arena_too_small_for_the_work_is_malformed", t_an_arena_too_small_for_the_work_is_malformed})
