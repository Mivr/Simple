#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/bank/banktool/tests/bkfx.h"

enum { ARENA_BYTES = 65536, TOOLS = 6 };

typedef struct {
    const char *name;
    const char *title;
    uint8_t flags;
    const char *description_start;
} expected_tool_t;

static const expected_tool_t expected_tools[TOOLS] = {
    {"get_card_income", "Compare card income with receipts", MCP_TOOL_READ_ONLY,
     "Compares, per bar night, the card money Viva received"},
    {"get_wallet", "Show the Viva wallet", MCP_TOOL_READ_ONLY, "Shows the Viva wallet as last read from Viva"},
    {"request_payment", "Request a payment", 0, "Records a payment request for a person to pay in the Viva app"},
    {"list_payment_requests", "List payment requests", MCP_TOOL_READ_ONLY, "Lists payment requests, newest first"},
    {"mark_payment_paid", "Mark a payment request paid", 0, "Records that payment request request_id was paid"},
    {"cancel_payment_request", "Cancel a payment request", MCP_TOOL_DESTRUCTIVE,
     "Cancels an open payment request that will not be paid"},
};

static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];

static bool str_is(core_str_t value, const char *expected) {
    size_t length = strlen(expected);
    return value.len == length && memcmp(value.ptr, expected, length) == 0;
}

static bool str_starts(core_str_t value, const char *prefix) {
    size_t length = strlen(prefix);
    return value.len >= length && memcmp(value.ptr, prefix, length) == 0;
}

static void t_the_toolset_is_bank_with_six_tools_in_contract_order(ctest_t *t) {
    size_t position;
    CHECK(t, strcmp(banktool_toolset.name, "bank") == 0);
    CHECK_EQ_U64(t, banktool_toolset.n_tools, TOOLS);
    CHECK_EQ_U64(t, banktool_toolset.ctx_bytes, sizeof(banktool_ctx_t));
    for (position = 0; position < TOOLS && position < banktool_toolset.n_tools; position++) {
        const mcp_tool_t *tool = &banktool_toolset.tools[position];
        CHECK(t, str_is(tool->name, expected_tools[position].name));
        CHECK(t, str_is(tool->title, expected_tools[position].title));
        CHECK_EQ_U64(t, tool->flags, expected_tools[position].flags);
        CHECK(t, str_starts(tool->description, expected_tools[position].description_start));
        CHECK(t, tool->call != NULL);
    }
}

static void t_every_schema_is_a_closed_object(ctest_t *t) {
    size_t position;
    for (position = 0; position < banktool_toolset.n_tools; position++) {
        const json_value_t *schema = NULL, *closed;
        core_arena_t arena;
        bool open = true;
        CHECK(t, core_arena_init(&arena, g_arena_memory, sizeof g_arena_memory));
        CHECK(t, json_parse(&arena, banktool_toolset.tools[position].input_schema, NULL, &schema, NULL) == JSON_OK);
        CHECK(t, json_type(schema) == JSON_OBJECT);
        closed = json_obj_get(schema, core_str_from_cstr("additionalProperties"));
        CHECK(t, closed != NULL && json_get_bool(closed, &open) && !open);
        CHECK(t, json_obj_get(json_obj_get(schema, core_str_from_cstr("properties")), core_str_from_cstr("action")) ==
                     NULL);
    }
}

static void t_descriptions_end_as_the_contract_says(ctest_t *t) {
    static const char *const endings[TOOLS] = {
        "never changes anything in Viva or on the till.", "Reads only; it never moves money.",
        "The change is immediate and lives only in this system.", "offset fetches the next ones. Reads only.",
        "lives only in this system; it does not check Viva.", "to pay later, request the payment again."};
    size_t position;
    for (position = 0; position < TOOLS; position++) {
        core_str_t description = banktool_toolset.tools[position].description;
        size_t length = strlen(endings[position]);
        CHECK(t, description.len > length &&
                     memcmp(description.ptr + description.len - length, endings[position], length) == 0);
    }
}

static void t_bind_needs_a_context_an_environment_and_a_caller(ctest_t *t) {
    static banktool_ctx_t ctx;
    club_env_t env;
    memset(&env, 0, sizeof env);
    CHECK(t, !banktool_toolset.bind(NULL, &env));
    CHECK(t, !banktool_toolset.bind(&ctx, NULL));
    CHECK(t, !banktool_toolset.bind(&ctx, &env));
    CHECK(t, bkfx_open(bkfx_local("2026-11-30", 14, 30)));
    CHECK(t, bkfx_ctx()->invoice_requests.status != NULL);
}

CTEST_SUITE("banktool_table",
            {"the_toolset_is_bank_with_six_tools_in_contract_order",
             t_the_toolset_is_bank_with_six_tools_in_contract_order},
            {"every_schema_is_a_closed_object", t_every_schema_is_a_closed_object},
            {"descriptions_end_as_the_contract_says", t_descriptions_end_as_the_contract_says},
            {"bind_needs_a_context_an_environment_and_a_caller", t_bind_needs_a_context_an_environment_and_a_caller})
