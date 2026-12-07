#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/root/tests/kit.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/mcp/mcp.h"

enum { ORACLE_ARENA_BYTES = 262144, ORACLE_TEXT_BYTES = 8192 };

typedef struct oracle_said {
    const char *text;
    bool is_error;
} oracle_said;

static const char ADD_DESCRIPTION[] =
    "Adds an amount to one of the sample's 64 counters and answers the new total. A counter stays from -5000 to "
    "5000; an addition that would leave that range is refused and changes nothing.";
static const char ADD_SCHEMA[] =
    "{\"type\":\"object\",\"properties\":{\"counter\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":64,"
    "\"description\":\"Which counter, 1 to 64.\"},\"amount\":{\"type\":\"integer\",\"minimum\":-1000,"
    "\"maximum\":1000,\"description\":\"What to add, -1000 to 1000.\"}},\"required\":[\"counter\",\"amount\"],"
    "\"additionalProperties\":false}";
static const char SHOW_SCHEMA[] =
    "{\"type\":\"object\",\"properties\":{\"counter\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":64,"
    "\"description\":\"Which counter, 1 to 64.\"}},\"required\":[\"counter\"],\"additionalProperties\":false}";

static oracle_said said;
static _Alignas(16) unsigned char arena_memory[ORACLE_ARENA_BYTES];
static char text_memory[ORACLE_TEXT_BYTES];
static char body_memory[KIT_ORACLE_BYTES];
static mcp_out_t last_out;

static bool answer_tool(void *context, const json_value_t *args, core_buf_t *text, bool *is_error) {
    const oracle_said *given = context;
    (void)args;
    *is_error = given->is_error;
    if (given->text == NULL) return false;
    core_buf_put_str(text, core_str_from_cstr(given->text));
    return !core_buf_overflow(text);
}

static const mcp_tool_t oracle_tools[] = {
    {.name = {"counter_add", 11}, .title = {"Add to a counter", 16},
     .description = {ADD_DESCRIPTION, sizeof ADD_DESCRIPTION - 1u}, .input_schema = {ADD_SCHEMA, sizeof ADD_SCHEMA - 1u},
     .call = answer_tool, .flags = 0},
    {.name = {"counter_show", 12}, .title = {"Show a counter", 14},
     .description = {"Answers the total of one of the sample's 64 counters.", 53},
     .input_schema = {SHOW_SCHEMA, sizeof SHOW_SCHEMA - 1u}, .call = answer_tool, .flags = MCP_TOOL_READ_ONLY},
};

static const mcp_toolset_t oracle_toolsets[] = {{.tools = oracle_tools, .n_tools = 2, .ctx = &said}};

static const mcp_action_t oracle_actions[] = {
    {.name = {"add", 3}, .summary = {"Add an amount to a counter and answer its new total.", 52},
     .tool = {"counter_add", 11}},
    {.name = {"show", 4}, .summary = {"Answer a counter's total.", 25}, .tool = {"counter_show", 12}},
};

static const mcp_family_t oracle_families[] = {
    {.name = {"counter", 7}, .title = {"Counters", 8}, .summary = {"Add to and show the sample's 64 counters.", 41},
     .actions = oracle_actions, .n_actions = 2},
};

static const char INSTRUCTIONS[] = "A sample server with 64 counters. Call the counter family with action add or show.";

static const mcp_server_t oracle_server = {
    .name = {"demo", 4}, .version = {"0.1.0", 5}, .instructions = {INSTRUCTIONS, sizeof INSTRUCTIONS - 1u},
    .toolsets = oracle_toolsets, .n_toolsets = 1, .families = oracle_families, .n_families = 1};

core_str_t kit_oracle(const char *body, const char *text, bool is_error) {
    mcp_in_t request = {.body = core_str_from_cstr(body)};
    core_arena_t arena;
    core_buf_t scratch;
    core_buf_t answer;
    said = (oracle_said){.text = text, .is_error = is_error};
    memset(&last_out, 0, sizeof last_out);
    if (!core_arena_init(&arena, arena_memory, sizeof arena_memory) ||
        !core_buf_init(&scratch, text_memory, sizeof text_memory) ||
        !core_buf_init(&answer, body_memory, sizeof body_memory)) {
        return (core_str_t){NULL, 0};
    }
    if (!mcp_handle(&oracle_server, &request, &arena, &scratch, &answer, &last_out)) return (core_str_t){NULL, 0};
    return (core_str_t){body_memory, core_buf_len(&answer)};
}

uint16_t kit_oracle_status(void) {
    return last_out.status;
}
