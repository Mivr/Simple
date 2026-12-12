#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_receipts/tests/icash_parse_receipts_bench.h"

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
    icash_arg arg = receipts_bench_arg();
    arg.item_id = 7;
    return receipts_bench_parse(operation, &arg, json);
}

static bench_parsed http(uint16_t operation, uint16_t status, const char *json) {
    icash_arg arg = receipts_bench_arg();
    return receipts_bench_parse_body(operation, &arg, status, json);
}

static bool judged(uint16_t operation, const char *json, uint8_t outcome, uint8_t answer_code) {
    bench_parsed parsed = answer(operation, json);
    icash_done expected = done_with(answer_code);
    return parsed.ended && parsed.outcome == outcome && done_is(&parsed, &expected) && parsed.commands == 0 &&
           receipts_bench_count() == 0;
}

static void t_a_429_without_a_body_is_limited_and_keeps_the_session(ctest_t *test) {
    bench_parsed parsed = http(ICASH_OP_RECEIPT, 429, "");
    icash_done expected = done_with(ICASH_ANSWER_HTTP_ERROR);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK(test, done_is(&parsed, &expected));
    CHECK_EQ_U64(test, parsed.commands, 0);
    CHECK_EQ_U64(test, parsed.http_status, 429);
    CHECK_EQ_U64(test, http(ICASH_OP_COMPLETED, 429, "").outcome, OUTCALL_OUTCOME_LIMITED);
}

static void t_other_http_statuses_are_judged_before_the_body(ctest_t *test) {
    CHECK_EQ_U64(test, http(ICASH_OP_OPEN, 401, "{'status':1}").outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, http(ICASH_OP_OPEN, 403, "{'status':1}").outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, http(ICASH_OP_DELETED, 500, "{'status':1}").outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, http(ICASH_OP_RECEIPT, 204, "").done.answer, ICASH_ANSWER_HTTP_ERROR);
    CHECK_EQ_U64(test, http(ICASH_OP_OPEN, 200, "{'status':1,'data':{'Data':[]}}").done.answer, ICASH_ANSWER_DATA);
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
        CHECK(test, judged(ICASH_OP_OPEN, not_one_object[index], bad, malformed));
    }
    CHECK(test, judged(ICASH_OP_RECEIPT, "{'status':1} x", bad, malformed));
    CHECK(test, judged(ICASH_OP_RECEIPT, "{'status':1,'data':{'TotalRecords':1,'TotalRecords':2}}", bad, malformed));
}

static void t_status_as_a_string_and_keys_in_any_order(ctest_t *test) {
    bench_parsed parsed = answer(ICASH_OP_OPEN, "{'data':{'TotalRecords':'0','Data':[]},'nonce':'17','status':'1'}");
    icash_listed end = receipts_bench_listed((bench_chunk){ICASH_LISTING_OPEN, 0, ICASH_LISTED_END}, 0, 0);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.done.answer, ICASH_ANSWER_DATA);
    CHECK_EQ_U64(test, parsed.done.flags, ICASH_DONE_END);
    CHECK_EQ_U64(test, parsed.commands, 1);
    CHECK(test, receipts_bench_command_is(0, ICASH_LISTED, &end, sizeof end));
}

static void t_a_broken_document_after_valid_rows_issues_nothing(ctest_t *test) {
    const uint8_t bad = OUTCALL_OUTCOME_BAD_ANSWER, malformed = ICASH_ANSWER_MALFORMED;
    CHECK(test, judged(ICASH_OP_DELETED,
                       "{'status':1,'data':{'Data':[{'OperationID':8,'OperationStatus':'DELETED','OperationType':'Sell',"
                       "'OperationCreateDate':'2025-12-05 21:00:00'},{'OperationID':9,'OperationStatus':'DELETED',",
                       bad, malformed));
    CHECK(test, judged(ICASH_OP_DELETED,
                       "{'status':1,'data':{'Data':[{'OperationID':8,'OperationStatus':'DELETED','OperationType':'Sell',"
                       "'OperationCreateDate':'2025-12-05 21:00:00'}]}},",
                       bad, malformed));
}

static void t_a_lost_session_is_refused_and_forgotten(ctest_t *test) {
    const uint8_t refused = OUTCALL_OUTCOME_REFUSED;
    CHECK(test, judged(ICASH_OP_RECEIPT, "{'status':0,'error_message':'Session expired'}", refused,
                       ICASH_ANSWER_SESSION_LOST));
    CHECK(test, judged(ICASH_OP_COMPLETED, "{'status':'0','error_message':'Missing value for ses'}", refused,
                       ICASH_ANSWER_SESSION_LOST));
    CHECK(test, judged(ICASH_OP_OPEN, "{'status':0,'error_message':'Session expired!'}", refused, ICASH_ANSWER_API_ERROR));
}

static void t_access_denied_keeps_the_session_and_refuses_no_change(ctest_t *test) {
    const uint8_t unauthorized = OUTCALL_OUTCOME_UNAUTHORIZED;
    CHECK(test, judged(ICASH_OP_COMPLETED, "{'status':0,'error_message':'Access denied!'}", unauthorized,
                       ICASH_ANSWER_ACCESS_DENIED));
    CHECK(test, judged(ICASH_OP_RECEIPT, "{'status':0,'error_message':'Access denied for this key'}", unauthorized,
                       ICASH_ANSWER_ACCESS_DENIED));
    CHECK(test, judged(ICASH_OP_DELETED, "{'error_message':'Authentication Error','status':0}", unauthorized,
                       ICASH_ANSWER_ACCESS_DENIED));
}

static void t_a_bad_signature_is_unauthorized(ctest_t *test) {
    CHECK(test, judged(ICASH_OP_OPEN, "{'status':0,'error_message':'Bad signature or nonce'}",
                       OUTCALL_OUTCOME_UNAUTHORIZED, ICASH_ANSWER_BAD_SIGNATURE));
}

static void t_sort_refused_only_for_items(ctest_t *test) {
    const uint8_t refused = OUTCALL_OUTCOME_REFUSED;
    CHECK(test, judged(ICASH_OP_OPEN, "{'status':0,'error_message':'sort must be in list: OperationID'}", refused,
                       ICASH_ANSWER_API_ERROR));
    CHECK(test, judged(ICASH_OP_DELETED, "{'status':0,'error_message':'Wrong value for OperationID'}", refused,
                       ICASH_ANSWER_API_ERROR));
    CHECK(test, judged(ICASH_OP_COMPLETED, "{'status':0}", refused, ICASH_ANSWER_API_ERROR));
}

CTEST_SUITE("icash_parse_receipts_answer",
            {"a_429_without_a_body_is_limited_and_keeps_the_session",
             t_a_429_without_a_body_is_limited_and_keeps_the_session},
            {"other_http_statuses_are_judged_before_the_body", t_other_http_statuses_are_judged_before_the_body},
            {"what_is_not_one_object_with_a_status_is_malformed", t_what_is_not_one_object_with_a_status_is_malformed},
            {"status_as_a_string_and_keys_in_any_order", t_status_as_a_string_and_keys_in_any_order},
            {"a_broken_document_after_valid_rows_issues_nothing", t_a_broken_document_after_valid_rows_issues_nothing},
            {"a_lost_session_is_refused_and_forgotten", t_a_lost_session_is_refused_and_forgotten},
            {"access_denied_keeps_the_session_and_refuses_no_change",
             t_access_denied_keeps_the_session_and_refuses_no_change},
            {"a_bad_signature_is_unauthorized", t_a_bad_signature_is_unauthorized},
            {"sort_refused_only_for_items", t_sort_refused_only_for_items})
