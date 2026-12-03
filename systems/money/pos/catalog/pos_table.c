#include "systems/money/pos/catalog/pos_catalog.h"

const declare_tool pos_rows[POS_TOOLS] = {
    {.name = "list_products",
     .title = "List products",
     .description = "Lists the products of the bar and door menu as the POS (the point-of-sale system) has them, with changes asked for her"
                    "e and not yet on the POS shown on top. One line per product: id | name | price including VAT | category | on sale or r"
                    "etired | sync state (on the POS, change waiting, or last change failed with the POS's reason). An id is a number (the "
                    "POS id) or new-N for a product not yet on the POS; both work as product_id in the other tools. Retired products are li"
                    "sted only with include_retired. The door's entries are a category like the others. Changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"category\":{\"type\":\"string\",\"description\":\"Only products of this categor"
               "y: its name or number as list_categories shows it; case does not matter.\"},\"search\":{\"type\":\"string\",\"descript"
               "ion\":\"Only products whose name contains this text; case does not matter for Latin and Cyrillic letters.\"},\"include"
               "_retired\":{\"type\":\"boolean\",\"default\":false,\"description\":\"Also list retired products and products deleted o"
               "r gone from the POS.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":512,\"default\":0,\"description\":"
               "\"Skip this many products of the list. A list cut at the size limit ends with a line that gives the offset of the next"
               " products.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_categories",
     .title = "List categories",
     .description = "Lists the menu categories (the POS's item groups): number, name, how many products are on sale and retired, the tax gr"
                    "oup and unit a new product of that category gets unless add_product is told otherwise, the order number and the stand "
                    "(the bar printer its orders print on) as the POS has them, and whether a change asked for here is waiting or failed. C"
                    "hanges asked for here and not yet on the POS are shown on top. A category added here has the number new-N until the PO"
                    "S gives it one; both work as category in the other tools. A category that holds no product at all is marked empty. Cha"
                    "nges nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "add_product",
     .title = "Add a product",
     .description = "Asks the POS to add a new product. Needs name (a short button label, at most 56 bytes: about 28 Cyrillic or 56 Latin l"
                    "etters), category (name or number from list_categories) and the price including VAT, given either as price_eur (euro, "
                    "for example 6.50) or as price_cents (whole cents, for example 650), never both. The tax group and unit are copied from"
                    " a product of the same category unless tax_group and unit are given. Not immediate: the product is marked \"change wai"
                    "ting\" until the POS has accepted it, and its id is new-N until the POS gives it a number. Refused if a product on sal"
                    "e in that category already has the name (case does not matter). The category may be one still waiting to be added (new"
                    "-N): the product then waits until the category is on the POS.",
     .schema = "{\"type\":\"object\",\"properties\":{\"name\":{\"type\":\"string\",\"description\":\"Button label, 1 to 56 bytes (abou"
               "t 28 Cyrillic or 56 Latin letters).\"},\"category\":{\"type\":\"string\",\"description\":\"Category name or number fro"
               "m list_categories.\"},\"price_eur\":{\"type\":[\"number\",\"string\"],\"description\":\"Price including VAT in euro, a"
               "t most two decimals, from 0 to 1000, for example 6.50. Give this or price_cents.\"},\"price_cents\":{\"type\":\"intege"
               "r\",\"minimum\":0,\"maximum\":100000,\"description\":\"Price including VAT in whole cents, for example 650 for 6.50 EU"
               "R. Give this or price_eur.\"},\"tax_group\":{\"type\":\"integer\",\"minimum\":1,\"description\":\"POS tax group number"
               "; by default the one of a product of the same category.\"},\"unit\":{\"type\":\"integer\",\"minimum\":1,\"description"
               "\":\"POS measure unit number; by default the one of a product of the same category.\"}},\"required\":[\"name\",\"categ"
               "ory\"],\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "update_product",
     .title = "Change a product",
     .description = "Asks the POS to change a product's name, category or price including VAT. Needs product_id from list_products and at l"
                    "east one of name, category, price_eur or price_cents (the price in one form only). A new category replaces all the pro"
                    "duct's categories. It may be a category still waiting to be added (new-N): the change then waits until the category is"
                    " on the POS. Changes asked for while an earlier change of the same product is still waiting are merged into it. Not im"
                    "mediate: the product is marked \"change waiting\" until the POS has accepted it. Cannot change the tax group or unit, "
                    "and cannot take a product off sale (use remove_product).",
     .schema = "{\"type\":\"object\",\"properties\":{\"product_id\":{\"type\":[\"string\",\"integer\"],\"description\":\"The id from l"
               "ist_products, for example 17 or new-231.\"},\"name\":{\"type\":\"string\",\"description\":\"New button label, 1 to 56 "
               "bytes.\"},\"category\":{\"type\":\"string\",\"description\":\"New category: name or number from list_categories.\"},\""
               "price_eur\":{\"type\":[\"number\",\"string\"],\"description\":\"New price including VAT in euro, at most two decimals,"
               " for example 6.50. Give this or price_cents.\"},\"price_cents\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":100000"
               ",\"description\":\"New price including VAT in whole cents, for example 650. Give this or price_eur.\"}},\"required\":["
               "\"product_id\"],\"additionalProperties\":false}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "remove_product",
     .title = "Take a product off sale",
     .description = "Takes a product off sale: the POS cannot delete products, so this sets its \"sales forbidden\" flag and the product st"
                    "ays in the list as retired. Undo with restore_product. Needs product_id from list_products. Not immediate: the product"
                    " is marked \"change waiting\" until the POS has accepted it. A product added here whose addition the POS refused is di"
                    "scarded instead, as it never reached the POS.",
     .schema = "{\"type\":\"object\",\"properties\":{\"product_id\":{\"type\":[\"string\",\"integer\"],\"description\":\"The id from l"
               "ist_products, for example 17 or new-231.\"}},\"required\":[\"product_id\"],\"additionalProperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE | DECLARE_IDEMPOTENT},
    {.name = "restore_product",
     .title = "Put a product back on sale",
     .description = "Puts a retired product back on sale on the POS. Needs product_id (list_products with include_retired shows retired pro"
                    "ducts). Not immediate: the product is marked \"change waiting\" until the POS has accepted it. Refused if another prod"
                    "uct on sale in the same category has the same name. Products deleted or gone from the POS cannot be restored.",
     .schema = "{\"type\":\"object\",\"properties\":{\"product_id\":{\"type\":[\"string\",\"integer\"],\"description\":\"The id from l"
               "ist_products, for example 17 or new-231.\"}},\"required\":[\"product_id\"],\"additionalProperties\":false}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "get_product_change",
     .title = "Check product changes",
     .description = "Tells whether changes asked for here have reached the POS. With product_id: the state of that product's change (waitin"
                    "g, failed with the POS's reason, or none, with whether the last change made here is on the POS or the POS changed the "
                    "product itself since) and the values asked for. Without product_id: every change still waiting or failed, oldest first"
                    ". To retry a failed change, ask for it again with update_product, remove_product or restore_product. Changes nothing. "
                    "Changes of categories are shown by list_categories.",
     .schema = "{\"type\":\"object\",\"properties\":{\"product_id\":{\"type\":[\"string\",\"integer\"],\"description\":\"A product id "
               "from list_products; leave out to list every waiting or failed change.\"},\"offset\":{\"type\":\"integer\",\"minimum\":"
               "0,\"maximum\":256,\"default\":0,\"description\":\"Without product_id: skip this many changes. A list cut at the size l"
               "imit ends with a line that gives the offset of the next changes.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "add_category",
     .title = "Add a category",
     .description = "Asks the POS to add a menu category (an item group). Needs name (at most 56 bytes: about 28 Cyrillic or 56 Latin lette"
                    "rs); order, the category's order number on the POS from 0 to 9999, is optional (the POS gives 0 without it). The categ"
                    "ory gets no stand (bar printer); a stand is set in the POS back office. Not immediate: the category is marked \"change"
                    " waiting\" and numbered new-N until the POS has accepted it; products can already be added to it or moved into it, and"
                    " they follow it to the POS. Refused if another category already has the name (case does not matter).",
     .schema = "{\"type\":\"object\",\"properties\":{\"name\":{\"type\":\"string\",\"description\":\"Category name, 1 to 56 bytes (abo"
               "ut 28 Cyrillic or 56 Latin letters).\"},\"order\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":9999,\"description\""
               ":\"Order number of the category on the POS, from 0 to 9999; leave out for 0.\"}},\"required\":[\"name\"],\"additionalP"
               "roperties\":false}",
     .annotations = 0},
    {.name = "update_category",
     .title = "Change a category",
     .description = "Asks the POS to rename a menu category or change its order number. Needs category (name or number from list_categories"
                    ") and at least one of name (at most 56 bytes) and order (from 0 to 9999). The category keeps its products and everythi"
                    "ng else it has on the POS. Changes asked for while an earlier change of the same category is still waiting are merged "
                    "into it. Not immediate: the category is marked \"change waiting\" until the POS has accepted it. Refused for a categor"
                    "y that has a remark, a picture, accounting codes or a stand on the POS, because a change sent from here would erase th"
                    "em: change such a category in the POS back office. Refused if another category already has the new name (case does not"
                    " matter).",
     .schema = "{\"type\":\"object\",\"properties\":{\"category\":{\"type\":\"string\",\"description\":\"The category to change: its n"
               "ame or number from list_categories, for example 5 or new-2.\"},\"name\":{\"type\":\"string\",\"description\":\"New nam"
               "e, 1 to 56 bytes.\"},\"order\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":9999,\"description\":\"New order number"
               ", from 0 to 9999.\"}},\"required\":[\"category\"],\"additionalProperties\":false}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "remove_category",
     .title = "Remove a category",
     .description = "Categories cannot be deleted through the POS's interface for this server: a person deletes an empty category in the PO"
                    "S back office (\320\241\321\202\320\276\320\272\320\270, \320\220\321\200\321\202\320\270\320\272\321\203\320\273\320"
                    "\275\320\270 \320\263\321\200\321\203\320\277\320\270). Needs category (name or number from list_categories). For a ca"
                    "tegory on the POS this changes nothing: it answers whether the category is empty and, if not, lists the products still"
                    " in it, which update_product can move to another category (products deleted on the POS can only be moved in the back o"
                    "ffice). A category added here whose addition the POS refused is discarded instead, as it never reached the POS. The di"
                    "scard is immediate.",
     .schema = "{\"type\":\"object\",\"properties\":{\"category\":{\"type\":\"string\",\"description\":\"The category: its name or num"
               "ber from list_categories, for example 5 or new-2.\"}},\"required\":[\"category\"],\"additionalProperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE | DECLARE_IDEMPOTENT}
};

const declare_table pos_table = {
    .tools = pos_rows,
    .tool_count = POS_TOOLS,
};
