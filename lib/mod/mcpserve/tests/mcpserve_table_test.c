#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/tests/mcpserve_bench.h"
#include "lib/view/caller/caller.h"

static const char ping_body[] = "{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"tools/call\",\"params\":{\"name\":\"kiosk\","
                                "\"arguments\":{\"action\":\"ping\"}}}";
static const char far_body[] = "{\"jsonrpc\":\"2.0\",\"id\":6,\"method\":\"tools/call\",\"params\":{\"name\":\"far\","
                               "\"arguments\":{\"action\":\"go\"}}}";
static const char list_body[] = "{\"jsonrpc\":\"2.0\",\"id\":8,\"method\":\"tools/list\"}";
static const char member_email[] = "member@example.test";
static const menu_oracle_mode failing = {MENU_ORACLE_FAIL, {0}, NULL};

static void open_sent(ctest_t *test, uint64_t conn) {
    bench_http http = mcpserve_bench_call(conn, member_email, ping_body);
    CHECK(test, mcpserve_bench_open());
    CHECK_EQ_I64(test, bench_known(0, 41, member_email), EVTEST_OK);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK(test, bench_call_of(conn) != NULL);
}

static void t_only_the_last_part_closes_a_call(ctest_t *test) {
    http_send send = {91, 0, 10, 5, 0, {0, 0, 0}};
    open_sent(test, 91);
    CHECK_EQ_I64(test, mcpserve_bench_fold(BENCH_SEND, &send, sizeof send), EVTEST_INVALID);
    CHECK_EQ_I64(test, bench_send_last(92), EVTEST_OK);
    CHECK(test, bench_call_of(91) != NULL);
    CHECK_EQ_I64(test, bench_send_last(91), EVTEST_OK);
    CHECK(test, bench_call_of(91) == NULL);
}

static void t_a_closed_connection_ends_its_call(ctest_t *test) {
    http_closed closed = {93, 0, HTTP_CLOSED_PEER_GONE, {0, 0, 0}};
    open_sent(test, 93);
    closed.conn = 94;
    CHECK_EQ_I64(test, bench_step_at(BENCH_CLOSED, &closed, sizeof closed, bench_t0), EVTEST_OK);
    CHECK(test, bench_call_of(93) != NULL);
    closed.conn = 93;
    CHECK_EQ_I64(test, bench_step_at(BENCH_CLOSED, &closed, sizeof closed, bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
    CHECK(test, bench_call_of(93) == NULL);
}

static void t_a_restart_ends_every_call_and_counts_the_start(ctest_t *test) {
    bench_http http = mcpserve_bench_call(96, member_email, ping_body);
    call_request request;
    core_str_t args = {NULL, 0};
    open_sent(test, 95);
    CHECK_EQ_I64(test, evtest_kit_start(mcpserve_bench_kit(), 7, bench_t0 + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_used(), 0);
    CHECK_EQ_U64(test, bench_calls()->starts, 7);
    CHECK_EQ_I64(test, bench_known(0, 41, member_email), EVTEST_OK);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK(test, bench_envelope(0, &request, &args));
    CHECK_EQ_U64(test, request.starts, 7);
}

static void t_a_second_request_on_a_busy_connection_ends_it(ctest_t *test) {
    bench_http http = mcpserve_bench_call(97, member_email, ping_body);
    open_sent(test, 97);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK(test, bench_same_answer(97, &http, &failing));
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_PENDING), 0);
    CHECK_EQ_U64(test, bench_used(), 0);
}

static void t_a_pending_for_a_busy_connection_is_ignored(ctest_t *test) {
    mcpserve_pending pending;
    const mcpserve_call *call = NULL;
    open_sent(test, 98);
    call = bench_call_of(98);
    memcpy(&pending, &call->pending, sizeof pending);
    pending.id_bytes = 0;
    pending.version_bytes = 0;
    pending.method_bytes = 0;
    pending.name_bytes = 0;
    pending.email_bytes = 0;
    pending.headers = 0;
    pending.args_bytes = 0;
    CHECK_EQ_I64(test, mcpserve_bench_fold(BENCH_PENDING, &pending, sizeof pending), EVTEST_OK);
    CHECK_EQ_U64(test, bench_calls()->ignored, 1);
    CHECK_EQ_U64(test, bench_used(), 1);
}

static void t_a_tool_of_a_system_past_the_slots_fails(ctest_t *test) {
    bench_http http = mcpserve_bench_call(99, member_email, far_body);
    CHECK(test, mcpserve_bench_open());
    mcpserve_bench_table()->menu.tools[MENU_FAR_AWAY].address.system = MCPSERVE_SYSTEMS_SERVED + 1u;
    CHECK(test, bench_open_with(mcpserve_bench_table()));
    CHECK_EQ_I64(test, bench_known(0, 41, member_email), EVTEST_OK);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK(test, bench_same_answer(99, &http, &failing));
}

static void t_a_server_without_a_people_list(ctest_t *test) {
    menu_oracle_mode refused = {MENU_ORACLE_REFUSE, {0}, caller_refusal_text(0)};
    bench_http http = mcpserve_bench_call(100, member_email, ping_body);
    call_request request;
    core_str_t args = {NULL, 0};
    CHECK(test, mcpserve_bench_open());
    mcpserve_bench_table()->menu.server.has_directory = 0;
    CHECK(test, bench_open_with(mcpserve_bench_table()));
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK(test, bench_same_answer(100, &http, &refused));
    http = mcpserve_bench_call(101, NULL, ping_body);
    http.check.identity = BENCH_IDENTITY_READER;
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK(test, bench_envelope(0, &request, &args));
    CHECK_EQ_U64(test, request.ticket.person, 0);
    CHECK_EQ_U64(test, request.ticket.caller, CALL_CALLER_READER);
}

static void check_bare_500(ctest_t *test, uint64_t conn) {
    static const char bare[] = "HTTP/1.1 500 Internal Server Error\r\n";
    static char answer[BENCH_ANSWER_ROOM];
    uint32_t bytes = mcpserve_bench_answer(conn, answer, sizeof answer);
    CHECK(test, bytes > sizeof bare - 1u);
    CHECK_EQ_MEM(test, answer, sizeof bare - 1u, bare, sizeof bare - 1u);
}

static void t_a_table_with_a_span_past_its_texts_fails(ctest_t *test) {
    bench_http http = mcpserve_bench_call(102, member_email, list_body);
    CHECK(test, mcpserve_bench_open());
    mcpserve_bench_table()->menu.families[1].summary.start = mcpserve_bench_table()->texts.used;
    mcpserve_bench_table()->menu.families[1].summary.bytes = 1;
    CHECK(test, bench_open_with(mcpserve_bench_table()));
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    check_bare_500(test, 102);
}

static void t_a_request_on_a_path_not_served_is_left_alone(ctest_t *test) {
    bench_http http = mcpserve_bench_call(103, member_email, list_body);
    CHECK(test, mcpserve_bench_open());
    mcpserve_bench_table()->rows.endpoints[0].serve = 0;
    CHECK(test, bench_open_with(mcpserve_bench_table()));
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
    CHECK(test, mcpserve_bench_open());
    http.path = "/other";
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
}

static void t_a_request_of_unknown_time_is_left_alone(ctest_t *test) {
    static unsigned char packed[MENU_ARGS_ROOM];
    bench_http http = mcpserve_bench_call(104, member_email, list_body);
    uint32_t length = bench_pack(&http, packed, sizeof packed);
    CHECK(test, mcpserve_bench_open());
    CHECK_EQ_I64(test, bench_step_at(BENCH_RECEIVED, packed, length, INT64_MIN), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
}

CTEST_SUITE("mcpserve_table", {"only_the_last_part_closes_a_call", t_only_the_last_part_closes_a_call},
            {"a_closed_connection_ends_its_call", t_a_closed_connection_ends_its_call},
            {"a_restart_ends_every_call_and_counts_the_start", t_a_restart_ends_every_call_and_counts_the_start},
            {"a_second_request_on_a_busy_connection_ends_it", t_a_second_request_on_a_busy_connection_ends_it},
            {"a_pending_for_a_busy_connection_is_ignored", t_a_pending_for_a_busy_connection_is_ignored},
            {"a_tool_of_a_system_past_the_slots_fails", t_a_tool_of_a_system_past_the_slots_fails},
            {"a_server_without_a_people_list", t_a_server_without_a_people_list},
            {"a_table_with_a_span_past_its_texts_fails", t_a_table_with_a_span_past_its_texts_fails},
            {"a_request_on_a_path_not_served_is_left_alone", t_a_request_on_a_path_not_served_is_left_alone},
            {"a_request_of_unknown_time_is_left_alone", t_a_request_of_unknown_time_is_left_alone})
