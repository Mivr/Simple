#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_menu/tests/icash_parse_menu_bench.h"

enum { DRINKS = 9, CHANGE = 4, REV = 2, NEW_ID = 31 };

static const char made_new[] = "the POS made a new category instead of changing this one";

static icash_arg write_arg(uint32_t group) {
    icash_arg arg = menu_bench_arg();
    arg.item_id = CHANGE;
    arg.rev = REV;
    arg.group = group;
    return arg;
}

static bench_parsed add_answer(const char *json) {
    icash_arg arg = write_arg(0);
    return menu_bench_parse(ICASH_OP_GROUP_ADD, &arg, json);
}

static bench_parsed update_answer(const char *json) {
    icash_arg arg = write_arg(DRINKS);
    return menu_bench_parse(ICASH_OP_GROUP_UPDATE, &arg, json);
}

static icash_done done_with(uint8_t answer, uint32_t pos_id) {
    icash_done done;
    memset(&done, 0, sizeof done);
    done.answer = answer;
    done.pos_id = pos_id;
    return done;
}

static bool judged(const bench_parsed *parsed, uint8_t outcome, uint8_t answer, uint32_t pos_id) {
    icash_done expected = done_with(answer, pos_id);
    return parsed->outcome == outcome && memcmp(&parsed->done, &expected, sizeof expected) == 0;
}

static bool malformed(const bench_parsed *parsed) {
    return judged(parsed, OUTCALL_OUTCOME_BAD_ANSWER, ICASH_ANSWER_MALFORMED, 0) && parsed->commands == 0;
}

static bool done_issued(void) {
    return menu_bench_count() == 0 && bench_find(ICASH_REFUSAL_TEXT, 0) == BENCH_NO_INDEX;
}

static bool refusal_issued(const char *reason) {
    return menu_bench_count() == 0 && bench_refusal_is(BENCH_CALL, reason);
}

static void t_an_add_answered_created_is_done_with_the_new_id(ctest_t *test) {
    bench_parsed parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':31,'mode':'created'}}");
    CHECK(test, judged(&parsed, OUTCALL_OUTCOME_OK, ICASH_ANSWER_CHANGE_DONE, NEW_ID));
    CHECK(test, done_issued());
    parsed = add_answer("{'data':{'mode':'created','SaleItemGroupID':'31'},'nonce':'1764964800','status':'1'}");
    CHECK(test, judged(&parsed, OUTCALL_OUTCOME_OK, ICASH_ANSWER_CHANGE_DONE, NEW_ID));
    CHECK(test, done_issued());
}

static void t_an_add_answer_without_a_usable_id_is_malformed(ctest_t *test) {
    bench_parsed parsed = add_answer("{'status':1,'data':{'mode':'created'}}");
    CHECK(test, malformed(&parsed));
    parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':0,'mode':'created'}}");
    CHECK(test, malformed(&parsed));
    parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':2147483648,'mode':'created'}}");
    CHECK(test, malformed(&parsed));
    parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':'3x','mode':'created'}}");
    CHECK(test, malformed(&parsed));
    parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':31,'SaleItemGroupID':32,'mode':'created'}}");
    CHECK(test, malformed(&parsed));
    parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':2147483647,'mode':'created'}}");
    CHECK(test, judged(&parsed, OUTCALL_OUTCOME_OK, ICASH_ANSWER_CHANGE_DONE, 2147483647u));
}

static void t_an_add_answer_whose_mode_is_not_created_is_malformed(ctest_t *test) {
    bench_parsed parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':31}}");
    CHECK(test, malformed(&parsed));
    parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':31,'mode':'updated'}}");
    CHECK(test, malformed(&parsed));
    parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':31,'mode':'Created'}}");
    CHECK(test, malformed(&parsed));
    parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':31,'mode':1}}");
    CHECK(test, malformed(&parsed));
    parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':31,'mode':'created','mode':'created'}}");
    CHECK(test, malformed(&parsed));
}

static void t_an_add_refused_by_the_pos_carries_its_text(ctest_t *test) {
    bench_parsed parsed = add_answer("{'status':0,'error_message':'Името вече съществува\\n'}");
    CHECK(test, judged(&parsed, OUTCALL_OUTCOME_REFUSED, ICASH_ANSWER_CHANGE_REFUSED, 0));
    CHECK(test, refusal_issued("Името вече съществува "));
    parsed = add_answer("{'status':0}");
    CHECK(test, judged(&parsed, OUTCALL_OUTCOME_REFUSED, ICASH_ANSWER_CHANGE_REFUSED, 0));
    CHECK(test, refusal_issued(""));
}

static void t_a_lost_session_or_denied_access_on_a_group_write_refuses_nothing(ctest_t *test) {
    bench_parsed parsed = add_answer("{'status':0,'error_message':'Session expired'}");
    CHECK(test, judged(&parsed, OUTCALL_OUTCOME_REFUSED, ICASH_ANSWER_SESSION_LOST, 0));
    CHECK_EQ_U64(test, parsed.commands, 0);
    parsed = update_answer("{'status':0,'error_message':'Access denied!'}");
    CHECK(test, judged(&parsed, OUTCALL_OUTCOME_UNAUTHORIZED, ICASH_ANSWER_ACCESS_DENIED, 0));
    CHECK_EQ_U64(test, parsed.commands, 0);
}

static void t_an_update_answered_updated_for_its_id_is_done(ctest_t *test) {
    bench_parsed parsed = update_answer("{'status':1,'data':{'SaleItemGroupID':9,'mode':'updated'}}");
    CHECK(test, judged(&parsed, OUTCALL_OUTCOME_OK, ICASH_ANSWER_CHANGE_DONE, 0));
    CHECK(test, done_issued());
    parsed = update_answer("{'status':'1','data':{'mode':'updated','SaleItemGroupID':'9'}}");
    CHECK(test, judged(&parsed, OUTCALL_OUTCOME_OK, ICASH_ANSWER_CHANGE_DONE, 0));
    CHECK(test, done_issued());
}

static void t_an_update_answered_created_is_refused_with_the_fixed_reason(ctest_t *test) {
    bench_parsed parsed = update_answer("{'status':1,'data':{'SaleItemGroupID':32,'mode':'created'}}");
    CHECK(test, judged(&parsed, OUTCALL_OUTCOME_REFUSED, ICASH_ANSWER_CHANGE_REFUSED, 0));
    CHECK(test, refusal_issued(made_new));
    parsed = update_answer("{'status':1,'data':{'SaleItemGroupID':9,'mode':'created'}}");
    CHECK(test, refusal_issued(made_new));
    parsed = update_answer("{'status':1,'data':{'mode':'created'}}");
    CHECK(test, judged(&parsed, OUTCALL_OUTCOME_REFUSED, ICASH_ANSWER_CHANGE_REFUSED, 0));
    CHECK(test, refusal_issued(made_new));
}

static void t_an_update_answer_for_another_id_or_without_mode_is_malformed(ctest_t *test) {
    icash_arg arg = write_arg(0);
    bench_parsed parsed = update_answer("{'status':1,'data':{'SaleItemGroupID':12,'mode':'updated'}}");
    CHECK(test, malformed(&parsed));
    parsed = update_answer("{'status':1,'data':{'mode':'updated'}}");
    CHECK(test, malformed(&parsed));
    parsed = update_answer("{'status':1,'data':{'SaleItemGroupID':9}}");
    CHECK(test, malformed(&parsed));
    parsed = update_answer("{'status':1,'data':{'SaleItemGroupID':9,'mode':'edited'}}");
    CHECK(test, malformed(&parsed));
    parsed = update_answer("{'status':1,'data':[]}");
    CHECK(test, malformed(&parsed));
    parsed = menu_bench_parse(ICASH_OP_GROUP_UPDATE, &arg, "{'status':1,'data':{'SaleItemGroupID':9,'mode':'updated'}}");
    CHECK(test, malformed(&parsed));
}

static void t_an_update_refused_by_the_pos_carries_its_text(ctest_t *test) {
    bench_parsed parsed = update_answer("{'status':0,'error_message':'Wrong value for SaleItemGroupName'}");
    CHECK(test, judged(&parsed, OUTCALL_OUTCOME_REFUSED, ICASH_ANSWER_CHANGE_REFUSED, 0));
    CHECK(test, refusal_issued("Wrong value for SaleItemGroupName"));
}

static void t_http_errors_on_a_group_write_issue_nothing(ctest_t *test) {
    icash_arg arg = write_arg(DRINKS);
    bench_parsed parsed;
    parsed = bench_parse_body(ICASH_OP_GROUP_UPDATE, &arg, 429, "");
    CHECK(test, judged(&parsed, OUTCALL_OUTCOME_LIMITED, ICASH_ANSWER_HTTP_ERROR, 0));
    parsed = bench_parse_body(ICASH_OP_GROUP_ADD, &arg, 404, "");
    CHECK(test, judged(&parsed, OUTCALL_OUTCOME_BAD_ANSWER, ICASH_ANSWER_HTTP_ERROR, 0));
    CHECK_EQ_U64(test, parsed.commands, 0);
}

CTEST_SUITE("icash_parse_menu_groups_answer",
            {"an_add_answered_created_is_done_with_the_new_id", t_an_add_answered_created_is_done_with_the_new_id},
            {"an_add_answer_without_a_usable_id_is_malformed", t_an_add_answer_without_a_usable_id_is_malformed},
            {"an_add_answer_whose_mode_is_not_created_is_malformed",
             t_an_add_answer_whose_mode_is_not_created_is_malformed},
            {"an_add_refused_by_the_pos_carries_its_text", t_an_add_refused_by_the_pos_carries_its_text},
            {"a_lost_session_or_denied_access_on_a_group_write_refuses_nothing",
             t_a_lost_session_or_denied_access_on_a_group_write_refuses_nothing},
            {"an_update_answered_updated_for_its_id_is_done", t_an_update_answered_updated_for_its_id_is_done},
            {"an_update_answered_created_is_refused_with_the_fixed_reason",
             t_an_update_answered_created_is_refused_with_the_fixed_reason},
            {"an_update_answer_for_another_id_or_without_mode_is_malformed",
             t_an_update_answer_for_another_id_or_without_mode_is_malformed},
            {"an_update_refused_by_the_pos_carries_its_text", t_an_update_refused_by_the_pos_carries_its_text},
            {"http_errors_on_a_group_write_issue_nothing", t_http_errors_on_a_group_write_issue_nothing})
