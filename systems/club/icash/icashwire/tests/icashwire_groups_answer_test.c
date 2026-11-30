#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashwire/tests/icashfx.h"

enum { DRINKS = 9, COFFEE = 12, CHANGE = 4, REV = 2, NEW_ID = 31 };

static icash_session_t g_session;

static const char made_new[] = "the POS made a new category instead of changing this one";

static icash_arg_t write_arg(uint32_t group) {
    icash_arg_t arg = icashfx_arg();
    arg.id = CHANGE;
    arg.rev = REV;
    arg.group = group;
    return arg;
}

static icashfx_parsed_t add_answer(const char *json) {
    icash_arg_t arg = write_arg(0);
    icashfx_session_open(&g_session);
    return icashfx_parse(&g_session, ICASH_OP_GROUP_ADD, &arg, json);
}

static icashfx_parsed_t update_answer(const char *json) {
    icash_arg_t arg = write_arg(DRINKS);
    icashfx_session_open(&g_session);
    return icashfx_parse(&g_session, ICASH_OP_GROUP_UPDATE, &arg, json);
}

static icash_done_t done_with(uint8_t answer, uint32_t pos_id) {
    icash_done_t done;
    memset(&done, 0, sizeof done);
    done.answer = answer;
    done.pos_id = pos_id;
    return done;
}

static bool judged(const icashfx_parsed_t *parsed, club_net_outcome_t outcome, uint8_t answer, uint32_t pos_id) {
    icash_done_t expected = done_with(answer, pos_id);
    return parsed->outcome == outcome && memcmp(&parsed->done, &expected, sizeof expected) == 0;
}

static bool malformed(const icashfx_parsed_t *parsed) {
    return judged(parsed, CLUB_NET_BAD_ANSWER, ICASH_ANSWER_MALFORMED, 0) && parsed->commands == 0;
}

static bool done_issued(uint32_t group) {
    pos_category_done_t done = {CHANGE, REV, group, 0};
    return icashfx_count() == 1 && icashfx_command_is(0, POS_CATEGORY_DONE, &done, sizeof done);
}

static bool refusal_issued(const char *reason) {
    pos_failure_t failure;
    memset(&failure, 0, sizeof failure);
    failure.change = CHANGE;
    failure.rev = REV;
    memcpy(failure.reason, reason, strlen(reason));
    return icashfx_count() == 1 && icashfx_command_is(0, POS_CATEGORY_REFUSED, &failure, sizeof failure);
}

static void t_an_add_answered_created_is_done_with_the_new_id(ctest_t *t) {
    icashfx_parsed_t parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':31,'mode':'created'}}");
    CHECK(t, judged(&parsed, CLUB_NET_OK, ICASH_ANSWER_CHANGE_DONE, NEW_ID));
    CHECK(t, done_issued(NEW_ID));
    parsed = add_answer("{'data':{'mode':'created','SaleItemGroupID':'31'},'nonce':'1764964800','status':'1'}");
    CHECK(t, judged(&parsed, CLUB_NET_OK, ICASH_ANSWER_CHANGE_DONE, NEW_ID));
    CHECK(t, done_issued(NEW_ID));
}

static void t_an_add_answer_without_a_usable_id_is_malformed(ctest_t *t) {
    icashfx_parsed_t parsed = add_answer("{'status':1,'data':{'mode':'created'}}");
    CHECK(t, malformed(&parsed));
    parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':0,'mode':'created'}}");
    CHECK(t, malformed(&parsed));
    parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':2147483648,'mode':'created'}}");
    CHECK(t, malformed(&parsed));
    parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':'3x','mode':'created'}}");
    CHECK(t, malformed(&parsed));
    parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':31,'SaleItemGroupID':32,'mode':'created'}}");
    CHECK(t, malformed(&parsed));
    parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':2147483647,'mode':'created'}}");
    CHECK(t, judged(&parsed, CLUB_NET_OK, ICASH_ANSWER_CHANGE_DONE, 2147483647u));
}

static void t_an_add_answer_whose_mode_is_not_created_is_malformed(ctest_t *t) {
    icashfx_parsed_t parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':31}}");
    CHECK(t, malformed(&parsed));
    parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':31,'mode':'updated'}}");
    CHECK(t, malformed(&parsed));
    parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':31,'mode':'Created'}}");
    CHECK(t, malformed(&parsed));
    parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':31,'mode':1}}");
    CHECK(t, malformed(&parsed));
    parsed = add_answer("{'status':1,'data':{'SaleItemGroupID':31,'mode':'created','mode':'created'}}");
    CHECK(t, malformed(&parsed));
}

static void t_an_add_refused_by_the_pos_carries_its_text(ctest_t *t) {
    icashfx_parsed_t parsed = add_answer("{'status':0,'error_message':'Името вече съществува\\n'}");
    CHECK(t, judged(&parsed, CLUB_NET_REFUSED, ICASH_ANSWER_CHANGE_REFUSED, 0));
    CHECK(t, refusal_issued("Името вече съществува "));
    parsed = add_answer("{'status':0}");
    CHECK(t, judged(&parsed, CLUB_NET_REFUSED, ICASH_ANSWER_CHANGE_REFUSED, 0));
    CHECK(t, refusal_issued(""));
}

static void t_a_lost_session_or_denied_access_on_a_group_write_refuses_nothing(ctest_t *t) {
    icashfx_parsed_t parsed = add_answer("{'status':0,'error_message':'Session expired'}");
    CHECK(t, judged(&parsed, CLUB_NET_REFUSED, ICASH_ANSWER_SESSION_LOST, 0));
    CHECK_EQ_U64(t, parsed.commands, 0);
    CHECK_EQ_U64(t, g_session.state, ICASH_SESSION_NONE);
    parsed = update_answer("{'status':0,'error_message':'Access denied!'}");
    CHECK(t, judged(&parsed, CLUB_NET_UNAUTHORIZED, ICASH_ANSWER_ACCESS_DENIED, 0));
    CHECK_EQ_U64(t, parsed.commands, 0);
}

static void t_an_update_answered_updated_for_its_id_is_done(ctest_t *t) {
    icashfx_parsed_t parsed = update_answer("{'status':1,'data':{'SaleItemGroupID':9,'mode':'updated'}}");
    CHECK(t, judged(&parsed, CLUB_NET_OK, ICASH_ANSWER_CHANGE_DONE, 0));
    CHECK(t, done_issued(0));
    parsed = update_answer("{'status':'1','data':{'mode':'updated','SaleItemGroupID':'9'}}");
    CHECK(t, judged(&parsed, CLUB_NET_OK, ICASH_ANSWER_CHANGE_DONE, 0));
    CHECK(t, done_issued(0));
}

static void t_an_update_answered_created_is_refused_with_the_fixed_reason(ctest_t *t) {
    icashfx_parsed_t parsed = update_answer("{'status':1,'data':{'SaleItemGroupID':32,'mode':'created'}}");
    CHECK(t, judged(&parsed, CLUB_NET_REFUSED, ICASH_ANSWER_CHANGE_REFUSED, 0));
    CHECK(t, refusal_issued(made_new));
    parsed = update_answer("{'status':1,'data':{'SaleItemGroupID':9,'mode':'created'}}");
    CHECK(t, refusal_issued(made_new));
    parsed = update_answer("{'status':1,'data':{'mode':'created'}}");
    CHECK(t, judged(&parsed, CLUB_NET_REFUSED, ICASH_ANSWER_CHANGE_REFUSED, 0));
    CHECK(t, refusal_issued(made_new));
}

static void t_an_update_answer_for_another_id_or_without_mode_is_malformed(ctest_t *t) {
    icash_arg_t arg = write_arg(0);
    icashfx_parsed_t parsed = update_answer("{'status':1,'data':{'SaleItemGroupID':12,'mode':'updated'}}");
    CHECK(t, malformed(&parsed));
    parsed = update_answer("{'status':1,'data':{'mode':'updated'}}");
    CHECK(t, malformed(&parsed));
    parsed = update_answer("{'status':1,'data':{'SaleItemGroupID':9}}");
    CHECK(t, malformed(&parsed));
    parsed = update_answer("{'status':1,'data':{'SaleItemGroupID':9,'mode':'edited'}}");
    CHECK(t, malformed(&parsed));
    parsed = update_answer("{'status':1,'data':[]}");
    CHECK(t, malformed(&parsed));
    icashfx_session_open(&g_session);
    parsed = icashfx_parse(&g_session, ICASH_OP_GROUP_UPDATE, &arg, "{'status':1,'data':{'SaleItemGroupID':9,'mode':'updated'}}");
    CHECK(t, malformed(&parsed));
}

static void t_an_update_refused_by_the_pos_carries_its_text(ctest_t *t) {
    icashfx_parsed_t parsed = update_answer("{'status':0,'error_message':'Wrong value for SaleItemGroupName'}");
    CHECK(t, judged(&parsed, CLUB_NET_REFUSED, ICASH_ANSWER_CHANGE_REFUSED, 0));
    CHECK(t, refusal_issued("Wrong value for SaleItemGroupName"));
}

static void t_http_errors_on_a_group_write_issue_nothing(ctest_t *t) {
    icash_arg_t arg = write_arg(DRINKS);
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    parsed = icashfx_parse_body(&g_session, ICASH_OP_GROUP_UPDATE, &arg, 429, icashfx_json(""));
    CHECK(t, judged(&parsed, CLUB_NET_LIMITED, ICASH_ANSWER_HTTP_ERROR, 0));
    parsed = icashfx_parse_body(&g_session, ICASH_OP_GROUP_ADD, &arg, 404, icashfx_json(""));
    CHECK(t, judged(&parsed, CLUB_NET_BAD_ANSWER, ICASH_ANSWER_HTTP_ERROR, 0));
    CHECK_EQ_U64(t, parsed.commands, 0);
}

static icashfx_parsed_t parse_add_of(uint32_t change, const char *json) {
    icash_arg_t arg = icashfx_arg();
    arg.id = change;
    arg.rev = 1;
    icashfx_session_open(&g_session);
    return icashfx_parse(&g_session, ICASH_OP_GROUP_ADD, &arg, json);
}

static void t_an_add_given_an_id_another_category_holds_is_not_done(ctest_t *t) {
    static const char taken[] = "the POS gave it a number another category has";
    pos_failure_t failure, expected;
    pos_category_push_t push;
    uint32_t change;
    icashfx_catalog_open();
    icashfx_list_category(DRINKS, "Напитки", 0, 3, 0);
    icashfx_list_category(COFFEE, "Кафе", 0, 4, 0);
    change = icashfx_category_add("Шотове", 0, POS_CATEGORY_FIELD_NAME);
    CHECK(t, change != 0);
    CHECK_EQ_U64(t, parse_add_of(change, "{'status':1,'data':{'SaleItemGroupID':12,'mode':'created'}}").commands, 1);
    CHECK_EQ_U64(t, icashfx_feed(icashfx_command(0)), 1);
    memset(&expected, 0, sizeof expected);
    expected.change = change;
    expected.rev = 1;
    memcpy(expected.reason, taken, sizeof taken - 1u);
    CHECK(t, ev_get(icashfx_fact(0), pos_type(POS_CATEGORY_FAILED), &failure, sizeof failure));
    CHECK(t, memcmp(&failure, &expected, sizeof expected) == 0);
    CHECK(t, pos_category_push(icashfx_pos(), change, &push));
    CHECK_EQ_U64(t, push.state, POS_STATE_FAILED);
    CHECK_EQ_U64(t, pos_category_of_key(icashfx_pos(), 1), POS_GROUP_LOCAL + 1u);
}

static void t_an_add_given_a_free_id_puts_the_category_on_the_pos(ctest_t *t) {
    pos_category_applied_t applied;
    pos_category_applied_t expected = {1, 1, POS_GROUP_LOCAL + 1u, NEW_ID, POS_APPLIED_DONE, {0}};
    uint32_t change;
    icashfx_catalog_open();
    icashfx_list_category(DRINKS, "Напитки", 0, 3, 0);
    change = icashfx_category_add("Шотове", 0, POS_CATEGORY_FIELD_NAME);
    CHECK_EQ_U64(t, parse_add_of(change, "{'status':1,'data':{'SaleItemGroupID':31,'mode':'created'}}").commands, 1);
    CHECK_EQ_U64(t, icashfx_feed(icashfx_command(0)), 1);
    CHECK(t, ev_get(icashfx_fact(0), pos_type(POS_CATEGORY_APPLIED), &applied, sizeof applied));
    CHECK(t, memcmp(&applied, &expected, sizeof expected) == 0);
    CHECK_EQ_U64(t, pos_category_of_key(icashfx_pos(), 1), NEW_ID);
    CHECK(t, core_str_eq(pos_group_name(icashfx_pos(), NEW_ID), core_str_from_cstr("Шотове")));
}

CTEST_SUITE("icashwire_groups_answer",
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
            {"http_errors_on_a_group_write_issue_nothing", t_http_errors_on_a_group_write_issue_nothing},
            {"an_add_given_an_id_another_category_holds_is_not_done",
             t_an_add_given_an_id_another_category_holds_is_not_done},
            {"an_add_given_a_free_id_puts_the_category_on_the_pos", t_an_add_given_a_free_id_puts_the_category_on_the_pos})
