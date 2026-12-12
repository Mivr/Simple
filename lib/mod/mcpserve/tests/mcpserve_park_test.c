#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/tests/mcpserve_bench.h"
#include "lib/view/caller/caller.h"

static const char add_body[] = "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\","
                               "\"arguments\":{\"action\":\"add\",\"amount\":3}}}";
static const char ping_body[] = "{\"jsonrpc\":\"2.0\",\"id\":\"p-2\",\"method\":\"tools/call\",\"params\":{\"name\":\"kiosk\","
                                "\"arguments\":{\"action\":\"ping\"}}}";
static const char new_email[] = "Newcomer@Example.test";
static const char other_email[] = "other@example.test";
static char answer[BENCH_ANSWER_ROOM];

static void park(ctest_t *test, uint64_t conn, const char *email, const char *body) {
    bench_http http = mcpserve_bench_call(conn, email, body);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_PENDING), 1);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND), 0);
    CHECK(test, bench_call_of(conn) != NULL);
}

static void open_parked(ctest_t *test) {
    CHECK(test, mcpserve_bench_open());
    park(test, 51, new_email, add_body);
}

static void t_an_unknown_caller_is_parked_and_asked(ctest_t *test) {
    bench_record ask;
    caller_ask fixed;
    open_parked(test);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_REQUEST_2), 0);
    CHECK(test, bench_nth(BENCH_ASK, 0, &ask));
    memcpy(&fixed, ask.payload, sizeof fixed);
    CHECK_EQ_U64(test, fixed.conn, 51);
    CHECK_EQ_U64(test, fixed.email_bytes, sizeof new_email - 1u);
    CHECK_EQ_U64(test, fixed.reader, 0);
    CHECK(test, fixed.name_bytes > 0u);
    CHECK_EQ_MEM(test, ask.payload + sizeof fixed, fixed.email_bytes, new_email, sizeof new_email - 1u);
    CHECK_EQ_U64(test, bench_call_of(51)->pending.state, MCPSERVE_PARKED);
    CHECK_EQ_U64(test, bench_call_of(51)->pending.email_bytes, sizeof new_email - 1u);
}

static void t_the_book_remembers_the_seq_of_its_own_ask(ctest_t *test) {
    bench_record ask;
    bench_record pending;
    open_parked(test);
    CHECK(test, bench_nth(BENCH_ASK, 0, &ask));
    CHECK(test, bench_nth(BENCH_PENDING, 0, &pending));
    CHECK_EQ_U64(test, bench_call_of(51)->ask_seq, ask.head.seq);
    CHECK_EQ_U64(test, bench_call_of(51)->opened_seq, pending.head.seq);
    CHECK_EQ_U64(test, bench_call_of(51)->envelope_seq, 0);
}

static void t_a_second_call_on_one_email_asks_nothing(ctest_t *test) {
    open_parked(test);
    park(test, 52, "newcomer@example.test", ping_body);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_ASK), 0);
    CHECK_EQ_U64(test, bench_call_of(52)->ask_seq, 0);
    park(test, 53, other_email, ping_body);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_ASK), 1);
}

static void check_resumed_nth(ctest_t *test, uint32_t nth, uint64_t conn, uint32_t person, uint8_t outcome) {
    bench_record record;
    mcpserve_resumed resumed;
    CHECK(test, bench_nth(BENCH_RESUMED, nth, &record));
    memcpy(&resumed, record.payload, sizeof resumed);
    CHECK_EQ_U64(test, resumed.conn, conn);
    CHECK_EQ_U64(test, resumed.person, person);
    CHECK_EQ_U64(test, resumed.outcome, outcome);
}

static void check_envelope_nth(ctest_t *test, uint32_t nth, uint64_t conn, uint32_t person) {
    call_request request;
    core_str_t args = {NULL, 0};
    CHECK(test, bench_envelope(nth, &request, &args));
    CHECK_EQ_U64(test, request.ticket.conn, conn);
    CHECK_EQ_U64(test, request.ticket.person, person);
    CHECK_EQ_U64(test, request.ticket.caller, CALL_CALLER_PERSON);
}

static void t_known_sends_every_call_parked_on_its_email(ctest_t *test) {
    static const menu_oracle_mode admitted = {MENU_ORACLE_ADMIT, {0}, NULL};
    bench_http http = mcpserve_bench_call(51, new_email, add_body);
    call_request request;
    core_str_t args = {NULL, 0};
    core_str_t today = {NULL, 0};
    open_parked(test);
    park(test, 52, new_email, ping_body);
    park(test, 53, other_email, ping_body);
    CHECK_EQ_I64(test, bench_known(51, 7, "newcomer@example.TEST"), EVTEST_OK);
    CHECK(test, bench_envelope(0, &request, &args));
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_REQUEST_2), 1);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_REQUEST_1), 1);
    CHECK_EQ_U64(test, request.ticket.conn, 51);
    CHECK(test, bench_oracle(&http, &admitted, answer, sizeof answer) > 0u);
    today = menu_oracle_args();
    CHECK_EQ_MEM(test, args.ptr, args.len, today.ptr, today.len);
    check_envelope_nth(test, 1, 52, 7);
    check_resumed_nth(test, 0, 51, 7, MCPSERVE_RESUMED_SENT);
    check_resumed_nth(test, 1, 52, 7, MCPSERVE_RESUMED_SENT);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_RESUMED), 2);
    CHECK_EQ_U64(test, bench_call_of(51)->pending.state, MCPSERVE_SENT);
    CHECK_EQ_U64(test, bench_call_of(52)->pending.state, MCPSERVE_SENT);
    CHECK_EQ_U64(test, bench_call_of(52)->person, 7);
    CHECK_EQ_U64(test, bench_call_of(53)->pending.state, MCPSERVE_PARKED);
    CHECK_EQ_I64(test, mcpserve_bench_tick(0, bench_t0 + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_RESUMED), 0);
    CHECK_EQ_U64(test, bench_call_of(53)->pending.state, MCPSERVE_PARKED);
}

static void t_four_parked_on_one_email_resume_on_one_known_in_order(ctest_t *test) {
    open_parked(test);
    park(test, 52, new_email, ping_body);
    park(test, 53, new_email, add_body);
    park(test, 54, new_email, ping_body);
    CHECK_EQ_I64(test, bench_known(51, 7, new_email), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_RESUMED), MCPSERVE_CALLS_MAX);
    for (uint32_t nth = 0; nth < MCPSERVE_CALLS_MAX; nth++) {
        check_envelope_nth(test, nth, 51u + nth, 7);
        check_resumed_nth(test, nth, 51u + nth, 7, MCPSERVE_RESUMED_SENT);
        CHECK_EQ_U64(test, bench_call_of(51u + nth)->pending.state, MCPSERVE_SENT);
    }
    CHECK_EQ_I64(test, bench_known(51, 7, new_email), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
}

static void t_a_repeated_reply_is_not_answered_again(ctest_t *test) {
    open_parked(test);
    CHECK_EQ_I64(test, bench_known(51, 7, new_email), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_RESUMED), 1);
    CHECK_EQ_I64(test, bench_known(51, 7, new_email), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
    CHECK_EQ_I64(test, bench_caller_refused(51, CALLER_FULL, new_email), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
    CHECK_EQ_U64(test, bench_call_of(51)->pending.state, MCPSERVE_SENT);
}

static void t_a_reply_to_a_request_never_asked_is_not_answered(ctest_t *test) {
    open_parked(test);
    CHECK_EQ_I64(test, bench_known(60, 8, other_email), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
    CHECK_EQ_I64(test, bench_caller_refused(61, CALLER_BAD_EMAIL, other_email), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
    CHECK_EQ_U64(test, bench_call_of(51)->pending.state, MCPSERVE_PARKED);
}

static void check_refusal(ctest_t *test, uint64_t conn, const char *body, uint8_t reason) {
    menu_oracle_mode refused = {MENU_ORACLE_REFUSE, {0}, caller_refusal_text(reason)};
    bench_http http = mcpserve_bench_call(conn, new_email, body);
    CHECK(test, bench_same_answer(conn, &http, &refused));
}

static void t_a_refusal_answers_every_call_parked_on_the_email(ctest_t *test) {
    open_parked(test);
    park(test, 52, new_email, ping_body);
    park(test, 53, other_email, ping_body);
    CHECK_EQ_I64(test, bench_caller_refused(51, CALLER_FULL, new_email), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_RESUMED), 2);
    check_refusal(test, 51, add_body, CALLER_FULL);
    check_refusal(test, 52, ping_body, CALLER_FULL);
    CHECK(test, bench_call_of(51) == NULL);
    CHECK(test, bench_call_of(52) == NULL);
    CHECK_EQ_U64(test, bench_call_of(53)->pending.state, MCPSERVE_PARKED);
    CHECK_EQ_I64(test, bench_caller_refused(51, CALLER_FULL, new_email), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
}

static evtest_rc refused_stored(uint64_t conn, uint8_t reason, const char *email) {
    static unsigned char payload[sizeof(caller_refused) + CALLER_EMAIL_MAX];
    caller_refused refused = {conn, (uint16_t)strlen(email), reason, {0}};
    memcpy(payload, &refused, sizeof refused);
    memcpy(payload + sizeof refused, email, refused.email_bytes);
    mcpserve_bench_store(true);
    return bench_step_at(BENCH_CALLER_REFUSED, payload, sizeof refused + refused.email_bytes, bench_t0);
}

static void t_a_refusal_reason_not_known_answers_not_added(ctest_t *test) {
    open_parked(test);
    park(test, 52, other_email, ping_body);
    CHECK_EQ_I64(test, refused_stored(51, 0, new_email), EVTEST_OK);
    check_refusal(test, 51, add_body, CALLER_NOT_ADDED);
    CHECK_EQ_I64(test, refused_stored(52, 200, other_email), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_RESUMED), 1);
    CHECK_EQ_U64(test, bench_used(), 0);
}

static void t_a_wait_open_at_a_restart_is_settled(ctest_t *test) {
    open_parked(test);
    CHECK_EQ_I64(test, evtest_kit_start(mcpserve_bench_kit(), 2, bench_t0 + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_used(), 0);
    CHECK_EQ_U64(test, bench_calls()->starts, 2);
    CHECK_EQ_I64(test, bench_known(51, 7, new_email), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
    CHECK_EQ_I64(test, bench_caller_refused(51, CALLER_FULL, new_email), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
}

static void t_an_answer_after_the_wait_ended_changes_nothing(ctest_t *test) {
    open_parked(test);
    for (uint32_t tick = 1; tick <= MCPSERVE_WAIT_S; tick++) {
        CHECK_EQ_I64(test, mcpserve_bench_tick(0, bench_t0 + (int64_t)tick * BENCH_SECOND), EVTEST_OK);
        CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
    }
    CHECK_EQ_U64(test, bench_call_of(51)->left_s, 1);
    CHECK_EQ_I64(test, mcpserve_bench_tick(0, bench_t0 + 101 * (int64_t)BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_call_of(51)->left_s, 0);
    CHECK_EQ_I64(test, bench_send_last(51), EVTEST_OK);
    CHECK(test, bench_call_of(51) == NULL);
    CHECK_EQ_I64(test, bench_known(51, 7, new_email), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
    CHECK_EQ_I64(test, mcpserve_bench_tick(0, bench_t0 + 102 * (int64_t)BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
}

CTEST_SUITE("mcpserve_park", {"an_unknown_caller_is_parked_and_asked", t_an_unknown_caller_is_parked_and_asked},
            {"the_book_remembers_the_seq_of_its_own_ask", t_the_book_remembers_the_seq_of_its_own_ask},
            {"a_second_call_on_one_email_asks_nothing", t_a_second_call_on_one_email_asks_nothing},
            {"known_sends_every_call_parked_on_its_email", t_known_sends_every_call_parked_on_its_email},
            {"four_parked_on_one_email_resume_on_one_known_in_order", t_four_parked_on_one_email_resume_on_one_known_in_order},
            {"a_repeated_reply_is_not_answered_again", t_a_repeated_reply_is_not_answered_again},
            {"a_reply_to_a_request_never_asked_is_not_answered", t_a_reply_to_a_request_never_asked_is_not_answered},
            {"a_refusal_answers_every_call_parked_on_the_email", t_a_refusal_answers_every_call_parked_on_the_email},
            {"a_refusal_reason_not_known_answers_not_added", t_a_refusal_reason_not_known_answers_not_added},
            {"a_wait_open_at_a_restart_is_settled", t_a_wait_open_at_a_restart_is_settled},
            {"an_answer_after_the_wait_ended_changes_nothing", t_an_answer_after_the_wait_ended_changes_nothing})
