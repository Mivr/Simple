# money.pos view_categories

The view module of Money's four category tools (`plan/wave5/port.md` 4.1, 4.5 and the T644e row of 11.4; `plan/wave5/host.md` 5.2, 11.4;
rulings D29, D35, D43, T1, T3): it turns the one closing record `pos.answered_categories` of `pos_ask` (T644c) and `changes` (T644b)
into the bytes a client gets, as one `call.reply` of rows (`lib/view/rows`), with every text of the category tools of the old module
`systems/club/pos/postool` (`list_categories`, `add_category`, `update_category`, `remove_category`). The product tools close on
`pos.answered_products` and are the view of T644d (`view_products`); the choices of that module are followed here.

| Part | Content |
|---|---|
| module name | `pos.view_categories`; descriptor `view_categories_module` (`src/view_categories_glue.c`) |
| handles | `pos.answered_categories` (`POS_ANSWERED_CATEGORIES`, with its tail: the argument error text or the internal-failure text) |
| emits | `call.reply` (`POS_CALL_REPLY`), exactly one per answer, `conn` the answer's `call.ticket.conn` |
| reads | `pos.menu` (`items_menu`, 117,296 bytes), through the selectors of `items` |
| state, selector | none; the module is pure |
| scratch | `view_categories_scratch`, 2,048 bytes: the groups of a category list (64), the products of a holding category (512) or the products of the waiting changes (256) |

The tool is `call.ticket.tool` (`POS_TOOL_*`): 1 `list_categories`, 7 `add_category`, 8 `update_category`, 9 `remove_category`.

## What the answer carries

| Field | Meaning for this view |
|---|---|
| `outcome` | `READ` for tool 1; `CHANGED`, `REFUSED` for tool 7; also `UNCHANGED` for tool 8; `DROPPED`, `REFUSED`, `NOT_REMOVABLE` for tool 9; `BAD_ARGUMENTS` and `BROKEN` for any category tool |
| tail | `BAD_ARGUMENTS` and `BROKEN`: the text, written as it is. Every other answer: no tail |
| `group` | `CHANGED` and `UNCHANGED`: the category whose line follows (an add: the local reference); `REFUSED`: the category as asked; `NOT_REMOVABLE`: the category; `REFUSED` with `CATEGORY_IN_USE`: the category the products wait for |
| `other` | `REFUSED`: the category the rejection names (the clashing one, or the one `changes` found); it wins over `group` where both could be shown, as the old `concerned` did |
| `reason` | `REFUSED`: the old code of the rejection (`POS_REJECT_*`); `NOT_REMOVABLE`: `POS_REMOVE_GONE`, `WAITING_ADD`, `EMPTY` or `HOLDING` |

Everything else is read from `pos.menu` when the answer is handled: names, orders, stands, sale and sync words, the counts and defaults of
a category, its products, the products whose waiting change names it.

## Texts

Every text of `postool` is written as it was, without a closing line feed (the old tool wrote none):

| Answer | Text |
|---|---|
| `list_categories` | `<n> category.` or `<n> categories.`, ` The POS menu has not been read yet.` when none is listed and no menu was read, then one line per category that is not gone: `<id> \| <name> \| <n> on sale, <n> retired[, <n> deleted on the POS] \| no defaults or defaults: tax group <t>, unit <u> \| order <o> or - \| stand - or no stand or stand <name> \| on the POS, change waiting, last change failed: <reason> or - [\| empty][\| name shortened]`; the id is the POS id or `new-<n>`; no budget (the old list had none: 64 lines of at most about 330 bytes) |
| `CHANGED` | `Requested; not yet on the POS.` and the category line |
| `UNCHANGED` | `Unchanged; the category already reads so.` and the category line |
| `DROPPED` | `Removed; the POS had refused to add it, so it never reached the POS.` |
| `REFUSED` | `Refused: ` and the text of the reason: duplicate name (with the other category's line), the catalog full, a locked category, a cut POS name, a category gone, a name, order or category the catalog did not take, or `the catalog did not accept the request (reason <n>).`; `CATEGORY_IN_USE`: `<n> product waits\|products wait to go into category <id> (<name>); give them another category ...` and one line per product, then `<m> more not shown; get_product_change lists them.` (`is_error`) |
| `NOT_REMOVABLE` | `GONE`: `Refused: category <id> is gone from the POS.`; `WAITING_ADD`, `EMPTY`, `HOLDING`: the old three texts, each with the category line, and for `HOLDING` one line per product that is not gone (retired and deleted ones included), ending with `<m> more not shown; list_products with category <id> and include_retired shows them.` (`is_error`) |
| `BAD_ARGUMENTS`, `BROKEN` | the tail (`is_error`) |
| anything else | `the catalog is not available` (`is_error`) |

"Anything else" is what the old tool never met and the chain cannot give, but a stored record can (ruling T3: a reply is still given so
the call ends): a text length unlike the tail, a tool that is not a category tool, an outcome the tool cannot give (`READ` with a
write tool, `UNCHANGED` for `add_category` or `remove_category`, `DROPPED` for any tool but `remove_category`, `NOT_REMOVABLE` for any
tool but `remove_category`, an outcome of 0 or past `NOT_REMOVABLE`), a `BAD_ARGUMENTS` or `BROKEN` with no text, a tail where none
belongs, a missing `pos.menu` or scratch, and a `NOT_REMOVABLE` whose reason is not 1 to 4 or whose category the menu does not hold
(the old tool refused an unknown category in the argument check). A `CHANGED` or `UNCHANGED` answer for a category the menu lost
prints its head and a line feed, as the old tool did.

User texts (names, stand names, failure reasons, product names) are written with the masked cell, rule `ROWS_MASK_SPACE` (D43, tag 8
rule 1): each byte below 0x20 and 0x7F is a space, every other byte as it is, as `postool_put_text` wrote them
(`user_texts_are_written_as_postool_wrote_them`: every byte value 1 to 255 in the category name, the stand name, the failure reason,
the product name and the product's category; byte 0 ends a stored name). The tail of `BAD_ARGUMENTS` and `BROKEN` is written with
`rows_text`: the old tool wrote its messages as they were, and the asks echo no user bytes.

The budget of the two product lists is the old one: a list stops after a whole line while its text is at most 24,000 bytes, less 128
while lines follow (`rows_shown`, `rows_restore`), and the cut line says how many remain
(`a_line_ending_exactly_at_the_reserve_is_kept`, `a_last_line_ending_exactly_at_the_budget_is_kept` pin both edges).

## Values from state (T1)

Every number of the answer is only printed or compared (groups, orders, stands and the others are looked up through the selectors of
`items`, which bound them and answer false for an unknown value); an order is printed as a signed 64-bit number; the held count of a
category is summed in 64 bits; the arrays of the scratch are filled by `items_group_list`, `items_list` and `items_changes` up to their
capacity.

## Old cases

| Old (`systems/club/pos/postool/tests`) | Here |
|---|---|
| `postool_list_test`, categories (4 of 13) | `view_categories_list_test` (9: the unread menu case is split from the product one, and the 64-line case of `postool_category_test` is added) |
| `postool_category_test` (16) | `view_categories_list_test` (the list cases), `view_categories_write_test` (9: the product-side cases are `view_products_wait_test`'s) |
| `postool_category_refusal_test` (15) | `view_categories_refusal_test` (9: the cases that injected a rejection are answers with the reason; the full-catalog case is the text of the limit), `view_categories_remove_test` (9), `view_categories_budget_test` (4) |
| new | `view_categories_text_test` (the 255 bytes), `view_categories_broken_test` (stored answers no tool gives), `view_categories_reply_test` (one reply per answer, the descriptor) |

The arguments (`postool_category_args_test`), the removal decision and the requests belong to `pos_ask`, the catalog golden rows and
`changes`; the product tools to `view_products`.

## Files

| File | Content |
|---|---|
| `view_categories.h` | shapes, keys, limits, the scratch type, the descriptor |
| `src/view_categories_on.c` | the handler, the plan (which fill, error or not), the arguments that must hold |
| `src/view_categories_line.c` | ids, products, prices, reasons, the product line |
| `src/view_categories_category.c` | the category label and line |
| `src/view_categories_refuse.c`, `src/view_categories_remove.c` | the refusal texts; the `NOT_REMOVABLE` texts and the products waiting for a category |
| `src/view_categories_list.c`, `src/view_categories_write.c` | the budget loop and `list_categories`; the heads of the writing tools, the text and the broken reply |
| `src/view_categories_glue.h`, `.c` | the glue of `runtime.md` 5.2 |
| `tests/view_categories_bench*.c`, `_seed.c`, `.h` | the bench (`items` and this module in the evtest kit; menus built with the old fixture through `put_*` inputs and stored facts), the direct harness |
| `tests/view_categories_*_test.c` | the tests above |
| `tests/view_categories_model*.c`, `.h`, `tests/view_categories_fuzz.c` | the model and the fuzz target |

## Fuzz and mutation check

`view_categories_fuzz` builds a menu (the old fixture with a waiting add, a failed add, category and product changes, a deleted and a
gone product, a gone category, or 400 products with 256 changes into a local category), folds up to 12 stored records of the 17 facts
with extreme values into it, then makes an answer with any tool, outcome, reason, group, other and a tail whose length may disagree;
one in 16 menus is the big one and then most answers are the two long lists. Most inputs call the handler directly (with or without
the scratch); one in eight also goes through the kit. Every reply is compared byte for byte with `tests/view_categories_model*.c`, a
plain C model written from the old `postool` (it reads the menu through the selectors of `items` only), and every output is checked
with `evcat_layout`.

`view_categories_fuzz` (`-seed=1 -runs=200000`) ran clean: 200,000 runs in 222 seconds (the built binary was run locally, not on the
farm).

Ten guards were broken once each, built under the sanitizers (`toolchains//:linux_san` tests) and run against the fuzz for 60,000 runs
(`-seed=1`); `git status` is clean for `src/` after each:

| Guard | Mutant | Killed by |
|---|---|---|
| `view_categories_list.c` 128 bytes kept for the closing line | the reserve dropped | `a_line_ending_exactly_at_the_reserve_is_kept`, `a_long_product_list_is_cut_at_the_budget`; the fuzz |
| `view_categories_list.c` a line past the limit is cut | `>` to `>=` | `a_line_ending_exactly_at_the_reserve_is_kept`, `a_last_line_ending_exactly_at_the_budget_is_kept`; not the fuzz (no input lands a line on the exact limit) |
| `view_categories_line.c` user texts are masked | `rows_text` for `rows_text_masked` | `user_texts_are_written_as_postool_wrote_them` and one more; the fuzz |
| `view_categories_on.c` no tail where none belongs | a tail allowed | `a_tail_where_none_belongs_is_broken`; the fuzz |
| `view_categories_on.c` a removal reason is 1 to 4 | the check removed | `a_category_that_cannot_be_kept_is_told_as_broken`; the fuzz |
| `view_categories_remove.c` gone products are not listed | accepted | one test; the fuzz |
| `view_categories_remove.c` the products waiting for the category | the group compared with `!=` | three tests; the fuzz |
| `view_categories_refuse.c` the named category wins | `group` only | six tests; the fuzz |
| `view_categories_category.c` a listed or local category has a stand | local not counted | five tests; the fuzz |
| `view_categories_list.c` gone categories are not listed | accepted | one test; the fuzz |
