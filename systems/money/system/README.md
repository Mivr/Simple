# money.system

The system declaration of `money`, system 2 of the club application (`plan/wave5/port.md` 4.8, T650b). It is not a module: no
handlers, no folds, no glue. `money_system.h` declares `extern const ev_system money_system;`, the enums `MONEY_SYSTEM_NUMBER` 2,
`MONEY_MONEY_SLOT` 1, `MONEY_POS_SLOT` 2, `MONEY_BANK_SLOT` 3, `MONEY_INVOICES_SLOT` 4, `MONEY_BOOKS_SLOT` 5, the instance and input
counts and the budgets. The BUCK target is `system`. It does not wire Money into the club application (T650c) and binds nothing of
Front (T650d); the placeholder of `apps/club/app/club_placeholders.c` (BN1) is T650c's to delete.

## What it declares

| Part | Content |
|---|---|
| subsystems | `money` (slot 1), `pos` (2), `bank` (3), `invoices` (4), `books` (5), each with its own catalog |
| foreign catalog | `money_foreign` (19 entries: `call.request_2`, `endpoints.verdict`, 14 Venue facts, the three `notify.*`) |
| shared (5) | `money.sales_shared` 819,232 bytes, `money.ledger_shared` 578,592, `money.bank` 868,408, `money.invoices` 2,134,048, `money.venue` 323,624 |
| instances | 50 in the subsystems (10, 7, 8, 7, 18) and 5 shared; the order of 4.5: domain modules, ask, views, then `declare.rows` and `call.unwrap_2` (`call_2_module`, ruling AP2) |
| helper libraries | `bank_lines`, `books_labels`, `invoices_lines` (BU1) are libraries of the modules, not instances |
| binds | `payreq` (5: the `money.sales_*` facts), `watch` (5: the `bank.payreq_*` and ledger facts), `monthcheck` (7: the ledger and sales facts) and `monthchange` (11: the ledger, invoice and sales facts); the other slots of `call.unwrap_2` and of `payreq`, `watch`, `monthcheck`, `monthchange` resolve through `money_foreign` |
| initial | five `declare.rows`: `table.tools` = `money_rows` (`MONEY_TOOLS` 11), `pos_rows` (10), `bank_rows` (6), `invoices_rows` (9), `books_rows` (21), `progress.own` {2, 1} to {2, 5} (AT1) |
| inputs (5) | `clock.tick` of `money`, `pos`, `bank`, `invoices`, `books`; the inbox takes all five each second (`inbox_inputs` 5, ruling CI1, as CG1 for Venue; with 4, `invoices` and `books` ticked every 2 s with `missed` 1) |
| outlets | none (`rt.step_refused` is not listed) |
| budgets | `inbox_inputs` 5, `inbox_bytes` 4,096, `step_bytes` 4,194,304 (below) |
| scratch | `MONEY_SCRATCH_BYTES` 285,040, the largest `scratch_bytes` of any module (`books.ask_lines`); the `ask` modules need 266,240, `books.planner` 53,624, `declare.rows` 32,768 |

The 4.5 limits hold: books has 19 instances (18 in section 4.5 plus `monthchange`, split out of `monthcheck` by the lead's ruling 2(b); no subsystem above 20), no module reads more than 9 selectors (limit 16), 5
shared modules (limit 5 for Money, 8 in general). No limit was exceeded, so none was raised.

## Instances: state, scratch, reads

State is held by the module's own object (sized by `sizeof`); a module not listed with a state is stateless and reads shared ones.
Reads are the selectors a module declares (`money.*` and the shared ones are system-scope).

| Subsystem | Module | State | Scratch | Reads |
|---|---|---|---|---|
| money | `sales` | 0 | 0 | `money.sales_shared` |
| | `forecast` | 57,352 (selector `money.forecast`) | 0 | `money.forecast` |
| | `ledger` | 0 | 0 | `money.ledger_shared` |
| | `ask_money` | 0 | 266,240 | `money.venue` |
| | `ask_cash` | 0 | 266,240 | `money.ledger_shared`, `money.sales_shared` |
| | `view_money` | 0 | 0 | `money.sales_shared`, `money.venue`, `money.forecast` |
| | `view_cash_books`, `view_cash_write` | 0 | 6,688, 3,856 | `money.ledger_shared`, `money.sales_shared`, `money.venue` |
| pos | `items` | 117,296 (`pos.menu`) | 0 | `pos.menu` |
| | `changes`, `pos_ask`, `view_products`, `view_categories` | 0 | 0, 266,240, 2,048, 2,048 | `pos.menu` |
| bank | `cardpay` | 0 | 0 | `money.bank` |
| | `wallet` | 316,320 (`bank.wallet`) | 0 | `bank.wallet` |
| | `payreq` | 54,512 (`bank.payreq_raises` 5,352, `bank.payreq_reasons` 49,160) | 0 | the raises, `money.bank`, `money.invoices`, `money.ledger_shared`, `money.sales_shared` |
| | `bank_ask` | 0 | 266,240 | `money.bank`, `money.invoices`, `money.ledger_shared`, `bank.wallet` |
| | `view_card`, `view_requests` | 0 | 23,072, 400 | `money.bank`, `bank.wallet`, plus `money.sales_shared` (card), `money.invoices`, `money.venue`, `bank.payreq_reasons` (requests) |
| invoices | `invoices` | 0 | 0 | `money.invoices`, `money.ledger_shared`, `money.bank` |
| | `watch` | 1,552 (`invoices.watch_raises`) | 0 | the raises, `money.invoices`, `money.bank`, `money.ledger_shared` |
| | `invoices_ask` | 0 | 266,240 | `money.invoices`, `money.ledger_shared` |
| | `view_list`, `view_files` | 0 | 12,288, 0 | `money.invoices`, `money.ledger_shared`, `money.bank`, `money.venue` |
| books | `bankbook` | 2,558,048 (`books.book`) | 5,184 | `books.book` |
| | `recon` | 3,245,984 (`books.matches`) | 0 | none |
| | `fiscal` | 74,472 (`books.fiscal`) | 0 | `books.fiscal` |
| | `monthend` | 182,800 (`books.months`) | 0 | `books.months` |
| | `monthcheck` | 4,944 (`books.monthcheck_raises`) | 4,944 | 9 selectors (the five `books.*`, `money.ledger_shared`, `money.invoices`, `money.sales_shared`, `money.venue`) |
| | `monthchange` | 38,544 (`books.monthchange_raises`) | 38,544 | the same 9 selectors |
| | `rules` | 0 | 0 | `books.book`, `books.matches`, `money.ledger_shared`, `money.invoices`, `money.bank` |
| | `planner` | 0 | 53,624 | the three `books.*`, `money.ledger_shared`, `money.invoices`, `money.bank` |
| | `ask_lines`, `ask_match`, `ask_close` | 0 | 285,040, 266,240, 266,240 | `books.book`, `books.matches` / `books.months` / `books.fiscal`, `money.*` |
| | `view_lines`, `view_match`, `view_status`, `view_pnl`, `view_devices`, `view_export` | 0 | 66,560, 2,216, 360, 2,048, 0, 2,688 | `books.*` and `money.*` per view (`money.sales_shared` for status, pnl, devices, export) |
| each tools subsystem | `declare.rows` | 21,616 (`declare.table` 48, `declare.progress` 21,568) | 32,768 | its own two |
| | `call.unwrap_2` | 8 (`call.starts`) | 0 | `call.starts` |

`money_venue` (the copy of Venue's calendar, people and shifts facts) is read by `ask_money`, `view_money`, the cash views,
`bank.view_requests`, `invoices.view_list`, `view_files`, `monthcheck`, `monthchange` and the books views; nothing writes it but its own folds.

## Which inputs and routed kinds reach which module (measured in the plan)

| Kind | Handled or folded by |
|---|---|
| `clock.tick` of `money`, `pos` | handled and folded by that subsystem's `declare.rows` alone |
| `clock.tick` of `bank`, `invoices`, `books` | `declare.rows` and the watches: `bank.payreq`, `invoices.watch`, `books.monthcheck` and `books.monthchange` |
| `rt.started` | handled by the five `declare.rows`; folded by them and by the five `call.unwrap_2` |
| `rt.step_refused` (routed back) | handled by `payreq`, `watch`, `monthcheck`, `monthchange` (each answers with its `<sub>.raise_refused`); folded by the five `declare.rows` |
| `call.request_2` | `call.unwrap_2` of the five subsystems |
| `endpoints.verdict` | folded by the five `declare.rows` |
| 5 calendar, 4 people, 5 staff facts | folded by `money.venue` |
| `notify.opened`, `notify.rejected` | folded by `payreq`, `watch`, `monthcheck`, `monthchange`, and handled for the wake by `payreq`, `watch`, `monthcheck` and `monthchange`; `notify.raise` (an emit of theirs) is folded by them too |
| `pos.put_item`, `put_item_name`, `put_group`, `pull_complete` | `pos.items` |
| `pos.put_category`, `put_category_name`, `categories_complete`, `change_done`, `change_refused`, `category_done`, `category_refused` | `pos.changes` |
| `money.sales_put_receipt`, `sales_put_taken_up_to` | `money.sales` |
| `bank.cardpay_put_sale`, `put_taken_up_to` | `bank.cardpay` |
| `bank.wallet_put_balance`, `put_beneficiary`, `put_beneficiary_name`, `put_txn` | `bank.wallet` |

Outlets: none. Inputs: the five ticks. The routed kinds Money takes are the 37 above; it emits to other systems 34 routes
(`sales.night_figures` and `books.fiscal_device_set` to Venue; 21 facts to Outside; the five `call.reply`, five `declare.row` and
`notify.raise` to Front).

## The routes of 4.8 as the bench builds them (71)

Into Money (37): Front `call.request_2`, `endpoints.verdict`, `notify.opened`, `notify.rejected` (4); Venue's 14 facts; Outside's
19 mirror inputs (11 pos, 2 sales, 2 cardpay, 4 wallet). Out of Money (34): `sales.night_figures`, `fiscal.device_set` to Venue
(2); the 18 copied facts of `outside_foreign` and the 3 pulled-item facts (21) to Outside; `call.reply` and `declare.row` of each
subsystem and `notify.raise` to Front (11). Every foreign kind of `money_foreign` has a route. Strict wiring reports every removed
route but the five `declare.row` routes (the known gap, pinned by `a_missing_declare_row_route_is_not_reported_by_strict_wiring`).

## Measured bounds (`evplan_step_bound`, strict, Money with generated stand-ins for Venue, Outside and Front)

| Start kind | Bound in bytes |
|---|---|
| routed `call.request_2` | 3,882,496 (the largest) |
| `rt.started` | 1,314,840 |
| `clock.tick` of `money`, `pos` | 262,976 each |
| `clock.tick` of `bank` | 263,144 |
| `clock.tick` of `books` | 263,312 |
| `clock.tick` of `invoices` | 263,144 |
| routed `rt.step_refused` | 608 |
| routed pos mirror inputs | 312 to 784 (`pos.put_category` 784, `put_item` 776) |
| routed `money.sales_put_taken_up_to` | 28,576 |
| routed `money.sales_put_receipt` | 1,600 |
| routed `bank.wallet_put_beneficiary` | 1,168 |
| every other routed kind | 72 to 392 (pinned one by one in `money_bounds_test`) |

The largest bound plus 80 (a refusal) is 3,882,576; `step_bytes` is the next power of two above it, 4,194,304 (ruling AU2), not
4.8's prediction of 8,388,608 (4.8 says each system declaration task reports its exact bound; the bound passes the budget with
room, so no doubling). The inbox holds the largest input record (24 bytes, a tick; `inbox_bytes` 4,096).

## Tests

`tests/money_bench.c` builds the application `bench` of four systems in the order of the club application (Venue 1, Money 2,
Outside 3, Front 4): the real `money_system` and three stand-ins made from the route table `tests/money_routes.c`. A stand-in
system has one source module per subsystem (catalog of the real owner; Venue's `calendar`, `people`, `reservations`, `staff`,
Outside's `icash`, `d1`, Front's `mcp`, `notify`), which emits every kind routed out of its system at `rt.started` and handles every
kind routed into it, so that strict wiring finds every route fed and read; the stand-in systems carry the real `venue_foreign` and
`outside_foreign` catalogs, because strict wiring wants each foreign entry owned by another system.

| Test file | Proves |
|---|---|
| `money_instances_test` | five subsystems in slot order with their catalogs, each one's instances in order with `state_bytes` and no bind but the binds of `payreq`, `watch`, `monthcheck` and `monthchange`, the five shared instances |
| `money_budget_test` | the state sizes pinned, their sum 11,483,848, no state object shared, the five tick inputs, the five `clock.wake` outlets (P751), budgets, `the_scratch_is_the_largest_need_of_any_module` |
| `money_initial_test` | `the_initial_table_equals_<table>` for the five tables (AT1), tools only, own addresses {2, 1} to {2, 5}, no other initial |
| `money_wiring_test` | `the_system_builds_strict`, bench mode, Money alone only in bench mode, each route removed fails strict (three parts), the declare-row gap, every foreign kind routed, route counts per pair |
| `money_plan_test` | `declare_rows_own_address_matches_the_plan` x5, `call.unwrap_2` slots x5, the notify slots of the four raising modules, every selector read declared with its size, the handlers of the ticks, the refusal, the copies |
| `money_bounds_test` | every bound above, the power of two, the inbox |

## Left to T650c

T650c adds the 71 routes (as `club_routes`), deletes `club_money_placeholder` and its two stub instances (BN1), pins the marks of 4.8
with Money's `step_bytes` 4,194,304, regenerates every raw file (BF2) and tests the real Venue, Outside and Front instead of the
stand-ins.
