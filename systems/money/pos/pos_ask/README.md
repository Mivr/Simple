# money.pos pos_ask

The `pos.ask` module of the `pos` subsystem of Money: the old `postool` argument checks, over the merged `pos.menu` selector of
`systems/money/pos/items` (T644a). Contract: `plan/wave5/port.md` row T644c ("`postool` argument cases"), D8, D49 and T1.

## Contract (D8)

The module handles one kind, `call.asked`, and reads one selector, `pos.menu`. It holds no state; its scratch is
`pos_ask_scratch` (a 256 KiB arena for the argument reader and a 4 KiB text buffer). Each call ends in exactly one output:

| Tool | Read or refused | Accepted write |
|---|---|---|
| `list_products`, `get_product_change` | `pos.answered_products` | - |
| `add_product` | `pos.answered_products` | `pos.request_add` |
| `update_product`, `remove_product`, `restore_product` | `pos.answered_products` | `pos.request_change` |
| `list_categories` | `pos.answered_categories` | - |
| `add_category` | `pos.answered_categories` | `pos.request_category_add` |
| `update_category` | `pos.answered_categories` | `pos.request_category_change` |
| `remove_category` | `pos.answered_categories` (also `NOT_REMOVABLE`) | `pos.request_category_discard` |

A read answers `READ` with the fields the view needs. A refused call answers `BAD_ARGUMENTS` with the old error text in the tail.

## Order of checks

1. An envelope out of range (tool above `CALL_TOOL_MAX`, a reserved byte, a caller, system or slot out of range, `args_bytes`
   above `CALL_ARGS_MAX`) is dropped with no output.
2. A missing `pos.menu`, a missing or short scratch, a tool from `POS_TOOLS` up, a tail whose length is not `args_bytes`, or
   arguments that are not one JSON object answer `BROKEN` with "the catalog is not available". Tools 1 and 7 to 9 answer on
   `answered_categories`, the rest on `answered_products`.
3. Unknown argument names, in the old words of each tool.
4. Each field in the old order: type and range first, then the rules that join fields ("not both" prices, "give at least one
   of"), then the lookups of the product and the category against `pos.menu`.

## Fields

- `name`: trimmed, 1 to 56 bytes, no byte below 0x20 and no 0x7F.
- `search`: trimmed, 1 to 56 bytes. It is carried as the answer's tail.
- `product_id`: a POS id (`17`, `"17"`) or a local key (`"new-1"`), found through `items_key_of_pos_id` and `items_item_view`.
- `category`: a folded name first, then `new-N` (a local category's key), then a number with leading zeros allowed. Zero, a local
  group number and an unknown group are unknown. A gone category is found by number but not by name.
- `price_eur` (two decimals, up to 1000) or `price_cents` (0 to 100,000), never both. `add_product` needs one of them.
- `offset`: 0 to 512 for `list_products`, 0 to 256 for `get_product_change`. `order`: 0 to 9,999.
- `tax_group`, `unit`: 1 to `UINT32_MAX`.

## Decisions

- A tool number from `POS_TOOLS` to `CALL_TOOL_MAX` answers `BROKEN` on `answered_products`.
- Arguments that are not an object take the `BROKEN` path, as the reader cannot open them.
- `get_product_change` carries `offset` also when `product_id` is given.
- `remove_category` decides here, from `items_category_describe`: only a local category whose add failed is removed, as a
  discard request. Any other answers `NOT_REMOVABLE` with the old reason: `GONE`, `WAITING_ADD` (local, add not failed), then
  `EMPTY` or `HOLDING` for a listed category.

## Old cases not ported

The schema, description, bind and buffer cases of the old `postool` tests check the tool table and the answer text. They belong
to the catalog golden rows and the view, and have no counterpart in this module.

## Files

| File | Holds |
|---|---|
| `pos_ask.h` | The scratch and `pos_ask_module` |
| `src/pos_ask_glue.c`, `src/pos_ask_glue.h` | The module descriptor, emits and the menu read |
| `src/pos_ask_on.c` | The envelope checks, the tool table and the answers |
| `src/pos_ask_fields.c`, `src/pos_ask_find.c` | The shared fields and the lookups |
| `src/pos_ask_products.c`, `src/pos_ask_writes.c`, `src/pos_ask_categories.c` | The ten tools |

## Tests

Seven `c_test` targets (`args`, `lookup`, `price`, `category_args`, `request`, `remove`, `call`) run the module in the evtest
kit with `items` beside it, seeded from the old fixture through `items` inputs (`tests/pos_ask_seed.c`). The `call` tests use a
direct harness for the paths the kit refuses (a tail of the wrong length, a missing scratch).

## Fuzz

`pos_ask_fuzz` folds up to 12 stored `pos.menu` records with extreme values into a copy of the seeded menu, then sends a call of
structured or raw arguments. A plain C model (`tests/pos_ask_model*.c`) writes the expected record for each structured call and
the output must match it byte for byte. Every output is checked with `evcat_layout` and `evcat_values`. One input in 16 goes
through the kit, the rest straight to the handler.
