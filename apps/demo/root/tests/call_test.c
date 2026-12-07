#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/root/tests/kit.h"
#include "ctest/ctest.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/foreign/tally_foreign.h"

enum { CHAIN = 10, FRONT_NUMBER = KIT_FRONT + 1, TALLY_NUMBER = KIT_TALLY + 1 };

typedef struct chain_link {
    uint16_t system;
    uint16_t kind;
    uint8_t type;
} chain_link;

typedef struct chain_walk {
    uint32_t seen;
    bool same;
} chain_walk;

static const chain_link chain[CHAIN] = {
    {FRONT_NUMBER, MCP_HTTP_RECEIVED, RAWFILE_EVENT},        {FRONT_NUMBER, MCP_MCPSERVE_PENDING, RAWFILE_EVENT},
    {FRONT_NUMBER, MCP_CALL_REQUEST_2, RAWFILE_EVENT},       {TALLY_NUMBER, TALLY_FOREIGN_CALL_REQUEST_2, RAWFILE_RECEIVED},
    {TALLY_NUMBER, COUNTS_CALL_ASKED, RAWFILE_EVENT},        {TALLY_NUMBER, COUNTS_ASK_ADD, RAWFILE_EVENT},
    {TALLY_NUMBER, COUNTS_ANSWERED, RAWFILE_EVENT},          {TALLY_NUMBER, COUNTS_CALL_REPLY, RAWFILE_EVENT},
    {FRONT_NUMBER, MCP_CALL_REPLY, RAWFILE_RECEIVED},        {FRONT_NUMBER, MCP_HTTP_SEND, RAWFILE_EVENT},
};

static bool in_chain(const kit_record *record) {
    for (uint32_t index = 0; index < CHAIN; index++) {
        if (chain[index].system == record->system && chain[index].kind == record->kind) return true;
    }
    return false;
}

static bool follow(void *context, const kit_record *record) {
    chain_walk *walk = context;
    const chain_link *want;
    if (!in_chain(record)) return true;
    want = walk->seen < CHAIN ? &chain[walk->seen] : NULL;
    walk->same = walk->same && want != NULL && want->system == record->system && want->kind == record->kind &&
                 want->type == record->type;
    walk->seen++;
    return true;
}

static uint32_t tool_now(const char *action, const char *arguments) {
    return kit_tool(hostsim_now(&kit_sim), action, arguments);
}

static bool served(const char *action, const char *arguments, const char *text) {
    uint32_t client = tool_now(action, arguments);
    return kit_quiet() && kit_tool_answered(client, action, arguments, text);
}

static void finish(ctest_t *test) {
    CHECK(test, kit_stopped());
    CHECK(test, kit_replays_same());
}

static void t_a_counter_add_is_served_end_to_end(ctest_t *test) {
    chain_walk walk = {.seen = 0, .same = true};
    CHECK(test, kit_serving(&demo_root_config));
    CHECK(test, served("add", "\"counter\":3,\"amount\":5", "Counter 3 is now 5 (changed by 5).\n"));
    CHECK_EQ_I64(test, kit_total(3), 5);
    CHECK(test, kit_stopped());
    CHECK(test, demo_root_kit_records(follow, &walk));
    CHECK(test, walk.same);
    CHECK_EQ_U64(test, walk.seen, CHAIN);
    CHECK(test, kit_replays_same());
}

static void t_a_counter_show_reads_the_total(ctest_t *test) {
    CHECK(test, kit_serving(&demo_root_config));
    CHECK(test, served("add", "\"counter\":9,\"amount\":-40", "Counter 9 is now -40 (changed by -40).\n"));
    CHECK(test, served("show", "\"counter\":9", "Counter 9 is -40.\n"));
    CHECK(test, served("show", "\"counter\":10", "Counter 10 is 0.\n"));
    CHECK_EQ_I64(test, kit_total(9), -40);
    finish(test);
}

static void t_an_argument_error_is_answered_with_its_text(ctest_t *test) {
    CHECK(test, kit_serving(&demo_root_config));
    CHECK(test, served("add", "\"counter\":3,\"amount\":1001", "amount must be an integer from -1000 to 1000"));
    CHECK_EQ_I64(test, kit_total(3), 0);
    finish(test);
}

static void t_a_full_counter_is_refused(ctest_t *test) {
    CHECK(test, kit_serving(&demo_root_config));
    for (uint32_t round = 1; round <= 5; round++) {
        CHECK(test, kit_quiet() && tool_now("add", "\"counter\":5,\"amount\":1000") != 0);
    }
    CHECK(test, kit_quiet());
    CHECK_EQ_I64(test, kit_total(5), 5000);
    CHECK(test, served("add", "\"counter\":5,\"amount\":1",
                       "Refused: counter 5 is 5000; adding 1 would leave -5000 to 5000.\n"));
    CHECK_EQ_I64(test, kit_total(5), 5000);
    finish(test);
}

CTEST_SUITE("call", {"a_counter_add_is_served_end_to_end", t_a_counter_add_is_served_end_to_end},
            {"a_counter_show_reads_the_total", t_a_counter_show_reads_the_total},
            {"an_argument_error_is_answered_with_its_text", t_an_argument_error_is_answered_with_its_text},
            {"a_full_counter_is_refused", t_a_full_counter_is_refused})
