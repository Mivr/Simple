# bank.wallet

The domain module of the `bank` subsystem of the `money` system that keeps the Viva wallet's mirror: one balance per
wallet, the saved beneficiaries (IBAN, currency, archived, both names) and, once Viva issues the credentials, the wallet's
own transactions (`plan/wave5/port.md` sections 4.1, 4.5 (bank row), 11.4 (the T645b row); rules 4.2, D10, D22, D33, D41;
rulings T1, AD1, AE1, BF1). It never moves money. It receives the four mirror inputs Outside sends (D22), and either
records each as a fact or refuses it, in the step of the input. It replaces the old `wallet` module
(`systems/club/bank/wallet`: four commands, five facts, one slice of 316,320 bytes).

| Part | Content |
|---|---|
| module name | `bank.wallet`; descriptor `wallet_module` (`src/wallet_glue.c`) |
| handles | `bank.wallet_put_balance`, `wallet_put_beneficiary`, `wallet_put_beneficiary_name`, `wallet_put_txn` |
| emits | `bank.wallet_balance_set`, `wallet_beneficiary_set` (up to 8 in a step), `wallet_beneficiary_named`, `wallet_txn_set`, `wallet_rejected` |
| selector | `bank.wallet` (`wallet_book`, 316,320 bytes), folds the five facts |
| reads | `bank.wallet` |
| state | `wallet_state` (the book alone); no scratch, no tick, no conversation, no forward |

The module is pure: no writable data, no I/O, no calls into another module, no allocation, no recursion. The book is the
fold of the module's own facts (AE1, AD1), and a refused step leaves nothing open: every input is shape A, answered in its
own step, and a step refused elsewhere drops the facts and leaves the book as it was (the retry decides again). The facts
that Outside's copy and the views read (`balance_set`, `txn_set`) are external; the beneficiary facts and `rejected` are
internal (T640c catalog). No record has a "when" field the module sets: a fact carries the input's head time (D11), and the
balance's `changed_utc` and the transaction's `created_utc` are data of the wallet, kept as given.

## Rules, in the order of the old reactor

Every fact is emitted with the input's values; a refusal is one `wallet_rejected` (`record`: the account or `txn_id` as
received, zero for a balance; `command`: the ordinal 1 to 4 of the old commands; `reason`). Nothing is emitted when the
input changes nothing, so importing the same pull twice emits nothing.

| Input | Checks in order, the first failure is the reason | Fact |
|---|---|---|
| `put_balance` | `BAD_FIELD` (wallet 0, currency 0 or above 999, primary above 1, reserved); `BAD_AMOUNT` (amount, available or overdraft beyond +-2,000,000,000); `BAD_TIME` (`changed_utc <= 0`); `FULL` (a new wallet while 8 are held) | nothing when amount, available, overdraft, currency and primary are stored as given (a newer `changed_utc` alone is nothing); else `balance_set` |
| `put_beneficiary` | `BAD_FIELD` (a flag other than `ARCHIVED`, currency above 999, reserved); `BAD_IBAN` (`iban_len` outside 15..34, bytes after it, `argcode_iban_valid` false); the end marker (all-zero account) is checked for reserved bytes only | the gone facts, then nothing when the stored one is not gone and has the same IBAN, `ARCHIVED` bit and currency, else `beneficiary_set` with `prev_account` zero; a new account while 128 are held: `FULL` after the gone facts |
| `put_beneficiary_name` | `BAD_FIELD` (field not 1 or 2, flags above 1, `len` above 52, bytes after `len`, a byte below 0x20, reserved); `UNKNOWN` (no stored beneficiary with that id; a gone one is stored) | nothing when the stored text and its cut flag are equal; else `beneficiary_named` |
| `put_txn` | `BAD_FIELD` (`txn_id` zero, `text_len` above 20, bytes after it); `BAD_AMOUNT` (amount or balance after beyond the limit); `BAD_TIME` (`created_utc <= 0`) | nothing when a kept transaction is byte-equal; else `txn_set` |

Gone detection is the old one: the adapter puts one complete list in ascending account order, each input naming the
account before it in `prev_account` (zero for the first), and ends it with an all-zero account whose `prev_account` is the
last one. An input marks each stored beneficiary that is not gone and lies strictly between `prev_account` and `account`
(for the end marker: strictly above `prev_account`), in ascending order, at most 7 (`WALLET_GONE_PER_PUT`), with a
`beneficiary_set` of its stored values, `prev_account` zero and flags `GONE` plus its `ARCHIVED` bit. The rest are found by
the next pull. A put out of order marks nothing. At most 7 gone facts and one more: `wallet_beneficiary_set` is declared
with `most` 8.

## The book and its folds

One selector holds everything, so that handler and fold decide on the same part (AD1): 8 balances ascending by wallet, 128
payees ascending by account bytes (gone ones keep their slot) and a ring of 4,096 transactions, with `newest_txn_utc` and the
counts. A fold reads the book and its record only. The old module's slice, byte for byte (`wallet_slice_t` is `wallet_book`).

| Fact | Effect | Counted in `n_rejected`, nothing else changed |
|---|---|---|
| `balance_set` | replace the wallet or insert it, ascending by wallet id | a payload the input would refuse; a new wallet while 8 are held |
| `beneficiary_set` | replace or insert, ascending by account bytes; IBAN, currency, `ARCHIVED` and `GONE` from the fact; the names and the two cut flags are kept | an all-zero account, a payload the input would refuse (a fact may also carry `GONE`); a new beneficiary while 128 are held |
| `beneficiary_named` | the beneficiary name (`NAME_CUT` 4) or friendly name (`FRIENDLY_CUT` 8) and its cut flag | a payload the input would refuse; an unknown account |
| `txn_set` | update a kept transaction with that id in place, else write slot `txn_next` of the ring (the oldest when full) and move `txn_next`; `newest_txn_utc` keeps the maximum `created_utc` ever folded | a payload the input would refuse |
| `rejected` | `n_rejected` + 1, saturating | never |

Applying a fact twice gives the bytes of applying it once, and the facts of a run folded into a zeroed book give the same
bytes (`refold_gives_the_same_state`).

## Capacity (ruling BF1)

The old counts stay: 8 wallets, 128 beneficiaries, 4,096 transactions. The old module held no per-text slots beyond the
fixed fields the slice has (a name is 52 bytes inline, a transaction text 20), so there is no pool and the state is the old
316,320 bytes: nothing changes in capacity and no case is refused that the old module accepted.

## Values read from state (ruling T1)

`n_wallets`, `n_payees` and `n_txns` are clamped to their arrays before any index (`wallet_wallets_used` and the others); a
counter is only compared with its limit before an increment; `txn_next` at or past the ring writes slot 0; a stored text
length above its field is read as the field (52, 34); every lookup is a bounded search over the used part; no time or amount
is used in a sum (they are compared). `wallet_txn_count` answers the clamped count (the old one answered the stored count).

## Selectors for the ask and the view

Every selector takes a `const wallet_book *` (the other modules of the subsystem read `bank.wallet` through
`ev_view_state`) and NULL gives NULL, 0 or the empty text. `wallet_balances` (the wallets ascending by id), `wallet_primary`
(the wallet of that currency with `primary` 1, else its lowest wallet), `wallet_payee_find` (by account, also when gone),
`wallet_payee_by_iban` (the first not gone and not archived by account order, else the first archived), `wallet_payees`
(not gone, not archived unless asked, by friendly name bytes, then name bytes, then account; the first `cap`),
`wallet_payee_name`, `_friendly`, `_iban`, `wallet_txn_count`, `wallet_newest_txn_utc` and `wallet_txns_between` (from
`range->from_utc` up to `range->to_utc`, newest first, equal times by ascending `txn_id`, the newest `cap`; the range is a
`wallet_range`, so the call has four parameters).

`wallet_id_from_text` (36 characters with dashes, or 32 hex digits, or 1 to 19 decimal digits without a leading 0: the 16
raw bytes, the decimal value as 8 little-endian bytes) and `wallet_id_to_text` (decimal when bytes 8..15 are zero, else the
36-character lower-case UUID) are the old account-id conversions, kept here because no library holds them (D15 moved only
the two shape checks: `argcode_iban_valid` and `argtext_wallet_id_valid`). The IBAN check is `argcode_iban_valid`.

## Differences from the old module

- The four commands are inputs of Outside (D22) and the facts are the catalog's (T640c): `bank.wallet_put_*` and
  `bank.wallet_*_set`. A `rejected` fact carries the ordinal of the old command (1 balance, 2 beneficiary, 3 name, 4 txn).
- The reserved bytes of an input are refused by the layout check before the handler (they cannot reach it through the
  runtime); the handler still answers `BAD_FIELD` for them, tested by calling it directly (`wallet_direct`).
- No `corr` or `mono_ms` to copy: the runtime gives a fact the cause and time of its input.
- The old tests of a wrong version, a NULL argument or a record of another type have no counterpart (the glue passes the
  state, a fact kind is not an input: `a_fact_kind_is_not_an_input`, `a_call_without_the_book_emits_nothing`).
- The selectors take the book (`wallet_book`), not the old slice, and `wallet_payee` is `wallet_payee_find` (the type took
  the name); `wallet_txns_between` takes a range.

## Old tests

Each old case keeps its name where its meaning survives; those that cannot are listed.

| Old file | New file | Cases without a counterpart or renamed |
|---|---|---|
| `wallet_balance_test` | `wallet_balance_test` | `a_new_balance_is_set_with_corr_and_time_of_its_command` is `a_new_balance_is_set_in_its_step` (the head time, no corr); `a_wrong_version_a_fact_or_null_arguments_produce_nothing` is `a_fact_kind_is_not_an_input` and `a_call_without_the_book_emits_nothing` (`wallet_open_test`); the reserved byte of `a_bad_wallet_currency_primary_or_reserved_is_bad_field` runs directly |
| `wallet_payee_test` | `wallet_payee_test` | the two reserved byte cases run directly |
| `wallet_name_test` | `wallet_name_test` | the reserved byte runs directly |
| `wallet_txn_test` | `wallet_txn_test` | none |
| `wallet_fold_test` | `wallet_fold_test` | `a_fact_of_another_version_counts_and_other_types_do_nothing` (no version in the head; the fact kinds are the module's) |
| `wallet_capacity_test`, `wallet_select_test`, `wallet_scenario_test` | the same names | none (the full tables are seeded by stored facts, the ring by 4,096 folds) |
| `wallet_id_test` | `wallet_id_test` | the IBAN cases call `argcode_iban_valid` (D15), the id cases `wallet_id_from_text` and `wallet_id_to_text`; the three UUID shape cases are one more test (`uuid_and_hex_texts_of_a_wrong_shape_are_refused`, the old one held ten checks) |
| `wallet_layout_test` | `wallet_open_test` | the layouts are the catalog's (T640c); the book's sizes and offsets are `_Static_assert`s in `wallet.h` and pinned in `the_state_is_the_old_slice_without_a_change_in_its_layout`; the type table and module are `the_module_handles_the_four_inputs_and_folds_the_five_facts` |
| `wallet_hub_test` | `wallet_open_test`, `wallet_scenario_test` | the hub is the runtime's: `a_refused_command_is_answered_with_one_rejected_fact` is `every_refusable_input_is_refused_in_its_step`, `replaying_the_hub_facts_into_a_fresh_hub_gives_the_same_bytes` is `refold_gives_the_same_state` |

New tests: `a_refused_step_leaves_the_book_as_it_was`, `refold_gives_the_same_state`,
`a_step_of_unknown_time_is_handled_as_any_other`, `a_step_older_than_the_last_is_handled`,
`every_input_that_changes_something_emits_its_fact_in_the_step`, `every_refusable_input_is_refused_in_its_step`, and the
T1 tests of `wallet_stored_test` (`put_balance_on_a_stored_count_past_the_limit_is_refused_full`,
`put_beneficiary_on_a_stored_count_past_the_limit_is_refused_full`,
`stored_fold_outside_the_array_changes_nothing_in_a_full_state`, a stored ring position and count, extreme amounts and
times, a stored newest time, stored text lengths past their fields).

## Fuzz and mutation

`wallet_fuzz` (`tests/wallet_fuzz*.c`, `wallet_model*.c`): a prelude of counts and tables at their limits (stored counts of
`UINT32_MAX`, 8 wallets, 128 beneficiaries, 4,096 transactions, the newest time and the rejected count at the top), up to 12
stored facts with extreme fields (`INT64_MAX`, `INT64_MIN`, one past each range, ids past the pools), then up to 3 inputs,
each delivered directly or as a step, with `stored` on and off, compared byte for byte with a model of the rules in standard C
(the model's lookup is the module's search, so that it agrees on states no fold would write), the model's fold applied to a
copy of the book, the two books compared at the end and the refold of the journal compared with the book.

Results: the standard run (`-seed=1 -runs=200000`) ran clean locally in 435 s. Four guards were mutated and restored (`git status`
clean for `src/`): the full-table check of `put_balance` (`>=` to `>`: two directed tests and the fuzz fail), the seven-gone
limit (`+ 1`: two directed tests and the fuzz fail), the clamp of `n_txns` (two directed tests and the fuzz-built sanitizer
report fail) and the clamp of `txn_next` (one directed test and the sanitizer report fail).

## Files

| File | Content |
|---|---|
| `wallet.h` | the book types and the sizes pinned by `_Static_assert`, the descriptor, the selectors, the id conversions |
| `src/wallet_glue.h`, `src/wallet_glue.c` | the glue of runtime 5.2: thunks, emit tables, handlers, folds, selector, read, the descriptor, the accessor and the five emit functions |
| `src/wallet_balance.c`, `wallet_payee.c`, `wallet_name.c`, `wallet_txn.c` | the four handlers (and the balance and transaction folds) |
| `src/wallet_payee_fold.c`, `wallet_reject.c` | the beneficiary and name folds, the refusal and the counter |
| `src/wallet_check.c`, `wallet_find.c` | the payload rules, the lookups and counts |
| `src/wallet_select.c`, `wallet_lists.c` | the selectors |
| `src/wallet_id.c` | the account-id conversions |
| `tests/wallet_bench.*`, `wallet_direct.*` | the bench on the kit (the bank subsystem with this module and a refusing instance) and a direct harness for payloads the layout check refuses (test kits) |
| `tests/wallet_*_test.c` | the cases above |
| `tests/wallet_model*.c`, `wallet_fuzz_*.c`, `wallet_fuzz.c` | the model, the generators, the preludes and the fuzz target |
