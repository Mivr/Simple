#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/tests/mcpserve_bench.h"

static const char add_body[] = "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\","
                               "\"arguments\":{\"action\":\"add\",\"amount\":3}}}";
static const char ping_body[] = "{\"jsonrpc\":\"2.0\",\"id\":\"p-1\",\"method\":\"tools/call\",\"params\":{\"name\":\"kiosk\","
                                "\"arguments\":{\"action\":\"ping\"}}}";
static const char far_body[] = "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\",\"params\":{\"name\":\"far\","
                               "\"arguments\":{\"action\":\"go\"}}}";
static const char old_name_body[] = "{\"jsonrpc\":\"2.0\",\"id\":10,\"method\":\"tools/call\",\"params\":{\"name\":"
                                    "\"tally_add\",\"arguments\":{\"amount\":3}}}";
static const char known_email[] = "member@example.test";
static const char no_caller_text[] =
    "Refused: no signed-in caller. This server answers tool calls only for requests that pass its sign-in proxy.";
static char answer[BENCH_ANSWER_ROOM];

static void open_known(ctest_t *test) {
    CHECK(test, mcpserve_bench_open());
    CHECK_EQ_I64(test, bench_known(0, 41, known_email), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
}

static void check_envelope(ctest_t *test, uint16_t kind, uint32_t person, uint8_t caller) {
    call_request request;
    core_str_t args = {NULL, 0};
    bench_record record;
    CHECK(test, bench_envelope(0, &request, &args));
    CHECK(test, bench_nth(kind, 0, &record));
    CHECK_EQ_U64(test, request.ticket.person, person);
    CHECK_EQ_U64(test, request.ticket.caller, caller);
    CHECK_EQ_U64(test, request.starts, 1);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND), 0);
}

static void check_args_as_today(ctest_t *test, const bench_http *http) {
    static const menu_oracle_mode admitted = {1, {0}, NULL};
    call_request request;
    core_str_t args = {NULL, 0};
    core_str_t today = {NULL, 0};
    CHECK(test, bench_envelope(0, &request, &args));
    CHECK(test, bench_oracle(http, &admitted, answer, sizeof answer) > 0u);
    today = menu_oracle_args();
    CHECK_EQ_MEM(test, args.ptr, args.len, today.ptr, today.len);
}

static void t_a_known_caller_gets_the_envelope(ctest_t *test) {
    bench_http http = mcpserve_bench_call(21, known_email, add_body);
    call_request request;
    core_str_t args = {NULL, 0};
    open_known(test);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    check_envelope(test, BENCH_REQUEST_2, 41, CALL_CALLER_PERSON);
    CHECK(test, bench_envelope(0, &request, &args));
    CHECK_EQ_U64(test, request.ticket.conn, 21);
    CHECK_EQ_U64(test, request.ticket.tool, menu_tool_of(MENU_TALLY_ADD)->row);
    CHECK_EQ_U64(test, request.address.system, 2);
    CHECK_EQ_U64(test, request.address.slot, 1);
    CHECK_EQ_U64(test, request.args_bytes, args.len);
    check_args_as_today(test, &http);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_PENDING), 1);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_ASK), 0);
}

static void t_the_book_remembers_the_seq_of_its_own_envelope(ctest_t *test) {
    bench_http http = mcpserve_bench_call(22, known_email, ping_body);
    bench_record envelope;
    bench_record pending;
    const mcpserve_call *call = NULL;
    open_known(test);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK(test, bench_nth(BENCH_REQUEST_1, 0, &envelope));
    CHECK(test, bench_nth(BENCH_PENDING, 0, &pending));
    CHECK(test, envelope.head.seq < pending.head.seq);
    call = bench_call_of(22);
    CHECK(test, call != NULL);
    if (call == NULL) return;
    CHECK_EQ_U64(test, call->envelope_seq, envelope.head.seq);
    CHECK_EQ_U64(test, call->opened_seq, pending.head.seq);
    CHECK_EQ_U64(test, call->ask_seq, 0);
    CHECK_EQ_U64(test, call->pending.state, MCPSERVE_SENT);
    CHECK_EQ_U64(test, call->person, 0);
    CHECK_EQ_U64(test, call->left_s, MCPSERVE_WAIT_S);
    CHECK_EQ_U64(test, call->fresh, 1);
    CHECK_EQ_U64(test, bench_calls()->stash_seq, 0);
}

static void t_the_pending_record_keeps_the_request(ctest_t *test) {
    bench_http http = mcpserve_bench_call(23, known_email, add_body);
    bench_record pending;
    mcpserve_pending fixed;
    open_known(test);
    http.version = "2025-06-18";
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK(test, bench_nth(BENCH_PENDING, 0, &pending));
    memcpy(&fixed, pending.payload, sizeof fixed);
    CHECK_EQ_U64(test, fixed.conn, 23);
    CHECK_EQ_I64(test, fixed.due_us, bench_t0 + MCPSERVE_WAIT_S * (int64_t)BENCH_SECOND);
    CHECK_EQ_U64(test, fixed.id_bytes, 1);
    CHECK_EQ_U64(test, fixed.version_bytes, 10);
    CHECK_EQ_U64(test, fixed.headers, HTTP_HEADER_VERSION);
    CHECK_EQ_U64(test, fixed.email_bytes, 0);
    CHECK_EQ_U64(test, fixed.args_bytes, 0);
    CHECK_EQ_U64(test, fixed.tool, MENU_TALLY_ADD);
    CHECK_EQ_MEM(test, pending.payload + sizeof fixed, 11, "72025-06-18", 11);
}

static void t_a_reader_is_sent_as_the_reader(ctest_t *test) {
    bench_http http = mcpserve_bench_call(24, NULL, ping_body);
    CHECK(test, mcpserve_bench_open());
    CHECK_EQ_I64(test, bench_known(0, 3, "reader@service.test"), EVTEST_OK);
    http.check.identity = BENCH_IDENTITY_READER;
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    check_envelope(test, BENCH_REQUEST_1, 3, CALL_CALLER_READER);
    CHECK_EQ_U64(test, bench_call_of(24)->pending.reader, 1);
}

static void t_a_logged_caller_is_sent_as_logged(ctest_t *test) {
    bench_http http = mcpserve_bench_call(25, known_email, ping_body);
    open_known(test);
    http.check.mode = BENCH_MODE_LOG;
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    check_envelope(test, BENCH_REQUEST_1, 41, CALL_CALLER_LOGGED);
}

static void t_a_caller_with_no_sign_in_is_refused_as_today(ctest_t *test) {
    static const menu_oracle_mode refused = {0, {0}, no_caller_text};
    bench_http http = mcpserve_bench_call(26, known_email, add_body);
    open_known(test);
    http.check.present = 0;
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK(test, bench_same_answer(26, &http, &refused));
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_PENDING), 0);
    CHECK_EQ_U64(test, bench_used(), 0);
}

static void t_a_forged_caller_gets_a_bare_403(ctest_t *test) {
    static const char forbidden[] = "HTTP/1.1 403 Forbidden\r\n";
    bench_http http = mcpserve_bench_call(27, known_email, add_body);
    uint32_t bytes = 0;
    open_known(test);
    http.check.verdict = 8;
    http.check.verdict_class = 1;
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    bytes = mcpserve_bench_answer(27, answer, sizeof answer);
    CHECK(test, bytes > sizeof forbidden - 1u);
    CHECK_EQ_MEM(test, answer, sizeof forbidden - 1u, forbidden, sizeof forbidden - 1u);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_PENDING), 0);
}

static void t_an_old_tool_name_is_answered_as_today(ctest_t *test) {
    static const menu_oracle_mode admitted = {1, {0}, NULL};
    bench_http http = mcpserve_bench_call(28, known_email, old_name_body);
    open_known(test);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK(test, bench_same_answer(28, &http, &admitted));
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_PENDING), 0);
}

static const menu_oracle_mode failing = {MENU_ORACLE_FAIL, {0}, NULL};

static void t_a_tool_of_an_unbound_system_fails_inside(ctest_t *test) {
    bench_http http = mcpserve_bench_call(29, known_email, far_body);
    open_known(test);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK(test, bench_same_answer(29, &http, &failing));
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_PENDING), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_REQUEST_1) + mcpserve_bench_count(BENCH_REQUEST_2), 0);
}

static void t_a_full_table_fails_inside(ctest_t *test) {
    bench_http last;
    open_known(test);
    for (uint64_t conn = 30; conn < 30u + MCPSERVE_CALLS_MAX; conn++) {
        bench_http http = mcpserve_bench_call(conn, known_email, ping_body);
        CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
        CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_REQUEST_1), 1);
    }
    last = mcpserve_bench_call(40, known_email, ping_body);
    CHECK_EQ_I64(test, bench_step_http(&last), EVTEST_OK);
    CHECK(test, bench_same_answer(40, &last, &failing));
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_REQUEST_1), 0);
    CHECK_EQ_U64(test, bench_used(), MCPSERVE_CALLS_MAX);
}

CTEST_SUITE("mcpserve_call", {"a_known_caller_gets_the_envelope", t_a_known_caller_gets_the_envelope},
            {"the_book_remembers_the_seq_of_its_own_envelope", t_the_book_remembers_the_seq_of_its_own_envelope},
            {"the_pending_record_keeps_the_request", t_the_pending_record_keeps_the_request},
            {"a_reader_is_sent_as_the_reader", t_a_reader_is_sent_as_the_reader},
            {"a_logged_caller_is_sent_as_logged", t_a_logged_caller_is_sent_as_logged},
            {"a_caller_with_no_sign_in_is_refused_as_today", t_a_caller_with_no_sign_in_is_refused_as_today},
            {"a_forged_caller_gets_a_bare_403", t_a_forged_caller_gets_a_bare_403},
            {"an_old_tool_name_is_answered_as_today", t_an_old_tool_name_is_answered_as_today},
            {"a_tool_of_an_unbound_system_fails_inside", t_a_tool_of_an_unbound_system_fails_inside},
            {"a_full_table_fails_inside", t_a_full_table_fails_inside})
