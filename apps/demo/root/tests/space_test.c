#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/root/tests/kit.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"

static const char ADD_FIRST[] = "\"counter\":7,\"amount\":2";
static const char ADD_SECOND[] = "\"counter\":7,\"amount\":3";

enum { CUT = 24, LOW_SPACE_MS = 15000, FIRST_REST_MS = 100, SECOND_REST_MS = 1000 };

typedef struct split_call {
    char text[2 * KIT_BODY_BYTES];
    uint32_t len;
    uint32_t client;
} split_call;

static split_call first_call;
static split_call second_call;

static void put_request(core_buf_t *text, const char *arguments) {
    const char *body = kit_tool_body("add", arguments);
    core_buf_put_str(text, core_str_from_cstr("POST /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\n"));
    core_buf_put_str(text, core_str_from_cstr("Content-Type: application/json\r\n"));
    core_buf_put_str(text, core_str_from_cstr("Accept: application/json, text/event-stream\r\n"));
    core_buf_put_str(text, core_str_from_cstr("Cf-Access-Jwt-Assertion: "));
    core_buf_put_str(text, hostsim_token("caller01"));
    core_buf_put_str(text, core_str_from_cstr("\r\nContent-Length: "));
    core_buf_put_u64(text, strlen(body));
    core_buf_put_str(text, core_str_from_cstr("\r\n\r\n"));
    core_buf_put_str(text, core_str_from_cstr(body));
}

static bool begin_call(split_call *call, const char *arguments) {
    core_buf_t text;
    memset(call, 0, sizeof *call);
    if (!core_buf_init(&text, call->text, sizeof call->text)) return false;
    put_request(&text, arguments);
    if (core_buf_overflow(&text) || core_buf_len(&text) <= CUT) return false;
    call->len = (uint32_t)core_buf_len(&text);
    call->client = hostsim_client_at(&kit_sim, hostsim_now(&kit_sim), call->text, call->len - CUT);
    return call->client != 0;
}

static bool finish_call(const split_call *call, uint64_t after_ms) {
    core_str_t rest = {call->text + call->len - CUT, CUT};
    return hostsim_client_more(&kit_sim, call->client, hostsim_now(&kit_sim) + after_ms, rest);
}

static bool accepted(const split_call *call) {
    const hostsim_client *client = hostsim_client_of(&kit_sim, call->client);
    return client != NULL && client->accepted && !client->closed;
}

static void hold_two(ctest_t *test, uint32_t *first, uint32_t *second) {
    hostsim_room(&kit_sim, kit_sim.memory.push_mark - 1u);
    CHECK_EQ_I64(test, hostsim_turn(&kit_sim), HOSTSIM_RUNNING);
    *first = kit_tool(hostsim_now(&kit_sim), "add", ADD_FIRST);
    *second = kit_tool(hostsim_now(&kit_sim) + 500u, "add", ADD_SECOND);
    CHECK_EQ_I64(test, hostsim_run_for(&kit_sim, 5000), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, demo_root_kit_said("demo: low disk space: "), 1);
    CHECK_EQ_U64(test, hostsim_answer_of(&kit_sim, *first).len, 0);
    CHECK_EQ_U64(test, hostsim_answer_of(&kit_sim, *second).len, 0);
    CHECK_EQ_I64(test, kit_total(7), 0);
}

static void t_low_space_takes_no_request_and_loses_none(ctest_t *test) {
    uint32_t first = 0;
    uint32_t second = 0;
    CHECK(test, kit_serving(&demo_root_config));
    hold_two(test, &first, &second);
    hostsim_room_back(&kit_sim);
    CHECK(test, kit_quiet());
    CHECK_EQ_U64(test, demo_root_kit_said("demo: disk space recovered"), 1);
    CHECK(test, kit_tool_answered(first, "add", ADD_FIRST, "Counter 7 is now 2 (changed by 2).\n"));
    CHECK(test, kit_tool_answered(second, "add", ADD_SECOND, "Counter 7 is now 5 (changed by 3).\n"));
    CHECK(test, hostsim_client_of(&kit_sim, first)->closed_ms <= hostsim_client_of(&kit_sim, second)->closed_ms);
    CHECK_EQ_I64(test, kit_total(7), 5);
    CHECK(test, kit_stopped());
    CHECK(test, kit_replays_same());
}

static void straddle_the_onset(ctest_t *test) {
    CHECK(test, begin_call(&first_call, ADD_FIRST));
    CHECK(test, begin_call(&second_call, ADD_SECOND));
    CHECK_EQ_I64(test, hostsim_turn(&kit_sim), HOSTSIM_RUNNING);
    CHECK(test, accepted(&first_call) && accepted(&second_call));
    hostsim_room(&kit_sim, kit_sim.memory.push_mark - 1u);
    CHECK_EQ_I64(test, hostsim_turn(&kit_sim), HOSTSIM_RUNNING);
    CHECK(test, finish_call(&first_call, FIRST_REST_MS));
    CHECK(test, finish_call(&second_call, SECOND_REST_MS));
}

static void t_a_request_mid_read_at_the_onset_of_low_space_is_answered(ctest_t *test) {
    CHECK(test, kit_serving(&demo_root_config));
    straddle_the_onset(test);
    CHECK_EQ_I64(test, hostsim_run_for(&kit_sim, LOW_SPACE_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, demo_root_kit_said("demo: low disk space: "), 1);
    CHECK(test, accepted(&first_call) && accepted(&second_call));
    CHECK_EQ_U64(test, hostsim_answer_of(&kit_sim, second_call.client).len, 0);
    CHECK_EQ_I64(test, kit_total(7), 0);
    hostsim_room_back(&kit_sim);
    CHECK(test, kit_quiet());
    CHECK(test, kit_tool_answered(first_call.client, "add", ADD_FIRST, "Counter 7 is now 2 (changed by 2).\n"));
    CHECK(test, kit_tool_answered(second_call.client, "add", ADD_SECOND, "Counter 7 is now 5 (changed by 3).\n"));
    CHECK_EQ_I64(test, kit_total(7), 5);
    CHECK(test, kit_stopped());
    CHECK(test, kit_replays_same());
}

CTEST_SUITE("space", {"low_space_takes_no_request_and_loses_none", t_low_space_takes_no_request_and_loses_none},
            {"a_request_mid_read_at_the_onset_of_low_space_is_answered",
             t_a_request_mid_read_at_the_onset_of_low_space_is_answered})
