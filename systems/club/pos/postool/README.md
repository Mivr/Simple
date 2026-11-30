# postool: the menu tools of the POS

The tool module of the `pos` subsystem. Ten MCP tools let staff read the bar and door menu that `catalog`
mirrors from the point-of-sale system (the POS) and ask for changes to products and categories, which `catalog`
records until an adapter has pushed them. The contracts are `plan/wave2/pos.md` section 11 and, for categories,
`plan/wave2/categories.md` section 12; `plan/wave2.md` sections 8 and 11 win where they differ (rulings 12, 13, 16
and 36). Pure: no allocation, no mutable statics, no I/O; every call reads
`CLUB_SLICE_POS` through `club_slice` and writes through `club_submit`.

`postool_toolset` holds the tools in this order, which only ever grows at its end (the index of a tool is in the
log); `bind` copies the `club_env_t` into `postool_ctx_t.env` and is
false for a NULL argument. Following ruling 33, the context also holds the working memory of one call, because a
function frame may not pass 512 bytes: `keys` (the sorted keys of `pos_list`, the change ids of `pos_changes`, and
the category refs of `pos_group_list`)
and `facts` (the facts `club_submit` copies back). Each call writes them before it reads them; nothing in them is
relied on between calls, so the root may carve the context from any static memory of `ctx_bytes` (2,856 bytes on
64-bit).

| tool | flags | arguments, in schema order | command |
|---|---|---|---|
| `list_products` | read-only | `category`, `search`, `include_retired`, `offset` | none |
| `list_categories` | read-only | none | none |
| `add_product` | none | `name`*, `category`*, `price_eur`, `price_cents`, `tax_group`, `unit` | `pos.request_add` |
| `update_product` | idempotent | `product_id`*, `name`, `category`, `price_eur`, `price_cents` | `pos.request_change` |
| `remove_product` | destructive, idempotent | `product_id`* | `pos.request_change`, SALES, forbid 1 |
| `restore_product` | idempotent | `product_id`* | `pos.request_change`, SALES, forbid 0 |
| `get_product_change` | read-only | `product_id`, `offset` | none |
| `add_category` | none | `name`*, `order` | `pos.request_category_add` |
| `update_category` | idempotent | `category`*, `name`, `order` | `pos.request_category_change` |
| `remove_category` | destructive, idempotent | `category`* | `pos.request_category_discard`, only for a refused add |

`*` required. A read-only tool declares `MCP_TOOL_READ_ONLY` alone.

## Arguments

Checked in this order; the first failure is the tool error (`is_error` true, the text below) and nothing is submitted.

1. `args` NULL is `{}`; anything else that is not an object: `arguments must be an object`.
2. A key not in the schema: `unknown argument; the arguments are a, b and c` (schema order), or
   `unknown argument; this tool takes no arguments` for `list_categories`.
3. Each argument in schema order; a missing required one is `<name> is required`.
4. Cross rules: both price forms; no price for an add; no field for an update (`give at least one of name and
   order` for `update_category`).
5. Lookups: `product_id`, then `category`.

| argument | accepted | otherwise |
|---|---|---|
| `product_id` | `"17"` (1 to 10 digits, no leading 0, at most 4294967295: a POS id), `"new-231"` (same digits: a key), JSON integer 1..4294967295 | `product_id must be an id from list_products, for example 17 or new-231`; no such item: `unknown product_id; list_products shows the ids` |
| `category` | a string: the lowest category, not gone, whose view name is fold-equal; else `new-<digits>` (no leading 0) naming a category key; else 1 to 10 digits naming the outside id of a category (gone ones too) | not a string: `category must be a string`; `unknown category; list_categories shows them` |
| `name` | a string, ASCII whitespace trimmed, then 1 to `POS_NAME_BYTES` bytes, no byte below 0x20, no 0x7F | `name must be 1 to 56 bytes of text (about 28 Cyrillic or 56 Latin letters) without control characters` |
| `price_eur` | a string, or a number by its source text, `[0-9]{1,4}(\.[0-9]{1,2})?`, at most 1000.00 | `price_eur must be euro with at most two decimals, from 0 to 1000, for example 6.50` |
| `price_cents` | a JSON integer, source text `[0-9]{1,6}`, 0..`POS_PRICE_MAX_CENTS` | `price_cents must be whole cents from 0 to 100000, for example 650 for 6.50 EUR` |
| `tax_group`, `unit` | JSON integers 1..4294967295 | `tax_group must be a positive integer` / `unit must be a positive integer` |
| `search` | a string, trimmed, 1 to 56 bytes | `search must be 1 to 56 bytes of text` |
| `include_retired` | a JSON boolean | `include_retired must be true or false` |
| `order` | a JSON integer, source text `[0-9]{1,4}`, 0..`POS_CATEGORY_ORDER_MAX` | `order must be a whole number from 0 to 9999` |
| `offset` | a JSON integer 0..`POS_ITEMS_CAP` (`list_products`) or 0..`POS_CHANGES_CAP` (`get_product_change`) | `offset must be a whole number from 0 to <cap>` |

Both prices: `give the price as price_eur or as price_cents, not both`. No price for an add: `give the price as
price_eur or as price_cents`. Nothing to change: `give at least one of name, category, price_eur and price_cents`.
Every number in these texts is written from its constant. The catalog missing: `the catalog is not available`.

## Output

Plain text, lines joined by `\n`, no newline at the end. Product line:
`<id> | <name> | <price> | <category> | <sale> | <sync>[ | name shortened]`, where the id is the POS id or
`new-<key>`, control bytes print as spaces, an empty name is `(no name)`, the price is `[-]<euro>.<cc> EUR`, the
category is the view groups' names joined by `, ` (`group <id>` for an unnamed group, `no category` for none), the
sale is `on sale`, `retired`, `deleted on the POS` or `gone from the POS`, and the sync is `on the POS`,
`change waiting`, `last change failed: <reason>` (`no reason given` when empty) or `-`.

- `list_products`: `<n> products.` (`1 product.`; `0 products. The POS menu has not been read yet.` before any pull),
  then the lines in `pos_list` order from `offset`.
- `list_categories`: `<n> categories.` (n lines; gone categories are left out), then in `pos_group_list` order the
  category line `<id> | <name> | <on> on sale, <r> retired[, <d> deleted on the POS] | <defaults> | order <o> |
  <stand> | <sync>[ | empty][ | name shortened]`: the id is the outside id or `new-<key>`, the defaults are
  `defaults: tax group <t>, unit <u>` or `no defaults`, the order is `-` while unknown, the stand is `no stand`,
  `stand <name>` (`stand <id>` without a name) or `stand -` before the group list has described the category (a
  category added here has no stand), and the sync is as for products. `empty` marks a category no product (gone ones
  aside) is in.
- Writes: a change recorded is `Requested; not yet on the POS.` and the product line; a request that changes nothing
  is `Unchanged; the product already reads so.` and the line (not an error); a retired refused add is
  `Removed; the POS had refused to add it, so it never reached the POS.`
- Category writes: `Requested; not yet on the POS.` and the category line; `Unchanged; the category already reads
  so.` and the line; the discard of a refused add `Removed; the POS had refused to add it, so it never reached the
  POS.` `remove_category` submits nothing for a category on the POS: it refuses with the products still in it (the
  products of `pos_list` with `include_retired`, gone ones left out, cut at the budget with `<m> more not shown;
  list_products with category <id> and include_retired shows them.`) or says that the empty category can only be
  deleted in the POS back office; a waiting add is refused; a gone category is refused.
- `get_product_change` with `product_id`: `<id>: change waiting.` (`<id>: change waiting until category new-<k> is on
  the POS.` while the change names a category still to be added, `<id>: change waiting; category new-<k> was not
  added to the POS: <reason>` when that add failed), `<id>: last change failed: <reason>` or
  `<id>: no change waiting[; the last change made here is on the POS | ; the POS changed it itself since].`, then
  `Requested: <fields>.` when there is a change, then the product line. Without: `<n> changes: <w> waiting, <f>
  failed.` (or `0 changes: nothing is waiting for the POS.`, or `0 changes: no product change is waiting for the
  POS.` when only category changes exist), then `Category changes: <w> waiting, <f> failed; list_categories shows
  them.` when there are any, then `<id> | waiting | <fields>` or `<id> | failed: <reason> | <fields>` from `offset`,
  oldest first.

**Budget.** A list stops at a record boundary so the text stays within `POSTOOL_TEXT_BUDGET` (24,000) bytes, keeping
`POSTOOL_CLOSING_RESERVE` for the last line `<m> more not shown; offset <k> shows the next ones, or narrow the list
with category or search.` (products) or `<m> more not shown; offset <k> shows the next ones.` (changes). 64 category
lines of at most `POSTOOL_GROUP_LINE_MAX` bytes always fit (a static assertion), so `list_categories` has no offset.
The products that wait for a refused category add end, when cut, with `<m> more not shown; get_product_change lists
them.`

## Submitting

One command per write, `club_submit` with `POSTOOL_FACTS_CAP` facts. A result other than `CLUB_SUBMIT_OK` is
`the catalog could not record the request`; the first fact that is `pos.rejected` is a refusal (`NO_CHANGE` is the
"Unchanged" answer), `pos.change_set` is success (its key is the item shown), `pos.item_dropped` of the subject is the
discard; none of these is `the catalog did not answer the request`. A category write reads `pos.rejected`,
`pos.category_change_set` (its group is the category shown) and `pos.category_dropped` of the subject the same way.

| reason | text after `Refused: ` |
|---|---|
| `ITEMS_FULL` | `the catalog holds 512 products, the most it can.` |
| `CHANGES_FULL` | `256 changes are waiting or failed, the most the catalog holds; get_product_change lists them.` |
| `BAD_NAME` | `the name is not valid text.` |
| `BAD_PRICE` | `the price must be from 0.00 to 1000.00 EUR.` |
| `UNKNOWN_ITEM` | `unknown product.` |
| `UNKNOWN_GROUP` | `unknown category.` |
| `UNKNOWN_TAX_GROUP` / `UNKNOWN_UNIT` | `no product on the POS uses tax group <t>; list_categories shows the values in use.` (`unit <u>`) |
| `NO_DEFAULTS` | `no product of <category> is on the POS to copy the tax group and unit from; give tax_group and unit (list_categories shows the values in use).` |
| `DUPLICATE_NAME` | `<other id> in <its category> already has that name.` and the other's product line |
| `NOT_ON_POS` | `<id> is deleted on the POS and cannot be changed here.` (or `is gone from the POS`) |
| `CATEGORY_GONE` | `category <id> is gone from the POS.` |
| other | `the catalog did not accept the request (reason <code>).` |

Category writes have their own texts:

| reason | text after `Refused: ` |
|---|---|
| `DUPLICATE_NAME` | `category <other id> already has that name.` and the other's category line |
| `GROUPS_FULL` | `the catalog holds 64 categories, the most it can.` |
| `CATEGORY_LOCKED` | `category <id> has settings on the POS that a change sent from here would erase (a remark, a picture, accounting codes or a stand); change it in the POS back office.` |
| `CATEGORY_NAME_CUT` | `the POS name of category <id> is longer than 56 bytes and a change sent from here would cut it; give a new name as well, or change it in the POS back office.` |
| `CATEGORY_GONE` | `category <id> is gone from the POS.` |
| `CATEGORY_IN_USE` | `<n> products wait to go into category <id> (<name>); give them another category with update_product, or remove them with remove_product, first.` and their product lines |
| `BAD_NAME`, `BAD_ORDER`, `UNKNOWN_GROUP` | `the name is not valid text.`, `the order must be a whole number from 0 to 9999.`, `unknown category.` |
| other | `the catalog did not accept the request (reason <code>).` |

The category concerned is `pos_rejected_t.other`, else the category the tool named.

`BAD_NAME`, `BAD_PRICE`, `UNKNOWN_ITEM` and `UNKNOWN_GROUP` cannot follow a request this module builds (its own checks
come first); the texts are there for a catalog that refuses anyway.

## Readings of the contract

- A category added here shows `no stand` while it is local (an add makes no stand); once applied it shows `stand -`
  and `order -` until the next group list, as the catalog's view says.
- A write's outcome is the first fact of a known kind, so the `pos.group_dropped` of an eviction before an add's
  `pos.category_change_set` does not hide the success.
- `remove_category` counts and lists the products of the view counts (on sale, retired, deleted on the POS), so gone
  products are not listed.
- `remove_category`'s description ends with `The discard is immediate.`: `plan/wave2.md` section 8 asks every write
  tool to say whether its change is immediate or waits.

## Layout

`src/postool.c` (texts, schemas, the tool table, bind), `src/postool_tools.c` (argument tables, entry points),
`src/postool_call.c` (one call: context, catalog, budget), `src/postool_args.c` and `src/postool_numbers.c`
(argument checks), `src/postool_lookup.c` (product and category lookups), `src/postool_line.c` and
`src/postool_requested.c` (lines), `src/postool_list.c`, `src/postool_changes.c`, `src/postool_write.c`,
`src/postool_submit.c` and `src/postool_refuse.c` (the tools); `src/postool_category_line.c` (category ids, labels
and lines), `src/postool_category_write.c`, `src/postool_category_submit.c` and `src/postool_category_refuse.c` (the
category tools).

## Tests

All through the hub: `tests/ptfx.c` composes `catalog_module` with `hub_open`, fills the mirror with the adapter's
put commands, binds `postool_toolset` and calls each tool with JSON arguments; fake sinks stand in for a sink that
fails, stays silent or refuses with a given reason. `postool_table_test` (names, titles, flags, schemas, limits from
constants, bind), `postool_args_test` and `postool_price_test` (every argument error in check order, both price
forms), `postool_list_test` (menu, search folding, retired, categories), `postool_write_test` (add to applied, merge,
remove, restore, failure and retry, discard), `postool_change_test` (`get_product_change`), `postool_refusal_test`
(every refusal), `postool_budget_test` (400 products, 256 changes), `postool_category_test` (the group list,
add to applied, rename, re-order, merge, products waiting for a category, 64 long lines), `postool_category_args_test`
(schemas, descriptions, every argument error of the category tools, the `category` forms),
`postool_category_refusal_test` (every refusal, each `remove_category` case, the budget cut), `postool_args_fuzz`
(`c_fuzz`: arbitrary JSON to two of the ten tools over the fixture menu, with or without a group list, a waiting or
refused category add, then full listings; every call returns true within the budget with UTF-8 text).
