# money.pos changes

The `pos.changes` module of the `pos` subsystem of Money: the old `catalog` module's request, result and category-list work, over the
merged catalog `systems/money/pos/catalog` (T640b) and the `pos.menu` selector of `systems/money/pos/items` (T644a). Contract:
`plan/wave5/port.md` row T644b ("old change, category and done/refused cases; shape E"), D8, D24, D38, D49, rulings T1, T3, T4, AE1,
AE2 and BF1.

## State: none

`state_bytes` is 0 and there is no fold. By ruling AE1 a conversation follows the module's own records, and by D49 `items` folds all
17 stored facts, so the module only reads `pos.menu` (`items_menu`, 117,296 bytes) and emits facts. The change conversation (shape E)
is opened by the fold of its own `change_set` (or `category_change_set`) and closed by the fold of its own `change_applied`,
`change_failed`, `category_applied`, `category_failed` (or a `*_dropped`). Everything the module decides is a function of the
menu and the input, so a refused step changes nothing: the next try decides the same.

## Handlers

| Input | Emits (most) | Closes with |
|---|---|---|
| `request_add` | `item_dropped`, `change_set`, `change_named`, `rejected` | `answered_products` |
| `request_change` | `item_dropped`, `change_set`, `change_named`, `rejected` | `answered_products` |
| `request_category_add` | `group_dropped`, `category_change_set`, `rejected` | `answered_categories` |
| `request_category_change` | `category_change_set`, `rejected` | `answered_categories` |
| `request_category_discard` | `category_dropped`, `rejected` | `answered_categories` |
| `change_done` | `change_applied`, `change_failed`, `rejected` | none |
| `change_refused` | `change_failed`, `rejected` | none |
| `category_done` | `category_applied`, `category_failed`, `rejected` | none |
| `category_refused` | `category_failed`, `rejected` | none |
| `put_category_name` | `group_dropped`, `group_set`, `category_applied`, `rejected` | none |
| `put_category` | `category_gone` (6), `category_set`, `category_failed`, `rejected` | none |
| `categories_complete` | `category_gone` (8) | none |

`put_group`, `put_item` and the rest of the pull stay with `items`. A request is the old command: the checks, their order, the
`rejected` fact (with `command` the old id of `POS_COMMAND_*`) and the facts are the old reactor's, case by case. The answered
record is new (D8): it is emitted last and copies the request's `call`.

## The answered record

| Outcome | When | `key` / `group` | `other`, `reason` |
|---|---|---|---|
| `CHANGED` | the facts were emitted | the product key (an add: the new key), the category (an add: the local ref) | 0 |
| `UNCHANGED` | the old `NO_CHANGE` rejection (the `rejected` fact is stored as before) | the product or category asked about | `reason` `NO_CHANGE` |
| `REFUSED` | any other rejection | the product (0 for an add) and its category as asked, the category as asked | `other` the clashing product or category (or the one the rejection names), `reason` the old code |
| `DROPPED` | `item_dropped` of a failed add; `category_dropped` | the key or the category | 0 |
| `BROKEN` | the menu cannot be read | | tail `the catalog is not available` |

`answered_products` also echoes the request's `tax_group` and `unit` (old `UNKNOWN_TAX_GROUP`, `UNKNOWN_UNIT` texts). A request whose
`call` is out of range (tool above `CALL_TOOL_MAX`, caller, system, slot, reserved byte, `args_bytes`) is dropped with no output
(ruling AF2); a result input with no menu answers nothing.

## Rules the old code did not have (T1, T3, T4)

- A stored `rev` at `UINT32_MAX` (a product change or a category change) refuses `CHANGES_FULL`; the old code wrapped to 0.
- A stored item `n_groups` above 4 is read as 4 (clash, defaults, eviction).
- T4: a result is answered once. A second `change_done` finds no waiting change and only stores the old `rejected UNKNOWN_CHANGE`
  (no second `change_applied`); a result for a change nobody asked, or already closed by a stored answer, is the same.
- T3: the one value a result carries that this module does not know is a non-zero reserved word. The runtime refuses such a record at
  delivery, so only a stored or hand-built one reaches the handler. The handler gives the old `rejected BAD_COMMAND` and, when the
  change is waiting, also closes it with a `change_failed` (or `category_failed`) saying `the POS answer carried a value this server
  does not know`, so the conversation never waits for ever.
- The push selectors of the old module (`pos_next_waiting`, `pos_category_push`, `pos_category_next_waiting`) are not ported (see
  `items`). Outside keeps its own copy.

## Old tests

| Old (`systems/club/pos/catalog/tests`) | Here |
|---|---|
| `catalog_add_test` | `changes_add_test` (all 16) |
| `catalog_change_test` | `changes_change_test` (all 22; `done_reserved_bytes_are_bad_command` runs the handler directly, the layout check refuses the record) |
| `catalog_category_request_test` | `changes_category_test` (13; a reserved byte is a direct case of its own; the push line of `a_request_on_a_local_add_merges_into_the_add` is dropped) |
| `catalog_category_outcome_test` | `changes_outcome_test` (10; the next-waiting and pushable lines are dropped) |
| `catalog_category_test` | `changes_name_test` (8), `changes_listing_test` (10; `category_put_with_a_reserved_byte_is_bad_command` is a direct case of its own) |
| `catalog_capacity_test`, `catalog_category_capacity_test` | `changes_capacity_test` (the request cases; the pull cases are `items`'s) |
| `catalog_scenario_test`, `catalog_category_scenario_test` | `changes_scenario_test` (7), `changes_category_scenario_test` (8); replay is `refold`; the push and edit-on-the-POS cases are `items`'s |
| `catalog_rx_test`, `catalog_category_rx_test`, `catalog_compat_test`, `catalog_layout_test` | not ported: the runtime, the converter (T651a) and the catalog tests (T640b) cover them |

## Tests

New in 4.2's form (`changes_open_test`, `changes_answer_test`): `a_refused_step_leaves_the_conversation_open` (a `change_done` step refused
on `change_applied`, state equal to before, the retry closes the change; the same for the refusal, the category results and the
requests), the five reply tests of 4.2 for the four result inputs, `a_request_on_a_stored_rev_past_the_limit_is_refused`,
`a_stored_group_count_past_the_limit_is_read_as_four`, `refold_gives_the_same_state`, and the answered cases of the table above.
The bench (`tests/changes_bench*.c`) runs `items` and `changes` in the evtest kit with a refuser that rejects a chosen own kind.

## Fuzz

`changes_fuzz` seeds a menu with waiting changes, folds up to 12 stored records of the 17 facts (ids from a pool of small numbers and
extremes) into a copy, then delivers up to 3 inputs of the 12 kinds, builds each answer with a plain-C model of the old behaviour
(`tests/changes_model*.c`, no call into the module) and compares kind, length and bytes of every output. Every output is also checked
with `evcat_layout` and `evcat_values` and against its handler's `most`. 15 inputs in 16 call the handler directly and fold its outputs
into the copy; 1 in 16 runs through the kit on a preset of the copy.

## Files

| File | Holds |
|---|---|
| `changes.h` | the descriptor |
| `src/changes_glue.c` | the glue of runtime 5.2: thunks, emit rows, handler table, the 16 emits, the `pos.menu` read |
| `src/changes_glue.h`, `src/changes_part.h` | the handler and helper declarations; the reply and answer records |
| `src/changes_on.c` | the twelve handlers: the envelope check, the menu, the reply |
| `src/changes_add.c`, `_edit.c` | the product requests |
| `src/changes_category_add.c`, `_change.c`, `_discard.c` | the category requests |
| `src/changes_outcome.c`, `_category_outcome.c` | the four results |
| `src/changes_names.c`, `_listing.c` | the category names and listing, and the gone runs |
| `src/changes_find.c`, `_room.c`, `_text.c`, `_view.c` | lookups over the menu, room and eviction rules, text rules, the clash |
| `src/changes_emit.c`, `_answer.c` | the emit helpers and the answered record |
