#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/root/tests/kit.h"
#include "ctest/ctest.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"

enum { RETRY_MS = 120000 };

static const char TOOLS_LIST[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\"}";
static const char INITIALIZE[] =
    "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2025-03-26\","
    "\"capabilities\":{},\"clientInfo\":{\"name\":\"sample\",\"version\":\"1.0\"}}}";
static const char NO_KEYS_TEXT[] = "Refused: the server cannot check sign-ins right now. Try again in a minute.";
static const char ADD_ARGUMENTS[] = "\"counter\":3,\"amount\":5";
static const char ADDED_TEXT[] = "Counter 3 is now 5 (changed by 5).\n";

static void check_equal(ctest_t *test, uint32_t client, core_str_t want) {
    core_str_t body = hostsim_body_of(&kit_sim, client);
    CHECK(test, want.len > 0);
    CHECK_EQ_U64(test, kit_status_of(client), kit_oracle_status());
    CHECK_EQ_MEM(test, body.ptr, body.len, want.ptr, want.len);
    CHECK_EQ_U64(test, kit_answers_in(client), 1);
}

static void check_fetched_after_the_start(ctest_t *test) {
    const hostsim_exchange *first = hostsim_exchange_at(&kit_sim, 0);
    CHECK(test, kit_keys() != NULL && kit_keys()->age_known == 1);
    CHECK_EQ_U64(test, hostsim_rule_used(&kit_sim, 1), 1);
    CHECK(test, first != NULL && first->rule == 1 && first->at_ms >= HOSTSIM_CLOCK_START_MS);
}

static void serve_one(ctest_t *test, const char *body, core_str_t want) {
    uint32_t client;
    CHECK(test, kit_serving(&demo_root_config));
    check_fetched_after_the_start(test);
    client = kit_call(hostsim_now(&kit_sim), body);
    CHECK(test, kit_quiet());
    check_equal(test, client, want);
    CHECK(test, kit_stopped());
    CHECK_EQ_U64(test, kit_kinds_in_file(KIT_FRONT + 1u, MCP_SIGNIN_KEYS_FETCHED), 1);
    CHECK(test, kit_replays_same());
}

static void t_tools_list_equals_todays_answer(ctest_t *test) {
    serve_one(test, TOOLS_LIST, kit_oracle(TOOLS_LIST, "", false));
}

static void t_initialize_equals_todays_answer(ctest_t *test) {
    serve_one(test, INITIALIZE, kit_oracle(INITIALIZE, "", false));
}

static void t_a_counter_call_equals_todays_answer(ctest_t *test) {
    const char *body = kit_tool_body("add", ADD_ARGUMENTS);
    serve_one(test, body, kit_oracle(body, ADDED_TEXT, false));
}

static void fetch_later(ctest_t *test) {
    CHECK(test, hostsim_serve_keys(&kit_sim) == 1);
    hostsim_advance(&kit_sim, RETRY_MS);
    CHECK(test, kit_quiet());
    CHECK(test, kit_keys() != NULL && kit_keys()->age_known == 1);
}

static void t_a_call_before_the_keys_are_fetched_is_no_keys(ctest_t *test) {
    const char *body = kit_tool_body("add", ADD_ARGUMENTS);
    uint32_t refused;
    uint32_t served;
    CHECK(test, kit_bare(&demo_root_config));
    CHECK_EQ_I64(test, hostsim_start(&kit_sim), HOSTSIM_RUNNING);
    CHECK(test, kit_quiet());
    refused = kit_call(hostsim_now(&kit_sim), body);
    CHECK(test, kit_quiet());
    check_equal(test, refused, kit_oracle(body, NO_KEYS_TEXT, true));
    CHECK_EQ_I64(test, kit_total(3), 0);
    fetch_later(test);
    served = kit_call(hostsim_now(&kit_sim), body);
    CHECK(test, kit_quiet());
    check_equal(test, served, kit_oracle(body, ADDED_TEXT, false));
    CHECK_EQ_I64(test, kit_total(3), 5);
    CHECK(test, kit_stopped());
    CHECK(test, kit_replays_same());
}

CTEST_SUITE("served", {"tools_list_equals_todays_answer", t_tools_list_equals_todays_answer},
            {"initialize_equals_todays_answer", t_initialize_equals_todays_answer},
            {"a_counter_call_equals_todays_answer", t_a_counter_call_equals_todays_answer},
            {"a_call_before_the_keys_are_fetched_is_no_keys", t_a_call_before_the_keys_are_fetched_is_no_keys})
