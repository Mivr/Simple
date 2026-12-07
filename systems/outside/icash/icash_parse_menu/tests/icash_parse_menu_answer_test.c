#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_menu/tests/icash_parse_menu_bench.h"

enum { CHANGE = 7, REV = 2 };

static icash_done done_with(uint8_t answer) {
    icash_done done;
    memset(&done, 0, sizeof done);
    done.answer = answer;
    return done;
}

static bool done_is(const bench_parsed *parsed, const icash_done *expected) {
    return memcmp(&parsed->done, expected, sizeof *expected) == 0;
}

static bench_parsed answer(uint16_t operation, const char *json) {
    icash_arg arg = menu_bench_arg();
    arg.item_id = CHANGE;
    arg.rev = REV;
    return menu_bench_parse(operation, &arg, json);
}

static bench_parsed http(uint16_t operation, uint16_t status, const char *json) {
    icash_arg arg = menu_bench_arg();
    return bench_parse_body(operation, &arg, status, json);
}

static bool judged(uint16_t operation, const char *json, uint8_t outcome, uint8_t answer_code) {
    bench_parsed parsed = answer(operation, json);
    icash_done expected = done_with(answer_code);
    return parsed.ended && parsed.outcome == outcome && done_is(&parsed, &expected) && parsed.commands == 0 &&
           menu_bench_count() == 0;
}

static bench_parsed login(uint32_t captured, const char *status, const char *message) {
    bench_parsed failed;
    icash_arg arg = menu_bench_arg();
    uint64_t go_seq;
    outcall_answered answered;
    memset(&failed, 0, sizeof failed);
    if (!menu_bench_reset()) return failed;
    go_seq = menu_bench_go(ICASH_OP_LOGIN, &arg);
    answered = menu_bench_answered(go_seq);
    answered.captured = captured;
    if (go_seq == 0 || bench_answer_plain(&answered, status, message) != EVTEST_OK) return failed;
    return menu_bench_walk();
}

static bool login_fails(uint32_t captured, const char *status, const char *message, uint8_t answer_code) {
    bench_parsed parsed = login(captured, status, message);
    icash_done expected = done_with(answer_code);
    return parsed.ended && done_is(&parsed, &expected) && parsed.commands == 0 && menu_bench_count() == 0;
}

static void t_a_429_without_a_body_is_limited_and_keeps_the_session(ctest_t *test) {
    bench_parsed parsed = http(ICASH_OP_ITEMS, 429, "");
    icash_done expected = done_with(ICASH_ANSWER_HTTP_ERROR);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK(test, done_is(&parsed, &expected));
    CHECK_EQ_U64(test, parsed.commands, 0);
    CHECK_EQ_U64(test, parsed.http_status, 429);
    parsed = http(ICASH_OP_UPDATE, 429, "");
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_LIMITED);
}

static void t_other_http_statuses_are_judged_before_the_body(ctest_t *test) {
    CHECK_EQ_U64(test, http(ICASH_OP_ITEMS, 401, "{'status':1}").outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, http(ICASH_OP_ITEMS, 403, "{'status':1}").outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, http(ICASH_OP_ITEMS, 500, "{'status':1}").outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, http(ICASH_OP_ITEMS, 204, "").done.answer, ICASH_ANSWER_HTTP_ERROR);
    CHECK_EQ_U64(test, http(ICASH_OP_ITEMS, 200, "{'status':1,'data':{'Data':[]}}").done.answer, ICASH_ANSWER_DATA);
}

static const char *const not_one_object[] = {
    "",
    "<html>busy</html>",
    "[{'status':1}]",
    "{'nonce':'1'}",
    "{'status':2}",
    "{'status':true}",
    "{'status':1.0}",
    "{'status':0,'status':1}",
    "{'status':1} x",
    "{'status':1,'data':{'Data':{}}}",
    "{'status':1,'data':[]}",
    "{'status':1,'data':{'Data':[],'Data':[]}}",
};

static void t_what_is_not_one_object_with_a_status_is_malformed(ctest_t *test) {
    const uint8_t bad = OUTCALL_OUTCOME_BAD_ANSWER, malformed = ICASH_ANSWER_MALFORMED;
    for (uint32_t index = 0; index < sizeof not_one_object / sizeof not_one_object[0]; index++) {
        CHECK(test, judged(ICASH_OP_ITEMS, not_one_object[index], bad, malformed));
    }
    CHECK(test, judged(ICASH_OP_UPDATE, "{'status':1} x", bad, malformed));
}

static void t_status_as_a_string_and_keys_in_any_order(ctest_t *test) {
    bench_parsed parsed = answer(ICASH_OP_ITEMS, "{'data':{'TotalRecords':'0','Data':[]},'nonce':'17','status':'1'}");
    pos_pull_complete end = {0, 0};
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.done.answer, ICASH_ANSWER_DATA);
    CHECK_EQ_U64(test, parsed.done.flags, ICASH_DONE_END);
    CHECK_EQ_U64(test, parsed.commands, 1);
    CHECK(test, bench_command_is(0, OUTSIDE_FOREIGN_POS_PULL_COMPLETE, &end, sizeof end));
}

static void t_a_broken_document_after_valid_rows_issues_nothing(ctest_t *test) {
    const uint8_t bad = OUTCALL_OUTCOME_BAD_ANSWER, malformed = ICASH_ANSWER_MALFORMED;
    CHECK(test, judged(ICASH_OP_ITEMS,
                       "{'status':1,'data':{'Data':[{'SaleItemID':8,'SaleItemStatus':'Normal','SaleItemForbidSales':0,"
                       "'SaleItemSellPrice':'1.00','SaleItemInventoryID':'T8','SaleItemName':'Чай'},{'SaleItemID':9,",
                       bad, malformed));
    CHECK(test, judged(ICASH_OP_ITEMS,
                       "{'status':1,'data':{'Data':[{'SaleItemID':8,'SaleItemStatus':'Normal','SaleItemForbidSales':0,"
                       "'SaleItemSellPrice':'1.00','SaleItemInventoryID':'T8','SaleItemName':'Чай'}]}},",
                       bad, malformed));
}

static void t_a_login_answer_opens_the_session(ctest_t *test) {
    bench_parsed parsed = login(1, "1", NULL);
    CHECK(test, parsed.ended);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.done.answer, ICASH_ANSWER_LOGGED_IN);
    CHECK_EQ_U64(test, parsed.commands, 0);
    CHECK_EQ_U64(test, bench_records(), 1);
}

static void t_every_other_login_answer_drops_the_login(ctest_t *test) {
    CHECK(test, login_fails(0, "0", "Authentication Error", ICASH_ANSWER_ACCESS_DENIED));
    CHECK(test, login_fails(0, "0", "Internal error", ICASH_ANSWER_API_ERROR));
    CHECK(test, login_fails(0, "0", "Session expired", ICASH_ANSWER_SESSION_LOST));
    CHECK(test, login_fails(0, "0", "Bad signature or nonce", ICASH_ANSWER_BAD_SIGNATURE));
    CHECK(test, login_fails(0, "0", NULL, ICASH_ANSWER_API_ERROR));
    CHECK(test, login_fails(0, "1", NULL, ICASH_ANSWER_MALFORMED));
    CHECK(test, login_fails(1, "2", NULL, ICASH_ANSWER_MALFORMED));
    CHECK(test, login_fails(1, "", NULL, ICASH_ANSWER_MALFORMED));
    CHECK(test, login_fails(0, "0", "sort must be in list: x", ICASH_ANSWER_API_ERROR));
    CHECK_EQ_U64(test, login(0, "1", NULL).outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, http(ICASH_OP_LOGIN, 429, "").outcome, OUTCALL_OUTCOME_LIMITED);
}

static void t_a_lost_session_is_refused_and_forgotten(ctest_t *test) {
    const uint8_t refused = OUTCALL_OUTCOME_REFUSED;
    CHECK(test, judged(ICASH_OP_ITEMS, "{'status':0,'error_message':'Session expired'}", refused,
                       ICASH_ANSWER_SESSION_LOST));
    CHECK(test, judged(ICASH_OP_UPDATE, "{'status':'0','error_message':'Missing value for ses'}", refused,
                       ICASH_ANSWER_SESSION_LOST));
    CHECK(test, judged(ICASH_OP_GROUPS, "{'status':0,'error_message':'Session expired!'}", refused,
                       ICASH_ANSWER_API_ERROR));
}

static void t_access_denied_keeps_the_session_and_refuses_no_change(ctest_t *test) {
    const uint8_t denied = OUTCALL_OUTCOME_UNAUTHORIZED;
    CHECK(test, judged(ICASH_OP_ITEMS, "{'status':0,'error_message':'Access denied!'}", denied,
                       ICASH_ANSWER_ACCESS_DENIED));
    CHECK(test, judged(ICASH_OP_ADD, "{'status':0,'error_message':'Access denied for this key'}", denied,
                       ICASH_ANSWER_ACCESS_DENIED));
    CHECK(test, judged(ICASH_OP_UPDATE, "{'error_message':'Authentication Error','status':0}", denied,
                       ICASH_ANSWER_ACCESS_DENIED));
    CHECK_EQ_U64(test, bench_find(ICASH_REFUSAL_TEXT, 0), BENCH_NO_INDEX);
}

static void t_a_bad_signature_is_unauthorized(ctest_t *test) {
    CHECK(test, judged(ICASH_OP_GROUPS, "{'status':0,'error_message':'Bad signature or nonce'}",
                       OUTCALL_OUTCOME_UNAUTHORIZED, ICASH_ANSWER_BAD_SIGNATURE));
    CHECK(test, judged(ICASH_OP_ADD, "{'status':0,'error_message':'Bad signature or nonce'}",
                       OUTCALL_OUTCOME_UNAUTHORIZED, ICASH_ANSWER_BAD_SIGNATURE));
}

static void t_sort_refused_only_for_items(ctest_t *test) {
    const uint8_t refused = OUTCALL_OUTCOME_REFUSED;
    CHECK(test, judged(ICASH_OP_ITEMS, "{'status':0,'error_message':'sort must be in list: SaleItemName, SaleItemCode'}",
                       refused, ICASH_ANSWER_SORT_REFUSED));
    CHECK(test, judged(ICASH_OP_GROUPS, "{'status':0,'error_message':'sort must be in list: OperationID'}", refused,
                       ICASH_ANSWER_API_ERROR));
    CHECK(test, judged(ICASH_OP_GROUPS, "{'status':0,'error_message':'Wrong value for OperationID'}", refused,
                       ICASH_ANSWER_API_ERROR));
    CHECK(test, judged(ICASH_OP_ITEMS, "{'status':0}", refused, ICASH_ANSWER_API_ERROR));
}

static void t_a_refused_push_issues_change_refused_with_a_clean_reason(ctest_t *test) {
    bench_parsed parsed = answer(ICASH_OP_ADD, "{'status':0,'error_message':'SaleItemInventoryID is mandatory'}");
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, parsed.done.answer, ICASH_ANSWER_CHANGE_REFUSED);
    CHECK_EQ_U64(test, parsed.commands, 0);
    CHECK(test, bench_refusal_is(BENCH_CALL, "SaleItemInventoryID is mandatory"));
    parsed = answer(ICASH_OP_UPDATE, "{'status':0,'error_message':'bad\\t\\u0000value\\nhere'}");
    CHECK(test, bench_refusal_is(BENCH_CALL, "bad  value here"));
}

static void t_a_long_reason_is_cut_on_a_character_boundary(ctest_t *test) {
    bench_parsed parsed = answer(ICASH_OP_UPDATE,
                                 "{'status':0,'error_message':'Грешка: артикулът не може да бъде записан сега'}");
    CHECK_EQ_U64(test, parsed.done.answer, ICASH_ANSWER_CHANGE_REFUSED);
    CHECK_EQ_U64(test, strlen("Грешка: артикулът не може да бъде з"), 63);
    CHECK(test, bench_refusal_is(BENCH_CALL, "Грешка: артикулът не може да бъде з"));
}

static void t_a_done_push_issues_change_done(ctest_t *test) {
    bench_parsed parsed = answer(ICASH_OP_ADD, "{'status':1,'data':{'SaleItemID':977,'SaleItemInventoryID':'CLUB-3'}}");
    icash_done expected = done_with(ICASH_ANSWER_CHANGE_DONE);
    expected.pos_id = 977;
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK(test, done_is(&parsed, &expected));
    CHECK_EQ_U64(test, bench_records(), 1);
    parsed = answer(ICASH_OP_ADD, "{'status':1,'data':{'SaleItemID':'977'}}");
    CHECK(test, done_is(&parsed, &expected));
    parsed = answer(ICASH_OP_UPDATE, "{'status':1,'data':'OK'}");
    expected.pos_id = 0;
    CHECK(test, done_is(&parsed, &expected));
    CHECK_EQ_U64(test, bench_records(), 1);
}

static void t_an_add_without_a_new_id_or_a_refused_command_is_malformed(ctest_t *test) {
    const uint8_t bad = OUTCALL_OUTCOME_BAD_ANSWER, malformed = ICASH_ANSWER_MALFORMED;
    CHECK(test, judged(ICASH_OP_ADD, "{'status':1,'data':'OK'}", bad, malformed));
    CHECK(test, judged(ICASH_OP_ADD, "{'status':1,'data':{'SaleItemID':0}}", bad, malformed));
    CHECK(test, judged(ICASH_OP_ADD, "{'status':1,'data':{'SaleItemID':5,'SaleItemID':6}}", bad, malformed));
}

static void t_an_answer_for_another_operation_is_not_claimed(ctest_t *test) {
    icash_arg arg = menu_bench_arg();
    uint64_t go_seq;
    outcall_answered answered;
    CHECK(test, menu_bench_reset());
    go_seq = menu_bench_go(ICASH_OP_OPEN, &arg);
    answered = menu_bench_answered(go_seq);
    CHECK(test, go_seq != 0);
    CHECK_EQ_U64(test, bench_answer_inline(&answered, "{'status':1,'data':{'Data':[]}}"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_records(), 0);
    answered = menu_bench_answered(go_seq + 100u);
    CHECK_EQ_U64(test, bench_answer_inline(&answered, "{'status':1}"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_records(), 0);
}

CTEST_SUITE("icash_parse_menu_answer",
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
            {"an_answer_for_another_operation_is_not_claimed", t_an_answer_for_another_operation_is_not_claimed})
