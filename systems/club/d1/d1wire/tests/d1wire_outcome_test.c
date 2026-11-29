#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1wire/tests/d1fx.h"

enum { HTTP_OK = 200, STATUSES = 8, PULL_OPS = 6, BROKEN = 9, BRANDS = 2 };

static const char resv_a_json[] = "\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\"";

static bool zero(const uint8_t *done) {
    for (size_t pos = 0; pos < CLUB_NET_DONE_ARG_BYTES; pos++) {
        if (done[pos] != 0) return false;
    }
    return true;
}

static bool ready(void) {
    d1fx_reset();
    if (!d1fx_prepare()) return false;
    d1fx_forget_commands();
    return true;
}

static club_net_outcome_t parse_op(uint16_t operation, uint16_t status, core_str_t body, uint8_t done[48]) {
    uint8_t arg[CLUB_NET_ARG_BYTES];
    club_net_wanted_t wanted;
    memset(arg, 0, sizeof arg);
    if (operation == D1_OP_CHECK || operation == D1_OP_PUSH) arg[offsetof(d1_arg_change_t, kind)] = RESV_CANCEL;
    wanted = d1fx_wanted(operation, arg, sizeof arg);
    memset(done, 0xAA, CLUB_NET_DONE_ARG_BYTES);
    return d1fx_parse(&wanted, status, body, done);
}

static void t_other_statuses_map_to_outcomes_without_reading_the_body(ctest_t *t) {
    const uint16_t ops[PULL_OPS] = {D1_OP_RESV_CHANGED, D1_OP_RESV_ALL, D1_OP_RESV_MISSING,
                                    D1_OP_EVENTS,       D1_OP_SERIES,   D1_OP_CHECK};
    const uint16_t statuses[STATUSES] = {401, 403, 429, 404, 400, 500, 503, 302};
    const club_net_outcome_t want[STATUSES] = {CLUB_NET_UNAUTHORIZED, CLUB_NET_UNAUTHORIZED, CLUB_NET_LIMITED,
                                               CLUB_NET_REFUSED,      CLUB_NET_REFUSED,      CLUB_NET_UNREACHABLE,
                                               CLUB_NET_UNREACHABLE,  CLUB_NET_REFUSED};
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    CHECK(t, ready());
    for (size_t operation = 0; operation < PULL_OPS; operation++) {
        for (size_t pos = 0; pos < STATUSES; pos++) {
            CHECK_EQ_I64(t, parse_op(ops[operation], statuses[pos], d1fx_answer(NULL, 0), done), want[pos]);
            CHECK(t, zero(done));
        }
    }
    CHECK_EQ_U64(t, d1fx_n_commands(), 0);
}

static void t_a_complete_successful_answer_is_ok(ctest_t *t) {
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    d1fx_row_t row = d1fx_resv_row(resv_a_json);
    CHECK(t, ready());
    CHECK_EQ_I64(t, parse_op(D1_OP_RESV_ALL, HTTP_OK, d1fx_answer(&row, 1), done), CLUB_NET_OK);
    CHECK_EQ_U64(t, done[0], D1_DONE_ROWS);
    CHECK_EQ_I64(t, parse_op(D1_OP_SERIES, HTTP_OK, d1fx_str("{\"success\":true,\"result\":[{\"results\":[]}]}"),
                             done),
                 CLUB_NET_OK);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_a_broken_or_unsuccessful_answer_is_a_bad_answer_with_zero_done(ctest_t *t) {
    const char *bodies[BROKEN] = {"{\"result\":[{\"results\":[],\"success\":true}],\"success\":false}",
                                  "{\"result\":[{\"results\":[],\"success\":false}],\"success\":true}",
                                  "{\"result\":[],\"success\":true}",
                                  "{\"result\":{},\"success\":true}",
                                  "[{\"result\":[{\"results\":[]}],\"success\":true}]",
                                  "{\"result\":[{\"results\":[]}],\"success\":true",
                                  "{\"result\":[{\"results\":[]}],\"success\":true}x",
                                  "{\"result\":[{\"results\":[{\"name\":\"\xc3\x28\"}]}],\"success\":true}",
                                  "{\"result\":[{\"results\":[{\"a\":[[[[[1]]]]]}]}],\"success\":true}"};
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    CHECK(t, ready());
    for (size_t pos = 0; pos < BROKEN; pos++) {
        CHECK_EQ_I64(t, parse_op(D1_OP_SERIES, HTTP_OK, d1fx_str(bodies[pos]), done), CLUB_NET_BAD_ANSWER);
        CHECK(t, zero(done));
    }
    CHECK_EQ_I64(t, parse_op(D1_OP_SERIES, HTTP_OK, d1fx_str(""), done), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_U64(t, d1fx_n_commands(), 0);
}

static void t_unknown_keys_and_later_results_are_skipped_at_any_depth(ctest_t *t) {
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    d1_done_page_t page;
    const char *body = "{\"x\":{\"results\":[{\"id\":1}]},\"result\":[{\"meta\":{\"a\":[1,{\"b\":2}],\"changes\":3},"
                       "\"results\":[{\"id\":\"33333333-0000-4000-8000-000000000001\",\"name\":\"A\",\"z\":{\"k\":[]}},"
                       "7],\"success\":true},{\"results\":[{\"id\":\"33333333-0000-4000-8000-000000000002\","
                       "\"name\":\"B\"}]}],\"errors\":[{\"code\":1,\"message\":\"m\"}],\"success\":true}";
    CHECK(t, ready());
    CHECK_EQ_I64(t, parse_op(D1_OP_SERIES, HTTP_OK, d1fx_str(body), done), CLUB_NET_OK);
    memcpy(&page, done, sizeof page);
    CHECK_EQ_U64(t, page.rows, 2);
    CHECK_EQ_U64(t, page.skipped, 1);
    CHECK_EQ_U64(t, d1fx_cal()->n_series, 1);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_a_wrong_adapter_operation_or_reserved_byte_is_a_bad_answer(ctest_t *t) {
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    club_net_wanted_t wanted;
    uint8_t arg[CLUB_NET_ARG_BYTES];
    CHECK(t, ready());
    memset(arg, 0, sizeof arg);
    wanted = d1fx_wanted(D1_OP_EVENTS, arg, sizeof arg);
    wanted.adapter = CLUB_ADAPTER_ACCESS;
    CHECK_EQ_I64(t, d1fx_parse(&wanted, HTTP_OK, d1fx_answer(NULL, 0), done), CLUB_NET_BAD_ANSWER);
    wanted = d1fx_wanted(9, arg, sizeof arg);
    CHECK_EQ_I64(t, d1fx_parse(&wanted, HTTP_OK, d1fx_answer(NULL, 0), done), CLUB_NET_BAD_ANSWER);
    arg[offsetof(d1_arg_page_t, reserved) + 3] = 1;
    wanted = d1fx_wanted(D1_OP_EVENTS, arg, sizeof arg);
    CHECK_EQ_I64(t, d1fx_parse(&wanted, HTTP_OK, d1fx_answer(NULL, 0), done), CLUB_NET_BAD_ANSWER);
    memset(arg, 0, sizeof arg);
    wanted = d1fx_wanted(D1_OP_PUSH, arg, sizeof arg);
    CHECK_EQ_I64(t, d1fx_parse(&wanted, HTTP_OK, d1fx_answer(NULL, 0), done), CLUB_NET_BAD_ANSWER);
    CHECK(t, zero(done));
    CHECK_EQ_U64(t, d1fx_n_commands(), 0);
}

static void t_null_arguments_or_a_small_arena_give_a_bad_answer(ctest_t *t) {
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    uint8_t arg[CLUB_NET_ARG_BYTES];
    club_net_wanted_t wanted;
    core_arena_t arena = {NULL, 0, 0};
    club_commands_t commands = d1fx_commands(), silent = {NULL, NULL};
    core_str_t body;
    CHECK(t, ready());
    memset(arg, 0, sizeof arg);
    wanted = d1fx_wanted(D1_OP_EVENTS, arg, sizeof arg);
    body = d1fx_answer(NULL, 0);
    CHECK_EQ_I64(t, d1wire_parse(NULL, &wanted, HTTP_OK, body, &arena, &commands, done), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_I64(t, d1wire_parse(d1fx_session(), NULL, HTTP_OK, body, &arena, &commands, done), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_I64(t, d1wire_parse(d1fx_session(), &wanted, HTTP_OK, body, NULL, &commands, done), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_I64(t, d1wire_parse(d1fx_session(), &wanted, HTTP_OK, body, &arena, NULL, done), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_I64(t, d1wire_parse(d1fx_session(), &wanted, HTTP_OK, body, &arena, &silent, done), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_I64(t, d1wire_parse(d1fx_session(), &wanted, HTTP_OK, body, &arena, &commands, NULL), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_I64(t, d1fx_parse_in(&wanted, HTTP_OK, body, D1_PARSE_ARENA_BYTES - 1, done), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_I64(t, d1fx_parse(&wanted, HTTP_OK, (core_str_t){NULL, 4}, done), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_U64(t, d1fx_n_commands(), 0);
    CHECK_EQ_I64(t, d1fx_parse_in(&wanted, HTTP_OK, body, D1_PARSE_ARENA_BYTES, done), CLUB_NET_OK);
    CHECK_EQ_U64(t, d1fx_n_commands(), BRANDS);
}

static void t_a_refused_command_stops_the_parse_at_once(ctest_t *t) {
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    d1fx_row_t rows[1];
    CHECK(t, ready());
    rows[0] = d1fx_resv_row(resv_a_json);
    d1fx_fail_at(2);
    CHECK_EQ_I64(t, parse_op(D1_OP_RESV_ALL, HTTP_OK, d1fx_answer(rows, 1), done), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_U64(t, d1fx_n_commands(), 2);
    CHECK(t, zero(done));
    CHECK(t, ready());
    d1fx_fail_at(0);
    CHECK_EQ_I64(t, parse_op(D1_OP_EVENTS, HTTP_OK, d1fx_answer(NULL, 0), done), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_U64(t, d1fx_n_commands(), 0);
}

CTEST_SUITE("d1wire_outcome",
            {"other_statuses_map_to_outcomes_without_reading_the_body",
             t_other_statuses_map_to_outcomes_without_reading_the_body},
            {"a_complete_successful_answer_is_ok", t_a_complete_successful_answer_is_ok},
            {"a_broken_or_unsuccessful_answer_is_a_bad_answer_with_zero_done",
             t_a_broken_or_unsuccessful_answer_is_a_bad_answer_with_zero_done},
            {"unknown_keys_and_later_results_are_skipped_at_any_depth",
             t_unknown_keys_and_later_results_are_skipped_at_any_depth},
            {"a_wrong_adapter_operation_or_reserved_byte_is_a_bad_answer",
             t_a_wrong_adapter_operation_or_reserved_byte_is_a_bad_answer},
            {"null_arguments_or_a_small_arena_give_a_bad_answer",
             t_null_arguments_or_a_small_arena_give_a_bad_answer},
            {"a_refused_command_stops_the_parse_at_once", t_a_refused_command_stops_the_parse_at_once})
