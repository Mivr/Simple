# Wave 5 design: the port (phases 3 to 6)

*2026-12-02 · status: design, for independent review · covers phases 3 to 6 of [plan/wave5.md](../wave5.md)*

This file says how the 17 subsystems of `systems/club` move onto the target runtime, in what order, how each move
is proven, how the stored data is converted, how the lake is fed, and how the old code is removed. It designs no
part of the runtime ([runtime.md](runtime.md)) or of the host ([host.md](host.md)); Appendix A lists what this plan
needs from them. Every count below was taken from the tree at commit `aa74b42` with `grep`, `wc` and by reading the
code; the command behind a count is named where it is not obvious.

## 0. What is being moved

| Fact | Value | How counted |
|---|---|---|
| Directories under `systems/club` | 17: the 15 domain subsystems plus `base` and `root` | `ls systems/club` |
| Modules | 49 (24 state modules registered in `root/app/src/registry.c`, 15 tool modules, 4 connector wires, `keywire`, `tokencheck`, `hub`, `kit`, `app`, `clubd`, `route`) | one directory per module |
| Source lines, tests excluded | 79,365 physical, 70,386 non-blank | `find … -not -path '*/tests/*' \| xargs cat \| wc -l` |
| Test lines | 127,395 | same, tests only |
| Modules above 2,000 physical lines | 15: `booktool` 6,249, `closetool` 4,888, `pos/catalog` 3,322, `labourtool` 3,076, `invtool` 2,981, `ledgertool` 2,893, `icashwire` 2,724, `invoices` 2,577, `root/app` 2,552, `d1wire` 2,479, `contracts` 2,399, `shifttool` 2,226, `banktool` 2,167, `shifts` 2,135, `resv` 2,021 | `wc -l` per module |
| Event type rows | 240 in 24 type tables: 119 stored (`EV_DURABLE`, `club.called` included), 121 not stored (`EV_EPHEMERAL`) | rows of every `ev_type_t …[] = {` table. `gate-events.md` says 338; that figure counts something else and `inventory.md` owns the authoritative one |
| Text-part kinds | 20 in 8 state modules (`payreq`, `bankbook`, `recon`, `requests`, `invoices`, `ledger`, `notify`, `resv`); `d1wire` builds the `resv` parts | rows whose payload is `textparts_part_t` |
| Folds (slices) | 31: 27 fed by stored facts, 4 sync slices (`access`, `icash`, `d1`, `viva`) fed only by unstored events | module tables |
| Tool families, tools | 15 families, 99 actions, 15 toolsets | `registry.c` |
| Old tool test cases | 1,141 `static void t_…` in the 15 tool modules' tests | `grep -c '^static void t_'` |
| Conformance script | every one of the 99 actions is called with `{}`; 185 further targeted `tcall` lines; the 28 actions of `books`, `monthend` and `labour` have no targeted call | `tools/mcp-conformance.sh` |
| Old log record | 104 bytes: a 96-byte `ev_t` (24-byte header, 72-byte payload) and an 8-byte trailer (CRC-32C, low 32 bits of seq) after a 32-byte file header | `lib/rt/dlog/README.md` |

What the old log holds: only `EV_DURABLE` facts and `club.called` (person, toolset, tool, wall time), which `root`
writes before the facts of every tool call that writes and links to them through the header field `corr`
(`root/app/src/write.c`). Requests, reads, replies, ticks, sync state and outside answers are not stored.

## 1. Decisions

| # | Point | Choice | Reason |
|---|---|---|---|
| D1 | Where new code lives | `systems/<system>/<subsystem>/<module>` with systems `venue`, `money`, `outside`, `front`; system-scope state in `systems/<system>/copies/<name>`; `systems/club` is not edited | Matches the target labels of `gate-events.md` §3; no path is shared with old code, so the old tree keeps building |
| D2 | Old and new side by side | No bridge. New systems are built behind their borders; the old binary stays untouched and is the oracle until phase 6 (section 5) | A bridge would make the old code impure, add a second source of truth and be deleted anyway; production is not touched this wave |
| D3 | Catalogs first | In phase 4 every subsystem's catalog is written and locked before any of its modules, all four systems' catalogs in the first round | Venue reads Money (contracts, labour) and Money reads Venue (month end, names): the systems' external events form a cycle |
| D4 | Order | `people` (phase 3), then Venue, Front's `notify`, Money, Outside (section 3) | Each step depends only on what is ported or on locked catalogs; Outside has the most host dependencies and goes last |
| D5 | Reads inside one system | A module reads its own subsystem's selectors and system-scope selectors. A system-scope selector folds only external events. No module reads another subsystem's internal selector | Answers `gate-events.md` open question 2 without forbidding what Money needs (recon reads five other states) |
| D6 | Reads across systems | The reading system keeps a local copy. It folds the owner's external record events where the old read was a keyed lookup; where the reader needs a computed figure, the owner publishes the figure as an external event computed by its own code | One computation per figure; no fold logic is copied into another system |
| D7 | End of a request | Every request is answered by zero or more answer events and then exactly one closing `<subsystem>.answered` (outcome: changed, unchanged, refused, bad arguments). Views render on the closing event | The old "no fact means unchanged" cannot be seen by a view; the closing event comes after every answer, so the view sees them all folded whatever read rule runtime.md picks |
| D8 | Multi-command tools | What a tool module did with several `club_submit` calls becomes one request handled by the owning subsystem, which reproduces every partial outcome (for example an email set and then a rename refused) | One call is one request event (architecture §12.2); replies must not change |
| D9 | Text in events | Text-part sequences and staged lists (`shifts.defaults_staged`) become the tail of one event. Split facts that each answer a separate command (`pos.item_set`/`pos.item_named`, `cal.event_set`/`cal.event_named`, `wallet.beneficiary_set`/`_named`) stay separate | The owner's rule targets text parts; the split facts are each idempotent on their own and merging them would change when facts appear |
| D10 | Time fields | A payload field moves to `time_us` only when every emitter sets it from the step's clock (checked in the catalog task by listing emitters, and in phase 5 on the data); others stay. `forecast.made_utc` stays | An import gives `made_utc` an older value; removing such a field would change state |
| D11 | Text that did not fit | Where the old code kept a record whose text could not be stored (pool full, a refused part), the new handler keeps the record with a `text_missing` mark and the view prints the old words (`(incomplete)`, `INCOMPLETE`, `(reason incomplete)`) | No new behaviour at capacity; the text-part events and their reject paths still go away |
| D12 | Notification dedupe | A raising module keeps its own raised and pending set: its own `notify.raise` requests plus Front's `notify.opened` and `notify.rejected`. It stops reading notify's state | Notify is in another system; a pending set reproduces the old "never raise twice" and the old retry after a refusal |
| D13 | Sync state | The four sync states fold only events since the last `host.started` of their system | Today they are never stored, so a restart starts them empty; storing every event must not change that |
| D14 | Pure helpers used across subsystems | `wallet_iban_ok`, `wallet_id_from_text`, `invoices_eik_valid`, `invoices_to_euro` become libraries under `lib/fmt/` | They are stateless; a library is the only allowed direct call |
| D15 | Converter | C, offline, under `tools/convert/`: a frame plus one mapping module per subsystem, written during that subsystem's port; old layouts vendored in `tools/convert/old/` | Uses the catalogs' own C structs and the runtime's raw-file writer, so no layout is restated in another language; survives phase 6 |
| D16 | State equivalence | Canonical dumps: one projection per subsystem of the old slice and of the new selector state, compared line for line; plus read-tool sweeps | Layouts differ by design, so bytes cannot be compared |
| D17 | Parity | Twin runners in simulation (old app through `app.h`, new composition root), the same simulated clock and the same scripted outside answers; exact compare of every reply | The only way to compare times and texts byte for byte |
| D18 | `club.called` | Converted into one `<system>.imported_call` event per system that holds facts of that call; those facts get it as `cause` | Keeps who did what per stream without a cause across streams |
| D19 | Lake writer | C, `tools/lake/`, its own binary, never a dependency of a server target; minimal Parquet writer (section 8) | C is the repository's language and the raw-file reader is reused; checked by reading back with DuckDB in tests |
| D20 | `sync` family | A fourth Outside subsystem `outside/sync` holds its declarations and view; the access key-fetch status reaches it as Front's external events | Three of its four status lines are Outside state |
| D21 | Caller to person | A Front module `front/access/callers` maps the verified email to a person and asks Venue to add an unknown caller | Club behaviour (`root/app/src/caller.c`); host.md delivers the verified email |
| D22 | Who owns mirror inputs | The subsystem that is fed owns the input kinds (`cal.put_event`, `resv.put`, `sales.put_receipt`, `pos.put_item`, `cardpay.put_sale`, `wallet.put_txn`); Outside emits them | Same direction as today; Venue and Money do not depend on Outside's catalogs |
| D23 | Clock | One clock event per second per system that subscribes, stored, plus one after every request that wrote, as today (`clubd/src/loop.c` ticks after `app_wrote`) | Watchers keep their exact per-second behaviour; conflicts with one conformance check (Q1) |
| D24 | Ported tests | Every old test case of a moved module is ported with its name and its expected strings; a string-coverage check fails when an expected string of an old tool test is missing from the new tests | The 1,141 old tool test cases are the most precise oracle for reply texts |

## 2. The dependency map today

Read from the code: the `reads` arrays of the module tables, the `club_slice` reads of the tool modules, the
selector functions called across subsystems, and the commands the connector wires issue. Include lines alone
overcount: `banktool`, `booktool`, `closetool`, `recon`, `invtool` and `labourtool` include `notify/alerts/alerts.h`
only through other headers and use nothing from it.

### 2.1 Inside one target system

These stay direct in meaning but change form: under D5 each read becomes a read of a system-scope selector that folds
the owner's external events.

| Subsystem | Module | Reads in the same system (not its own subsystem) | What for |
|---|---|---|---|
| calendar | `cal`, `caltool` | none | |
| people | `people`, `peopletool` | none | |
| reservations | `resv` | calendar: `cal_event` | a booking needs a known event |
| reservations | `resvtool` | calendar: `cal_event`, `cal_events_between`; people: `people_name` | lists by night, who asked |
| staff | `shifts` | calendar: `cal_event`, `cal_events_between`, `cal_event_series`, `cal_series`; people: `people_active` | shifts of events, defaults per series, active staff |
| staff | `contracts` | calendar and shifts through `contracts_findings`, `contracts_coverage`; people: `people_exists` | labour rules per week, coverage per night |
| staff | `shifttool`, `labourtool` | calendar: `cal_events_between`, `cal_event_series`, `cal_series_name`; people: `people_by_email`, `people_name` | lists, the `person` argument by email |
| feedback | `reqtool` | people: `people_name` | author names |
| money | `moneytool`, `ledgertool` | none outside `money` (sales, forecast, ledger are one subsystem) | |
| pos | `catalog`, `postool` | none | |
| bank | `cardpay` | money: `sales_frozen_up_to`, `sales_night`, `sales_night_final`, `sales_night_receipts` | card income against receipts |
| bank | `payreq` (watch) | money: sales slice (through `cardpay_gap`) | card gap notification |
| bank | `banktool` | money: `sales_night`, `sales_night_final`, `sales_nights_between`, `sales_taken_up_to`, ledger; invoices | card income, requests with their invoices |
| invoices | `invoices` | money: `ledger_entry`; bank: `payreq_lookup`, `payreq_status` | paid state of an invoice |
| invoices | `invtool` | money: ledger; bank: payreq | links, paid state |
| books | `bankbook` | invoices: `invoices_to_euro` (pure helper) | currency |
| books | `monthend` | invoices: `invoices_eik_valid` (pure helper) | supplier class key |
| books | `fiscal` | money: `sales_month_register` | fiscal report against receipts |
| books | `recon` | money: `ledger_entry`; invoices: `invoices_exists`, `invoices_gross_cents`, `invoices_of_request`, `invoices_record`, `invoices_state`; bank: `payreq_get`, `payreq_status` | members of a match must exist and balance |
| books | `monthcheck` | money: `ledger_entry`, `ledger_counts_between`, `sales_month_register`, `sales_night`; invoices: seven selectors | the month checklist |
| books | `booktool`, `closetool` | money, bank, invoices states | answers, suggestions, profit and loss, export |
| icash, d1, viva | all | none of each other | |
| notify | `alerts`, `alerttool` | none | |
| access | `keysync`, `keywire`, `tokencheck` | none | |

### 2.2 Across a system border

28 crossings. The architecture (§15.3) estimated about 30. Each row says how it is resolved: which external events
the owner publishes and which local copy the reader keeps.

| # | Reader (system/module) | Owner | What it reads or sends | Why | Resolution |
|---|---|---|---|---|---|
| 1 | Venue `staff/contracts` (watch and coverage) | Money `money/sales` | `sales_night`, `sales_night_final`, `sales_register`, `sales_row`, `sales_split` | staffing rule against turnover; coverage | Money's sales handler publishes a new external `sales.night_figures` (night, register rows, split, final flag), computed by sales' own selector code when a night changes. Venue keeps `venue/copies/money` |
| 2 | Venue `labourtool` | Money `books/fiscal` | `fiscal_active`, `fiscal_device` | which registers count in coverage | `fiscal.device_set` is external; `venue/copies/money` keeps the devices |
| 3 | Venue `labourtool` | Money `money/sales` | the slice, through `contracts_coverage` | coverage answer | as row 1 |
| 4 | Venue `contracts` (watch) | Front `notify` | `notify_raised`; emits `NOTIFY_RAISE` | labour findings, unapproved schedule, coverage | emits Front's external `notify.raise`; own raised and pending set (D12) |
| 5 | Money `moneytool` | Venue `calendar` | `cal_event`, `cal_event_night`, `cal_events_between` | events of a night in income answers | Venue publishes `cal.*` facts; Money keeps `money/copies/calendar` |
| 6 | Money `monthcheck` (watch) | Venue `calendar`, `staff/shifts` | `shifts_events_between`, `shifts_view` | schedule and hours items of the checklist | Venue publishes `shifts.row_set`, `shifts.row_dropped`, `shifts.event_frozen`; Money keeps `money/copies/shifts` (with the calendar copy) |
| 7 | Money `closetool` | Venue `calendar`, `shifts`, `people` | through `monthcheck_check`; `people_name` | month status, notes | the copies of rows 5, 6 and 8 |
| 8 | Money `booktool` | Venue `people` | `people_by_email`, `people_exists`, `people_name` | the "why" argument names a person by email or id; names | Venue publishes `people.added`, `named`, `email_set`, `removed`; Money keeps `money/copies/people` |
| 9 | Money `banktool` | Venue `people` | `people_name` | who asked, who marked paid | row 8's copy |
| 10 | Money `invtool` | Venue `people` | `people_name` | who read, corrected, linked | row 8's copy |
| 11 | Money `ledgertool` | Venue `people` | `people_name` | who added, voided, counted | row 8's copy |
| 12 | Money `payreq` (watch) | Front `notify` | `notify_raised`; `NOTIFY_RAISE` | overdue request, card gap | as row 4 |
| 13 | Money `invoices` (tick) | Front `notify` | same | unpaid invoice | as row 4 |
| 14 | Money `monthcheck` (watch) | Front `notify` | same | five month-end kinds | as row 4 |
| 15 | Outside `d1sync` | Venue `calendar` | `cal_events_between`, `cal_series_list` | which nights and series to pull | `cal.*` facts; Outside keeps `outside/copies/venue` |
| 16 | Outside `d1sync`, `d1wire` (build) | Venue `reservations` | `resv_counts`, `resv_next_change`, `resv_record_ids`, `resv_outbound`, `resv_valid` | push waiting bookings, check ids | Venue publishes `resv.requested`, `applied`, `failed`, `change_forgotten`, `set`, `removed`; the copy keeps the outbound changes, ids and counts; `resv_valid` becomes part of that copy's read functions |
| 17 | Outside `d1wire` (parse) | Venue `calendar`, `reservations` | issues `CAL_PUT_*`, `CAL_DROP_*`, `RESV_PUT`, `RESV_PUT_CANCELLED`, `RESV_PUT_TEXT`, `RESV_DROP`, `RESV_APPLY`, `RESV_FAIL` | mirror the website | Outside emits Venue-owned external input kinds (D22), texts in the tail of `resv.put` |
| 18 | Outside `icashsync`, `vivasync` | Venue `calendar` | `cal_events_between` | pace pulls around events | row 15's copy |
| 19 | Outside `icashsync`, `icashwire` (build) | Money `pos` | `pos_next_waiting`, `pos_change_get`, `pos_change_counts`, `pos_category_*`, `pos_group_is_local`, `pos_type` | push product and category changes | Money publishes `pos.change_*`, `pos.category_*`, `pos.group_*`; Outside keeps `outside/copies/money` |
| 20 | Outside `icashsync`, `icashwire` | Money `money/sales` | `sales_open_receipts`, `sales_receipt`, `sales_taken_up_to`, `sales_status_of` | which receipts to read again | `sales.receipt_set`, `sales.taken_up_to` are external; row 19's copy keeps open receipts and the mark |
| 21 | Outside `icashwire` (parse) | Money `pos`, `money/sales` | issues `POS_PUT_*`, `POS_PULL_COMPLETE`, `POS_CHANGE_DONE/REFUSED`, `POS_CATEGORY_*`, `SALES_PUT_RECEIPT`, `SALES_PUT_TAKEN_UP_TO` | mirror the POS | Outside emits Money-owned input kinds (D22) |
| 22 | Outside `vivasync` | Money `bank/cardpay`, `bank/wallet` | `cardpay_newest_utc`, `cardpay_taken_up_to`, `wallet_newest_txn_utc`, `wallet_primary` | windows of the next pull | `cardpay.sale_set`, `cardpay.taken_up_to`, `wallet.txn_set`, `wallet.balance_set` are external; row 19's copy keeps the newest times and the primary wallet |
| 23 | Outside `vivawire` (parse) | Money `bank` | issues `CARDPAY_PUT_*`, `WALLET_PUT_*`; calls `wallet_iban_ok`, `wallet_id_from_text` | mirror Viva | Money-owned input kinds; the two helpers become a library (D14) |
| 24 | Outside `vivasync` (done) | Front `notify` | `notify_raised`; raise "adapter failing" | as row 4 | as row 4 |
| 25 | Front `root/app` caller | Venue `people` | `people_by_email`, `people_count`, `people_email_ok`; issues `PEOPLE_ADD` | map the signed-in email to a person; add at first sign-in | Venue publishes people facts; Front keeps `front/copies/people`; `front/access/callers` sends `people.add_caller` and waits (section 4.3) |
| 26 | Front `alerttool` | Venue `people` | `people_name` | who marked a notification done | row 25's copy |
| 27 | Front `root/synctool` | Outside `icash`, `d1`, `viva`; Front `access` | each adapter's `status()` on its sync slice | `get_sync_status` | the view moves to `outside/sync` (D20); it reads Outside's states and a copy of the key-fetch status from Front's external events |
| 28 | Front `root/app` (sync now) | Outside, Front `access` | `CLUB_SYNC_NOW` to every adapter | `sync_now` | request `sync.run` in Outside; Outside sends `sync.requested` to Front for the key fetch |

### 2.3 What each system publishes and keeps

| System | Publishes to other systems | Keeps copies of |
|---|---|---|
| Venue | people facts (Front, Money); `cal.*` facts (Money, Outside); `shifts.row_set`, `row_dropped`, `event_frozen` (Money); `resv` outbound facts (Outside); `notify.raise` (Front); reply rows (Front) | Money's `sales.night_figures`, `fiscal.device_set` |
| Money | `sales.night_figures`, `fiscal.device_set` (Venue); `pos.*` change and group facts, `sales.receipt_set`, `sales.taken_up_to`, `cardpay.sale_set`, `cardpay.taken_up_to`, `wallet.txn_set`, `wallet.balance_set` (Outside); `notify.raise` (Front); reply rows (Front) | Venue's calendar, people, shifts |
| Outside | Venue- and Money-owned mirror inputs; `notify.raise` (Front); `sync.requested` (Front); reply rows of `sync` (Front) | Venue's calendar and reservation changes; Money's POS changes, open receipts, card and wallet marks; Front's key-fetch status |
| Front | tool requests to every system; `people.add_caller` (Venue); `notify.opened`, `notify.rejected` (raisers); key-fetch status (Outside) | Venue's people |

## 3. The order of the port

| Step | Phase | What | Why here | Needs before it starts |
|---|---|---|---|---|
| 1 | 3 | `people` (Venue) with `front/copies/people` and `front/access/callers`, the twin runners, the converter frame and the dump frame | The smallest subsystem with every shape: requests, refusals, a read, a cross-system copy and a conversation; it is the measurement of phase 3 | Phase 2 exit: the composition root serves a declared tool over MCP in simulation |
| 2 | 4 | Catalog round: the catalogs of all Venue, Front (`notify`) and Money subsystems | D3: the Venue–Money cycle and the raisers' `notify.raise` need every external entry fixed first | Step 1 measured and the lead's go |
| 3 | 4 | Venue: calendar, reservations, feedback, staff (shifts, then contracts and labour) | Money's views and watchers fold Venue's events; Venue needs from Money only two locked external kinds, stubbed in tests until Money is ported | Step 2 |
| 4 | 4 | Front: `notify` | Raisers in Venue (done) and Money (next) can then be proven against the real notify | Step 3's `contracts.watch` |
| 5 | 4 | Money: money, pos, bank, invoices, books | Depends on Venue copies and notify; books last, because it reads every other Money state | Steps 3 and 4 |
| 6 | 4 | Outside: catalogs, copies, icash, d1, viva, sync | The connectors feed Venue and Money, read their states, and need the HTTPS client, outgoing calls and secrets of host.md; most risk (Appendix A) | Steps 3 and 5 ported; host's HTTPS client, outgoing calls and secret store |
| 7 | 5 | Full-size converter run, read sweeps, lake writer | Mapping modules already exist per subsystem; phase 5 proves them on full-size data | Step 6 |
| 8 | 6 | Removal | | Phase 5 exit and the owner's agreement to delete |

What must exist in a system before another system's subsystem is ported:

| Port of | Must exist first |
|---|---|
| Any subsystem | Its own catalog, locked; for each crossing it reads, the owner's external kinds locked (they may be stubbed by scripted events in tests) |
| Money views that print names or nights | Venue's `people` and `calendar` ported, so the Money copies are proven against real Venue events, not only stubs |
| A raiser (`contracts.watch`, `payreq.watch`, `invoices.watch`, `monthcheck.watch`, viva) | `notify.raise`, `notify.opened`, `notify.rejected` locked; for the end-to-end parity of its family, `notify` ported |
| `staff/contracts` | `sales.night_figures` and `fiscal.device_set` locked in Money's catalogs (step 2) |
| Outside connectors | The input kinds they emit and the external kinds they copy, ported in Venue and Money; host's drivers |

Each step ends when every task of it is merged, its families pass the twin runner, its converter mappings pass on
the synthetic log, and the border check of runtime.md reports no dependency across the system's border except
external events.

## 4. The recipe for one subsystem

### 4.1 Steps and task types

A subsystem `S` of system `Y` moves in these tasks, in this order. Each task is one module in its own directory.

| Order | Task type | Path | Produces | Done when |
|---|---|---|---|---|
| 1 | catalog | `systems/Y/S/catalog/` | C structs (fixed part, at most one tail), descriptor rows, lock file, generated code (runtime.md); the list of emitters of every time field removed (D10); for each text that could be left incomplete, the old paths that did it (D11) | lock matches the scan; round trip and `validate` tests per entry; fuzz of `validate` |
| 2 | state | `systems/Y/S/state/` (one task per state; system scope when another subsystem of `Y` reads it) | the fold and its read functions, same caps as the old slice | one test per fold input; replay twice equals once; fill to cap; fuzz |
| 3 | copy | `systems/Y/copies/<owner>/` (once per owner and system) | a system-scope selector folding another system's external events | one test per input kind; a stub stream from the owner's catalog |
| 4 | handler | `systems/Y/S/handler/` (split by inputs when above 2,000 lines) | the handling of requests and inputs: answers, then `answered` | one test per old reactor test case, same names; every refusal reason; every partial outcome |
| 5 | watch | `systems/Y/S/watch/` (only where the old module reacted to `CLUB_TICK`) | clock-driven decisions and `notify.raise` | the old watch tests; raised and pending set (D12) |
| 6 | endpoints | `systems/Y/S/endpoints/` | the declaration rows: family, actions, tools (name, title, description, schema, annotations, old registry index) | rows equal the golden `tools/list` of the old binary byte for byte |
| 7 | view | `systems/Y/S/view/` (split by tool groups) | reply rows for every tool of the family, argument-error texts | every old tool test case ported with its expected strings; string-coverage check |
| 8 | convert | `tools/convert/S/` and `tools/convert/old/S.h` | mapping of every old stored kind of `S` (section 7); vendored old structs | synthetic log of `S`'s cases converts; vendored layout equals old layout |
| 9 | dump | `tools/dump/old/S.c`, `tools/dump/new/S.c` | canonical projection of the old slices and the new states | old and new dumps of the synthetic log are equal |
| 10 | parity | `tools/parity/cases/<family>/` | case files: the conformance script's calls of the family, translated; generated sweeps | twin transcripts identical; accepted differences only from the register |

Task template:

| Field | Content |
|---|---|
| Id | `T5NN-<subsystem>-<type>`, the number from the ranges of section 11 |
| Paths | exactly one module directory (or for `dump`, its two files); nothing else is written |
| Depends on | the tasks whose outputs it includes, by id |
| Reads | the old module(s) it replaces, their README and tests; this file; the catalog |
| Tests by behaviour | one test per public behaviour, named after it (`refuses_a_taken_email_whatever_the_case`); the ported old cases keep their names |
| Modes | every test in release and under the sanitizers |
| Limits | frame §2: functions 20 lines, 4 parameters, nesting 3, complexity 10; files 500 lines; module 2,000 code lines; static memory |
| Done | all tests pass in both modes; the lead re-runs them and the tree; the line count is recorded in the task report |

### 4.2 Worked example: `people` (phase 3)

**Old code.** `people/people` (649 physical lines, 555 non-blank: 9 event kinds, one fold, one reactor) and
`people/peopletool` (613 physical, 541 non-blank: 4 tools), plus `root/app/src/caller.c` (93 lines: the caller
lookup and the add at first sign-in). 95 and 79 old test cases.

**New modules.**

| Module | Path | Content | Estimate (non-blank) |
|---|---|---|---|
| catalog | `systems/venue/people/catalog/` | 11 entries, below | 200 |
| state | `systems/venue/people/state/` | system scope, because `shifts`, `contracts` and other Venue views read it; the fold and `people_by_email`, `people_exists`, `people_active`, `people_name`, `people_email`, `people_count` with the old semantics | 250 |
| handler | `systems/venue/people/handler/` | the five requests | 350 |
| endpoints | `systems/venue/people/endpoints/` | the `people` family row, 4 action rows, 4 tool rows | 140 |
| view | `systems/venue/people/view/` | all reply and argument-error texts of `peopletool` | 400 |
| people copy | `systems/front/copies/people/` | email to person (active only, ASCII case-insensitive), names, count | 200 |
| callers | `systems/front/access/callers/` | caller to person, with the add at first sign-in | 350 |

**Catalog** (`people`, Venue). Every entry is external: requests come from Front, answers go to Front and Money.
Argument fields carry a status byte set by host's MCP module from the field table (absent, given, wrong JSON type);
strings arrive untrimmed in the tail. The tail maximum of a request is the event cap minus the header and the fixed
part, so every string an HTTP request can carry fits.

| # | Kind | Fixed part | Tail | From → to |
|---|---|---|---|---|
| 0 | `people.list` | caller, `include_removed` and its status | none | Front → Venue |
| 1 | `people.add` | caller, name and email status, name and email lengths | name then email | Front → Venue |
| 2 | `people.update` | caller, person and its status, name and email status and lengths | name then email | Front → Venue |
| 3 | `people.remove` | caller, person and its status | none | Front → Venue |
| 4 | `people.add_caller` | reader flag, email length | email | Front → Venue |
| 5 | `people.added` | person, name length | name | Venue → all |
| 6 | `people.named` | person | name | Venue → all |
| 7 | `people.email_set` | person | email (empty clears) | Venue → all |
| 8 | `people.removed` | person | none | Venue → all |
| 9 | `people.rejected` | person, holder, request kind, reason (the old codes 1 to 7) | none | Venue → Front |
| 10 | `people.answered` | outcome (changed, unchanged, refused, bad arguments), field and problem for bad arguments, new person id | none | Venue → Front |

Events before: 9 kinds (4 commands, 5 facts). After: 11. No text parts. Reply rows use host's generic row kind.

**Handler rules**, taken from `people_react.c`, `people_react_add.c`, `peopletool_args.c` and `peopletool_tools.c`:

- Arguments first, in the old order: `name` (required for add; string; trimmed; 1 to 64 bytes; valid UTF-8 without
  control characters), `email` (string; trimmed; at most 64 bytes; when not empty, one `@`, printable ASCII, no
  spaces), `person` (integer 1 to 4294967295), `include_removed` (boolean); for update, "give name, email or both".
  A failure emits `people.answered` with outcome bad arguments and the field and problem; nothing else.
- `add`: email taken by an active person (ASCII case-insensitive) → `rejected` `EMAIL_TAKEN` with the holder; 128
  people already → `FULL`; else `added` (id = count + 1) and, with an email, `email_set`. The old two-command path
  for a name and email above 68 bytes together (`add_by_email_then_rename`) disappears: one request carries both,
  the facts and the reply are the same as the old final ones.
- `update`: email first, as `set_email` did: no person → `NO_PERSON`; removed → `REMOVED`; taken by another active
  person → `EMAIL_TAKEN`; same as now → nothing. A refusal stops. Then the name, as `rename` did. The outcome rule of
  `submit_update` is kept: a refused rename after a changed email is refused, and the `email_set` stays.
- `remove`: no person → `NO_PERSON`; already removed → unchanged; else `removed`.
- `add_caller`: bad email → `BAD_EMAIL`; full → `FULL`; taken → `EMAIL_TAKEN` with the holder (the copy in Front
  was behind, section 4.3); else `added` with the local part of the email as the name, or `Invoice reader` when the
  reader flag is set, and `email_set`.
- Every request ends with `people.answered`.

**State.** The old `people_slice_t` (17,416 bytes, 128 records). The fold keeps the old quirks: an `added` with an id
above count + 1 or 0 is counted in `n_rejected` and not applied; `named` and `email_set` for an unknown id are
counted; a `rejected` is counted.

**View.** On `people.answered` it builds, from the state and the request (Appendix A, H4), exactly the texts of
`peopletool_text.c`: `Added.`, `Updated.`, `No change.`, `Removed.`, `Already removed.`, the person line, the five
refusal forms, `name is required`, `give name, email or both`, the length texts with their numbers, the unknown
argument texts per tool (or host renders those from the rows; Appendix A, H2). On `people.list` it builds the list
with its head line. `the list of people is not available` and `the change could not be recorded` cannot happen in
the new runtime (accepted differences 1 and 2, section 6.4).

**Endpoints.** The family row (`people`, `People`, its summary, registry index 1), the four action rows of
`registry.c`, and the four tool rows of `peopletool_tools.c` (names, titles, descriptions, schemas, annotations
read-only, none, idempotent, destructive and idempotent).

### 4.3 The caller conversation (Front and Venue)

```
host access check ──caller verified (email, reader?)──▶ front/access/callers
callers: email in front/copies/people? ── yes ──▶ admitted(person) ──▶ MCP module builds the request
                                        └─ no ──▶ people.add_caller ═══link═══▶ venue/people/handler
venue: added + email_set + answered, or rejected + answered ═══link═══▶ front/copies/people, callers
callers: answered(changed, person) → admitted; rejected EMAIL_TAKEN(holder) → admitted(holder);
         rejected BAD_EMAIL → "Refused: the sign-in email cannot be used here."; FULL → "Refused: the caller could not
         be added to the people list, because it is full."; any other or the deadline → "Refused: the caller could
         not be added to the people list."
```

The pending call is state of `callers` with a deadline (architecture §4.4). No caller email gives host's refusal or
`Refused: no signed-in caller. …` as in `caller.c`. The texts are copied, not rewritten.

### 4.4 People: tests by behaviour, parity, conversion, measurement

- **Handler:** `adds_a_person_with_an_email`, `adds_a_person_without_an_email`, `an_empty_email_means_none`,
  `name_and_email_are_trimmed`, `the_new_id_follows_the_highest_given`, `refuses_a_taken_email_whatever_the_case`,
  `a_removed_persons_email_is_free_again`, `refuses_the_129th_person`, `update_sets_email_then_name`,
  `a_refused_email_stops_the_rename`, `a_refused_rename_keeps_the_new_email`, `update_with_the_same_values_is_unchanged`,
  `a_removed_person_cannot_be_changed`, `remove_twice_is_unchanged`, `caller_named_by_local_part`,
  `reader_caller_named_invoice_reader`, `caller_with_a_taken_email_is_refused_with_its_holder`,
  `every_request_ends_with_answered`, plus every case of the old `people_react_*_test.c`.
- **State:** one test per fold input, `out_of_range_ids_are_counted_not_applied`, `replay_twice_equals_once`,
  `by_email_finds_only_active_people`, `fill_to_128`, fuzz.
- **View and endpoints:** every case of the 8 old `peopletool` test files with its expected text; rows equal golden.
- **Front:** `known_email_is_admitted`, `unknown_email_asks_venue_once`, `holder_is_admitted_after_a_race`,
  `full_list_gives_the_full_text`, `deadline_gives_the_not_added_text`, `case_of_the_email_does_not_matter`.
- **Parity:** the conformance script's people section (lines 1708–1741) and its identity checks (lines 1546–1610),
  translated into case files; sweeps generated from the four schemas.
- **Conversion:** section 7.2, row `people`; dump of id, active, name, email for every person, `n_people`,
  `n_rejected`.
- **Measurement** (phase 3 checkpoint, written to `plan/wave5/people-measure.md`): non-blank lines and agent tokens of
  the new people and Front modules against the old 1,189 (`people`, `peopletool`, `caller.c`); events per second and
  nanoseconds per event for (a) replay of 1,000,000 stored people events against `hub_replay` of 1,000,000
  `people.named` facts, (b) 100,000 `update_person` calls end to end in simulation against `app_serve` of the same
  calls; bytes written to the raw file per call against the old log; release build, one pinned core, best of 5.

### 4.5 Every other subsystem

Estimates are non-blank code lines, from the old module's lines minus argument parsing and submission (the generic
MCP module replaces them) minus text-part handling. "Events" counts this subsystem's catalog entries; host's
generic kinds (reply rows, outgoing calls) are not counted.

| Subsystem (system) | New modules and estimated lines | Events before → after | Text parts that fold into tails | Views | Tools declared |
|---|---|---|---|---|---|
| calendar (Venue) | catalog 250, state 450 (system scope), handler 350, endpoints 220, view 550 | 19 → 22: 10 inputs from Outside, 3 read requests, 9 answers | none | 1 | 3 (`calendar`) |
| reservations (Venue) | catalog 350, state 650, handler-outside 650 (inputs from d1, clock), handler-tools 600, endpoints 200, view 1,000 | 19 → 22: 5 inputs, 6 tool requests, 11 answers | inputs `resv.put_text`, `resv.request_text`; facts `resv.text_set`, `resv.request_text_set` → tails of `resv.put`, `resv.request`, `resv.requested`; a text changed alone becomes one `resv.text_set` with the whole text | 1 | 6 (`reservations`) |
| staff (Venue) | catalog 450, shifts-state 650 (system scope), shifts-handler 1,100, contracts-state 500, contracts-handler 700, contracts-watch 650, shifts-endpoints 260, labour-endpoints 260, shifts-view 1,500, labour-view-report 1,200, labour-view-records 1,100 | 25 → 31: shifts 10 requests and 8 answers; contracts 7 requests and 6 answers | staged list `shifts.defaults_staged` (input and fact) → tail of `shifts.set_defaults` and `shifts.defaults_set` | 3 | 17 (`shifts` 10, `labour` 7) |
| feedback (Venue) | catalog 250, state 550, handler 450, endpoints 340, view 1,150 | 13 → 14: 8 requests, 6 answers | input `requests.put_text`; facts `requests.title_part`, `body_part`, `comment_part` → tails of `requests.opened`, `edited`, `commented` | 1 | 8 (`feedback`) |
| Venue copies | `venue/copies/money` 350 | | | | |
| notify (Front) | catalog 200, state 300, handler 350, endpoints 110, view 650 | 7 → 7: `notify.raise`, list, `mark_done`, `opened`, `done`, `rejected`, `answered` | `notify.put_note`, `notify.note_set` → tails of `notify.mark_done`, `notify.done` | 1 | 2 (`notifications`) |
| money (Money) | catalog 400, sales-state 450 (system scope), sales-handler 400, forecast-state 150, forecast-handler 220, ledger-state 750 (system scope), ledger-handler 750, money-endpoints 120, cash-endpoints 250, money-view 1,000, cash-view-books 1,100, cash-view-write 900 | 24 → 28: 3 inputs from Outside, 11 tool requests, 13 answers, new `sales.night_figures` | `ledger.put_text`, `ledger.text_set` → tails of `ledger.add_entry`/`entry_added`, `void_entry`/`entry_voided`, `record_count`/`count_recorded` | 3 | 11 (`money` 3, `cash` 8) |
| pos (Money) | catalog 500, state 900, handler-outside 800, handler-tools 750, endpoints 150, view 1,500 | 33 → 39: 11 inputs from Outside, 10 tool requests, 17 answers, `answered` | none | 1 | 10 (`pos`) |
| bank (Money) | catalog 400, cardpay-state 300 (system scope), cardpay-handler 350, wallet-state 300, wallet-handler 500, payreq-state 400 (system scope), payreq-handler 450, payreq-watch 300, endpoints 160, view 1,600 | 23 → 25: cardpay 2 inputs, 3 answers; wallet 4 inputs, 5 answers; payreq 6 requests, 4 answers and `answered` | `payreq.put_reason`, `payreq.reason_set` → tails of `payreq.request`, `payreq.added` | 1 | 6 (`bank`) |
| invoices (Money) | catalog 450, state 950 (system scope), handler 950, watch 300, endpoints 230, view-list 1,300, view-files 1,000 | 13 → 16: 9 requests, 7 answers | `invoices.put_text`, `invoices.text_set` → tails of `invoices.put_reading`/`reading_set`, `correct`/`corrected` | 2 | 9 (`invoices`) |
| books (Money) | catalog 750, bankbook-state 450, bankbook-handler 750, recon-state 550, recon-handler 700, fiscal-state 400, fiscal-handler 550, monthend-state 300, monthend-handler 450, monthcheck-watch 1,150, rules (library) 1,400, planner 900, books-endpoints 430, monthend-endpoints 130, books-view-lines 1,300, books-view-suggest 1,000, monthend-view-status 1,300, monthend-view-pnl 900, monthend-view-export 1,100 (19 modules, cap 20) | 32 → 38: 21 requests, 16 answers, `answered` | `bankbook.put_text`, `bankbook.text_set`, `recon.put_text`, `recon.text_set` → tails of the line, statement, member and dissolve events | 5 | 21 (`books` 10, `monthend` 11) |
| Money copies | `money/copies/calendar` 300, `money/copies/people` 200, `money/copies/shifts` 350 | | | | |
| icash (Outside) | catalog 300, state 450, handler 850, request 900, parse-menu 1,000, parse-receipts 900 | 7 → 8 (sync events; its mirror outputs are Money's kinds) | none | 0 | 0 |
| d1 (Outside) | catalog 200, state 350, handler 750, request 750, parse 1,400 | 4 → 5 | none (it now builds whole texts for `resv.put`) | 0 | 0 |
| viva (Outside) | catalog 150, state 300, handler 650, request 300, parse 1,100 | 3 → 4 | none | 0 | 0 |
| sync (Outside) | catalog 80, endpoints 140, view 350 | 0 → 2: `sync.status`, `sync.run` (plus `sync.requested` to Front) | none | 1 | 2 (`sync`) |
| Outside copies | `outside/copies/venue` 550, `outside/copies/money` 550, `outside/copies/front` 150 | | | | |

`books/rules` holds the suggestion engine that both `suggest` (a read) and `apply_suggestions` (a write) use today
(`booktool_candidate.c`, `_plan.c`, `_rules.c`, `_rules_docs.c`, `_match.c`, `_check.c`): a library, so that a view
and a handler call the same code (D14 applies). Outside's catalogs hold only sync state; the request and answer of
an outside call are host's generic kinds.

## 5. Old and new side by side

This is the riskiest choice of the plan. Two ways were weighed.

**A. A bridge.** The old hub runs inside the new host as one more system; a translation layer turns old `ev_t`
facts into new events and back, so a ported subsystem runs with unported ones in one binary.

- The hub owns writable slice memory and the tool modules read it directly (`club_slices_t`), so the bridge is
  impure and would have to be exempt like a driver.
- After `people` is ported, twelve old modules still read `CLUB_SLICE_PEOPLE` (ten tool modules, `shifts` and
  `contracts`; section 2), and `root/app` adds callers to it. The bridge must keep an old people slice up to date from
  new events: two folds of one state, which is the inconsistency the design forbids.
- Two logs (`dlog` and the raw event file) or old facts written into the raw file as foreign kinds; replay then
  depends on both formats.
- The old code no longer runs in its own environment, so it stops being an untouched oracle.
- Estimated 2,000 to 4,000 lines of translation per direction, all deleted in phase 6.
- The benefit, deploying one ported subsystem early, is not wanted: `main` stays as deployed and the cut-over is
  the owner's decision after phase 6 (frame §1, §5).

**B. Behind the border, old untouched (recommended).** New systems are built in `systems/venue`, `money`,
`outside`, `front`. The new binary grows system by system; a system whose peers are not ported runs with no link to
them, as the design allows (§8.1). Tests stand in for missing peers with scripted external events taken from the
owner's locked catalog. The old binary is not edited and is both the production server and the parity oracle until
phase 6.

What B costs, and what the plan does about each:

| Cost | Plan |
|---|---|
| No end-to-end run of the whole new binary until Outside is ported | Each system is proven end to end with stubs; T587-full-parity runs everything once Outside is in; the conformance script runs against the new binary then |
| Catalog stubs can drift from the owner's real behaviour | Catalogs are locked first (D3); when the owner is ported, the reader's tests are re-run with recorded owner output instead of stubs (part of the owner's parity task) |
| Code exists twice during the wave | Old code is frozen. A production fix to an old module after its port must come with a task that mirrors it and re-runs that family's parity; recorded in `decisions.md` |
| The converter meets real data late | One mapping module per subsystem is written during that subsystem's port and checked on the synthetic log at once (section 7) |
| Parity of a view that needs another system's data waits for that system | The order of section 3 ports owners first; where not possible (labour needs Money), the view's tests use stubs and its full parity is re-run when the owner lands |

## 6. Parity proof

### 6.1 Twin runners

- `tools/parity/case/`: one case format and one transcript format. A case is a list of steps, each at a simulated
  time: an MCP call (caller email, family, action, arguments), a clock tick, a scripted outside answer (adapter,
  operation, HTTP status, body file), a restart, a capture of a value from the last reply by a regular expression,
  and a `$NAME` substitution of captured values. A transcript has one line per reply: step number, `isError`, the
  exact text; plus the `tools/list` result and the `initialize` result.
- `tools/parity/old/`: runs a case against the old app through `app.h` (`app_open`, `app_tick`, `app_serve`) with
  `simclock`, `simfs` and a scripted `app_https_t`, as `root/app/tests/netfx_https.c` does. It changes no old code.
  It can keep the old log it wrote, which makes the synthetic logs of section 7.4.
- `tools/parity/new/`: runs the same case against the new composition root in simulation (Appendix A, H9).
- Between two steps both runners run to quiescence: every queued event, cross-system deliveries included, is handled
  before the next step. This replaces the old synchronous `club_submit` for comparison purposes.

### 6.2 Cases and where they come from

| Source | What | Covers |
|---|---|---|
| Conformance script | Its club sections (people, identity, feedback, money, staff, reservations, POS, sync, cash, notifications, bank, invoices), translated by hand into case files once per family, with captures for ids | The 185 targeted calls and the `{}` call of every action |
| Old tool tests | Ported into the new modules' tests with their names and expected strings (D24). A string-coverage script lists every string literal compared in an old tool test and fails if one is missing from the new tests | All 1,141 old tool cases, including the 28 actions the conformance script does not exercise |
| Generated sweeps | `tools/parity/sweep/` reads the golden `tools/list` and writes, per tool: `{}`; each required argument missing; each argument with every wrong JSON type; an unknown argument; for integers min − 1, min, max, max + 1; for strings empty, whitespace only, the longest allowed, one byte longer, invalid UTF-8 escape; run from several seeded states (empty, typical, full) | Argument-error texts, the riskiest part (risk 1) |
| Scripted outside answers | For icash, d1 and viva: answers taken from the old `joint` tests' fixtures (`icash/joint`, `d1/joint`, `viva/joint`), invented data only | Sync status texts, mirrored records shown by views |
| Read sweeps on converted state (phase 5) | Every read tool over every id and every night in the log's range, run on the old app replaying the old log and on the new binary folding the converted file | Views over real-sized state |

Recorded calls of real clients do not exist: the old log keeps `club.called` without arguments, and no access log
keeps bodies. The read sweeps of phase 5 stand in for them on real data.

### 6.3 Comparison

- Reply text and `isError`: byte for byte, per step.
- `tools/list`: per tool, name, title, description, annotations and every string in `inputSchema` byte for byte;
  the order of tools; the JSON structure compared after sorting object keys. `initialize`: the instructions text byte
  for byte. Golden files are written once by the old runner (`tools/parity/golden/`).
- Transcripts are compared whole; the first differing line is reported with its step.

### 6.4 Accepted differences

An accepted difference is a line in `plan/wave5/parity.md` (created by T556-people-parity) with the case, the old and
new texts, the reason, and the lead's initials and date. Without that line a difference fails the task. The plan
expects only these, all unreachable in the new runtime:

| # | Old text | Why it cannot occur |
|---|---|---|
| 1 | `the change could not be recorded` (and the `not recorded` outcome of every tool) | The new host stores the request and its answers before any reply leaves; a failed write stops the host, as a failed append stops the old one (exit 3) |
| 2 | `the list of people is not available` and the other "slice not available" texts | A view always has its declared state |
| 3 | Notification numbers when two systems raise in the same second | The old code numbered raises of one tick in reactor order; the new numbering follows delivery order across systems (Q5) |

Event-level differences (which events are stored, their kinds and order) are not differences: parity is about what
clients see.

## 7. Data conversion

### 7.1 The converter

`tools/convert/` is an offline C program: `convert <old log> <raw event file>`.

- **Frame** (`tools/convert/frame/`): reads the old log with a vendored reader (the format of `lib/rt/dlog`: header
  check, CRC-32C per record, torn tail cut, `DLOG_CORRUPT` stops); groups records by `corr`; dispatches each record
  by its type id's base (`CLUB_BASE_*`) to the subsystem's mapping module; assigns per-system sequence numbers from
  1 in log order; writes through runtime.md's raw-file writer to a temporary name and renames it when done. An old
  kind with no mapping stops the run with its id and record number.
- **Mapping modules** (`tools/convert/<subsystem>/`): one per subsystem, pure: old record (and, for text joins, the
  following records of the same group) in, new events out.
- **Vendored old layouts** (`tools/convert/old/<subsystem>.h`): the old payload structs of the stored kinds, with
  their `_Static_assert`s; a test compares each with the old header while the old header exists.
- **Delivered copies.** For every converted event that another system subscribes to (section 2.3), the frame also
  writes the delivery into the receiving system's stream right after, in the form runtime.md defines (Appendix A,
  R3). Final copies then equal what the live system would have folded.

### 7.2 Rules for every old stored kind

- **Kind.** Each old stored kind maps to the new kind of the same name in its subsystem's catalog unless the table
  below says otherwise. `rejected` facts keep their reason; their old command id maps to the new request kind.
- **Text joins.** A text-part fact sequence (parts 0 to n − 1 of one `owner` and `field`) that follows its record
  fact in the same group becomes the tail of that record's new event; a sequence that stands alone becomes one
  "text set" event with the whole text. A sequence cut short (a missing part, a new part 0, the end of the log, a
  refused part) maps to the record with the `text_missing` mark (D11). Parts are joined with `textparts_apply`'s
  rules, so the joined text equals what the old fold shows.
- **Time** (`time_us`), first rule that applies: (a) a stamp field removed by D10 → that field × 1,000,000; (b) the
  group's `club.called` → its `now_utc` × 1,000,000; (c) the last time of an earlier record of the same system
  (carried forward), and the first records before any known time take the first known time. No time is adjusted to
  make a stream monotone; if runtime.md requires monotone time, the converter reports each violation and stops.
- **Cause.** Facts of a `club.called` group: the seq of that system's `imported_call` event (D18). Others: 0.
- **Stamp check.** For every removed stamp field, every record whose group has a `club.called` must have
  stamp = `now_utc`; tick-driven stamps have no `club.called` and are accepted. The run lists each mismatch.

| Old subsystem | Old stored kinds (count) | New events | Text joined | Time |
|---|---|---|---|---|
| root/kit | `club.called` (1) | one `<system>.imported_call` (person, toolset, tool) per system with facts in the group | | `now_utc` |
| calendar | `event_set`, `event_named`, `event_slugged`, `brand_set`, `event_removed`, `event_series_set`, `series_set`, `series_removed`, `rejected` (9) | same names | none | carried (they come from the website pull or the old import) |
| people | `added`, `named`, `email_set`, `removed`, `rejected` (5) | same names; `rejected` of `PEOPLE_ADD` maps to `people.add`, or to `people.add_caller` when its group has no `club.called` (sign-in adds run outside a call, `write.c` `plain_facts`); `PEOPLE_RENAME` and `PEOPLE_SET_EMAIL` to `people.update` | none | called, else carried |
| feedback | `opened`, `title_part`, `body_part`, `edited`, `status_set`, `commented`, `comment_part`, `rejected` (8) | `opened` (title and body), `edited` (texts), `status_set`, `commented` (text), `rejected` | title, body, comment parts | stamp `at` |
| reservations | `set`, `cancelled_at`, `text_set`, `removed`, `changed_outside`, `requested`, `request_text_set`, `applied`, `failed`, `change_forgotten`, `rejected` (11) | `set` (texts that follow it), standalone `text_set`, `requested` (request texts), others same | `text_set`, `request_text_set` | stamp `at_utc` of `requested`; else called or carried. `cancelled_utc`, `updated_utc`, `outside_utc` come from the website and stay |
| staff/shifts | `position_set`, `defaults_staged`, `defaults_set`, `row_set`, `row_dropped`, `note_set`, `event_frozen`, `rejected` (8) | `defaults_set` with the staged rows since the last commit of that series; others same | staged rows | stamp `since_utc` of `defaults_set` |
| staff/contracts | `contract_set`, `role_set`, `approved`, `planned_set`, `rejected` (5) | same names | none | stamp `decided_utc` of `approved` |
| money/sales | `receipt_set`, `night_totals_set`, `night_totals_dropped`, `taken_up_to`, `rejected` (5) | same names; plus one `sales.night_figures` per night touched, computed by the new sales code after the night's last converted fact | none | carried (`complete_utc`, `up_to_utc` come from the POS and stay) |
| money/forecast | `set`, `cleared`, `rejected` (3) | same | none | called or carried (`made_utc` stays, D10) |
| money/ledger | `entry_added`, `text_set`, `entry_voided`, `count_recorded`, `rejected` (5) | `entry_added`, `entry_voided`, `count_recorded` with their texts; `rejected` | `text_set` | called; the catalog task decides whether `recorded_utc`, `voided_utc`, `counted_utc` are stamps |
| pos | 17 kinds | same names | none | carried |
| bank/cardpay | `sale_set`, `taken_up_to`, `rejected` (3) | same | none | carried |
| bank/wallet | `balance_set`, `beneficiary_set`, `beneficiary_named`, `txn_set`, `rejected` (5) | same | none | `changed_utc` of `balance_set` is the answer's time: stamp |
| bank/payreq | `added`, `reason_set`, `payment_marked`, `cancel_recorded`, `rejected` (5) | `added` (reason), others same | `reason_set` | stamps `requested_utc`, `marked_utc`, `cancelled_utc` |
| invoices | `file_added`, `reading_set`, `corrected`, `text_set`, `marked`, `payment_set`, `rejected` (7) | `reading_set` and `corrected` with their texts; others same | `text_set` | stamps `seen_utc`, `decided_utc`; `modified_utc` is the file's and stays |
| books/bankbook | `account_set`, `statement_set`, `line_set`, `text_set`, `voided`, `rejected` (6) | the record events with their texts | `text_set` | stamp `decided_utc` of `voided` |
| books/recon | `member_added`, `dissolved`, `text_set`, `rejected` (4) | `member_added`, `dissolved` with their texts | `text_set` | stamp `decided_utc` |
| books/fiscal | `device_set`, `report_set`, `rejected` (3) | same | none | called or carried |
| books/monthend | `marked`, `closed`, `reopened`, `class_set`, `rejected` (5) | same | none | stamp `decided_utc` (`closed_utc`, `reopened_utc` are kept if the catalog task finds another emitter) |
| notify | `opened`, `done`, `note_set`, `rejected` (4) | `opened`, `done` with the note, `rejected`; plus deliveries of `opened` and `rejected` to the raising system (D12), chosen by the kind's high byte | `note_set` | stamps `raised_utc`, `done_utc` |
| icash, d1, viva, access | none stored | none: their states start empty after a restart (D13) | | |

119 old stored kinds in all. The new catalogs of those subsystems must exist before the mapping is written, so each
subsystem's convert task depends on its catalog task.

### 7.3 Proving state equivalence

- `tools/dump/old/`: replays an old log into a hub of the old modules (`hub_replay`, as `root/app` does at start)
  and prints one canonical line per record of each of the 27 fact-fed slices, through the old selector functions,
  and the 4 sync slices' "initial" check.
- `tools/dump/new/`: folds a raw event file through runtime.md's replay and prints the same lines from the new
  states. Times print as Unix seconds (the new `time_us` divided by 1,000,000), texts as bytes, marks as words.
- One projection pair per subsystem, written in that subsystem's dump task, so both sides agree by construction.
- Equivalent means the two outputs are identical. Every selector is covered because every old slice has a
  projection and every new state appears in one.
- Then the read sweeps (section 6.2) run on both, to cover what views compute from the states.

### 7.4 Data for the public repository and the full-size run

- **Synthetic logs.** Made by running case files through the old runner, which keeps the old log it wrote. Per
  subsystem: its parity cases. Full size: `tools/loggen/` writes long case files (a given number of simulated days;
  every write tool; outside answers from invented menus, receipts, bookings and card sales; a variant that fills
  every state to its cap). Invented data only; no real name, product, amount or host. Generated logs live under
  `/data`, never in the repository; a few small ones (under 1,000 records) are committed as fixtures.
- **Size.** The owner runs a count of records per kind on a private copy of the production log and gives the lead
  only the counts. The full-size synthetic log must reach at least those counts per kind and at least the total.
- **The real log.** Converted and checked privately from a copy the owner makes; never in a task; results reported as
  counts and pass or fail only (Q7). Before the cut-over the check is run again on the then current log, from the
  tag of section 9.

## 8. The lake writer

- **Where and what.** `tools/lake/`, a C program `lake --raw <raw event file> --out <lake directory>`, run on a
  timer by the deployment (not designed here). It is a separate binary: no server target depends on it, checked by a
  test that queries the build graph for reverse dependencies of `//tools/lake/...` under `//systems/...`.
- **Reads.** The raw event file, read-only, through runtime.md's reader library (the same code the host uses, so the
  format is stated once). It reads only whole records whose checksum is good and stops at the last one; a record
  being written is left for the next run.
- **Writes, first form.** One row per event, no catalog needed: `system` (u16), `kind` (u16 catalog index), `seq`
  (u64), `cause` (u64), `time_us` (i64), `payload` (binary). Files are
  `<lake>/<system>/<kind>/<yyyy-mm-dd UTC>/part-<first seq>-<last seq>.parquet`: Parquet with PLAIN encoding, no
  compression, all columns required, one row group per file. Each file is written under a temporary name and
  renamed. The cursor of a system is the largest last seq among its part files, so a crash after a rename loses
  nothing and a crash before it repeats nothing.
- **Rigor.** Lower than the server's: no gate grading, but the house style, the limits of frame §2 and static
  memory; it does its file I/O through `lib/io`'s ports so that `simfs` can test it.
- **Tests:** `three_rows_match_the_golden_bytes`; `duckdb_reads_every_column_back` (integration test, DuckDB via
  `uv`, test-only); `a_crash_at_every_write_point_then_a_rerun_gives_each_row_once` (simfs);
  `the_raw_file_is_never_written` (simfs write count on it is 0); `a_torn_tail_is_not_read`;
  `an_empty_and_a_64_KB_payload_round_trip`; `days_split_at_utc_midnight`; `rows_per_kind_equal_records_per_kind`;
  `no_server_target_links_the_lake_writer`.

## 9. Removal (phase 6)

Before anything is deleted, T594-remove-prep tags the last commit with the old code as `wave5-old-final`, records the
old runner's transcripts of every case file and the old dumps of every synthetic log as golden files, and switches
the parity and dump comparisons to those files. Then, in this order:

| Step | Task | Deleted | Why this order |
|---|---|---|---|
| 1 | T595-remove-old-harness | `tools/parity/old/`, `tools/dump/old/` | They link old code |
| 2 | T595-remove-root | `systems/club/root/` (`app`, `clubd`, `route`, `synctool`) | Nothing depends on them |
| 3 | T596-remove-tools | the 14 tool modules: `calendar/caltool`, `people/peopletool`, `feedback/reqtool`, `reservations/resvtool`, `staff/shifttool`, `staff/labourtool`, `money/moneytool`, `money/ledgertool`, `pos/postool`, `bank/banktool`, `invoices/invtool`, `books/booktool`, `books/closetool`, `notify/alerttool` | Only root used them |
| 4 | T597-remove-outside | `icash/`, `d1/`, `viva/` (wires, sync modules, `joint` tests), `access/` (once host's access check replaced it) | They depend on Venue, Money and notify; nothing depends on them |
| 5 | T597-remove-cycle | `books/monthcheck`, `staff/contracts` | The two old modules that read across Venue and Money; removing them breaks the cycle |
| 6 | T598-remove-money | `money/{sales,forecast,ledger}`, `pos/catalog`, `bank/{cardpay,wallet,payreq}`, `invoices/invoices`, `books/{bankbook,recon,fiscal,monthend}` | Venue no longer depends on them |
| 7 | T598-remove-venue | `calendar/cal`, `people/people`, `reservations/resv`, `staff/shifts`, `feedback/requests` | |
| 8 | T598-remove-base | `notify/alerts`, `base/hub`, `base/kit`, then the directory `systems/club` | Everything old included `kit.h`; most raisers included `alerts.h` |
| 9 | T599-remove-lib | each library under `lib/` with no remaining reverse dependency: expected `lib/rt/{rx,rxwire,rxindex,elog,sel}`, `lib/ds/textparts`, `lib/fmt/mcp`, `lib/fmt/httpsrv`, `lib/fmt/claims`; `lib/rt/ev`, `lib/rt/dlog`, `lib/rt/mbox` only if `lib/sim/trace` and `lib/sim/simhost` no longer use them (they do today) | Decided by a reverse-dependency query at that time, not by this list |

The check after each step: the whole tree builds; every test passes in release and under the sanitizers; the
conformance script passes in managed mode against the new binary (with Q1 and Q2 applied); the parity cases match
the golden transcripts; the dumps of the synthetic logs match the golden dumps; `tools/convert` still builds (it
depends only on its vendored layouts and runtime.md's writer). After step 8 the binary serves all 15 families.

## 10. Risk register

| # | Risk | How it would show | What the plan does |
|---|---|---|---|
| 1 | Argument-error texts differ: the old tools wrote each check and its text by hand (trimming, ranges, cross-field rules, check order) and a generic parser cannot reproduce them all | Sweep transcripts differ on `isError` texts | Host passes raw values with a status per field (Appendix A, H2); subsystems check in the old order; sweeps over every argument; string-coverage check of the old tests |
| 2 | Size: `tools/list` is 61,272 bytes (wave4.md §11) against a 64 KB event; outside answers up to 1 MiB (`APP_NET_BODY_BYTES`); request bodies up to 64 KiB (`APP_REQUEST_BODY_MAX`) | `tools/list` refused or cut; a parse sees half an answer; a long call refused | Needs H5 and H6 from host.md (pages or blobs, blob windows for parse modules); parity cases with the longest list and the largest scripted answers |
| 3 | A secret reaches the raw file: icash signs each request with an HMAC of a secret (`icashwire_sign.c`); viva keeps an OAuth token in session memory (`viva_session_t`); the token answer itself is a body | A canary secret found in the raw file or the lake | Needs H6 (named credentials, signing and token refresh inside the driver or secret store, token answers never stored); every Outside parity case scans the raw file and lake for canary values |
| 4 | Behaviour changes because everything is stored: sync state would survive a restart; ticks would be stored | Sync status differs after a restart; the conformance "idle" check fails | D13 (sync state resets on `host.started`); Q1 for the idle check |
| 5 | Lag across systems changes outcomes that were synchronous: first sign-in, notification dedupe, watchers reading other systems at a tick, Outside reading waiting changes | Duplicate notifications; a call refused at first sign-in; a change pushed one tick later | Quiescence between steps in parity; D12 pending sets; the holder race in `callers`; copies updated before the next clock event (Appendix A, R3) |
| 6 | Converter errors (stamps, text joins, rejected command ids, cut sequences) found only on the real log, after catalogs are locked | Dump differences on the real log | Mapping per subsystem during phase 4 on synthetic logs; conservative D10; the stamp check; the fill-to-cap synthetic log; a wrong locked entry is replaced by a new entry (catalogs only grow) |
| 7 | The stricter limits (20-line functions, 2,000-line modules) and the size of the old tool modules make views slow to write and split badly | Tasks over budget; modules near 2,000 | Splits planned in section 4.5; phase 3 measures the cost before phase 4 starts |
| 8 | A catalog layout locked early is wrong (the Venue–Money cycle forces early locks) | A module needs a field its catalog lacks | Catalog round reviewed by the lead before any module; a correction is a new entry and the old one is marked read-only |
| 9 | Storage and replay cost: ticks (4 systems × 86,400 a day), reads, replies and outside answers are all stored | Phase 3 measurement or the full-size replay is too slow or too large | Measured in phase 3 and on the full-size synthetic log; the numbers go to the lead before phase 4 and before phase 6 |
| 10 | Old code changes during the wave (production fixes) and the new code is proven against a stale oracle | Parity passes, production differs | Old code frozen; any change to an old module needs a mirrored task and a re-run of the family's parity (section 5) |

## 11. Tasks

Ranges: T550–T559 phase 3; T560–T589 phase 4 (Venue T560–T566, Front T567–T568, Money T569–T579, Outside
T580–T587); T590–T599 phases 5 and 6. Within a number, the suffix names the module. "Opus" marks the tasks that need
the stronger model; the rest run on Sonnet. At most four tasks run at once; two tasks never share a path (every task
owns one directory, or for `dump` its two files). The batches at the end of each table are an order the lead can
follow; any order that respects "depends on" is fine.

Abbreviations in "depends on": `RT` the runtime of phase 1 (catalog generator, scopes, raw-file writer and reader,
replay), `HOST` the host of phase 2 (composition root in simulation, MCP module, declaration rows, views, renderer).

### 11.1 Phase 3: `people` (T550–T559)

| Id | Module (path) | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T550-parity-case | `tools/parity/case/` | — | `reads_every_step_kind`; `a_bad_line_is_refused_with_its_number`; `captures_and_substitutes`; `transcript_lines_are_stable`; fuzz of the reader | Sonnet |
| T550-parity-old | `tools/parity/old/` | T550-parity-case | `a_case_runs_on_the_old_app_with_simulated_time`; `the_same_case_twice_gives_the_same_transcript`; `writes_golden_tools_list_and_initialize`; `scripted_answers_reach_the_adapter`; `keeps_the_old_log_it_wrote` | Opus |
| T551-people-catalog | `systems/venue/people/catalog/` | RT, HOST | `each_entry_round_trips`; `validate_refuses_a_wrong_tail_length`; `validate_refuses_an_unknown_reason`; `lock_matches_the_scan`; fuzz of `validate` | Opus |
| T551-convert-frame | `tools/convert/frame/` | RT | `reads_an_old_log_and_cuts_a_torn_tail`; `a_corrupt_record_stops_the_run`; `sequence_numbers_start_at_one_per_system`; `called_becomes_one_marker_per_system`; `time_comes_from_stamp_then_called_then_carried`; `an_unmapped_kind_stops_with_its_id`; `a_crash_at_every_write_point_leaves_no_output_file` | Opus |
| T552-people-state | `systems/venue/people/state/` | T551-people-catalog | one test per fold input; `out_of_range_ids_are_counted_not_applied`; `by_email_finds_only_active_people`; `replay_twice_equals_once`; `fill_to_128`; fuzz | Sonnet |
| T552-people-endpoints | `systems/venue/people/endpoints/` | T551-people-catalog, T550-parity-old (golden) | `rows_equal_the_golden_people_family`; `every_row_names_an_external_request` | Sonnet |
| T552-dump-frame | `tools/dump/old/` and `tools/dump/new/` frames | RT | `an_empty_old_log_dumps_initial_states`; `an_empty_raw_file_dumps_initial_states`; `compare_reports_the_first_difference` | Sonnet |
| T553-people-handler | `systems/venue/people/handler/` | T552-people-state | the handler list of section 4.4 and every case of the old `people_react_*_test.c` | Sonnet |
| T553-people-view | `systems/venue/people/view/` | T552-people-state, T552-people-endpoints | every case of the 8 old `peopletool` test files with its text; `list_head_counts_active_and_removed` | Opus |
| T553-front-peoplecopy | `systems/front/copies/people/` | T551-people-catalog | one test per people kind; `case_of_the_email_does_not_matter`; `removed_people_are_not_found_by_email` | Sonnet |
| T554-front-callers | `systems/front/access/callers/` | T553-front-peoplecopy, HOST | the Front list of section 4.4; `no_email_gives_the_no_caller_text` | Opus |
| T554-parity-new | `tools/parity/new/` | T550-parity-case, HOST | `a_case_runs_on_the_new_root_with_simulated_time`; `runs_to_quiescence_between_steps`; `same_case_twice_same_transcript` | Opus |
| T555-parity-sweep | `tools/parity/sweep/` | T550-parity-old | `writes_the_missing_required_cases`; `writes_every_wrong_type`; `writes_integer_and_string_bounds`; `the_same_schema_gives_the_same_cases` | Sonnet |
| T555-people-convert | `tools/convert/people/`, `tools/convert/old/people.h` | T551-convert-frame, T551-people-catalog | one test per old kind; `rejected_of_a_sign_in_add_maps_to_add_caller`; `vendored_layout_equals_the_old_header` | Sonnet |
| T556-people-dump | `tools/dump/old/people.c`, `tools/dump/new/people.c` | T552-dump-frame, T552-people-state | `old_and_new_dumps_of_the_people_cases_are_equal`; `a_changed_name_shows_in_the_dump` | Sonnet |
| T556-people-parity | `tools/parity/cases/people/`, creates `plan/wave5/parity.md` | T553-people-handler, T553-people-view, T554-front-callers, T554-parity-new, T555-parity-sweep | twin transcripts equal on the conformance people and identity cases and the sweeps; string-coverage of `peopletool` tests | Sonnet |
| T557-people-measure | `tools/bench/people/`, writes `plan/wave5/people-measure.md` | T556-people-parity | `bench_runs_replay_and_calls_old_and_new`; the measurements of section 4.4 | Opus |

Batches: (T550-parity-case, T551-people-catalog, T551-convert-frame, T552-dump-frame) → (T550-parity-old,
T552-people-state, T553-front-peoplecopy) → (T552-people-endpoints, T553-people-handler, T555-parity-sweep,
T555-people-convert) → (T553-people-view, T554-front-callers, T554-parity-new, T556-people-dump) → T556-people-parity
→ T557-people-measure.

### 11.2 Phase 4, Venue (T560–T566)

| Id | Module (path) | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T560-cal-catalog | `systems/venue/calendar/catalog/` | T557 (go) | round trip per entry; `validate`; lock; fuzz | Opus |
| T560-resv-catalog | `systems/venue/reservations/catalog/` | T557 | same; `texts_of_a_booking_fit_one_tail` | Opus |
| T560-staff-catalog | `systems/venue/staff/catalog/` | T557, T569-money-catalog, T569-books-catalog (for the two Money kinds it copies) | same; `staged_defaults_fit_one_tail` | Opus |
| T560-feedback-catalog | `systems/venue/feedback/catalog/` | T557 | same; `a_4096_byte_body_fits` | Sonnet |
| T561-cal-state | `systems/venue/calendar/state/` | T560-cal-catalog | every old `cal_fold` and `cal_select` case; `night_of_an_event_as_before` | Sonnet |
| T561-cal-handler | `systems/venue/calendar/handler/` | T561-cal-state | every old `cal_react*` case; `gap_drops_remove_between_ids`; `full_refuses_with_FULL` | Sonnet |
| T561-cal-endpoints | `systems/venue/calendar/endpoints/` | T560-cal-catalog | `rows_equal_golden_calendar` | Sonnet |
| T561-cal-view | `systems/venue/calendar/view/` | T561-cal-state, T561-cal-endpoints | every `caltool` case (110); `upcoming_events_json_as_before` | Sonnet |
| T562-resv-state | `systems/venue/reservations/state/` | T560-resv-catalog | every old `resv` fold case; `texts_as_before`; `text_missing_shows_incomplete` | Sonnet |
| T562-resv-outside | `systems/venue/reservations/outside/` | T562-resv-state, T561-cal-state | every old case for `put`, `put_cancelled`, `drop`, `apply`, `fail`, tick; `unchanged_put_emits_nothing_but_answered` | Opus |
| T562-resv-tools | `systems/venue/reservations/tools/` | T562-resv-state, T561-cal-state | every old case for book, update, cancel, reinstate; `taken_table_is_refused` | Sonnet |
| T562-resv-endpoints | `systems/venue/reservations/endpoints/` | T560-resv-catalog | `rows_equal_golden_reservations` | Sonnet |
| T562-resv-view | `systems/venue/reservations/view/` | T562-resv-state, T562-resv-endpoints, T552-people-state | every `resvtool` case (60) | Sonnet |
| T563-shifts-state | `systems/venue/staff/shifts-state/` | T560-staff-catalog | every old `shifts` fold and select case | Sonnet |
| T563-shifts-handler | `systems/venue/staff/shifts-handler/` | T563-shifts-state, T561-cal-state, T552-people-state | every old `shifts` react and freeze case; `defaults_set_in_one_request` | Opus |
| T563-shifts-endpoints | `systems/venue/staff/shifts-endpoints/` | T560-staff-catalog | `rows_equal_golden_shifts` | Sonnet |
| T563-shifts-view | `systems/venue/staff/shifts-view/` | T563-shifts-state, T563-shifts-endpoints | every `shifttool` case (75) | Sonnet |
| T564-venue-moneycopy | `systems/venue/copies/money/` | T560-staff-catalog | `night_figures_replace_the_night`; `devices_as_set`; stub stream from Money's catalog | Sonnet |
| T564-contracts-state | `systems/venue/staff/contracts-state/` | T560-staff-catalog | every old `contracts` fold case | Sonnet |
| T564-contracts-handler | `systems/venue/staff/contracts-handler/` | T564-contracts-state, T563-shifts-state | every old `contracts` react case; `approve_emits_planned_rows_then_approved` | Sonnet |
| T564-contracts-watch | `systems/venue/staff/contracts-watch/` | T564-contracts-state, T564-venue-moneycopy | every old watch case; `raises_at_most_one_per_tick`; `pending_raise_is_not_repeated`; `a_rejected_raise_is_retried` | Opus |
| T564-labour-endpoints | `systems/venue/staff/labour-endpoints/` | T560-staff-catalog | `rows_equal_golden_labour` | Sonnet |
| T564-labour-view-report | `systems/venue/staff/labour-view-report/` | T564-contracts-state, T564-venue-moneycopy, T564-labour-endpoints | `labourtool` cases of report and coverage | Opus |
| T564-labour-view-records | `systems/venue/staff/labour-view-records/` | T564-contracts-state, T564-labour-endpoints | `labourtool` cases of contracts, roles, approval, export | Sonnet |
| T565-feedback-state | `systems/venue/feedback/state/` | T560-feedback-catalog | every old `requests` fold case | Sonnet |
| T565-feedback-handler | `systems/venue/feedback/handler/` | T565-feedback-state | every old `requests` react case; `title_and_body_in_one_request` | Sonnet |
| T565-feedback-endpoints | `systems/venue/feedback/endpoints/` | T560-feedback-catalog | `rows_equal_golden_feedback` | Sonnet |
| T565-feedback-view | `systems/venue/feedback/view/` | T565-feedback-state, T565-feedback-endpoints | every `reqtool` case (103) | Sonnet |
| T566-cal-convert, T566-resv-convert, T566-staff-convert, T566-feedback-convert | `tools/convert/<sub>/`, `tools/convert/old/<sub>.h` | the catalog of `<sub>`, T551-convert-frame | one test per old kind; text joins and cut sequences; staged defaults joined | Sonnet (resv: Opus) |
| T566-cal-dump, T566-resv-dump, T566-staff-dump, T566-feedback-dump | `tools/dump/{old,new}/<sub>.c` | the states of `<sub>`, T552-dump-frame | `old_and_new_dumps_equal` on `<sub>`'s synthetic log | Sonnet |
| T566-calendar-parity, T566-reservations-parity, T566-shifts-parity, T566-labour-parity, T566-feedback-parity | `tools/parity/cases/<family>/` | that family's modules, its convert and dump | twin transcripts equal; string coverage; Venue border check clean (last of them) | Sonnet |

### 11.3 Phase 4, Front: `notify` (T567–T568)

| Id | Module (path) | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T567-notify-catalog | `systems/front/notify/catalog/` | T557 | round trip; `validate`; lock; `a_raise_from_each_system_validates` | Opus |
| T567-notify-state | `systems/front/notify/state/` | T567-notify-catalog | every old `alerts` fold case; `cap_2048` | Sonnet |
| T567-notify-handler | `systems/front/notify/handler/` | T567-notify-state | every old `alerts` react case; `same_kind_and_subject_opens_once_ever`; `ids_follow_delivery_order` | Sonnet |
| T567-notify-endpoints | `systems/front/notify/endpoints/` | T567-notify-catalog | `rows_equal_golden_notifications` | Sonnet |
| T567-notify-view | `systems/front/notify/view/` | T567-notify-state, T567-notify-endpoints, T553-front-peoplecopy | every `alerttool` case (63) | Sonnet |
| T568-notify-convert | `tools/convert/notify/` | T567-notify-catalog | one test per old kind; `opened_is_delivered_to_the_raising_system` | Sonnet |
| T568-notify-dump | `tools/dump/{old,new}/notify.c` | T567-notify-state | dumps equal | Sonnet |
| T568-notifications-parity | `tools/parity/cases/notifications/` | the above; T564-contracts-watch | transcripts equal; a labour finding raised by Venue is listed by Front | Sonnet |

### 11.4 Phase 4, Money (T569–T579)

| Id | Module (path) | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T569-money-catalog | `systems/money/money/catalog/` | T557 | round trip; `validate`; lock; `night_figures_layout` | Opus |
| T569-pos-catalog | `systems/money/pos/catalog/` | T557 | round trip; `validate`; lock | Sonnet |
| T569-bank-catalog | `systems/money/bank/catalog/` | T557 | same; `request_with_invoice_list_fits` | Sonnet |
| T569-invoices-catalog | `systems/money/invoices/catalog/` | T557 | same | Sonnet |
| T569-books-catalog | `systems/money/books/catalog/` | T557 | same; `fifty_lines_fit_one_request` | Opus |
| T569-lib-iban | `lib/fmt/iban/` | — | the old `wallet_iban_ok` and `wallet_id_from_text` cases; fuzz | Sonnet |
| T569-lib-eik | `lib/fmt/eik/` | — | the old `invoices_eik_valid` cases; fuzz | Sonnet |
| T569-lib-euro | `lib/fmt/euro/` | — | the old `invoices_to_euro` cases | Sonnet |
| T570-money-copy-calendar | `systems/money/copies/calendar/` | T560-cal-catalog | one test per kind; `night_of_event_as_in_venue` | Sonnet |
| T570-money-copy-people | `systems/money/copies/people/` | T551-people-catalog | one test per kind; `by_email_as_in_venue` | Sonnet |
| T570-money-copy-shifts | `systems/money/copies/shifts/` | T560-staff-catalog | `events_between_as_in_venue`; `view_rows_as_in_venue` | Sonnet |
| T571-sales-state | `systems/money/money/sales-state/` | T569-money-catalog | every old `sales` fold and select case | Sonnet |
| T571-sales-handler | `systems/money/money/sales-handler/` | T571-sales-state | every old `sales` react case; `night_figures_follow_each_changed_night` | Opus |
| T571-forecast-state | `systems/money/money/forecast-state/` | T569-money-catalog | every old `forecast` fold case | Sonnet |
| T571-forecast-handler | `systems/money/money/forecast-handler/` | T571-forecast-state | every old `forecast` react case | Sonnet |
| T571-ledger-state | `systems/money/money/ledger-state/` | T569-money-catalog | every old `ledger` fold and texts case; `text_missing_shows_incomplete` | Sonnet |
| T571-ledger-handler | `systems/money/money/ledger-handler/` | T571-ledger-state, T571-sales-state | every old `ledger` react case; `book_till_in_one_request` | Sonnet |
| T572-money-endpoints | `systems/money/money/money-endpoints/` | T569-money-catalog | rows equal golden `money` | Sonnet |
| T572-cash-endpoints | `systems/money/money/cash-endpoints/` | T569-money-catalog | rows equal golden `cash` | Sonnet |
| T572-money-view | `systems/money/money/money-view/` | T571-sales-state, T571-forecast-state, T570-money-copy-calendar, T572-money-endpoints | every `moneytool` case (54) | Sonnet |
| T572-cash-view-books | `systems/money/money/cash-view-books/` | T571-ledger-state, T570-money-copy-people, T572-cash-endpoints | `ledgertool` cases of list, balance, summary, counts | Sonnet |
| T572-cash-view-write | `systems/money/money/cash-view-write/` | T571-ledger-state, T570-money-copy-people, T572-cash-endpoints | `ledgertool` cases of add, void, count, book till | Sonnet |
| T573-pos-state | `systems/money/pos/state/` | T569-pos-catalog | every old `catalog` fold and select case | Sonnet |
| T573-pos-outside | `systems/money/pos/outside/` | T573-pos-state | every old case for pulls, change done and refused, categories | Opus |
| T573-pos-tools | `systems/money/pos/tools/` | T573-pos-state | every old case for requests to add, change, discard | Sonnet |
| T573-pos-endpoints | `systems/money/pos/endpoints/` | T569-pos-catalog | rows equal golden `pos` | Sonnet |
| T573-pos-view | `systems/money/pos/view/` | T573-pos-state, T573-pos-endpoints | every `postool` case (126) | Sonnet |
| T574-cardpay-state | `systems/money/bank/cardpay-state/` | T569-bank-catalog | every old `cardpay` fold and select case | Sonnet |
| T574-cardpay-handler | `systems/money/bank/cardpay-handler/` | T574-cardpay-state, T571-sales-state | every old `cardpay` react and match case | Opus |
| T574-wallet-state | `systems/money/bank/wallet-state/` | T569-bank-catalog | every old `wallet` fold case | Sonnet |
| T574-wallet-handler | `systems/money/bank/wallet-handler/` | T574-wallet-state, T569-lib-iban | every old `wallet` react case | Sonnet |
| T574-payreq-state | `systems/money/bank/payreq-state/` | T569-bank-catalog | every old `payreq` fold case | Sonnet |
| T574-payreq-handler | `systems/money/bank/payreq-handler/` | T574-payreq-state, T575-invoices-state | every old `payreq` react case; `refuses_before_anything_unless_every_invoice_is_payable`; `links_every_invoice_then_answers` | Opus |
| T574-payreq-watch | `systems/money/bank/payreq-watch/` | T574-payreq-state, T574-cardpay-state | every old watch case; pending and retry as T564-contracts-watch | Opus |
| T574-bank-endpoints | `systems/money/bank/endpoints/` | T569-bank-catalog | rows equal golden `bank` | Sonnet |
| T574-bank-view | `systems/money/bank/view/` | the three bank states, T570-money-copy-people, T574-bank-endpoints | every `banktool` case (54) | Sonnet |
| T575-invoices-state | `systems/money/invoices/state/` | T569-invoices-catalog | every old `invoices` fold and texts case | Sonnet |
| T575-invoices-handler | `systems/money/invoices/handler/` | T575-invoices-state, T571-ledger-state, T574-payreq-state, T569-lib-eik | every old `invoices` react case | Sonnet |
| T575-invoices-watch | `systems/money/invoices/watch/` | T575-invoices-state | every old tick case; pending and retry | Opus |
| T575-invoices-endpoints | `systems/money/invoices/endpoints/` | T569-invoices-catalog | rows equal golden `invoices` | Sonnet |
| T575-invoices-view-list | `systems/money/invoices/view-list/` | T575-invoices-state, T570-money-copy-people, T575-invoices-endpoints | `invtool` cases of list, get, waiting, totals | Sonnet |
| T575-invoices-view-files | `systems/money/invoices/view-files/` | same | `invtool` cases of files, readings, corrections, links, marks | Sonnet |
| T576-bankbook-state | `systems/money/books/bankbook-state/` | T569-books-catalog | every old `bankbook` fold and select case | Sonnet |
| T576-bankbook-handler | `systems/money/books/bankbook-handler/` | T576-bankbook-state, T576-monthend-state, T569-lib-euro | every old `bankbook` react case | Sonnet |
| T576-recon-state | `systems/money/books/recon-state/` | T569-books-catalog | every old `recon` fold case | Sonnet |
| T576-recon-handler | `systems/money/books/recon-handler/` | T576-recon-state, T576-bankbook-state, T571-ledger-state, T575-invoices-state, T574-payreq-state | every old `recon` react case | Opus |
| T576-fiscal-state | `systems/money/books/fiscal-state/` | T569-books-catalog | every old `fiscal` fold, select and compare case | Sonnet |
| T576-fiscal-handler | `systems/money/books/fiscal-handler/` | T576-fiscal-state, T576-monthend-state | every old `fiscal` react case | Sonnet |
| T576-monthend-state | `systems/money/books/monthend-state/` | T569-books-catalog | every old `monthend` fold case | Sonnet |
| T576-monthend-handler | `systems/money/books/monthend-handler/` | T576-monthend-state, T569-lib-eik | every old `monthend` react case | Sonnet |
| T577-books-rules | `systems/money/books/rules/` (library) | T576-recon-state, T576-bankbook-state | the old `booktool` cases of candidates, plans and rules | Opus |
| T577-books-planner | `systems/money/books/planner/` | T577-books-rules, T576-recon-handler | the old `booktool` cases of apply, match, unmatch, void; `a_failed_member_stops_with_the_old_words` | Opus |
| T577-monthcheck-watch | `systems/money/books/monthcheck-watch/` | the books states, T570-money-copy-calendar, T570-money-copy-shifts | every old `monthcheck` case; pending and retry | Opus |
| T577-books-endpoints | `systems/money/books/books-endpoints/` | T569-books-catalog | rows equal golden `books` | Sonnet |
| T577-monthend-endpoints | `systems/money/books/monthend-endpoints/` | T569-books-catalog | rows equal golden `monthend` | Sonnet |
| T577-books-view-lines | `systems/money/books/view-lines/` | books states, T570-money-copy-people, T577-books-endpoints | `booktool` cases of accounts, lines, statements | Sonnet |
| T577-books-view-suggest | `systems/money/books/view-suggest/` | T577-books-rules, T577-books-endpoints | `booktool` cases of suggest and the answers of apply and match | Sonnet |
| T577-monthend-view-status | `systems/money/books/view-status/` | books states, copies, T577-monthend-endpoints | `closetool` cases of status, devices, fiscal, confirm, close, reopen | Opus |
| T577-monthend-view-pnl | `systems/money/books/view-pnl/` | books states | `closetool` cases of profit and loss and supplier classes | Sonnet |
| T577-monthend-view-export | `systems/money/books/view-export/` | books states | `closetool` cases of export | Sonnet |
| T578-<sub>-convert for money, pos, bank, invoices, books | `tools/convert/<sub>/`, `tools/convert/old/<sub>.h` | the catalog of `<sub>`, T551-convert-frame | one test per old kind; text joins; `night_figures_computed_after_the_last_fact` (money) | Sonnet (money, books: Opus) |
| T578-<sub>-dump for the same five | `tools/dump/{old,new}/<sub>.c` | the states of `<sub>` | dumps equal | Sonnet |
| T579-<family>-parity for money, cash, pos, bank, invoices, books, monthend | `tools/parity/cases/<family>/` | that family's modules, convert, dump; T568-notifications-parity | transcripts equal; string coverage; Money border check clean (last of them); labour parity re-run with Money ported | Sonnet |

### 11.5 Phase 4, Outside (T580–T587)

| Id | Module (path) | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T580-icash-catalog | `systems/outside/icash/catalog/` | Venue and Money ported | round trip; `validate`; lock | Opus |
| T580-d1-catalog | `systems/outside/d1/catalog/` | same | same | Sonnet |
| T580-viva-catalog | `systems/outside/viva/catalog/` | same | same | Sonnet |
| T580-sync-catalog | `systems/outside/sync/catalog/` | same | same | Sonnet |
| T581-outside-copy-venue | `systems/outside/copies/venue/` | T560-cal-catalog, T560-resv-catalog | `outbound_change_as_resv_outbound`; `ids_and_counts_as_before`; `events_between_as_in_venue` | Opus |
| T581-outside-copy-money | `systems/outside/copies/money/` | T569-pos-catalog, T569-money-catalog, T569-bank-catalog | `next_waiting_as_pos_next_waiting`; `open_receipts_as_before`; `newest_marks_as_before` | Opus |
| T581-outside-copy-front | `systems/outside/copies/front/` | HOST (key-fetch status kinds) | one test per kind | Sonnet |
| T582-icash-state | `systems/outside/icash/state/` | T580-icash-catalog | every old `icashsync` fold case; `starts_empty_after_host_started` | Sonnet |
| T582-icash-handler | `systems/outside/icash/handler/` | T582-icash-state, T581-outside-copy-money, T581-outside-copy-venue | every old `icashsync` react case | Opus |
| T582-icash-request | `systems/outside/icash/request/` | T580-icash-catalog, HOST (outgoing calls, named credentials) | every old `icashwire` build case; `no_secret_in_the_request_event` | Opus |
| T582-icash-parse-menu | `systems/outside/icash/parse-menu/` | T580-icash-catalog, T569-pos-catalog | old `icashwire` parse cases of items, groups, categories, changes | Opus |
| T582-icash-parse-receipts | `systems/outside/icash/parse-receipts/` | T580-icash-catalog, T569-money-catalog | old parse cases of receipts, listings, survey | Opus |
| T583-d1-state | `systems/outside/d1/state/` | T580-d1-catalog | every old `d1sync` fold case; starts empty | Sonnet |
| T583-d1-handler | `systems/outside/d1/handler/` | T583-d1-state, T581-outside-copy-venue | every old `d1sync` react case | Opus |
| T583-d1-request | `systems/outside/d1/request/` | T580-d1-catalog, HOST | every old `d1wire` build case | Opus |
| T583-d1-parse | `systems/outside/d1/parse/` | T580-d1-catalog, T560-cal-catalog, T560-resv-catalog | every old `d1wire` parse case; `texts_whole_in_one_put` | Opus |
| T584-viva-state | `systems/outside/viva/state/` | T580-viva-catalog | every old `vivasync` fold case; starts empty | Sonnet |
| T584-viva-handler | `systems/outside/viva/handler/` | T584-viva-state, T581-outside-copy-money | every old `vivasync` react case; the failing-adapter raise with pending and retry | Opus |
| T584-viva-request | `systems/outside/viva/request/` | T580-viva-catalog, HOST | every old `vivawire` build case; `token_never_in_an_event` | Opus |
| T584-viva-parse | `systems/outside/viva/parse/` | T580-viva-catalog, T569-bank-catalog, T569-lib-iban | every old `vivawire` parse case | Opus |
| T585-sync-endpoints | `systems/outside/sync/endpoints/` | T580-sync-catalog | rows equal golden `sync` | Sonnet |
| T585-sync-view | `systems/outside/sync/view/` | the four sync states, T581-outside-copy-front, T585-sync-endpoints | every `synctool` case (50); `run_asks_front_for_the_key_fetch` | Sonnet |
| T586-icash-parity, T586-d1-parity, T586-viva-parity, T586-sync-parity | `tools/parity/cases/<name>/` | the connector's modules | transcripts equal with scripted answers; canary secrets absent from the raw file; Outside border check clean (last of them) | Opus |
| T587-full-parity | `tools/parity/cases/all/` | every phase 4 task | every case file of every family on the whole new binary; `tools/list` and `initialize` equal golden; conformance script in managed mode passes (Q1, Q2 applied) | Opus |

### 11.6 Phases 5 and 6 (T590–T599)

| Id | Module (path) | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T590-loggen | `tools/loggen/` | T550-parity-old | `writes_n_days_of_cases`; `every_write_tool_appears`; `fill_variant_reaches_every_cap`; `the_same_seed_gives_the_same_log` | Sonnet |
| T591-convert-full | `tools/convert/check/`, writes `plan/wave5/convert-report.md` | T590-loggen, every convert and dump task | full-size synthetic log converts; dumps equal; stamp check clean; report of carried times per kind; instructions for the owner's private run (counts only) | Opus |
| T592-read-sweep | `tools/parity/readsweep/` | T591-convert-full | `every_read_tool_over_every_id_and_night`; old (log) and new (converted file) transcripts equal on the full-size log | Sonnet |
| T593-lake | `tools/lake/` | RT (reader) | the tests of section 8 | Opus |
| T594-remove-prep | tag and golden files under `tools/parity/golden/`, `tools/dump/golden/` | T587, T591, T592, the owner's agreement | `parity_against_golden_passes`; `dumps_against_golden_pass` | Sonnet |
| T595-remove-old-harness | deletes `tools/parity/old/`, `tools/dump/old/` | T594 | the check of section 9 | Sonnet |
| T595-remove-root | deletes `systems/club/root/` | T595-remove-old-harness | the check of section 9 | Sonnet |
| T596-remove-tools | deletes the 14 tool modules | T595-remove-root | the check | Sonnet |
| T597-remove-outside | deletes `icash/`, `d1/`, `viva/`, `access/` | T596 | the check | Sonnet |
| T597-remove-cycle | deletes `books/monthcheck`, `staff/contracts` | T597-remove-outside | the check | Sonnet |
| T598-remove-money | deletes the Money state modules | T597-remove-cycle | the check | Sonnet |
| T598-remove-venue | deletes the Venue state modules | T598-remove-money | the check | Sonnet |
| T598-remove-base | deletes `notify/alerts`, `base/`, `systems/club` | T598-remove-venue | the check; `the_binary_serves_every_family` | Sonnet |
| T599-remove-lib | deletes the `lib/` modules with no reverse dependency | T598-remove-base | the check | Sonnet |

The removal tasks run one at a time; T590–T593 may run alongside each other.

## 12. Open questions for the lead

| # | Question | Recommendation |
|---|---|---|
| Q1 | The conformance check "four idle seconds append nothing to the event log" (`tools/mcp-conformance.sh` line 2324) cannot hold when clock events are stored (D23). Change the check, or replace the per-second tick by timers that modules set for their next due time? | Keep the per-second tick and, with the owner's agreement, change the check to "appends only clock events". Timers would change the decision logic of six watchers, which is more risk than the check is worth |
| Q2 | `clubd import` (96-byte command records into the running service, used once to seed the calendar of a new server) has no place in the new runtime. Port it or drop it with its conformance checks? | Drop it, with the owner's agreement; seeding a new server is done with the converter. Its only input kinds (`ledger.put_imported_*`, `forecast.drop`, `sales.put_night_totals`, the calendar import) are not ported; their stored facts are converted |
| Q3 | The lake writer in C with a minimal Parquet writer, or in Python with pyarrow? | C (D19): one reader of the raw file, the repository's language; DuckDB checks the files in tests |
| Q4 | If the real log holds text sequences cut short, keep the `text_missing` mark (D11) or drop the record's text? | Keep the mark; the old views show those records as incomplete and so should the new ones |
| Q5 | Notification numbers may come in another order when two systems raise in the same second. Accept it? | Accept, with a fixed delivery order across systems (Venue, Money, Outside) from runtime.md, and list it as accepted difference 3 |
| Q6 | `gate-events.md` open question 2: may a module read another subsystem's selectors? | Only system-scope selectors that fold external events (D5) |
| Q7 | Who runs the conversion and the dumps on the real log? | The owner, from a private copy on `/data`, using the tag of section 9 for the old dump; only counts and pass or fail come back |
| Q8 | May the old modules still change during the wave? | Only production fixes, each with a task that mirrors it in the new code and re-runs the family's parity (risk 10) |

## Appendix A. What this plan needs from runtime.md and host.md

| # | From | Need |
|---|---|---|
| R1 | runtime | The catalog generator: structs, descriptor rows, lock file, `validate`, dispatcher, typed emit and read accessors, and the field table host uses to build requests |
| R2 | runtime | System-scope selectors that fold only external events, readable by every subsystem of the system (D5) |
| R3 | runtime | How a delivered cross-system event appears in the receiving stream, so the converter can write deliveries; a fixed delivery order across systems (Q5); copies updated before the next clock event |
| R4 | runtime | Which state a handler and a view read (before or after the event they handle); D7 works with either |
| R5 | runtime | A `host.started` event in every system's stream at start (D13) |
| R6 | runtime | The raw-file writer and reader as a library usable by offline tools (converter, dumps, lake writer) without a host |
| R7 | runtime | A replay entry point that folds a raw file and exposes each selector's state to a projection (`tools/dump/new`) |
| R8 | runtime | Whether `time_us` must be non-decreasing in a stream; sequence numbers from 1 per system; `cause` 0 allowed for converted events |
| R9 | runtime | A step output budget large enough for one parse of an outside answer (today a parse issues one command per record, each run as its own instant by `root/app/src/netturn.c`) |
| R10 | runtime | The clock: a per-second event to each subscribing system and one after every request that wrote (D23) |
| H1 | host | Declaration rows that reproduce today's families exactly: family name, title, summary and registry index; action name and summary; tool name, title, description, schema, annotations; old tool names accepted as today (`plan/wave3/families.md` §3.5); the server instructions text |
| H2 | host | Request building that leaves every argument check but "arguments must be an object" and the per-tool unknown-argument text to the subsystem: raw values with a status per field, strings untrimmed |
| H3 | host | The access check's result as an event: verified email, whether the caller is the invoice reader, or a refusal text; the old texts of `caller.c` for a missing caller |
| H4 | host | A view receives the request that started the call together with the closing `answered` (or can read it by `cause`); reply rows; a renderer that gives the same text and `isError`; the 24,000-byte budget unchanged |
| H5 | host | Answers above 64 KB (the 61,272-byte `tools/list` plus its envelope) paged or as blobs, byte-identical for the client |
| H6 | host | The HTTPS client with named credentials covering: bearer (d1), basic (viva classic API), the icash HMAC signature over nonce, warehouse and key, the viva OAuth token fetched and refreshed outside events, any icash login session kept outside events; answers above 64 KB as blobs readable through a window |
| H7 | host | Outgoing calls: one call in flight per connector, deadlines (default 10 s, at most 15 s), the outcomes of `club_net_outcome_t`, `Retry-After` |
| H8 | host | The binary's command line, start-up refusals, exit codes and output lines as `clubd` has them (the conformance script checks them), minus `import` if Q2 is answered as recommended |
| H9 | host | A simulation entry for `tools/parity/new`: simulated clock, simulated socket input, scripted HTTPS answers, run to quiescence |
| H10 | host | The key-fetch status as external events (started, ended, outcome, time) for `outside/sync`, and a `sync.requested` input for the fetch |

## Appendix B. Known defects carried over unchanged

Listed so that nobody fixes them inside the port. No defect visible to clients was found in the code read for this
plan; `inventory.md` may list more. A gap once noted for `list_income` ("1 nights") is already fixed in the tree
(`moneytool_put_count` picks the singular).

| # | Where | Defect |
|---|---|---|
| 1 | eight text-holding modules | A record can be stored with its text incomplete (pool full, a refused part) and is then shown as incomplete; kept by D11 |
| 2 | `people/peopletool`, `add_person` | A name and email above 68 bytes together are stored as an add with the email's local part and then a rename; only the stored facts show it. The new code stores one add (D8); clients see no difference |
