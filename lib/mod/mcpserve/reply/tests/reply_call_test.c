#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/mod/mcpserve/reply/tests/reply_bench.h"

static const char add_body[] = "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\","
                               "\"arguments\":{\"action\":\"add\",\"amount\":3}}}";
static const char ping_body[] = "{\"jsonrpc\":\"2.0\",\"id\":\"p-2\",\"method\":\"tools/call\",\"params\":{\"name\":\"kiosk\","
                                "\"arguments\":{\"action\":\"ping\"}}}";
static const char modern_body[] = "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\","
                                  "\"arguments\":{\"action\":\"add\",\"amount\":3},\"_meta\":{\"io.modelcontextprotocol/"
                                  "protocolVersion\":\"2026-07-28\",\"io.modelcontextprotocol/clientCapabilities\":{}}}}";
static const char added_text[] = "Added 3 to the tally.\nTotal 9.";
static char answer[BENCH_ANSWER_ROOM];

static void open_call(ctest_t *test, const bench_pending *spec) {
    CHECK(test, reply_bench_open());
    CHECK_EQ_I64(test, reply_bench_open_call(spec), EVTEST_OK);
}

static void check_reply(ctest_t *test, const bench_pending *spec, const char *body, const menu_oracle_mode *mode) {
    mcp_in_t request = reply_bench_request(spec, core_str_from_cstr(body));
    CHECK_EQ_I64(test, bench_reply(spec->conn, mode->text, mode->is_error), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_count(BENCH_SEND), 1);
    CHECK(test, reply_bench_same_answer(spec->conn, &request, mode));
    CHECK(test, reply_bench_call_of(spec->conn) == NULL);
}

static void t_a_reply_is_answered_as_today(ctest_t *test) {
    bench_pending spec = reply_bench_sent(81);
    menu_oracle_mode plain = {MENU_ORACLE_ADMIT, 0, {0}, added_text};
    menu_oracle_mode failing = {MENU_ORACLE_ADMIT, 1, {0}, "Refused: invented reason."};
    open_call(test, &spec);
    check_reply(test, &spec, add_body, &plain);
    spec.conn = 82;
    CHECK_EQ_I64(test, reply_bench_open_call(&spec), EVTEST_OK);
    check_reply(test, &spec, add_body, &failing);
}

static void t_a_reply_with_a_string_id_is_answered_as_today(ctest_t *test) {
    bench_pending spec = reply_bench_sent(83);
    menu_oracle_mode plain = {MENU_ORACLE_ADMIT, 0, {0}, "pong"};
    spec.id_text = "\"p-2\"";
    spec.family = BENCH_FAMILY_KIOSK;
    spec.action = BENCH_ACTION_PING;
    spec.tool = MENU_KIOSK_PING;
    open_call(test, &spec);
    check_reply(test, &spec, ping_body, &plain);
}

static void t_a_reply_to_a_modern_call_is_answered_as_today(ctest_t *test) {
    bench_pending spec = reply_bench_sent(84);
    menu_oracle_mode plain = {MENU_ORACLE_ADMIT, 0, {0}, added_text};
    spec.headers = HTTP_HEADER_VERSION | HTTP_HEADER_METHOD | HTTP_HEADER_NAME;
    spec.version = "2026-07-28";
    spec.method = "tools/call";
    spec.name = "tally";
    open_call(test, &spec);
    check_reply(test, &spec, modern_body, &plain);
}

static void t_an_empty_version_header_is_answered_as_today(ctest_t *test) {
    char bare_room[256];
    core_buf_t bare;
    bench_pending spec = reply_bench_sent(85);
    bench_pending absent = reply_bench_sent(86);
    spec.headers = HTTP_HEADER_VERSION;
    spec.version = "";
    open_call(test, &spec);
    CHECK_EQ_I64(test, reply_bench_open_call(&absent), EVTEST_OK);
    CHECK_EQ_I64(test, bench_reply(85, added_text, 0), EVTEST_OK);
    CHECK(test, core_buf_init(&bare, bare_room, sizeof bare_room) && httproute_write_bare(500, 0, &bare));
    CHECK_EQ_U64(test, reply_bench_answer(85, answer, sizeof answer), core_buf_len(&bare));
    CHECK_EQ_MEM(test, answer, core_buf_len(&bare), bare_room, core_buf_len(&bare));
    CHECK_EQ_I64(test, bench_reply(86, added_text, 0), EVTEST_OK);
    CHECK(test, reply_bench_answer(86, answer, sizeof answer) > core_buf_len(&bare));
    CHECK(test, reply_bench_call_of(85) == NULL && reply_bench_call_of(86) == NULL);
}

static void t_a_reply_of_no_text_is_answered_as_today(ctest_t *test) {
    bench_pending spec = reply_bench_sent(87);
    menu_oracle_mode empty = {MENU_ORACLE_ADMIT, 0, {0}, ""};
    open_call(test, &spec);
    check_reply(test, &spec, add_body, &empty);
}

static void t_the_largest_reply_is_answered_in_four_parts(ctest_t *test) {
    static char text[32768];
    static char id_room[257];
    bench_pending spec = reply_bench_sent(88);
    menu_oracle_mode largest = {MENU_ORACLE_ADMIT, 1, {0}, text};
    static char body[512];
    mcp_in_t request;
    memset(text, 1, sizeof text - 1u);
    memset(id_room, 'a', sizeof id_room - 1u);
    id_room[0] = '"';
    id_room[sizeof id_room - 2u] = '"';
    spec.id_text = id_room;
    (void)snprintf(body, sizeof body, "{\"jsonrpc\":\"2.0\",\"id\":%s,\"method\":\"tools/call\",\"params\":{\"name\":"
                   "\"tally\",\"arguments\":{\"action\":\"add\"}}}", id_room);
    open_call(test, &spec);
    request = reply_bench_request(&spec, core_str_from_cstr(body));
    CHECK_EQ_I64(test, bench_reply(88, text, 1), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_count(BENCH_SEND), 4);
    CHECK(test, reply_bench_answer(88, answer, sizeof answer) > 3u * REPLY_PART_BYTES);
    CHECK(test, reply_bench_same_answer(88, &request, &largest));
    CHECK(test, reply_bench_call_of(88) == NULL);
}

CTEST_SUITE("reply_call", {"a_reply_is_answered_as_today", t_a_reply_is_answered_as_today},
            {"a_reply_with_a_string_id_is_answered_as_today", t_a_reply_with_a_string_id_is_answered_as_today},
            {"a_reply_to_a_modern_call_is_answered_as_today", t_a_reply_to_a_modern_call_is_answered_as_today},
            {"an_empty_version_header_is_answered_as_today", t_an_empty_version_header_is_answered_as_today},
            {"a_reply_of_no_text_is_answered_as_today", t_a_reply_of_no_text_is_answered_as_today},
            {"the_largest_reply_is_answered_in_four_parts", t_the_largest_reply_is_answered_in_four_parts})
