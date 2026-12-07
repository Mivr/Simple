# tools/loggen: the synthetic log generator (T690a)

Makes case files of `tools/parity/case` that drive the old application through its write tools, so that the old
runner (`tools/parity/old`) writes a large old log from invented data only. Phase 5 uses the logs to test the
converter and the new application on volume; nothing here is real club data.

## Use

`loggen <seed> <days> <variant> <out>` writes the numbered chain `<out>/0001.case`, `0002.case`, and so on. Run the
files in order on one old-runner log directory (a file run after another replays the log). Variants:

| Variant | What it makes |
|---|---|
| `normal` | `days` days. Each day is ten units (people, cash, reservations, feedback, money, invoices, books, month end, shop, staff) and `ticks 600` |
| `fill` | The `days` argument is ignored. Fills every store a write tool can reach to its cap, once, then tries one more and keeps the refusal |

Every file keeps to the case limits (4,096 steps and 1 MiB; they do not change). A unit is never split over two
files. The start is the phase 3 seed (`parity_old seed`, 20 events); bookings use those events and nothing scripts d1.
The same seed and arguments give the same files byte for byte; the log differs by seed. Values are derived from the
call operands, never from replies, except the reservation ids, which come from captures (`$BOOKED`).

## Caps the fill variant reaches

The fill takes 10 files and 36,753 steps. Every row below is reached; a runner proof (ruling CD6) was done once on the
release build: the full fill chain on the old runner, then the old dump, gave every value in the table, and 24 steps
were refused (the cap's refusal at cap + 1, text in the last column). T691a runs the fill chain again at full size.

Six caps stay ctests on the old runner, each in a target of at most 2 s alone in the sanitizer build
(`fill_forecasts_test`, `fill_fiscal_test`, `fill_classes_test`, `fill_contracts_categories_test`, test
`fill_variant_reaches_every_cap`): FORECAST_NIGHTS_CAP, FISCAL_DEVICES_CAP, FISCAL_REPORTS_CAP, MONTHEND_CLASSES_CAP,
CONTRACTS_CAP and POS_GROUPS_CAP. They pin the dump's value and the refusal text.

The other 21 caps cost more than 2 s on the runner, so they are pinned at the generator level, with no runner:
`fill_chain_reaches_<cap>_by_count` (target `loggen_count_test`) checks the number of calls of the cap's write tool in
the generated chain, by value, in the files and order the runner takes. A count is the cap plus the one refused call.

| Cap | Pinned calls |
|---|---|
| PEOPLE_CAP | people.add 1 (the seed holds 128 people; the add is refused) |
| RESV_CAP, RESV_CHANGES_CAP | reservations.book 49 (48 and one refused), reservations.update 209 (208 and one refused) |
| REQUESTS_CAP | feedback.request 513, feedback.report 512 |
| REQUESTS_COMMENTS_CAP | feedback.comment 4,097 |
| REQUESTS_CHANGES_CAP | feedback.edit 4,097 |
| LEDGER_ENTRIES_CAP | cash.add 6,145 |
| LEDGER_COUNTS_CAP, LEDGER_VOIDS_CAP | cash.count 513, cash.void 513 |
| PAYREQ_CAP, NOTIFY_CAP | bank.request_payment 2,049 (the notifications also need the `ticks`, not counted) |
| INVOICES_CAP | invoices.submit_file 8,193 |
| INVOICES_IBANS_CAP | invoices.submit_file 1,025, invoices.submit_reading 1,025 |
| BANKBOOK_ACCOUNTS_CAP, BANKBOOK_STATEMENTS_CAP, BANKBOOK_LINES_CAP | books.set_account 17, books.submit_statement 1,025, books.submit_lines 1,025 |
| MONTHEND_MONTHS_CAP, MONTHEND_MARKS_CAP | monthend.close 240, monthend.confirm 2,050 |
| RECON_MATCHES_CAP, RECON_MEMBERS_CAP, RECON_MONTHS_CAP | books.match 1,777 (with the statements and lines above) |

`the_reached_caps_are_pinned_by_value` pins every value below.

| Cap | Value | Source | Counted as | Refusal text pinned |
|---|---|---|---|---|
| PEOPLE_CAP | 128 | systems/club/people/people/people.h:14 | `people.counts people` | the list of people is full (128 people |
| RESV_CAP | 2048 | systems/club/reservations/resv/resv.h:13 | `reservations.counts records+bookings_waiting` | the reservation store is full |
| RESV_CHANGES_CAP | 256 | systems/club/reservations/resv/resv.h:14 | `reservations.counts waiting` | too many changes are waiting for the website |
| REQUESTS_CAP | 1024 | systems/club/feedback/requests/requests.h:15 | `feedback.counts requests` | the list of requests is full (1024 requests) |
| REQUESTS_COMMENTS_CAP | 4096 | systems/club/feedback/requests/requests.h:16 | `feedback.counts comments` | no room for more comments (4096 in all) |
| REQUESTS_CHANGES_CAP | 4096 | systems/club/feedback/requests/requests.h:17 | `feedback.counts changes` | no room for more status changes and edits (4096 in all) |
| LEDGER_ENTRIES_CAP | 6144 | systems/club/money/ledger/ledger.h:15 | `cash.counts entries` | the cash ledger is full (6144 entries) |
| LEDGER_COUNTS_CAP | 512 | systems/club/money/ledger/ledger.h:16 | `cash.counts counts` | the list of cash counts is full (512) |
| LEDGER_VOIDS_CAP | 512 | systems/club/money/ledger/ledger.h:17 | `cash.counts voids` | the list of voided entries is full (512) |
| FORECAST_NIGHTS_CAP | 1024 | systems/club/money/forecast/forecast.h:13 | `money.forecast_counts nights` | the forecast table is full (1024 nights) |
| PAYREQ_CAP | 2048 | systems/club/bank/payreq/payreq.h:18 | `bank.request_counts requests` | the list of payment requests is full (2048) |
| NOTIFY_CAP | 2048 | systems/club/notify/alerts/alerts.h:15 | `notify.counts records` | none (value only) |
| INVOICES_CAP | 8192 | systems/club/invoices/invoices/invoices.h:16 | `invoices.counts records` | the invoice list is full (8192 files) |
| INVOICES_IBANS_CAP | 1024 | systems/club/invoices/invoices/invoices.h:17 | `invoices.counts ibans` | the list of IBANs is full (1024) |
| BANKBOOK_ACCOUNTS_CAP | 16 | systems/club/books/bankbook/bankbook.h:15 | `books.bank_counts accounts` | the list of accounts is full (16) |
| BANKBOOK_STATEMENTS_CAP | 1024 | systems/club/books/bankbook/bankbook.h:16 | `books.bank_counts statements` | the list of statements is full (1024) |
| BANKBOOK_LINES_CAP | 16384 | systems/club/books/bankbook/bankbook.h:17 | `books.bank_counts lines` | the list of bank lines is full (16384) |
| FISCAL_DEVICES_CAP | 8 | systems/club/books/fiscal/fiscal.h:15 | `books.fiscal_counts devices` | the list of fiscal devices is full (8) |
| FISCAL_REPORTS_CAP | 1024 | systems/club/books/fiscal/fiscal.h:16 | `books.fiscal_counts reports` | the list of fiscal reports is full (1024) |
| MONTHEND_CLASSES_CAP | 512 | systems/club/books/monthend/monthend.h:16 | `monthend.counts classes` | the month-end store is full (240 months, 2048 marks or 512 classes) |
| MONTHEND_MONTHS_CAP | 240 | systems/club/books/monthend/monthend.h:14 | `monthend.counts months` | the month-end store is full (240 months, 2048 marks or 512 classes) |
| MONTHEND_MARKS_CAP | 2048 | systems/club/books/monthend/monthend.h:15 | `monthend.counts marks` | none (value only) |
| CONTRACTS_CAP | 64 | systems/club/staff/contracts/contracts.h:18 | `contracts.counts contracts` | the list of contracts is full (64) |
| POS_GROUPS_CAP | 64 | systems/club/pos/catalog/catalog.h:15 | `pos.counts groups` | the catalog holds 64 categories |
| RECON_MATCHES_CAP | 16384 | systems/club/books/recon/recon.h:19 | `books.recon_counts matches` | the matches are full (16384 matches, 40960 items, or 255 matches on one item) |
| RECON_MEMBERS_CAP | 40960 | systems/club/books/recon/recon.h:20 | `books.recon_counts members` | none (value only) |
| RECON_MONTHS_CAP | 240 | systems/club/books/recon/recon.h:23 | `books.recon_counts months` | none (value only) |


## Caps not reached (ruling CD3)

`unreachable_caps_are_listed` pins these by name and reason. T690b feeds the connector syncs (receipts, card sales,
wallets, the icash queue and the calendar events), which no write tool can reach.

| Cap | Value | Source | Reason |
|---|---|---|---|
| CAL_EVENTS_CAP | 512 | systems/club/calendar/cal/cal.h:13 | no write tool makes events, brands or series: they come from the d1 sync (CD3, calendar) |
| CAL_BRANDS_CAP | 8 | systems/club/calendar/cal/cal.h:13 | no write tool makes events, brands or series: they come from the d1 sync (CD3, calendar) |
| CAL_SERIES_CAP | 64 | systems/club/calendar/cal/cal.h:29 | no write tool makes events, brands or series: they come from the d1 sync (CD3, calendar) |
| SALES_NIGHTS_CAP | 1024 | systems/club/money/sales/sales.h:13 | receipts come from the icash sync, which the old runner never runs (CD3) |
| SALES_KEPT_CAP | 4096 | systems/club/money/sales/sales.h:14 | receipts come from the icash sync, which the old runner never runs (CD3) |
| CARDPAY_NIGHTS_CAP | 2048 | systems/club/bank/cardpay/cardpay.h:15 | card sales, wallets and payees come from the viva sync, which the old runner never runs (CD3) |
| CARDPAY_KEPT_CAP | 8192 | systems/club/bank/cardpay/cardpay.h:16 | card sales, wallets and payees come from the viva sync, which the old runner never runs (CD3) |
| WALLET_WALLETS_CAP | 8 | systems/club/bank/wallet/wallet.h:14 | card sales, wallets and payees come from the viva sync, which the old runner never runs (CD3) |
| WALLET_BENEFICIARIES_CAP | 128 | systems/club/bank/wallet/wallet.h:15 | card sales, wallets and payees come from the viva sync, which the old runner never runs (CD3) |
| WALLET_TXNS_CAP | 4096 | systems/club/bank/wallet/wallet.h:16 | card sales, wallets and payees come from the viva sync, which the old runner never runs (CD3) |
| ICASH_QUEUE_CAP | 512 | systems/club/icash/icashsync/icashsync.h:17 | the icash sync queue is filled by the icash sync only (CD3) |
| ICASH_FETCHED_CAP | 256 | systems/club/icash/icashsync/icashsync.h:18 | the icash sync queue is filled by the icash sync only (CD3) |
| POS_ITEMS_CAP | 512 | systems/club/pos/catalog/catalog.h:14 | a product needs an existing POS item, and the menu comes from the icash sync: add_product is always refused |
| POS_CHANGES_CAP | 256 | systems/club/pos/catalog/catalog.h:16 | a waiting change is one per category (at most 64, repeated updates join) or one per product (always refused) |
| SHIFTS_POSITIONS_CAP | 32 | systems/club/staff/shifts/shifts.h:15 | positions come from the POS (icash sync): set_position and every shift tool are refused |
| SHIFTS_SERIES_CAP | 64 | systems/club/staff/shifts/shifts.h:16 | positions come from the POS (icash sync): set_position and every shift tool are refused |
| SHIFTS_LINES_CAP | 12 | systems/club/staff/shifts/shifts.h:17 | positions come from the POS (icash sync): set_position and every shift tool are refused |
| SHIFTS_DEFAULT_SHIFTS_CAP | 12 | systems/club/staff/shifts/shifts.h:18 | positions come from the POS (icash sync): set_position and every shift tool are refused |
| SHIFTS_EVENTS_CAP | 704 | systems/club/staff/shifts/shifts.h:20 | positions come from the POS (icash sync): set_position and every shift tool are refused |
| SHIFTS_NOTES_CAP | 512 | systems/club/staff/shifts/shifts.h:21 | positions come from the POS (icash sync): set_position and every shift tool are refused |
| CONTRACTS_APPROVALS_CAP | 240 | systems/club/staff/contracts/contracts.h:20 | an approval needs planned shifts of a declared person, and no shift can be made without a position |
| CONTRACTS_ROWS_CAP | 8192 | systems/club/staff/contracts/contracts.h:21 | an approval needs planned shifts of a declared person, and no shift can be made without a position |
| CONTRACTS_STAGING_CAP | 256 | systems/club/staff/contracts/contracts.h:22 | an approval needs planned shifts of a declared person, and no shift can be made without a position |
| KEYWIRE_KEYS_CAP | 4 | systems/club/access/keywire/keywire.h:15 | the key store is filled by the key fetch, not by a write tool |

## Tests

| Target | Tests |
|---|---|
| `loggen_files_test` | `writes_n_days_of_cases`, a chain of several files, the fill chain within the case limits, the case id, `same_seed_same_files`, a bad configuration |
| `loggen_tools_test` | `every_write_tool_appears` (the 58 write tools of the golden rows), the forms are golden actions |
| `loggen_same_seed_test` | `same_seed_same_log`: two runs of one seed (from an empty start, because the 20-event seed costs most of a second) leave the same old log, byte for byte |
| `loggen_chain_test` | a chain of two files gives the same log as one file with the same steps |
| `fill_*_test` | `fill_variant_reaches_every_cap`, four shards on the old runner |
| `loggen_count_test` | `fill_chain_reaches_<cap>_by_count`, 21 caps |
| `loggen_caps_test` | `unreachable_caps_are_listed`, the reached caps pinned by value |
| `loggen_smoke_old_test`, `loggen_smoke_new_test` | a generated case (seed 7, 4 days, units people, reservations and feedback, from an empty start) gives the committed transcript on the old runner and on the new runner; the two runners cannot link together, so both compare with `tests/data/smoke.transcript` |

The smoke case uses only ported families: people, reservations and feedback.

## Layout

`loggen.h` (the library API), `src/` (templates, expansion, stages, day units, the CLI), `tests/` (the kit that runs
chains on the old runner, and the tests).

## Size and cost (release build, old runner, loaded machine)

| Log | Files | Steps | Old log records | Old log bytes | Time | Peak memory |
|---|---|---|---|---|---|---|
| 1 day | 1 | 54 | 4,436 | 461,376 | 0.25 s | 28 MB |
| 7 days | 1 | 347 | 5,174 | 538,128 | 2.2 s | 28 MB |
| 30 days | 1 | 1,346 | 7,459 | 775,768 | 26.6 s | 28 MB |
| fill | 10 | 36,753 | 173,728 | 18,067,744 | 140.6 s | 53 MB |

Records are the events the old dump reports, seed included. The time grows faster than the
steps because the old runner replays the log at every `ticks`.
