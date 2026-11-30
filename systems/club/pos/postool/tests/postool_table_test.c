#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/pos/postool/tests/ptfx.h"

enum { ARENA_BYTES = 65536, NUMBER_TEXT = 24 };

static _Alignas(64) unsigned char arena_mem[ARENA_BYTES];

static const mcp_tool_t *tool(unsigned index) {
    return &postool_toolset.tools[index];
}

static bool same(core_str_t value, const char *expected) {
    return core_str_eq(value, core_str_from_cstr(expected));
}

static bool contains(core_str_t hay, const char *needle) {
    return core_str_find(hay, core_str_from_cstr(needle)) != CORE_NPOS;
}

static const json_value_t *schema_of(unsigned index, core_arena_t *arena) {
    const json_value_t *root = NULL;
    if (!core_arena_init(arena, arena_mem, sizeof arena_mem)) return NULL;
    if (json_parse(arena, tool(index)->input_schema, NULL, &root, NULL) != JSON_OK) return NULL;
    return root;
}

static bool properties_are(unsigned index, const char *const *names, size_t count) {
    core_arena_t arena;
    const json_value_t *properties = json_obj_get(schema_of(index, &arena), core_str_from_cstr("properties"));
    size_t at;
    if (json_type(properties) != JSON_OBJECT || json_len(properties) != count) return false;
    for (at = 0; at < count; at++) {
        if (!same(json_key_at(properties, at), names[at])) return false;
    }
    return true;
}

static uint64_t schema_maximum(unsigned index, const char *property) {
    core_arena_t arena;
    const json_value_t *properties = json_obj_get(schema_of(index, &arena), core_str_from_cstr("properties"));
    const json_value_t *field = json_obj_get(properties, core_str_from_cstr(property));
    uint64_t maximum = 0;
    if (!json_get_u64(json_obj_get(field, core_str_from_cstr("maximum")), &maximum)) return 0;
    return maximum;
}

static void t_the_toolset_holds_ten_tools_in_contract_order(ctest_t *t) {
    static const char *const names[] = {"list_products",   "list_categories", "add_product",       "update_product",
                                        "remove_product",  "restore_product", "get_product_change", "add_category",
                                        "update_category", "remove_category"};
    unsigned index;
    CHECK_EQ_STR(t, postool_toolset.name, "postool");
    CHECK_EQ_U64(t, postool_toolset.n_tools, PTFX_TOOLS);
    CHECK_EQ_U64(t, postool_toolset.ctx_bytes, sizeof(postool_ctx_t));
    CHECK_EQ_U64(t, sizeof(postool_ctx_t),
                 sizeof(club_env_t) + POS_ITEMS_CAP * sizeof(uint32_t) + POSTOOL_FACTS_CAP * sizeof(ev_t));
    for (index = 0; index < PTFX_TOOLS; index++) CHECK(t, same(tool(index)->name, names[index]));
}

static void t_titles_are_as_the_contract_writes_them(ctest_t *t) {
    CHECK(t, same(tool(PTFX_LIST_PRODUCTS)->title, "List products"));
    CHECK(t, same(tool(PTFX_LIST_CATEGORIES)->title, "List categories"));
    CHECK(t, same(tool(PTFX_ADD_PRODUCT)->title, "Add a product"));
    CHECK(t, same(tool(PTFX_UPDATE_PRODUCT)->title, "Change a product"));
    CHECK(t, same(tool(PTFX_REMOVE_PRODUCT)->title, "Take a product off sale"));
    CHECK(t, same(tool(PTFX_RESTORE_PRODUCT)->title, "Put a product back on sale"));
    CHECK(t, same(tool(PTFX_GET_PRODUCT_CHANGE)->title, "Check product changes"));
    CHECK(t, same(tool(PTFX_ADD_CATEGORY)->title, "Add a category"));
    CHECK(t, same(tool(PTFX_UPDATE_CATEGORY)->title, "Change a category"));
    CHECK(t, same(tool(PTFX_REMOVE_CATEGORY)->title, "Remove a category"));
}

static void t_read_only_tools_declare_read_only_alone(ctest_t *t) {
    CHECK_EQ_U64(t, tool(PTFX_LIST_PRODUCTS)->flags, MCP_TOOL_READ_ONLY);
    CHECK_EQ_U64(t, tool(PTFX_LIST_CATEGORIES)->flags, MCP_TOOL_READ_ONLY);
    CHECK_EQ_U64(t, tool(PTFX_GET_PRODUCT_CHANGE)->flags, MCP_TOOL_READ_ONLY);
}

static void t_write_tools_declare_their_flags(ctest_t *t) {
    CHECK_EQ_U64(t, tool(PTFX_ADD_PRODUCT)->flags, 0);
    CHECK_EQ_U64(t, tool(PTFX_UPDATE_PRODUCT)->flags, MCP_TOOL_IDEMPOTENT);
    CHECK_EQ_U64(t, tool(PTFX_REMOVE_PRODUCT)->flags, MCP_TOOL_DESTRUCTIVE | MCP_TOOL_IDEMPOTENT);
    CHECK_EQ_U64(t, tool(PTFX_RESTORE_PRODUCT)->flags, MCP_TOOL_IDEMPOTENT);
    CHECK_EQ_U64(t, tool(PTFX_ADD_CATEGORY)->flags, 0);
    CHECK_EQ_U64(t, tool(PTFX_UPDATE_CATEGORY)->flags, MCP_TOOL_IDEMPOTENT);
    CHECK_EQ_U64(t, tool(PTFX_REMOVE_CATEGORY)->flags, MCP_TOOL_DESTRUCTIVE | MCP_TOOL_IDEMPOTENT);
}

static void t_every_schema_parses_as_a_closed_object(ctest_t *t) {
    unsigned index;
    for (index = 0; index < PTFX_TOOLS; index++) {
        core_arena_t arena;
        const json_value_t *root = schema_of(index, &arena);
        bool closed = true;
        core_str_t type = {NULL, 0};
        CHECK(t, json_get_str(json_obj_get(root, core_str_from_cstr("type")), &type) && same(type, "object"));
        CHECK(t, json_get_bool(json_obj_get(root, core_str_from_cstr("additionalProperties")), &closed) && !closed);
    }
}

static void t_schema_properties_are_the_arguments_in_order(ctest_t *t) {
    static const char *const products[] = {"category", "search", "include_retired", "offset"};
    static const char *const add[] = {"name", "category", "price_eur", "price_cents", "tax_group", "unit"};
    static const char *const update[] = {"product_id", "name", "category", "price_eur", "price_cents"};
    static const char *const product[] = {"product_id"};
    static const char *const change[] = {"product_id", "offset"};
    CHECK(t, properties_are(PTFX_LIST_PRODUCTS, products, 4));
    CHECK(t, properties_are(PTFX_LIST_CATEGORIES, NULL, 0));
    CHECK(t, properties_are(PTFX_ADD_PRODUCT, add, 6));
    CHECK(t, properties_are(PTFX_UPDATE_PRODUCT, update, 5));
    CHECK(t, properties_are(PTFX_REMOVE_PRODUCT, product, 1));
    CHECK(t, properties_are(PTFX_RESTORE_PRODUCT, product, 1));
    CHECK(t, properties_are(PTFX_GET_PRODUCT_CHANGE, change, 2));
}

static void t_schema_limits_are_the_catalog_constants(ctest_t *t) {
    CHECK_EQ_U64(t, schema_maximum(PTFX_ADD_PRODUCT, "price_cents"), POS_PRICE_MAX_CENTS);
    CHECK_EQ_U64(t, schema_maximum(PTFX_UPDATE_PRODUCT, "price_cents"), POS_PRICE_MAX_CENTS);
    CHECK_EQ_U64(t, schema_maximum(PTFX_LIST_PRODUCTS, "offset"), POS_ITEMS_CAP);
    CHECK_EQ_U64(t, schema_maximum(PTFX_GET_PRODUCT_CHANGE, "offset"), POS_CHANGES_CAP);
}

static const char *limit_text(char *storage, size_t bytes, const char *before, uint64_t number, const char *after) {
    core_buf_t text;
    if (!core_buf_init(&text, storage, bytes)) return "";
    core_buf_put_str(&text, core_str_from_cstr(before));
    core_buf_put_u64(&text, number);
    core_buf_put_str(&text, core_str_from_cstr(after));
    return core_buf_cstr(&text);
}

static void t_described_name_and_price_limits_are_the_catalog_constants(ctest_t *t) {
    char storage[96];
    core_str_t add = tool(PTFX_ADD_PRODUCT)->description;
    core_str_t add_schema = tool(PTFX_ADD_PRODUCT)->input_schema;
    CHECK(t, contains(add, limit_text(storage, sizeof storage, "at most ", POS_NAME_BYTES, " bytes")));
    CHECK(t, contains(add, limit_text(storage, sizeof storage, "about ", POS_NAME_BYTES / 2, " Cyrillic")));
    CHECK(t, contains(add_schema, limit_text(storage, sizeof storage, "1 to ", POS_NAME_BYTES, " bytes")));
    CHECK(t, contains(add_schema, limit_text(storage, sizeof storage, "from 0 to ", POS_PRICE_MAX_CENTS / 100, ",")));
    CHECK(t, contains(tool(PTFX_UPDATE_PRODUCT)->input_schema,
                      limit_text(storage, sizeof storage, "1 to ", POS_NAME_BYTES, " bytes")));
}

static void t_descriptions_say_what_each_tool_does_and_does_not(ctest_t *t) {
    CHECK(t, contains(tool(PTFX_LIST_PRODUCTS)->description, "Changes nothing."));
    CHECK(t, contains(tool(PTFX_LIST_CATEGORIES)->description, "is marked empty. Changes nothing."));
    CHECK(t, contains(tool(PTFX_ADD_PRODUCT)->description, "Not immediate"));
    CHECK(t, contains(tool(PTFX_UPDATE_PRODUCT)->description, "merged into it"));
    CHECK(t, contains(tool(PTFX_REMOVE_PRODUCT)->description, "Undo with restore_product."));
    CHECK(t, contains(tool(PTFX_RESTORE_PRODUCT)->description, "cannot be restored."));
    CHECK(t, contains(tool(PTFX_GET_PRODUCT_CHANGE)->description, "oldest first"));
}

static postool_ctx_t bound_ctx;

static void t_bind_refuses_null_and_copies_the_environment(ctest_t *t) {
    postool_ctx_t *ctx = &bound_ctx;
    club_env_t env;
    memset(&env, 0x5A, sizeof env);
    memset(ctx, 0, sizeof *ctx);
    CHECK(t, !postool_toolset.bind(NULL, &env));
    CHECK(t, !postool_toolset.bind(ctx, NULL));
    CHECK(t, postool_toolset.bind(ctx, &env));
    CHECK_EQ_MEM(t, &ctx->env, sizeof ctx->env, &env, sizeof env);
}

static void t_a_call_without_text_or_error_flag_returns_false(ctest_t *t) {
    core_buf_t text;
    char storage[64];
    bool is_error = false;
    CHECK(t, ptfx_open());
    CHECK(t, core_buf_init(&text, storage, sizeof storage));
    CHECK(t, !tool(PTFX_LIST_CATEGORIES)->call(NULL, NULL, NULL, &is_error));
    CHECK(t, !tool(PTFX_LIST_CATEGORIES)->call(NULL, NULL, &text, NULL));
}

static void t_a_null_context_is_a_missing_catalog(ctest_t *t) {
    core_buf_t text;
    char storage[64];
    bool is_error = false;
    CHECK(t, core_buf_init(&text, storage, sizeof storage));
    CHECK(t, tool(PTFX_LIST_PRODUCTS)->call(NULL, NULL, &text, &is_error));
    CHECK(t, is_error);
    CHECK_EQ_STR(t, core_buf_cstr(&text), "the catalog is not available");
}

static void t_every_tool_says_when_the_catalog_is_not_available(ctest_t *t) {
    unsigned index;
    CHECK(t, ptfx_open());
    ptfx_hide_catalog();
    for (index = 0; index < PTFX_TOOLS; index++) {
        CHECK(t, ptfx_call(index, "{\"product_id\":17}"));
        CHECK(t, ptfx_error());
        CHECK_EQ_STR(t, ptfx_text(), "the catalog is not available");
    }
}

static void t_a_text_buffer_too_small_makes_the_call_fail(ctest_t *t) {
    CHECK(t, ptfx_open());
    ptfx_menu();
    CHECK(t, !ptfx_call_with_text(PTFX_LIST_PRODUCTS, NULL, 40));
    CHECK(t, !ptfx_call_with_text(PTFX_LIST_CATEGORIES, NULL, 16));
    CHECK(t, ptfx_call_with_text(PTFX_LIST_CATEGORIES, "[]", 28));
    CHECK_EQ_STR(t, ptfx_text(), "arguments must be an object");
}

CTEST_SUITE("postool_table",
            {"the_toolset_holds_ten_tools_in_contract_order", t_the_toolset_holds_ten_tools_in_contract_order},
            {"titles_are_as_the_contract_writes_them", t_titles_are_as_the_contract_writes_them},
            {"read_only_tools_declare_read_only_alone", t_read_only_tools_declare_read_only_alone},
            {"write_tools_declare_their_flags", t_write_tools_declare_their_flags},
            {"every_schema_parses_as_a_closed_object", t_every_schema_parses_as_a_closed_object},
            {"schema_properties_are_the_arguments_in_order", t_schema_properties_are_the_arguments_in_order},
            {"schema_limits_are_the_catalog_constants", t_schema_limits_are_the_catalog_constants},
            {"described_name_and_price_limits_are_the_catalog_constants",
             t_described_name_and_price_limits_are_the_catalog_constants},
            {"descriptions_say_what_each_tool_does_and_does_not", t_descriptions_say_what_each_tool_does_and_does_not},
            {"bind_refuses_null_and_copies_the_environment", t_bind_refuses_null_and_copies_the_environment},
            {"a_call_without_text_or_error_flag_returns_false", t_a_call_without_text_or_error_flag_returns_false},
            {"a_null_context_is_a_missing_catalog", t_a_null_context_is_a_missing_catalog},
            {"every_tool_says_when_the_catalog_is_not_available", t_every_tool_says_when_the_catalog_is_not_available},
            {"a_text_buffer_too_small_makes_the_call_fail", t_a_text_buffer_too_small_makes_the_call_fail})
