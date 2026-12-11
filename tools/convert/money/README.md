# convert/money: Money's mapping for the converter (money, pos, bank)

The pure mapping of `plan/wave5/port.md` 7.1 and 7.2 for the Money system's subsystems (task T651a). It plugs into the
frame (`tools/convert/frame`, T606a) as one `convert_mapping` row: `money_convert_mapping(&context)` claims the 43 stored
old kinds of `systems/club/money/{sales,forecast,ledger}`, `systems/club/pos/catalog` and
`systems/club/bank/{cardpay,wallet,payreq}` and writes every event into system `MONEY_CONVERT_SYSTEM` (1, `CLUB_MONEY`)
through `convert_emit`. Its second pass (`after`, the fold-only pass of 7.2) writes `money.sales_night_figures`.
`club.called` is the frame's: inside a call it becomes `money.imported_call` before the first Money event of the group.

No allocation, no I/O, no writable static data: everything it holds is in the caller's `money_convert` (keep it in
static storage, clear it with `money_convert_reset` before a run). It never depends on `systems/club`: the old payloads
are vendored under `old/` with the prefix `old_` and their `_Static_assert`s; the three tests that include the old
headers are `money_layout_test`, `money_pos_layout_test` and `money_bank_layout_test` (kinds, sizes and offsets).

## Kinds

Every old stored kind converts to a record; none converts to nothing. The old commands (`*_PUT_*`, `ADD_*`, `REQUEST`,
`CANCEL`, ...) were never stored and are not claimed (`exactly_the_old_stored_kinds_are_claimed`).

| Old kind | New event | How | Test |
|---|---|---|---|
| `sales.receipt_set`, `night_totals_set`, `night_totals_dropped`, `taken_up_to` | same names under `money.sales_` | the payload as it is (same layouts) | `money_sales_test` |
| `sales.rejected` | `money.sales_rejected` | `command` 0x0500 to 0x0502 becomes 1 to 3 | `money_sales_test` |
| `forecast.set` | `money.forecast_set` | 56 bytes to 48: `made_utc` is the head time (rule `WHEN`); the old `reserved` must be zero | `money_sales_test` |
| `forecast.cleared` | `money.forecast_cleared` | as it is | `money_sales_test` |
| `forecast.rejected` | `money.forecast_rejected` | `command` 0x0510, 0x0511 becomes 1, 2 | `money_sales_test` |
| `ledger.entry_added` and its `text_set` parts (field 1) | `money.ledger_entry_added` | 40 bytes, then the counterparty and the note as the tail; `recorded_utc` is the head time; `text_missing` 1 when the note is not whole | `money_ledger_test` |
| `ledger.count_recorded` and its `text_set` parts (field 2) | `money.ledger_count_recorded` | 64 bytes, then the note; `counted_utc` is the head time | `money_ledger_test` |
| `ledger.text_set` with no held record | nothing of its own | the duplicate of the last applied part is skipped (the old fold ignored it); any other stops (`text_without_record`, `text_done`) | `money_ledger_test` |
| `ledger.entry_voided` | `money.ledger_entry_voided` | 16 bytes, then the reason; `voided_utc` is the head time | `money_ledger_test` |
| `ledger.rejected` | `money.ledger_rejected` | `command` 0x0520 to 0x0525 becomes 1 to 6 | `money_ledger_test` |
| the 17 `pos.*` facts (`item_set` to `category_dropped`) | the same 17 under `pos.` | as they are, in the old order; `pos.rejected` keeps the old command ids (T640b) | `money_pos_test` (one test each) |
| `cardpay.sale_set`, `taken_up_to` | `bank.cardpay_sale_set`, `cardpay_taken_up_to` | as they are | `money_bank_test` |
| `cardpay.rejected` | `bank.cardpay_rejected` | `command` 0x0C00, 0x0C01 becomes 1, 2 | `money_bank_test` |
| `wallet.balance_set`, `beneficiary_set`, `beneficiary_named`, `txn_set` | same names under `bank.wallet_` | as they are | `money_bank_test` |
| `wallet.rejected` | `bank.wallet_rejected` | `command` 0x0C08 to 0x0C0B becomes 1 to 4 | `money_bank_test` |
| `payreq.added` and its `reason_set` parts | `bank.payreq_added` | 56 bytes, then the reason; `requested_utc` is the head time; `text_missing` 1 when no whole reason came in the group | `money_payreq_test` |
| `payreq.reason_set` in a later group | `bank.payreq_reason_set` | the whole reason once its parts are in, time rule `RULES` | `money_payreq_test` |
| `payreq.payment_marked` | `bank.payreq_payment_marked` | 40 bytes to 32: `marked_utc` is the head time | `money_payreq_test` |
| `payreq.cancel_recorded` | `bank.payreq_cancel_recorded` | 16 bytes to 8: `cancelled_utc` is the head time | `money_payreq_test` |
| `payreq.rejected` | `bank.payreq_rejected` | `command` 0x0C10 to 0x0C13 becomes 1 to 4 | `money_payreq_test` |

Every other event takes the frame's time rule `RULES`. A record of version other than 1 is `CONVERT_UNMAPPED`; non-zero
bytes past an old payload stop (`bytes_past_the_old_payload_stop`).

## Amounts

No amount is rounded, scaled or wrapped: every amount is copied at its own width (cents stay cents). `money_amounts_test`
writes, for each field below, the low and high values of the new catalog's range and a plain value, and reads them back
exactly; one past each end gives `CONVERT_RANGE` naming the field with the raw value (the frame's check, never clamped).

| Old field | New field |
|---|---|
| receipt `cash_cents`, `card_cents`, `other_cents`, `tip_cents` (i32) | same, i32, offsets 16 to 28 |
| night totals `bar_cents`, `door_cents` (i64) | same, i64 |
| forecast `low_cents`, `expected_cents`, `high_cents`, `bar_cents`, `door_cents` (i64, offsets 16 to 48) | same, i64, offsets 8 to 40 |
| ledger entry `amount_cents` (i32) | same, i32 |
| ledger count `counted_cents` (i32), `book_cents` (i64), `coins_cents` (i32) | same widths, offsets 8, 16, 32 |
| pos item and change `price_cents` (i32) | same, i32 (no range) |
| cardpay `amount_cents`, `tip_cents`, `commission_cents` (i32) | same, i32 |
| wallet balance `amount_cents`, `available_cents`, `overdraft_cents`, txn `amount_cents`, `balance_after_cents` (i64) | same, i64 |
| payreq `amount_cents` (i32, offset 16) | same, i32, offset 8 |

## Holding and joining

One record at a time is held: a ledger entry, a ledger count or a payment request. One old tool call was one group (one
corr), so a record and its text parts come in one group. The text parts of the held record are staged (one stage for
the ledger note, one for the payment reason, `textparts` rules: a part out of order or of another owner stops); any
`*.rejected` is queued behind the held record (at most 8). Anything else, and the end of every group, writes the held
record, then its queue. A ledger part of another group stops (`text_without_record`): the old code never wrote one.
One exception is the old reactor's own order: a count that settles writes its correction entry (`correction_entry`, kind 5, flag
`FROM_COUNT`, no note) right after itself, and the count's note parts come after that entry. Such an entry is kept behind the held
count and written right after it, so the parts still join the count (`a_count_note_after_its_correction_entry_joins`; any other
entry between a count and its note still stops, `an_entry_not_from_the_count_before_its_note_stops`). Found by T691a on a real log.
A payment reason whose parts did not all come in the request's group leaves the request with `text_missing` 1; its later
parts (from part 0) make one `bank.payreq_reason_set` when whole.

## Pools (BF1)

The converter folds every event it writes into its own copies of `money_ledger_shared`, `money_bank` and `payreq`
(the module fold tables). Before a record with text it checks the pool that would take it; if it does not fit, the
conversion stops with `CONVERT_MAPPING`, `in_tail` set, the field naming the pool (`ledger_pool_bytes`,
`reason_pool_bytes`, `reason_set_pool_bytes`) and `value` the bytes the pool would need. Nothing is truncated. The ledger pool is the old
1,048,576 bytes again since P760, the capacity of the old ledger's texts. Tests:
`the_*_pool_fits_to_its_last_byte` and `a_*_past_the_pool_stops` in `money_checks_test`.

## Night figures (7.2)

The old sales code derived each night's figures (source, final, hours, totals) when shown; the new `money.sales_shared`
folds them, and `money.sales_night_figures` records them. After the last fact, the second pass reads the folded
`money.sales_shared` and writes one `money.sales_night_figures` for each night a receipt or night total touched, in night
order, at the time of that night's last record (rule `EXACT`). `night_figures_after_the_last_fact` converts a fixture of
three nights and checks the figures; `money_old_figures_test` folds the same fixture into the old sales code and checks
the same values (source, final, the hour cells), so the new figures equal what the old code shows.

The differential over generated logs: the old sales library (`systems/club/money/sales`) and the new one
(`systems/money/money/sales`, which the converter's second pass calls) define the same global names (`sales_module`,
`sales_kept_of`, `sales_kept_matches`, `sales_normalise`, `sales_receipt_problem`), so no binary can link both. The two
sides are therefore joined by one pinned result (`pinned_figures` in `tests/money_generated.c`): 300 old Money logs are
generated from seeds 1 to 300 by the fuzz's generator (`tests/money_fuzz_gen.c`, shaped records only, no broken
record), and for every night a receipt or night total of the log touches, the source, the final flag and the 48 hour
cells are added into one FNV-1a digest, with counts beside it (1,510 nights, 1,151 from receipts, 175 from totals, 1,107
final, 177 hour cells with receipts). `the_old_code_gives_the_pinned_figures` (`money_old_nights_test`, which links the
old library and not the converter) folds each log through the old `sales_fold` and reads `sales_night`,
`sales_night_final` and `sales_night_hours`; `the_new_figures_equal_the_old_pinned_figures` (`money_real_test`) converts
each log with the real Money catalogs (every one converts) and reads the written `money.sales_night_figures`. Both must
give the pinned digest and counts, so the old and the new figures are equal on every night of every log.

## Fuzz

`tests/money_fuzz.c`: up to 48 old records, raw (any stored kind, any bytes) or shaped (calls, receipts, totals, ledger
entries and counts with whole or cut notes, voids, payment requests with reasons in the same or a later group,
rejections, pos keys, and broken records the converter must refuse: bytes past an old payload, a rejection of an
unknown command, a request without a reason), a pool preset near its capacity. One input in eight runs the whole frame, the others call the
mapping directly. Checks: only the expected results; a shaped log with a broken record stops; any other shaped log converts or stops only on a pool, with the named pool
and a value past it; no module refused a text; every written ledger and payreq tail has the length its head declares
and the letters the shaped records wrote; `text_missing` exactly when the note is not whole; one figures record per
touched night, and on the frame path (shaped inputs) one figures record for exactly the nights the old log touches. The
old code's own figures are not compared inside the fuzz: it cannot link the old sales library (above); the pinned
differential covers that.

Fuzz group (ruling CJ3). The fuzz converts into a group of `KIT_FUZZ_GROUP_BYTES` (256 KiB) instead of the club's 4 MiB,
so each input clears less memory; the directed tests keep the club group (`the_fuzz_group_is_only_for_the_fuzz`). The
bound, in `tests/money_kit.h`: a fuzz output has at most `KIT_FUZZ_EVENTS` (160) events and deliveries, each payload at
most `KIT_FUZZ_EVENT_BYTES` (1,024 bytes), so it needs at most 160 × `rawfile_event_bytes(RAWFILE_RECEIVED, 1024)` bytes,
and `the_fuzz_group_holds_its_most_events` checks that this fits the group: no group splits, the output is the one the
club group gives. Every fuzz run checks the bound (`convert_money_kit_fuzz_fits` in `tests/money_bound.c`: events plus deliveries, and
the payload of every written record) and fails past it; `an_output_past_the_bound_is_seen` shows the check refuses one
event too many and one byte too many, and `an_output_past_the_group_is_refused` that a direct output larger than its
group stops with `CONVERT_FULL`, which the fuzz never accepts. Largest seen over the 200,000 standard runs and the corpus:
44 events and deliveries, a 392-byte payload.

```
buck2 build //tools/convert/money:money_fuzz__bin --target-platforms toolchains//:linux_fuzz --show-full-output
<binary> -seed=1 -runs=200000 -rss_limit_mb=2048
setarch -R <binary> -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048
```

## Mutation check of the key guards

Each mutant below was built in release mode with the tests and in fuzz mode, then restored (`git status` clean for
`src/`). Every one fails a directed test and stops the fuzz (standard command, `-seed=1 -runs=200000`; after ruling CJ3 the
fuzz stops them at runs 12,757, 5,596, 3,686, 8,192 and 3,961, in the order of the table).

| Guard | Mutant | Directed test that fails |
|---|---|---|
| pool check (BF1), `money_convert_emit.c` | never stops | `a_ledger_text_past_the_pool_stops`, `a_reason_past_the_pool_stops`, `a_reason_set_past_the_pool_stops` |
| zero bytes past an old payload, `money_convert.c` | not checked | `bytes_past_the_old_payload_stop` |
| command range of a rejection, `money_convert_simple.c` | `>=` becomes `>` | `a_rejection_of_an_unknown_command_stops` |
| a note is whole only at `note_len`, `money_convert_ledger.c` | any whole text is the note | `a_whole_note_short_of_note_len_is_missing` |
| `reason_len` 0, `money_convert_payreq.c` | accepted | `a_request_without_a_reason_stops` |

## Ambiguities and choices

- Ruling BT1: Money has one imported call, `money.imported_call`; `pos.imported_call` was removed from `money.pos`. The
  test application holds the real Money catalogs (`money`, `pos`, `bank`, `books`, `invoices`; `money.foreign` needs
  owning modules, which a converter has not), test `the_real_money_catalogs_convert`.
- `payreq.added` with `reason_len` 0 stops: the old command refused it and the new fold refuses it with
  `text_missing` 0.
- The pool check is conservative: it counts every byte of the text against the pool before the fold sees it.
- Figures are written only for nights this log touched.
