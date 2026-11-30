#include "systems/club/pos/postool/postool.h"

#include "systems/club/pos/postool/src/postool_internal.h"

static const char list_products_name[] = "list_products";
static const char list_products_title[] = "List products";
static const char list_products_description[] =
    "Lists the products of the bar and door menu as the POS (the point-of-sale system) has them, with changes asked "
    "for here and not yet on the POS shown on top. One line per product: id | name | price including VAT | category "
    "| on sale or retired | sync state (on the POS, change waiting, or last change failed with the POS's reason). An "
    "id is a number (the POS id) or new-N for a product not yet on the POS; both work as product_id in the other "
    "tools. Retired products are listed only with include_retired. The door's entries are a category like the "
    "others. Changes nothing.";
static const char list_products_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"category\":{\"type\":\"string\",\"description\":\"Only products of this category: its name or number as "
    "list_categories shows it; case does not matter.\"},"
    "\"search\":{\"type\":\"string\",\"description\":\"Only products whose name contains this text; case does not "
    "matter for Latin and Cyrillic letters.\"},"
    "\"include_retired\":{\"type\":\"boolean\",\"default\":false,\"description\":\"Also list retired products and "
    "products deleted or gone from the POS.\"},"
    "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":512,\"default\":0,\"description\":\"Skip this many "
    "products of the list. A list cut at the size limit ends with a line that gives the offset of the next "
    "products.\"}},"
    "\"additionalProperties\":false}";

static const char list_categories_name[] = "list_categories";
static const char list_categories_title[] = "List categories";
static const char list_categories_description[] =
    "Lists the menu categories (the POS's item groups): number, name, how many products are on sale and retired, "
    "the tax group and unit a new product of that category gets unless add_product is told otherwise, the order "
    "number and the stand (the bar printer its orders print on) as the POS has them, and whether a change asked for "
    "here is waiting or failed. Changes asked for here and not yet on the POS are shown on top. A category added "
    "here has the number new-N until the POS gives it one; both work as category in the other tools. A category "
    "that holds no product at all is marked empty. Changes nothing.";
static const char list_categories_schema[] = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}";

static const char add_product_name[] = "add_product";
static const char add_product_title[] = "Add a product";
static const char add_product_description[] =
    "Asks the POS to add a new product. Needs name (a short button label, at most 56 bytes: about 28 Cyrillic or 56 "
    "Latin letters), category (name or number from list_categories) and the price including VAT, given either as "
    "price_eur (euro, for example 6.50) or as price_cents (whole cents, for example 650), never both. The tax group "
    "and unit are copied from a product of the same category unless tax_group and unit are given. Not immediate: "
    "the product is marked \"change waiting\" until the POS has accepted it, and its id is new-N until the POS gives "
    "it a number. Refused if a product on sale in that category already has the name (case does not matter). The "
    "category may be one still waiting to be added (new-N): the product then waits until the category is on the "
    "POS.";
static const char add_product_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"name\":{\"type\":\"string\",\"description\":\"Button label, 1 to 56 bytes (about 28 Cyrillic or 56 Latin "
    "letters).\"},"
    "\"category\":{\"type\":\"string\",\"description\":\"Category name or number from list_categories.\"},"
    "\"price_eur\":{\"type\":[\"number\",\"string\"],\"description\":\"Price including VAT in euro, at most two "
    "decimals, from 0 to 1000, for example 6.50. Give this or price_cents.\"},"
    "\"price_cents\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":100000,\"description\":\"Price including VAT "
    "in whole cents, for example 650 for 6.50 EUR. Give this or price_eur.\"},"
    "\"tax_group\":{\"type\":\"integer\",\"minimum\":1,\"description\":\"POS tax group number; by default the one "
    "of a product of the same category.\"},"
    "\"unit\":{\"type\":\"integer\",\"minimum\":1,\"description\":\"POS measure unit number; by default the one of "
    "a product of the same category.\"}},"
    "\"required\":[\"name\",\"category\"],\"additionalProperties\":false}";

static const char update_product_name[] = "update_product";
static const char update_product_title[] = "Change a product";
static const char update_product_description[] =
    "Asks the POS to change a product's name, category or price including VAT. Needs product_id from list_products "
    "and at least one of name, category, price_eur or price_cents (the price in one form only). A new category "
    "replaces all the product's categories. It may be a category still waiting to be added (new-N): the change then "
    "waits until the category is on the POS. Changes asked for while an earlier change of the same product is still "
    "waiting are merged into it. Not immediate: the product is marked \"change waiting\" until the POS has accepted "
    "it. Cannot change the tax group or unit, and cannot take a product off sale (use remove_product).";
static const char update_product_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"product_id\":{\"type\":[\"string\",\"integer\"],\"description\":\"The id from list_products, for example 17 "
    "or new-231.\"},"
    "\"name\":{\"type\":\"string\",\"description\":\"New button label, 1 to 56 bytes.\"},"
    "\"category\":{\"type\":\"string\",\"description\":\"New category: name or number from list_categories.\"},"
    "\"price_eur\":{\"type\":[\"number\",\"string\"],\"description\":\"New price including VAT in euro, at most two "
    "decimals, for example 6.50. Give this or price_cents.\"},"
    "\"price_cents\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":100000,\"description\":\"New price including "
    "VAT in whole cents, for example 650. Give this or price_eur.\"}},"
    "\"required\":[\"product_id\"],\"additionalProperties\":false}";

static const char remove_product_name[] = "remove_product";
static const char remove_product_title[] = "Take a product off sale";
static const char remove_product_description[] =
    "Takes a product off sale: the POS cannot delete products, so this sets its \"sales forbidden\" flag and the "
    "product stays in the list as retired. Undo with restore_product. Needs product_id from list_products. Not "
    "immediate: the product is marked \"change waiting\" until the POS has accepted it. A product added here whose "
    "addition the POS refused is discarded instead, as it never reached the POS.";
static const char product_schema[] =
    "{\"type\":\"object\",\"properties\":{\"product_id\":{\"type\":[\"string\",\"integer\"],\"description\":\"The id "
    "from list_products, for example 17 or new-231.\"}},\"required\":[\"product_id\"],\"additionalProperties\":false}";

static const char restore_product_name[] = "restore_product";
static const char restore_product_title[] = "Put a product back on sale";
static const char restore_product_description[] =
    "Puts a retired product back on sale on the POS. Needs product_id (list_products with include_retired shows "
    "retired products). Not immediate: the product is marked \"change waiting\" until the POS has accepted it. "
    "Refused if another product on sale in the same category has the same name. Products deleted or gone from the "
    "POS cannot be restored.";

static const char get_product_change_name[] = "get_product_change";
static const char get_product_change_title[] = "Check product changes";
static const char get_product_change_description[] =
    "Tells whether changes asked for here have reached the POS. With product_id: the state of that product's change "
    "(waiting, failed with the POS's reason, or none, with whether the last change made here is on the POS or the "
    "POS changed the product itself since) and the values asked for. Without product_id: every change still waiting "
    "or failed, oldest first. To retry a failed change, ask for it again with update_product, remove_product or "
    "restore_product. Changes nothing. Changes of categories are shown by list_categories.";
static const char get_product_change_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"product_id\":{\"type\":[\"string\",\"integer\"],\"description\":\"A product id from list_products; leave out "
    "to list every waiting or failed change.\"},"
    "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":256,\"default\":0,\"description\":\"Without "
    "product_id: skip this many changes. A list cut at the size limit ends with a line that gives the offset of the "
    "next changes.\"}},"
    "\"additionalProperties\":false}";

static const char add_category_name[] = "add_category";
static const char add_category_title[] = "Add a category";
static const char add_category_description[] =
    "Asks the POS to add a menu category (an item group). Needs name (at most 56 bytes: about 28 Cyrillic or 56 "
    "Latin letters); order, the category's order number on the POS from 0 to 9999, is optional (the POS gives 0 "
    "without it). The category gets no stand (bar printer); a stand is set in the POS back office. Not immediate: "
    "the category is marked \"change waiting\" and numbered new-N until the POS has accepted it; products can "
    "already be added to it or moved into it, and they follow it to the POS. Refused if another category already "
    "has the name (case does not matter).";
static const char add_category_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"name\":{\"type\":\"string\",\"description\":\"Category name, 1 to 56 bytes (about 28 Cyrillic or 56 Latin "
    "letters).\"},"
    "\"order\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":9999,\"description\":\"Order number of the category "
    "on the POS, from 0 to 9999; leave out for 0.\"}},"
    "\"required\":[\"name\"],\"additionalProperties\":false}";

static const char update_category_name[] = "update_category";
static const char update_category_title[] = "Change a category";
static const char update_category_description[] =
    "Asks the POS to rename a menu category or change its order number. Needs category (name or number from "
    "list_categories) and at least one of name (at most 56 bytes) and order (from 0 to 9999). The category keeps its "
    "products and everything else it has on the POS. Changes asked for while an earlier change of the same category "
    "is still waiting are merged into it. Not immediate: the category is marked \"change waiting\" until the POS has "
    "accepted it. Refused for a category that has a remark, a picture, accounting codes or a stand on the POS, "
    "because a change sent from here would erase them: change such a category in the POS back office. Refused if "
    "another category already has the new name (case does not matter).";
static const char update_category_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"category\":{\"type\":\"string\",\"description\":\"The category to change: its name or number from "
    "list_categories, for example 5 or new-2.\"},"
    "\"name\":{\"type\":\"string\",\"description\":\"New name, 1 to 56 bytes.\"},"
    "\"order\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":9999,\"description\":\"New order number, from 0 to "
    "9999.\"}},"
    "\"required\":[\"category\"],\"additionalProperties\":false}";

static const char remove_category_name[] = "remove_category";
static const char remove_category_title[] = "Remove a category";
static const char remove_category_description[] =
    "Categories cannot be deleted through the POS's interface for this server: a person deletes an empty category "
    "in the POS back office (Стоки, Артикулни групи). Needs category (name or number from list_categories). For a "
    "category on the POS this changes nothing: it answers whether the category is empty and, if not, lists the "
    "products still in it, which update_product can move to another category (products deleted on the POS can only "
    "be moved in the back office). A category added here whose addition the POS refused is discarded instead, as it "
    "never reached the POS. The discard is immediate.";
static const char remove_category_schema[] =
    "{\"type\":\"object\",\"properties\":{\"category\":{\"type\":\"string\",\"description\":\"The category: its "
    "name or number from list_categories, for example 5 or new-2.\"}},\"required\":[\"category\"],"
    "\"additionalProperties\":false}";

static const mcp_tool_t postool_tools[] = {
    {{list_products_name, sizeof list_products_name - 1u},
     {list_products_title, sizeof list_products_title - 1u},
     {list_products_description, sizeof list_products_description - 1u},
     {list_products_schema, sizeof list_products_schema - 1u},
     postool_tool_list_products,
     MCP_TOOL_READ_ONLY},
    {{list_categories_name, sizeof list_categories_name - 1u},
     {list_categories_title, sizeof list_categories_title - 1u},
     {list_categories_description, sizeof list_categories_description - 1u},
     {list_categories_schema, sizeof list_categories_schema - 1u},
     postool_tool_list_categories,
     MCP_TOOL_READ_ONLY},
    {{add_product_name, sizeof add_product_name - 1u},
     {add_product_title, sizeof add_product_title - 1u},
     {add_product_description, sizeof add_product_description - 1u},
     {add_product_schema, sizeof add_product_schema - 1u},
     postool_tool_add_product,
     0},
    {{update_product_name, sizeof update_product_name - 1u},
     {update_product_title, sizeof update_product_title - 1u},
     {update_product_description, sizeof update_product_description - 1u},
     {update_product_schema, sizeof update_product_schema - 1u},
     postool_tool_update_product,
     MCP_TOOL_IDEMPOTENT},
    {{remove_product_name, sizeof remove_product_name - 1u},
     {remove_product_title, sizeof remove_product_title - 1u},
     {remove_product_description, sizeof remove_product_description - 1u},
     {product_schema, sizeof product_schema - 1u},
     postool_tool_remove_product,
     MCP_TOOL_DESTRUCTIVE | MCP_TOOL_IDEMPOTENT},
    {{restore_product_name, sizeof restore_product_name - 1u},
     {restore_product_title, sizeof restore_product_title - 1u},
     {restore_product_description, sizeof restore_product_description - 1u},
     {product_schema, sizeof product_schema - 1u},
     postool_tool_restore_product,
     MCP_TOOL_IDEMPOTENT},
    {{get_product_change_name, sizeof get_product_change_name - 1u},
     {get_product_change_title, sizeof get_product_change_title - 1u},
     {get_product_change_description, sizeof get_product_change_description - 1u},
     {get_product_change_schema, sizeof get_product_change_schema - 1u},
     postool_tool_get_product_change,
     MCP_TOOL_READ_ONLY},
    {{add_category_name, sizeof add_category_name - 1u},
     {add_category_title, sizeof add_category_title - 1u},
     {add_category_description, sizeof add_category_description - 1u},
     {add_category_schema, sizeof add_category_schema - 1u},
     postool_tool_add_category,
     0},
    {{update_category_name, sizeof update_category_name - 1u},
     {update_category_title, sizeof update_category_title - 1u},
     {update_category_description, sizeof update_category_description - 1u},
     {update_category_schema, sizeof update_category_schema - 1u},
     postool_tool_update_category,
     MCP_TOOL_IDEMPOTENT},
    {{remove_category_name, sizeof remove_category_name - 1u},
     {remove_category_title, sizeof remove_category_title - 1u},
     {remove_category_description, sizeof remove_category_description - 1u},
     {remove_category_schema, sizeof remove_category_schema - 1u},
     postool_tool_remove_category,
     MCP_TOOL_DESTRUCTIVE | MCP_TOOL_IDEMPOTENT},
};

static bool postool_bind(void *ctx, const club_env_t *env) {
    postool_ctx_t *bound = ctx;
    if (bound == NULL || env == NULL) return false;
    bound->env = *env;
    return true;
}

const club_toolset_t postool_toolset = {
    .name = "postool",
    .tools = postool_tools,
    .n_tools = sizeof postool_tools / sizeof postool_tools[0],
    .ctx_bytes = sizeof(postool_ctx_t),
    .bind = postool_bind,
};
