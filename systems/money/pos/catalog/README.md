# money.pos catalog

The subsystem catalog of the `pos` subsystem of the `money` system (scope 2, kinds from 8192; slot 2 of Money, fixed from phase 3).
Contract: `plan/wave5/port.md` sections 4.1 (the catalog part), 4.5 (pos row and its conversation, shape E), 7.2 (pos: 17 old stored
kinds, same names), D8, D9, D10, D12, D22, D33, D34, D35, D40, D50, ruling 4.10 (no "when" fields), T1, AT1 and the T640b row of section
11.4. The modules of T644a (`items`), T644b (`changes`), T644c (`pos_ask`), T644d and T644e (`view_products`, `view_categories`) are
built on it, and so are Outside's foreign catalog and `outside_money` (they list and fold the mirror inputs and facts below).

The old `pos` subsystem has one event module (`catalog`) and one tool family (`postool`, 10 tools). By D34 `pos.*` stays `pos.*`:
the 16 old commands (11 inputs from Outside, 5 requests) and the 17 old facts keep their names.

| Index | Entries | Border | What |
|---|---|---|---|
| 0 to 10 | `put_item`, `put_item_name`, `put_group`, `pull_complete`, `put_category`, `put_category_name`, `categories_complete`, `change_done`, `change_refused`, `category_done`, `category_refused` | external | the 11 mirror inputs and result inputs that Outside emits (D22), consumed by the pos modules |
| 11 to 15 | `request_add`, `request_change`, `request_category_add`, `request_category_change`, `request_category_discard` | internal | typed requests (D8), each starting with `call_request` |
| 16 to 32 | `item_set`, `item_named`, `item_gone`, `item_dropped`, `group_set`, `group_dropped`, `change_set`, `change_named`, `change_applied`, `change_failed`, `rejected`, `category_set`, `category_gone`, `category_change_set`, `category_applied`, `category_failed`, `category_dropped` | external | the 17 old stored facts, in the old order |
| 33 to 34 | `answered_products`, `answered_categories` | internal | the closing answers, one per view (D35): `view_products` and `view_categories` |
| 35 to 38 | `clock.tick`, `call.asked`, `call.reply`, `declare.row` | library | listed once, in that library order |

`call.request_2`, `endpoints.verdict` and `notify.*` are in `money.foreign` (T650a), not here. `pos` raises nothing, so it has no
`raise_refused` (D13): its only outbound conversation is shape E (a change waiting for Outside), closed by the own `change_applied`,
`change_failed`, `category_applied` and `category_failed`, which the modules emit on Outside's `change_done`, `change_refused`,
`category_done` and `category_refused` inputs.

## Facts and inputs

The old payloads of `systems/club/pos/catalog/catalog.h`, field for field and byte for byte (the struct sizes and offsets are pinned
by `_Static_assert` and by `pos_shapes_test`): there is no "when" field in any of them, so nothing leaves. Only the `_t` suffix goes and
the `reserved` members become reserved rows (a non-zero byte is refused when the record is delivered). Names stay inline `char` arrays
(56 bytes, the inventory number 20, a failure reason 64, a stand name 52): the old events have no text parts, so D10 gives no tail.
`pos_group` is the layout of three entries (`put_group`, `put_category_name`, `group_set`), `pos_failure` of four (`change_refused`,
`category_refused`, `change_failed`, `category_failed`), `pos_key` of two and `pos_group_id` of three.

`rejected.command` keeps the old numbers: it is the old event id of the command that was refused, 0x0700 to 0x070F
(`POS_COMMAND_*`), the same value the old reactor stored (`h.type`). The new requests answer under the old id of the command they
replace (`request_add` 0x0706, `request_change` 0x0707, `request_category_add` 0x070D, `request_category_change` 0x070E,
`request_category_discard` 0x070F), so converted and new rejections read alike. `reason` is the old code, 1 to 23.

A mirror input and a result input bound nothing but the layout: every value the old reactor checked (a zero id, too many groups, a
flag, a stale revision) is answered by the handler with a `rejected` fact, as it was, and a range would turn that answer into a refused
step of the sender (the money catalog's rule for `put_receipt`). A fact bounds what the old reactor emitted (ranges below).

## Requests and answers

A request carries what the `ask` module read and resolved, after the state lookups the old tool made (a product id is its key, a
category name its outside id or local ref): `request_add` price, category, optional tax group and unit (0 means "copy from the
category") and the name; `request_change` the item key, the changed fields in `mask` (`POS_FIELD_*`), `forbid` for the sales field, and
the new price, category and name; `request_category_add` and `request_category_change` the order, the mask and the name;
`request_category_discard` the category. The requests bound only the call prefix, as the money requests do: every refusal the old
handler gave (`BAD_NAME`, `BAD_PRICE`, `UNKNOWN_GROUP`, `BAD_ORDER`, `BAD_COMMAND`) still has to be reachable by a test of the handler.
`order` is a `u32` in `request_category_add`, the old `u16` elsewhere: a request is not stored by the old code and the add needed the
padding to the 8-byte alignment of the call prefix.

`answered_products` closes the six product tools (`list_products`, `add_product`, `update_product`, `remove_product`,
`restore_product`, `get_product_change`), `answered_categories` the four category tools; the tool is `call.ticket.tool`, the index in
`pos_table`. Both end in a text tail of at most 4,096 bytes: the argument error text (outcome `BAD_ARGUMENTS`), the internal-failure text
(`BROKEN`) or, for `list_products`, the `search` text.

| Field | `answered_products` | `answered_categories` |
|---|---|---|
| `key`, `group` | the product shown or concerned; the category filter (0: none) | the category shown or concerned (the outside id or the local ref) |
| `other` | the clashing product of `DUPLICATE_NAME` | the clashing category (`DUPLICATE_NAME`) or the one the rejection names |
| `tax_group`, `unit` | echoed from the request for `UNKNOWN_TAX_GROUP` and `UNKNOWN_UNIT` | none |
| `offset`, `include_retired` | the list and change offsets (0..512), the retired flag | none |
| `outcome` | `POS_OUTCOME_*` 1 to 7: read, changed, unchanged, refused, bad arguments, broken, dropped (the discard of a refused add) | 1 to 8: the same, and `NOT_REMOVABLE` for the refusals of `remove_category` that submit nothing |
| `reason` | the old rejected reason (0 when none) | the old rejected reason, or `POS_REMOVE_*` 1 to 4 (gone, waiting add, empty, holding) with `NOT_REMOVABLE` |

The view reads everything else (names, prices, product and category lines, counts, the products waiting for a category) from its own
subsystem's state. A view or ask task that needs a field this layout lacks reports it before the lock changes.

## Ranges (D33)

- Call prefix of a request or an answer: `call.ticket.tool` 0..159, `caller` 1..3, `address.system` 1..16, `address.slot` 1..5,
  `args_bytes` 0..65,472, as in the money catalogs.
- Facts: ids (item key, outside id, group, change) 1..4,294,967,295; `n_groups` 0..4; `status` and `forbid` 0..1; `flags` 0..134
  (`item_set`: the cut flags and `OUTSIDE`), 0..129 (`item_named`), 0..1 (`group_set`), 0..12 (`category_set`); change `kind` 1..2, `mask`
  0..15 (category 0..3), applied `outcome` 1..2, category `order` 0..9,999, rejected `command` 0x0700..0x070F and `reason` 1..23.
  Prices, tax groups, units, groups of an item, revisions and the outside id of a result have no range: the POS may send anything, and
  a fold checks every value in code (T1).
- Answers: `outcome` and `text_bytes` 0..4,096 as above, `offset` 0..512, `include_retired` 0..1, `reason` 0..23. Echoed request
  values have no range.

## Tool rows

`pos_table` (`declare_table`, tool rows only) holds the 10 tools of the old `postool` toolset in toolset order, byte for byte
(non-ASCII bytes are written as octal escapes: the catalog sources are ASCII). `pos_rows` is exported with `POS_TOOLS` (ruling AT1); the
rows are the `initial` content of Money's pos `declare.rows` instance (T650b). `tool_rows_equal_golden` compares them with
`tools/parity/golden/rows/pos.txt`.

## `clock.wake`

`clock.wake` (`POS_CLOCK_WAKE` 8231, index 39) is appended after the last entry, so no kind listed before it moves;
`clock.tick` is now 16 bytes (`at_s`, `asked_s`), so its line and the head of `pos.lock` changed and the lock was
produced again with `tools/evlock.py write`. `tests/pos_wake_test.c` checks both against `tests/pos_before_wake.lock`,
this catalog's lock before the wake (`no_listed_kind_moves`, `every_listing_lock_is_produced_again`). No module emits or
folds the wake yet.

Ruling BT1 removed `pos.imported_call` (index 35, from T640b): Money's one imported call is `money.imported_call`. The
library entries after it moved down one (`clock.tick` 35 to `clock.wake` 39) and `pos.lock` was written again; the
entry lines of `tests/pos_before_wake.lock` moved with them (its head line is the historical one, which no test reads).

## Files

| File | Content |
|---|---|
| `pos_limits.h` | limits, enumerations, old codes |
| `pos_facts.h`, `pos_calls.h` | the payload structs with their size assertions: inputs and facts; requests, answers |
| `pos_catalog.h` | kinds, counts and the declarations |
| `pos_input_entries.c`, `pos_request_entries.c` | the 11 inputs; the 5 requests |
| `pos_item_entries.c`, `pos_change_entries.c`, `pos_category_entries.c` | the facts (items, groups and rejections; changes; categories) |
| `pos_answered_entries.c` | the two answers |
| `pos_catalog.c`, `pos_table.c` | the entry list and catalog; the tool rows |
| `pos.lock` | produced by `python3 -I -B tools/evlock.py write systems/money/pos/catalog` |
| `tests/pos_kit.c` | payload builder and a standard-C model of the layout and value checks |
| `tests/*_test.c` | lock, catalog, shapes, values, one test per entry (inputs, facts, calls), tool rows |
| `tests/pos_values_fuzz.c` | fuzz of `evcat_layout` and `evcat_values` on the 35 own entries against the model |
