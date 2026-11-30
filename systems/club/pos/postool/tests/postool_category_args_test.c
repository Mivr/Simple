#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/pos/postool/tests/ptfx.h"

enum { ARENA_BYTES = 65536 };

static const char name_rule[] =
    "name must be 1 to 56 bytes of text (about 28 Cyrillic or 56 Latin letters) without control characters";
static const char order_rule[] = "order must be a whole number from 0 to 9999";
static const char unknown_category[] = "unknown category; list_categories shows them";

static _Alignas(64) unsigned char arena_mem[ARENA_BYTES];

static void expect_error(ctest_t *t, unsigned tool, const char *args, const char *text) {
    size_t logged = ptfx_logged();
    CHECK(t, ptfx_call(tool, args));
    CHECK(t, ptfx_error());
    CHECK_EQ_STR(t, ptfx_text(), text);
    CHECK_EQ_U64(t, ptfx_logged(), logged);
}

static void open_listed_menu(ctest_t *t) {
    CHECK(t, ptfx_open());
    ptfx_menu();
    ptfx_list_menu();
    CHECK_EQ_U64(t, ptfx_failures(), 0);
}

static const mcp_tool_t *tool(unsigned index) {
    return &postool_toolset.tools[index];
}

static const json_value_t *property(unsigned index, const char *name) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    if (!core_arena_init(&arena, arena_mem, sizeof arena_mem)) return NULL;
    if (json_parse(&arena, tool(index)->input_schema, NULL, &root, NULL) != JSON_OK) return NULL;
    return json_obj_get(json_obj_get(root, core_str_from_cstr("properties")), core_str_from_cstr(name));
}

static bool property_at(unsigned index, size_t at, const char *name) {
    core_arena_t arena;
    const json_value_t *root = NULL, *properties;
    if (!core_arena_init(&arena, arena_mem, sizeof arena_mem)) return false;
    if (json_parse(&arena, tool(index)->input_schema, NULL, &root, NULL) != JSON_OK) return false;
    properties = json_obj_get(root, core_str_from_cstr("properties"));
    return core_str_eq(json_key_at(properties, at), core_str_from_cstr(name));
}

static uint64_t maximum_of(unsigned index, const char *name) {
    uint64_t maximum = 0;
    if (!json_get_u64(json_obj_get(property(index, name), core_str_from_cstr("maximum")), &maximum)) return 0;
    return maximum;
}

static bool says(unsigned index, const char *words) {
    return core_str_find(tool(index)->description, core_str_from_cstr(words)) != CORE_NPOS;
}

static void t_the_category_schemas_list_the_arguments_in_order(ctest_t *t) {
    CHECK(t, property_at(PTFX_ADD_CATEGORY, 0, "name") && property_at(PTFX_ADD_CATEGORY, 1, "order"));
    CHECK(t, property(PTFX_ADD_CATEGORY, "category") == NULL);
    CHECK(t, property_at(PTFX_UPDATE_CATEGORY, 0, "category") && property_at(PTFX_UPDATE_CATEGORY, 1, "name"));
    CHECK(t, property_at(PTFX_UPDATE_CATEGORY, 2, "order"));
    CHECK(t, property_at(PTFX_REMOVE_CATEGORY, 0, "category") && !property_at(PTFX_REMOVE_CATEGORY, 1, "name"));
    CHECK_EQ_U64(t, maximum_of(PTFX_ADD_CATEGORY, "order"), POS_CATEGORY_ORDER_MAX);
    CHECK_EQ_U64(t, maximum_of(PTFX_UPDATE_CATEGORY, "order"), POS_CATEGORY_ORDER_MAX);
}

static void t_the_category_descriptions_say_what_happens(ctest_t *t) {
    CHECK(t, says(PTFX_ADD_CATEGORY, "Not immediate"));
    CHECK(t, says(PTFX_ADD_CATEGORY, "at most 56 bytes: about 28 Cyrillic or 56 Latin letters"));
    CHECK(t, says(PTFX_ADD_CATEGORY, "from 0 to 9999"));
    CHECK(t, says(PTFX_UPDATE_CATEGORY, "merged into it"));
    CHECK(t, says(PTFX_UPDATE_CATEGORY, "a remark, a picture, accounting codes or a stand"));
    CHECK(t, says(PTFX_REMOVE_CATEGORY, "cannot be deleted through the POS's interface"));
    CHECK(t, says(PTFX_REMOVE_CATEGORY, "(Стоки, Артикулни групи)"));
    CHECK(t, says(PTFX_ADD_PRODUCT, "The category may be one still waiting to be added (new-N)"));
    CHECK(t, says(PTFX_UPDATE_PRODUCT, "categories. It may be a category still waiting to be added (new-N)"));
    CHECK(t, says(PTFX_GET_PRODUCT_CHANGE, "Changes of categories are shown by list_categories."));
}

static void t_add_category_checks_name_then_order(ctest_t *t) {
    open_listed_menu(t);
    expect_error(t, PTFX_ADD_CATEGORY, "{\"title\":\"Beer\"}", "unknown argument; the arguments are name and order");
    expect_error(t, PTFX_ADD_CATEGORY, NULL, "name is required");
    expect_error(t, PTFX_ADD_CATEGORY, "{\"order\":-1}", "name is required");
    expect_error(t, PTFX_ADD_CATEGORY, "{\"name\":\"\",\"order\":-1}", name_rule);
    expect_error(t, PTFX_ADD_CATEGORY, "{\"name\":5}", name_rule);
    expect_error(t, PTFX_ADD_CATEGORY, "{\"name\":\"Bad\\u0001name\"}", name_rule);
    expect_error(t, PTFX_ADD_CATEGORY, "{\"name\":\"123456789012345678901234567890123456789012345678901234567\"}",
                 name_rule);
}

static void t_an_order_is_a_whole_number_up_to_the_limit(ctest_t *t) {
    static const char *const refused[] = {"-1", "10000", "1.5", "1.0", "1e2", "\"3\"", "null", "true", "99999"};
    static const char *const prefix = "{\"name\":\"Beer\",\"order\":";
    char storage[96];
    size_t index;
    open_listed_menu(t);
    for (index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        core_buf_t args;
        CHECK(t, core_buf_init(&args, storage, sizeof storage));
        core_buf_put_str(&args, core_str_from_cstr(prefix));
        core_buf_put_str(&args, core_str_from_cstr(refused[index]));
        core_buf_put_char(&args, '}');
        expect_error(t, PTFX_ADD_CATEGORY, core_buf_cstr(&args), order_rule);
        expect_error(t, PTFX_UPDATE_CATEGORY, "{\"category\":\"5\",\"order\":10000}", order_rule);
    }
    CHECK(t, ptfx_call(PTFX_ADD_CATEGORY, "{\"name\":\"Beer\",\"order\":9999}"));
    CHECK_EQ_STR(t, ptfx_text(), "Requested; not yet on the POS.\nnew-1 | Beer | 0 on sale, 0 retired | no defaults | "
                                 "order 9999 | no stand | change waiting | empty");
    CHECK(t, ptfx_call(PTFX_UPDATE_CATEGORY, "{\"category\":\"5\",\"order\":0}"));
    CHECK(t, !ptfx_error());
}

static void t_update_category_checks_arguments_then_cross_rules_then_lookups(ctest_t *t) {
    open_listed_menu(t);
    expect_error(t, PTFX_UPDATE_CATEGORY, "{\"group\":\"5\"}",
                 "unknown argument; the arguments are category, name and order");
    expect_error(t, PTFX_UPDATE_CATEGORY, "{}", "category is required");
    expect_error(t, PTFX_UPDATE_CATEGORY, "{\"name\":\"Beer\"}", "category is required");
    expect_error(t, PTFX_UPDATE_CATEGORY, "{\"category\":5,\"name\":\"\"}", "category must be a string");
    expect_error(t, PTFX_UPDATE_CATEGORY, "{\"category\":\"Nope\",\"name\":\"\"}", name_rule);
    expect_error(t, PTFX_UPDATE_CATEGORY, "{\"category\":\"Nope\",\"name\":\"Beer\",\"order\":-2}", order_rule);
    expect_error(t, PTFX_UPDATE_CATEGORY, "{\"category\":\"Nope\"}", "give at least one of name and order");
    expect_error(t, PTFX_UPDATE_CATEGORY, "{\"category\":\"Nope\",\"name\":\"Beer\"}", unknown_category);
}

static void t_remove_category_checks_its_one_argument(ctest_t *t) {
    open_listed_menu(t);
    expect_error(t, PTFX_REMOVE_CATEGORY, "{\"name\":\"Cocktails\"}", "unknown argument; the arguments are category");
    expect_error(t, PTFX_REMOVE_CATEGORY, NULL, "category is required");
    expect_error(t, PTFX_REMOVE_CATEGORY, "{\"category\":5}", "category must be a string");
    expect_error(t, PTFX_REMOVE_CATEGORY, "{\"category\":\"Nope\"}", unknown_category);
}

static void t_a_category_is_named_by_name_then_new_key_then_number(ctest_t *t) {
    static const char summer[] = "1 product.\nnew-8 | Ледена вода | 3.00 EUR | Лятно меню | on sale | change waiting";
    open_listed_menu(t);
    CHECK(t, ptfx_call(PTFX_ADD_CATEGORY, "{\"name\":\"Лятно меню\"}"));
    CHECK(t, ptfx_call(PTFX_ADD_PRODUCT, "{\"name\":\"Ледена вода\",\"category\":\"new-1\",\"price_cents\":300,"
                                         "\"tax_group\":2,\"unit\":1}"));
    CHECK(t, ptfx_call(PTFX_LIST_PRODUCTS, "{\"category\":\"лятно МЕНЮ\"}"));
    CHECK_EQ_STR(t, ptfx_text(), summer);
    CHECK(t, ptfx_call(PTFX_LIST_PRODUCTS, "{\"category\":\"new-1\"}"));
    CHECK_EQ_STR(t, ptfx_text(), summer);
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"category\":\"new-01\"}", unknown_category);
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"category\":\"new-0\"}", unknown_category);
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"category\":\"new-\"}", unknown_category);
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"category\":\"new-2\"}", unknown_category);
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"category\":\"new-12345678901\"}", unknown_category);
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"category\":\"2147483649\"}", unknown_category);
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"category\":\"NEW-1\"}", unknown_category);
}

static void t_a_category_named_like_new_wins_over_the_key(ctest_t *t) {
    open_listed_menu(t);
    CHECK(t, ptfx_call(PTFX_ADD_CATEGORY, "{\"name\":\"Лятно меню\"}"));
    CHECK(t, ptfx_call(PTFX_ADD_CATEGORY, "{\"name\":\"new-1\"}"));
    CHECK(t, ptfx_call(PTFX_REMOVE_CATEGORY, "{\"category\":\"new-1\"}"));
    CHECK(t, core_str_starts_with(core_str_from_cstr(ptfx_text()),
                                  core_str_from_cstr("Refused: category new-2 (new-1) is still waiting")));
}

CTEST_SUITE("postool_category_args",
            {"the_category_schemas_list_the_arguments_in_order", t_the_category_schemas_list_the_arguments_in_order},
            {"the_category_descriptions_say_what_happens", t_the_category_descriptions_say_what_happens},
            {"add_category_checks_name_then_order", t_add_category_checks_name_then_order},
            {"an_order_is_a_whole_number_up_to_the_limit", t_an_order_is_a_whole_number_up_to_the_limit},
            {"update_category_checks_arguments_then_cross_rules_then_lookups",
             t_update_category_checks_arguments_then_cross_rules_then_lookups},
            {"remove_category_checks_its_one_argument", t_remove_category_checks_its_one_argument},
            {"a_category_is_named_by_name_then_new_key_then_number",
             t_a_category_is_named_by_name_then_new_key_then_number},
            {"a_category_named_like_new_wins_over_the_key", t_a_category_named_like_new_wins_over_the_key})
