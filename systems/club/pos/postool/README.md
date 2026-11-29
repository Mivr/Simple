# postool: the menu tools of the POS

The tool module of the `pos` subsystem. Seven MCP tools let staff read the bar and door menu that `catalog`
mirrors from the point-of-sale system (the POS) and ask for changes, which `catalog` records until an adapter has
pushed them. The contract is `plan/wave2/pos.md` section 11; `plan/wave2.md` sections 8 and 11 win where they
differ (rulings 12, 13 and 16). Pure: no allocation, no mutable statics, no I/O; every call reads
`CLUB_SLICE_POS` through `club_slice` and writes through `club_submit`.

`postool_toolset` holds the tools in this order; `bind` copies the `club_env_t` into `postool_ctx_t.env` and is
false for a NULL argument. Following ruling 33, the context also holds the working memory of one call, because a
function frame may not pass 512 bytes: `keys` (the sorted keys of `pos_list`, and the change ids of `pos_changes`)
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

`*` required. A read-only tool declares `MCP_TOOL_READ_ONLY` alone.

## Arguments

Checked in this order; the first failure is the tool error (`is_error` true, the text below) and nothing is submitted.

1. `args` NULL is `{}`; anything else that is not an object: `arguments must be an object`.
2. A key not in the schema: `unknown argument; the arguments are a, b and c` (schema order), or
   `unknown argument; this tool takes no arguments` for `list_categories`.
3. Each argument in schema order; a missing required one is `<name> is required`.
4. Cross rules: both price forms; no price for an add; no field for an update.
5. Lookups: `product_id`, then `category`.

| argument | accepted | otherwise |
|---|---|---|
| `product_id` | `"17"` (1 to 10 digits, no leading 0, at most 4294967295: a POS id), `"new-231"` (same digits: a key), JSON integer 1..4294967295 | `product_id must be an id from list_products, for example 17 or new-231`; no such item: `unknown product_id; list_products shows the ids` |
| `category` | a string: the lowest group whose name is fold-equal, else 1 to 10 digits naming a group | not a string: `category must be a string`; `unknown category; list_categories shows them` |
| `name` | a string, ASCII whitespace trimmed, then 1 to `POS_NAME_BYTES` bytes, no byte below 0x20, no 0x7F | `name must be 1 to 56 bytes of text (about 28 Cyrillic or 56 Latin letters) without control characters` |
| `price_eur` | a string, or a number by its source text, `[0-9]{1,4}(\.[0-9]{1,2})?`, at most 1000.00 | `price_eur must be euro with at most two decimals, from 0 to 1000, for example 6.50` |
| `price_cents` | a JSON integer, source text `[0-9]{1,6}`, 0..`POS_PRICE_MAX_CENTS` | `price_cents must be whole cents from 0 to 100000, for example 650 for 6.50 EUR` |
| `tax_group`, `unit` | JSON integers 1..4294967295 | `tax_group must be a positive integer` / `unit must be a positive integer` |
| `search` | a string, trimmed, 1 to 56 bytes | `search must be 1 to 56 bytes of text` |
| `include_retired` | a JSON boolean | `include_retired must be true or false` |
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
- `list_categories`: `<n> categories.`, then `<id> | <name> | <on> on sale, <r> retired | defaults: tax group <t>,
  unit <u>` (or `| no defaults`) in `pos_group_list` order.
- Writes: a change recorded is `Requested; not yet on the POS.` and the product line; a request that changes nothing
  is `Unchanged; the product already reads so.` and the line (not an error); a retired refused add is
  `Removed; the POS had refused to add it, so it never reached the POS.`
- `get_product_change` with `product_id`: `<id>: change waiting.`, `<id>: last change failed: <reason>` or
  `<id>: no change waiting[; the last change made here is on the POS | ; the POS changed it itself since].`, then
  `Requested: <fields>.` when there is a change, then the product line. Without: `<n> changes: <w> waiting, <f>
  failed.` (or `0 changes: nothing is waiting for the POS.`), then `<id> | waiting | <fields>` or
  `<id> | failed: <reason> | <fields>` from `offset`, oldest first.

**Budget.** A list stops at a record boundary so the text stays within `POSTOOL_TEXT_BUDGET` (24,000) bytes, keeping
`POSTOOL_CLOSING_RESERVE` for the last line `<m> more not shown; offset <k> shows the next ones, or narrow the list
with category or search.` (products) or `<m> more not shown; offset <k> shows the next ones.` (changes). 64 groups
always fit, so `list_categories` has no offset.

## Submitting

One command per write, `club_submit` with `POSTOOL_FACTS_CAP` facts. A result other than `CLUB_SUBMIT_OK` is
`the catalog could not record the request`; the first fact that is `pos.rejected` is a refusal (`NO_CHANGE` is the
"Unchanged" answer), `pos.change_set` is success (its key is the item shown), `pos.item_dropped` of the subject is the
discard; none of these is `the catalog did not answer the request`.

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
| other | `the catalog did not accept the request (reason <code>).` |

`BAD_NAME`, `BAD_PRICE`, `UNKNOWN_ITEM` and `UNKNOWN_GROUP` cannot follow a request this module builds (its own checks
come first); the texts are there for a catalog that refuses anyway.

## Layout

`src/postool.c` (texts, schemas, the tool table, bind), `src/postool_tools.c` (argument tables, entry points),
`src/postool_call.c` (one call: context, catalog, budget), `src/postool_args.c` and `src/postool_numbers.c`
(argument checks), `src/postool_lookup.c` (product and category lookups), `src/postool_line.c` and
`src/postool_requested.c` (lines), `src/postool_list.c`, `src/postool_changes.c`, `src/postool_write.c`,
`src/postool_submit.c` and `src/postool_refuse.c` (the tools).

## Tests

All through the hub: `tests/ptfx.c` composes `catalog_module` with `hub_open`, fills the mirror with the adapter's
put commands, binds `postool_toolset` and calls each tool with JSON arguments; fake sinks stand in for a sink that
fails, stays silent or refuses with a given reason. `postool_table_test` (names, titles, flags, schemas, limits from
constants, bind), `postool_args_test` and `postool_price_test` (every argument error in check order, both price
forms), `postool_list_test` (menu, search folding, retired, categories), `postool_write_test` (add to applied, merge,
remove, restore, failure and retry, discard), `postool_change_test` (`get_product_change`), `postool_refusal_test`
(every refusal), `postool_budget_test` (400 products, 256 changes), `postool_args_fuzz` (`c_fuzz`: arbitrary JSON to
two tools over the fixture menu, then a full listing; every call returns true within the budget with UTF-8 text).
