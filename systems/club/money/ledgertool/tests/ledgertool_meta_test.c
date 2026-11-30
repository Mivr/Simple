#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/money/ledgertool/tests/ltfx.h"

enum { ARENA_BYTES = 131072, PHRASE_CAP = 256 };

static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];
static char g_phrase[PHRASE_CAP];
static char g_tool_text[8192];

typedef struct {
    const char *name;
    const char *title;
    uint8_t flags;
} expected_tool_t;

static const expected_tool_t expected_tools[] = {
    {"list_cash_ledger", "List the cash ledger", MCP_TOOL_READ_ONLY},
    {"get_cash_balance", "Get the cash balance", MCP_TOOL_READ_ONLY},
    {"get_cash_summary", "Summarize the cash ledger", MCP_TOOL_READ_ONLY},
    {"list_cash_counts", "List cash counts", MCP_TOOL_READ_ONLY},
    {"add_cash_entry", "Add a cash entry", 0},
    {"void_cash_entry", "Void a cash entry", MCP_TOOL_DESTRUCTIVE},
    {"record_cash_count", "Record a cash count", 0},
    {"book_till_cash", "Book a night's till cash", 0},
};

static const mcp_tool_t *tool(size_t at) {
    return &ledgertool_toolset.tools[at];
}

static const char *text_of(core_str_t value) {
    size_t n = value.len < sizeof g_tool_text - 1u ? value.len : sizeof g_tool_text - 1u;
    memcpy(g_tool_text, value.ptr, n);
    g_tool_text[n] = 0;
    return g_tool_text;
}

static const char *phrase(const char *before, uint64_t number, const char *after) {
    core_buf_t out;
    if (!core_buf_init(&out, g_phrase, sizeof g_phrase)) return "";
    core_buf_put_str(&out, core_str_from_cstr(before));
    core_buf_put_u64(&out, number);
    core_buf_put_str(&out, core_str_from_cstr(after));
    return core_buf_cstr(&out);
}

static bool says(size_t at, const char *wanted) {
    return strstr(text_of(tool(at)->description), wanted) != NULL;
}

static const json_value_t *schema(size_t at, core_arena_t *arena) {
    const json_value_t *root = NULL;
    if (!core_arena_init(arena, g_arena_memory, sizeof g_arena_memory)) return NULL;
    if (json_parse(arena, tool(at)->input_schema, NULL, &root, NULL) != JSON_OK) return NULL;
    return root;
}

static const json_value_t *field(const json_value_t *value, const char *name) {
    return json_obj_get(value, core_str_from_cstr(name));
}

static uint64_t maximum_of(size_t at, const char *property) {
    core_arena_t arena;
    uint64_t number = 0;
    const json_value_t *root = schema(at, &arena);
    if (!json_get_u64(field(field(field(root, "properties"), property), "maximum"), &number)) return UINT64_MAX;
    return number;
}

static void t_the_toolset_is_cash_with_eight_tools_in_order(ctest_t *t) {
    size_t at;
    CHECK(t, strcmp(ledgertool_toolset.name, "cash") == 0);
    CHECK_EQ_U64(t, ledgertool_toolset.n_tools, 8);
    CHECK_EQ_U64(t, ledgertool_toolset.ctx_bytes, sizeof(ledgertool_ctx_t));
    for (at = 0; at < 8; at++) {
        CHECK_EQ_STR(t, text_of(tool(at)->name), expected_tools[at].name);
        CHECK_EQ_STR(t, text_of(tool(at)->title), expected_tools[at].title);
        CHECK_EQ_U64(t, tool(at)->flags, expected_tools[at].flags);
        CHECK(t, tool(at)->call != NULL);
    }
}

static void t_read_tools_say_they_change_nothing_and_writes_say_where(ctest_t *t) {
    size_t at;
    for (at = 0; at < 4; at++) CHECK(t, says(at, "Reads only; changes nothing."));
    for (at = 4; at < 8; at++) CHECK(t, says(at, "The change is immediate and lives only in this system"));
}

static void t_every_schema_is_a_closed_json_object(ctest_t *t) {
    size_t at;
    for (at = 0; at < 8; at++) {
        core_arena_t arena;
        const json_value_t *root = schema(at, &arena);
        bool closed = true;
        CHECK(t, json_type(root) == JSON_OBJECT);
        CHECK(t, json_get_bool(field(root, "additionalProperties"), &closed) && !closed);
        CHECK(t, json_type(field(root, "properties")) == JSON_OBJECT);
    }
}

static void t_descriptions_state_the_limits_of_the_constants(ctest_t *t) {
    CHECK(t, says(0, phrase("at most ", LEDGERTOOL_RANGE_MAX_NIGHTS, " nights")));
    CHECK(t, says(0, phrase("from_date to ", LEDGERTOOL_DEFAULT_NIGHTS - 1, " nights before to_date")));
    CHECK(t, says(2, phrase("at most ", LEDGERTOOL_RANGE_MAX_NIGHTS, " nights")));
    CHECK(t, says(3, phrase("at most ", LEDGERTOOL_RANGE_MAX_NIGHTS, " nights")));
    CHECK(t, says(3, phrase("from_date to ", LEDGERTOOL_RANGE_MAX_NIGHTS - 1, " nights before it")));
    CHECK(t, says(4, phrase("at most ", LEDGER_ENTRY_MAX_CENTS / 100, ")")));
    CHECK(t, says(4, phrase("at most ", LEDGER_COUNTERPARTY_MAX, " bytes: about 16 Cyrillic or 32 Latin letters")));
    CHECK(t, says(4, phrase("at most ", LEDGER_NOTE_MAX, " bytes")));
    CHECK(t, says(5, phrase("at most ", LEDGER_REASON_MAX, " bytes: about 26 Cyrillic or 52 Latin letters")));
    CHECK(t, says(6, phrase("(0 to ", LEDGER_PIECES_MAX, ")")));
    CHECK(t, says(6, phrase("at most ", LEDGER_COUNT_MAX_CENTS / 100, " in all")));
    CHECK(t, says(6, phrase("A note (at most ", LEDGER_NOTE_MAX, " bytes)")));
}

static void t_schema_limits_are_the_constants(ctest_t *t) {
    CHECK_EQ_U64(t, maximum_of(0, "offset"), LEDGER_LINES_CAP);
    CHECK_EQ_U64(t, maximum_of(2, "offset"), LEDGERTOOL_RANGE_MAX_NIGHTS);
    CHECK_EQ_U64(t, maximum_of(3, "offset"), LEDGER_COUNTS_CAP);
    CHECK_EQ_U64(t, maximum_of(4, "amount"), LEDGER_ENTRY_MAX_CENTS / 100);
    CHECK_EQ_U64(t, maximum_of(4, "replaces_entry_id"), LEDGER_ENTRIES_CAP);
    CHECK_EQ_U64(t, maximum_of(5, "entry_id"), LEDGER_ENTRIES_CAP);
    CHECK_EQ_U64(t, maximum_of(6, "coins"), LEDGER_COUNT_MAX_CENTS / 100);
    CHECK_EQ_U64(t, maximum_of(6, "total"), LEDGER_COUNT_MAX_CENTS / 100);
}

static void t_the_pieces_schema_lists_every_denomination(ctest_t *t) {
    core_arena_t arena;
    const json_value_t *pieces = field(field(field(schema(6, &arena), "properties"), "pieces"), "properties");
    size_t at;
    CHECK_EQ_U64(t, json_len(pieces), LEDGER_DENOMINATIONS);
    for (at = 0; at < LEDGER_DENOMINATIONS; at++) {
        uint64_t maximum = 0;
        const json_value_t *piece = field(pieces, phrase("", (uint64_t)ledger_denomination_cents[at] / 100u, ""));
        CHECK(t, json_get_u64(field(piece, "maximum"), &maximum));
        CHECK_EQ_U64(t, maximum, LEDGER_PIECES_MAX);
    }
}

static void t_schema_text_limits_match_the_argument_checks(ctest_t *t) {
    CHECK(t, strstr(text_of(tool(4)->input_schema), phrase("1 to ", LEDGER_COUNTERPARTY_MAX, " bytes")) != NULL);
    CHECK(t, strstr(text_of(tool(4)->input_schema), phrase("1 to ", LEDGER_NOTE_MAX, " bytes")) != NULL);
    CHECK(t, strstr(text_of(tool(5)->input_schema), phrase("1 to ", LEDGER_REASON_MAX, " bytes")) != NULL);
    CHECK(t, strstr(text_of(tool(6)->input_schema), phrase("at most ", LEDGER_NOTE_MAX, " bytes")) != NULL);
    CHECK(t, strstr(text_of(tool(0)->input_schema), phrase("at most ", LEDGERTOOL_RANGE_MAX_NIGHTS - 1, " days")) !=
             NULL);
}

CTEST_SUITE("ledgertool_meta",
            {"the_toolset_is_cash_with_eight_tools_in_order", t_the_toolset_is_cash_with_eight_tools_in_order},
            {"read_tools_say_they_change_nothing_and_writes_say_where",
             t_read_tools_say_they_change_nothing_and_writes_say_where},
            {"every_schema_is_a_closed_json_object", t_every_schema_is_a_closed_json_object},
            {"descriptions_state_the_limits_of_the_constants", t_descriptions_state_the_limits_of_the_constants},
            {"schema_limits_are_the_constants", t_schema_limits_are_the_constants},
            {"the_pieces_schema_lists_every_denomination", t_the_pieces_schema_lists_every_denomination},
            {"schema_text_limits_match_the_argument_checks", t_schema_text_limits_match_the_argument_checks})
