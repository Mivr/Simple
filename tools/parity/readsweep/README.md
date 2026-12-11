# tools/parity/readsweep: every read over every id and night (T692a)

The read sweep of `plan/wave5/port.md` section 7 (D17, the T692a row): after a full-size conversion, every read tool
is called over every id and every night of the log, on the old runner with the old log and on the new runner with
the converted file, and the two transcripts must be equal byte for byte. The ids come from the old state dump of the
log (`tools/convert/check:check_dump_old` or `tools/dump/old`), so the list is fixed before either side answers.

## Interface

| Declaration | What it does |
|---|---|
| `readsweep_reset(ids)`, `readsweep_collect(ids, dump)` | Takes the ids out of the lines of an old dump: `people.person id`, `calendar.event id` and `reservations.record id` (32 hex digits, written as a uuid), `feedback.request id` (written `R-<id>`), `invoices.record id`, `bank.request id`, `pos.item pos_id` (`new-<key>` for a product not yet in the POS). A value of another shape is skipped; past 8,192 ids of one kind `dropped` counts the rest |
| `readsweep_plan(ids, range, sink)` | Calls `sink->emit(context, form, arguments)` once per read, in a fixed order (below); false for a NULL sink, a backward range or a refused emit |
| `parity_readsweep <old dump> <first day> <last day> <at seconds> <credential> <directory>` | Writes `readsweep-1001.case`, `-1002`, ... of at most 2,000 calls each (the case limit is 4,096 steps), the first with `tools/list` and `initialize`; case n starts `at <seconds> + n`. Prints the number of calls, of files, of ids per kind and of ids dropped. Exit 0, 1 (a file not written), 2 (usage, the dump unreadable) |

## The reads (the cutover rehearsal's read list, without its caps on ids and nights)

1. Fixed: `people.list` (with and without removed), `calendar.series`, `calendar.upcoming` (50), `pos.list_categories`,
   `pos.list_products` (retired too), `pos.check_changes`, `shifts.list_positions`, `shifts.list_defaults`,
   `shifts.mine`, `labour.contracts`, `bank.wallet` (archived too), `invoices.list_files` (unreadable too), `cash.list`,
   `cash.counts`, `cash.balance`, `sync.status`, `feedback.list`; `notifications.list` per status (open, done, all),
   `bank.list_requests` (open, paid, cancelled, all), `invoices.list` (unpaid, paid, all, problems), `feedback.list`
   (each of its eight states).
2. Windows of 62 days: `money.list`, `cash.summary`, `bank.card_income`, `calendar.find`, `notifications.list` (all);
   windows of 31 days: `labour.coverage`, `shifts.list`.
3. Every night: `money.get`, `cash.balance`, `reservations.list` (cancelled too), `bank.card_income`.
4. Every month: `books.accounts`, `books.lines` (all), `books.suggest`, `monthend.status`, `.devices`, `.fiscal`,
   `.pnl` (both), `labour.report`, `labour.export` (schedule, hours), `monthend.export` (its six parts).
5. Every id: `feedback.get`, `reservations.get`, `invoices.get`, `bank.list_requests` by request, `pos.check_changes`
   by product, `money.get`, `shifts.list_defaults` and `reservations.list` by event, `shifts.list` by person (the
   first 30 days).

## Tests

| File | Proves |
|---|---|
| `tests/readsweep_ids_test.c` | every id kind shaped for its read; a full list counts what it drops; a value of the wrong shape skipped |
| `tests/readsweep_plan_test.c` | the call count and lines of a three-night range; every found id gets its reads; the plan read back by `case_read` is a valid case; a backward range plans nothing |

## Runs

The full-size runs and their results are in `plan/wave5/convert-report.md` ("The read sweep").
