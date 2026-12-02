# Wave 5 design: the port (phases 3 to 6)

*2026-12-02 · revision 4 · status: design, for review · covers phases 3 to 6 of [plan/wave5.md](../wave5.md) · binds:
[rulings.md](rulings.md) (sections D, F to S), [runtime.md](runtime.md) version 4 sections 12 and 13,
[host.md](host.md) as merged on 2026-12-02 (sections 7, 10, 11), [arguments.md](arguments.md), [inventory.md](inventory.md)*

This file says how the 17 subsystems of `systems/club` move onto the target runtime, in what order, how each move
is proven, how the stored data is converted, how the lake is fed and how the old code is removed. It designs no part
of the runtime or of the host. Appendix A lists each runtime facility used, with its section of `runtime.md`, and
each requirement on `host.md`. Every count is taken from `inventory.md` (base commit `aa74b42`) or `arguments.md`
unless the row names another source.

Revision 2 applied the rulings up to K. Revision 3 aligned the file with rulings M to P: time follows the call's
chain (N1) and the host's names are used. Revision 4 applies rulings Q to S and `review-consistency-2.md`: the
inbox and step budgets of the four systems (S1), the key fetch as host code (S2), unique module names (S3), exact
task dependencies (S5), and Front as `host.md` now composes it. The last section lists where each item is handled.

## 0. What is being moved

| Fact | Value | Source |
|---|---|---|
| Directories under `systems/club` | 17: 15 domain subsystems plus `base` and `root` | `ls systems/club` |
| Modules | 52 directories. Kinds (a module can have two): event 24, tool 15, connector 4, wire 4, other 9 (3 of them test-only `joint` modules) | inventory §0, §1 |
| Code lines | 70,386 in 685 files; test lines 114,181. By kind: tool 30,625 (43.5%), event 25,378, wire 6,720, other 4,719, event+connector 2,944 | inventory §1 |
| By target system | Money 36,574 · Venue 17,394 · Outside 8,713 · Front 6,551 · Base (hub, kit) 1,154 | inventory §1 |
| Modules above 2,000 code lines | 11: `booktool` 5,601, `closetool` 4,413, `pos/catalog` 2,981, `labourtool` 2,767, `invtool` 2,682, `ledgertool` 2,607, `icashwire` 2,380, `invoices` 2,274, `root/app` 2,264, `d1wire` 2,183, `contracts` 2,138 | inventory §1 |
| Event types | 240 rows in 24 tables: 119 stored (`DURABLE`, `club.called` included), 121 not stored (`EPHEMERAL`) | inventory §0, §2 |
| Text-part kinds | 20 kinds in 8 event modules use `textparts_part_t` | inventory §14 |
| State | 31 slices in 23 modules | inventory §0 |
| Reads | 31 reactors declare 91 slice reads, 51 of them of another module's slice | inventory §0 |
| Calls across a border | 69 call sites in 28 module pairs; 941 call sites inside one system | inventory §0, §14 |
| Tools | 15 families, 99 actions (58 write, 41 read only) in 15 tool modules | inventory §7 |
| Arguments | 380 arguments, 62 distinct formats, 698 error texts; a plain field table expresses 4 of 99 actions | arguments.md §3.3, §4.2, §5 |
| Old tool test cases | 1,141 `static void t_…` in the 15 tool modules' tests | `grep -c '^static void t_'` |
| Tests | 510 `c_test` and 27 `c_fuzz` targets in `systems/club` | inventory §12 |
| Conformance script | every action is called with `{}`; 185 further targeted `tcall` lines; the 28 actions of `books`, `monthend` and `labour` have no targeted call | `tools/mcp-conformance.sh` |
| Old log record | 104 bytes: a 96-byte `ev_t` (24-byte header, 72-byte payload) and an 8-byte trailer, after a 32-byte file header | `lib/rt/dlog/README.md` |

The old log holds only `DURABLE` facts and `club.called` (person, toolset, tool, wall time), which `root` writes
before the facts of every writing call and links to them through `corr`. Requests, reads, replies, ticks, sync
state and outside answers are not stored.

## 1. Decisions

In the last column, rulings come before the semicolon and review findings after it (C from
`review-consistency.md`, M and m from `review-host.md`); "host" points into `host.md`.

| # | Point | Choice | Settles |
|---|---|---|---|
| D1 | Paths | Systems `systems/{venue,money,outside,front}/<subsystem>/<module>`; system-scope modules `systems/<S>/shared/<module>`; system declaration `systems/<S>/system`; foreign catalog `systems/<S>/foreign`; the application `apps/club/app` (declaration, routes, wiring test) and `apps/club/clubd` (binary). `systems/club` is not edited before phase 6 | G8, G9, G12; C14, C22 |
| D2 | Old and new side by side | No bridge. New systems are built behind their borders; the old binary stays untouched and is the oracle until phase 6 (section 5) | C22 |
| D3 | Catalogs first | Every catalog of a system, and its foreign catalog, is locked before any module that emits or folds its entries. All Venue, Front `notify` and Money catalogs are locked in the first round of phase 4 | the Venue–Money cycle |
| D4 | Order | Phase 3: `people` and `reservations` (Venue) with the Venue and Front composition. Phase 4: rest of Venue, Front `notify`, Money, Outside (section 3). The key fetch is host code (`signin.fetch`, host T566), built in phase 2 | K7, frame §4, S2 |
| D5 | Reads inside a system | A module reads the selectors of its own subsystem and the system-scope selectors of its system, nothing else. A state that another subsystem of the same system reads lives in a system-scope module, folded from its owner's external events; the owner's own modules read it there too, so it is folded once | F1, F2; C5 |
| D6 | Reads across systems | A copy of another system's state is a system-scope selector over that system's external events arriving on a link. Where the reader needs a computed figure, the owner publishes the figure as an external event computed by its own code. No `copies` directories | F3; C5 |
| D7 | Shape of a subsystem | A catalog directory (entries, lock, lock test and the tool declaration rows), domain modules (state and handlers), one pure `ask` module per tool group, view modules, and the generic instances of `host.md` (`declare.rows`, `call.unwrap_<n>`; `outcall.queue` where the subsystem calls out; no timer module, ruling P Q5). A tool subsystem of Front itself (`notify`) has no generic instance: its `ask` handles `mcp`'s `call.request_4`, its view emits `mcp`'s `call.reply`, its tool rows are in Front's table (host D36). At most 20 instances, generic ones counted; at most 5 subsystems per system (section 4.5) | K1, K8, F4; C20 |
| D8 | The request chain | Front's `mcpserve.serve` emits the envelope `call.request_<n>`, routed into system `n`'s foreign kind (host D36); each tool subsystem's `call.unwrap_<n>` keeps its own address and re-emits it as `call.asked`, one kind per subsystem (raw arguments in the tail); the `ask` module checks the arguments in the old order and emits the typed request, or the closing `<sub>.answered` with the argument error. The domain handler emits facts and then `<sub>.answered`. A read goes from `ask` straight to `answered`. The view renders on `answered` only and emits one `call.reply`. Every typed request and every `answered` starts with `call_request`; every chain ends in exactly one `answered`, which carries the request fields the view prints | G3, G6, K1, K5, N6; C6 |
| D9 | Multi-command tools | What a tool did with several `club_submit` calls becomes one request; the handler reproduces every partial outcome (an email set, then a rename refused) | architecture §12.2 |
| D10 | Text in events | Text-part sequences and staged lists (`shifts.defaults_staged`) become the tail of one event. Split facts that each answer one command (`pos.item_set`/`pos.item_named`, `cal.event_set`/`cal.event_named`, `wallet.beneficiary_set`/`_named`) stay separate | owner's rule on text parts |
| D11 | Time | Time follows the chain: a driver input (and `rt.started`) is stamped from the wall clock; a step started by a routed record keeps its origin's `time_us`, so a call carries its admission time in the head of every event of its chain, in every system. Payloads keep a time field only where the time is data; every "when this happened" field goes, and handlers and folds read `head->time_us` instead (section 4.10). Time within a stream is not monotonic and nothing assumes it is. A step whose time is unknown (`INT64_MIN`) sets nothing from it and decides nothing that needs it | N1 (overrides revision 2's D11) |
| D12 | Text that did not fit | A record whose text could not be stored keeps a `text_missing` mark and the view prints the old words | I (port 4) |
| D13 | Notification dedupe | A raising module keeps its own raised and pending set from its `notify.raise` emits and Front's `notify.opened` and `notify.rejected` | I (port 5) |
| D14 | Sync state | The four sync states fold `rt.started` and reset on it, so they start empty after every start, as today | R5, J5 |
| D15 | Shared helpers | Format checks used outside argument reading (`wallet_iban_ok`, `wallet_id_from_text`, `invoices_eik_valid`) are `argcode_iban_valid`, `argtext_wallet_id_valid` and `argcode_eik_valid` of `lib/view/argcode` and `argtext`; `invoices_to_euro` becomes `lib/fmt/euro` | K3; host 11.3 |
| D16 | Converter | Offline C under `tools/convert/`: a frame and one mapping module per system; it writes the imported range of `runtime.md` §10.3, deliveries in a later group, and `imported_call` entries in named subsystem catalogs (section 7) | C17 |
| D17 | State equivalence | Canonical dumps of the old slices and the new selectors, compared line for line; plus read sweeps | |
| D18 | Parity | Twin runners in simulation; exact compare of every reply (section 6) | |
| D19 | Lake | A small C printer that reads committed groups through `rawfile`, and a conversion to Parquet by DuckDB outside the server; no Parquet writer by hand (section 8) | C9, I (port 3); C18 |
| D20 | `sync` family | A fourth Outside subsystem `sync` holds its `ask` and view; statuses reach it through the system-scope selector `outside.status`, the key fetch's as `signin.fetch_status` with its times from the heads; `sync.run` asks for a key fetch with `signin.fetch_now` (host 3.7) | S2 |
| D21 | Caller to person | `host.md`'s caller conversation, unchanged (host 3.5, 11.6). The `people` handler answers `caller.ask` and emits `caller.known` and `caller.gone` on every email change; it re-sends the directory after every start, 64 at a time (section 4.3) | G5, J6, N7; C7, M2 |
| D22 | Mirror inputs | The fed subsystem owns the input kinds (`cal.put_event`, `resv.put`, `sales.put_receipt`, `pos.put_item`, `cardpay.put_sale`, `wallet.put_txn` …). Outside lists them in its foreign catalog and emits them; a route delivers them | runtime §4.6 |
| D23 | Clock | Each system declares one `clock.tick` input; the clock driver's periodic binding pushes it once a second. No timer module: a due time is compared in `clock.tick` steps. The old extra tick after every writing request is dropped; watchers and connectors react at the next second | G10, N5, P Q5 |
| D24 | Ported tests | Every old test case of a moved module is ported with its name and its expected strings | |
| D25 | Large outside answers | Parsed as a walk of bounded steps: the answer body is a blob (`to_blob`); the first step is the `outcall.answered` step, each next one a `clock.tick` step (a continuation handled in its own cascade would be a `cascade-cycle`); the parse position is state folded from a continuation event; each step emits at most 64 records of a kind (section 4.7) | G11; C16 |
| D26 | Outgoing effects | Every connector operation is classified, with its handler for an unknown outcome (section 4.7). An `outcall.request` delivered again is never sent: it comes back as `UNKNOWN` and the same handler applies. Connector arguments stay 56 bytes | J10, J11, M2; M6, M7 |
| D27 | Order | Nothing relies on an order beyond `runtime.md` §9.1: round robin over systems, and inside a system link and inbox alternate. A copy is not guaranteed to be updated before the next tick | D4, D5, M7; C15 |
| D28 | Arguments | Checked in the subsystem by `ask` modules, in today's order and with today's texts, through `lib/view/args`. A check that reads state stays where it is today: in `ask` when the old tool looked it up, in the handler when the old event module refused the command. The `ask` module builds the error text and carries it in `answered` | K1–K5; C6, M10 |
| D29 | Reply size | Each view keeps its tool's text budget (`*_TEXT_BUDGET` = 24,000 in seven tool modules) and its "more" line under the 32,768-byte cap of `lib/view/rows`, so `call.reply` never overflows | C28, J15 |
| D30 | Task ids | Ranges of ruling H3; one module per task; related tasks share a number told apart by a letter (`T603a`); each lettered task is one module, one worktree, one branch | H3, H4, N2 |
| D31 | Removal tasks | Each removal task deletes one dependency layer, so the tree builds after every merge (section 9) | N3 |
| D32 | Phase 3 | 30 tasks (section 11.1), all needed again in phase 4. Ruling N4 accepted 33; Front's `http` catalog (P Q4), its `access` catalog (S2: every host module of Front is in `mcp`) and Front's foreign catalog fall away; Venue's foreign catalog stays, because it lists `call.request_1` and `endpoints.verdict` (host D36) | N4, P Q4, S2 |
| D33 | Ranges | Each bounded field's range is set from what the old code accepts and may only widen. A value a fold or handler uses as an index, a size or a count is bounds-checked in code, and every module's fuzz target feeds stored payloads to its folds and handlers. Where old data lies outside a range, the range is widened before conversion; data is never changed | M3, O |
| D34 | Entry names | This file writes entries with the old event family as prefix (`cal.*`, `resv.*`, `sales.*` …) so that each can be found in the old code. In the catalogs an own entry is `<subsystem>.<word>` (`runtime.md` 6.3): where the family is the subsystem's only old event module the family is replaced by the subsystem (`cal.event_set` → `calendar.event_set`, `resv.put` → `reservations.put`, `requests.opened` → `feedback.opened`; `pos.*`, `people.*`, `notify.*`, `invoices.*` unchanged); otherwise the family becomes the first word (`sales.night_figures` → `money.sales_night_figures`, `shifts.row_set` → `staff.shifts_row_set`, `cardpay.sale_set` → `bank.cardpay_sale_set`, `fiscal.device_set` → `books.fiscal_device_set`). Library entries keep their library's name | runtime 6.3 |
| D35 | One `answered` per view | A subsystem with one view has `<sub>.answered`; one with several has one kind per view (`staff.answered_shifts`, `staff.answered_report`, `staff.answered_records`), each handled by its view alone. The static step bound then counts one `call.reply` per answer path, not one per view | runtime 7.2 |
| D36 | Module names | A module name is unique within a system, across its subsystems and its system scope. Money's subsystem `money` has modules `sales` and `ledger` (`money.sales`, `money.ledger`), so the Money shared modules are `money.sales_shared` and `money.ledger_shared`. No other system has a subsystem named like itself, so no other shared module can clash; a generic module has one instance per subsystem that lists it, by `runtime.md` 6.1, and no shared module bears a library's name | S3 |
| D37 | Budgets | Inboxes as `host.md` 7.3 (4 inputs each); step budgets Front 1 MiB and Outside 2 MiB as there, Venue raised to 4 MiB and Money to 8 MiB because the routed envelope's static bound passes 2 MiB (section 4.8) | S1, Q6 |

## 2. The dependency map

### 2.1 Reads inside one system, now system-scope selectors

The old `reads` arrays and selector calls inside a target system (inventory §6a, §6b) become reads of these
system-scope modules (`systems/<S>/shared/<module>`, name `<system>.<word>`). At most 8 per system
(`runtime.md` §12.1); none counts as a subsystem.

| System | Shared module | Folds (external entries of) | Replaces the old reads of | Read by |
|---|---|---|---|---|
| Venue | `venue.calendar` | calendar | `cal_event`, `cal_events_between`, `cal_event_series`, `cal_series`, `cal_series_name`, `cal_event_night` | calendar, reservations, staff |
| Venue | `venue.people` | people | `people_by_email`, `people_exists`, `people_active`, `people_name`, `people_count` | people, reservations, staff, feedback |
| Venue | `venue.money` | Money's `sales.night_figures`, `fiscal.device_set` (copy, D6) | `sales_night*`, `sales_register`, `sales_row`, `sales_split`, `fiscal_active`, `fiscal_device` | staff |
| Money | `money.sales_shared` | money (sales facts) | `sales_night`, `sales_night_final`, `sales_nights_between`, `sales_taken_up_to`, `sales_frozen_up_to`, `sales_night_receipts`, `sales_month_register` | money, bank, books |
| Money | `money.ledger_shared` | money (ledger facts) | `ledger_entry`, `ledger_counts_between` | money, invoices, bank, books |
| Money | `money.bank` | bank (`payreq`, `cardpay` facts) | `payreq_lookup`, `payreq_status`, `payreq_get`, `cardpay_*` | bank, invoices, books |
| Money | `money.invoices` | invoices | `invoices_exists`, `invoices_gross_cents`, `invoices_of_request`, `invoices_record`, `invoices_state` and the seven checklist selectors | invoices, bank, books |
| Money | `money.venue` | Venue's calendar, people and shifts facts (copy) | `cal_event*`, `people_by_email`, `people_exists`, `people_name`, `shifts_events_between`, `shifts_view` | money, bank, invoices, books |
| Outside | `outside.venue` | Venue's calendar and reservation facts (copy) | `cal_events_between`, `cal_series_list`, `resv_counts`, `resv_next_change`, `resv_record_ids`, `resv_outbound`, `resv_valid` | icash, d1, viva |
| Outside | `outside.money` | Money's pos change and group facts, `sales.receipt_set`, `sales.taken_up_to`, `cardpay.*`, `wallet.*` marks (copy) | `pos_next_waiting`, `pos_change_*`, `pos_category_*`, `pos_group_is_local`, `sales_open_receipts`, `sales_receipt`, `sales_status_of`, `cardpay_newest_utc`, `wallet_primary` … | icash, viva |
| Outside | `outside.status` | each connector's status facts; Front's `signin.fetch_status` (copy; one record when a fetch starts and one when it ends, its time taken from the head, host D32; Outside's `sync` catalog lists the `signin` library) | each adapter's `status()` | sync |
| Front | `front.people` | Venue's people facts (copy) | `people_name` in `alerttool` | notify |

Inside one subsystem nothing changes in form: `shifts` and `contracts` are both in `staff`; `sales`, `forecast` and
`ledger` in `money`; `bankbook`, `recon`, `fiscal`, `monthend` and `monthcheck` in `books`. The pure helpers
`invoices_to_euro`, `invoices_eik_valid`, `wallet_iban_ok` and `wallet_id_from_text` become library functions (D15).

### 2.2 Across a system border

28 module pairs (inventory §14). Each row says how it is resolved: a copy (D6), a route into an owned input kind
(D22), or a published figure.

| # | Reader | Owner | What it reads or sends | Resolution |
|---|---|---|---|---|
| 1 | Venue `contracts` (watch, coverage) | Money `sales` | night figures, registers, split, final flag | Money's `sales` publishes `sales.night_figures` (new, computed by its own code when a night changes); route to Venue; `venue.money` |
| 2 | Venue `labourtool` | Money `fiscal` | `fiscal_active`, `fiscal_device` | `fiscal.device_set` external; route to Venue; `venue.money` |
| 3 | Venue `labourtool` | Money `sales` | the slice through `contracts_coverage` | as row 1 |
| 4 | Venue `contracts` (watch) | Front `notify` | raise | `notify.raise` in Venue's foreign catalog, routed to Front; `notify.opened`/`rejected` routed back; D13 |
| 5 | Money `moneytool` | Venue `calendar` | events of a night | `cal.*` facts routed to Money; `money.venue` |
| 6 | Money `monthcheck` | Venue `shifts` | `shifts_events_between`, `shifts_view` | `shifts.row_set`, `row_dropped`, `event_frozen` routed to Money; `money.venue` |
| 7 | Money `closetool` | Venue `calendar`, `shifts`, `people` | through `monthcheck_check`; names | rows 5, 6, 8 |
| 8 | Money `booktool` | Venue `people` | by email, exists, name | `people.added`, `named`, `email_set`, `removed` routed to Money; `money.venue` |
| 9 | Money `banktool` | Venue `people` | names | row 8 |
| 10 | Money `invtool` | Venue `people` | names | row 8 |
| 11 | Money `ledgertool` | Venue `people` | names | row 8 |
| 12 | Money `payreq` (watch) | Front `notify` | raise | as row 4 |
| 13 | Money `invoices` (tick) | Front `notify` | raise | as row 4 |
| 14 | Money `monthcheck` (watch) | Front `notify` | raise | as row 4 |
| 15 | Outside `d1sync` | Venue `calendar` | nights and series to pull | `cal.*` routed to Outside; `outside.venue` |
| 16 | Outside `d1sync`, `d1wire` build | Venue `reservations` | waiting changes, ids, counts, `resv_valid` | `resv.requested`, `applied`, `failed`, `change_forgotten`, `set`, `removed` routed to Outside; `outside.venue` (with `resv_valid` as its read function) |
| 17 | Outside `d1wire` parse | Venue `calendar`, `reservations` | issues `CAL_PUT_*`, `CAL_DROP_*`, `RESV_PUT*`, `RESV_DROP`, `RESV_APPLY`, `RESV_FAIL` | Venue-owned input kinds, listed in Outside's foreign catalog, routed to Venue (D22); texts in the tail of `resv.put` |
| 18 | Outside `icashsync`, `vivasync` | Venue `calendar` | events between | row 15 |
| 19 | Outside `icashsync`, `icashwire` build | Money `pos` | waiting changes, categories, groups | `pos.change_*`, `pos.category_*`, `pos.group_*` routed to Outside; `outside.money` |
| 20 | Outside `icashsync`, `icashwire` | Money `sales` | open receipts, receipt, taken-up-to | `sales.receipt_set`, `sales.taken_up_to` routed to Outside; `outside.money` |
| 21 | Outside `icashwire` parse | Money `pos`, `sales` | issues `POS_PUT_*`, `POS_PULL_COMPLETE`, `POS_CHANGE_*`, `POS_CATEGORY_*`, `SALES_PUT_*` | Money-owned input kinds via Outside's foreign catalog (D22) |
| 22 | Outside `vivasync` | Money `cardpay`, `wallet` | newest times, primary wallet | `cardpay.sale_set`, `taken_up_to`, `wallet.txn_set`, `balance_set` routed to Outside; `outside.money` |
| 23 | Outside `vivawire` parse | Money `bank` | issues `CARDPAY_PUT_*`, `WALLET_PUT_*`; `wallet_iban_ok`, `wallet_id_from_text` | Money-owned input kinds (D22); `argcode_iban_valid`, `argtext_wallet_id_valid` (D15) |
| 24 | Outside `vivasync` | Front `notify` | raise "adapter failing" | as row 4 |
| 25 | Front `root/app` caller | Venue `people` | by email, count, email check; `PEOPLE_ADD` | `host.md`'s `caller.*` conversation (D21) |
| 26 | Front `alerttool` | Venue `people` | names | people facts routed to Front; `front.people` |
| 27 | Front `root/synctool` | Outside, Front `access` (now host `signin.fetch`) | each adapter's status | the view moves to `outside/sync`; Front's `signin.fetch_status` routed to Outside; `outside.status` |
| 28 | Front `root/app` (sync now) | Outside, Front `access` (now host `signin.fetch`) | `CLUB_SYNC_NOW` | `sync.run` in Outside; `signin.fetch_now` routed to Front's `mcp` (host 3.7) |

### 2.3 Routes per pair of systems

Host routes (host 7.1, D36) and the port's own. System numbers: Venue 1, Money 2, Outside 3, Front 4.

| From → to | Entries |
|---|---|
| Front → Venue, Money, Outside | `call.request_<n>` of that system and `endpoints.verdict`, each into the target's foreign kind (G3, host D36); Front → Venue also `caller.ask` into `people`'s kind; Front → each raising system `notify.opened`, `notify.rejected`; Front → Outside `signin.fetch_status` |
| Venue → Front | `call.reply`; `declare.row`; `caller.known`, `caller.gone`, `caller.refused`; people facts; `notify.raise` |
| Venue → Money | `cal.*`, people and shifts facts listed in rows 5, 6, 8 |
| Venue → Outside | `cal.*` and `resv.*` facts of rows 15, 16 |
| Money → Front | `call.reply`; `declare.row`; `notify.raise` |
| Money → Venue | `sales.night_figures`, `fiscal.device_set` |
| Money → Outside | facts of rows 19, 20, 22 |
| Outside → Venue, Money | the owned input kinds of rows 17, 21, 23 |
| Outside → Front | `call.reply`; `declare.row`; `notify.raise`; `signin.fetch_now` |

`call.reply`, `declare.row` and the `caller.*` answers are many-to-one routes into `mcp`'s kinds (`runtime.md`
6.4). Front's own `notify` gets no route: its `ask` handles `mcp`'s `call.request_4` (host D36). The route table
lives in `apps/club/app` and grows with each system (section 4.8); it stays under the 256 routes of `runtime.md`
12.1.

## 3. The order of the port

| Step | Phase | What | Needs before it starts |
|---|---|---|---|
| 1 | 3 | `people` and `reservations`; the calendar catalog and `venue.calendar` (no calendar module); the Venue and Front composition with `apps/club`; the twin runners; the converter frame and its Venue mapping (calendar, people, reservations); the dumps; the measurement | the runtime and host tasks each phase 3 task names (section 11.1), not the whole phase 2 exit |
| 2 | 4 | Catalog round: every Venue, Front `notify` and Money catalog, and the foreign catalogs they need | step 1 measured, the lead's go |
| 3 | 4 | Venue: calendar, staff, feedback, `venue.money` | step 2 |
| 4 | 4 | Front: `notify`, `front.people` | step 2 |
| 5 | 4 | Money: money, pos, bank, invoices, books | steps 3 and 4 |
| 6 | 4 | Outside: icash, d1, viva, sync, the full parity | steps 3 and 5; host's HTTPS client, outgoing calls, secrets, blobs |
| 7 | 5 | Full-size conversion, read sweeps, lake | step 6 |
| 8 | 6 | Removal | phase 5 exit, the owner's agreement |

| Port of | Must exist first |
|---|---|
| any subsystem | its catalog locked; every external entry it folds or emits locked in its owner's catalog (stand-ins in tests are scripted events of those entries) |
| a module that reads a shared selector | that shared module |
| a raiser (`labourwatch`, `payreq`, invoices `watch`, `monthcheck`, viva `sync`) | `notify.raise`, `notify.opened`, `notify.rejected` locked; `notify` ported before its family's end-to-end parity |
| `staff` | `sales.night_figures` and `fiscal.device_set` locked (step 2) |
| Outside | the input kinds it emits and the facts it copies, ported in Venue and Money |

A step ends when every task in it is merged, its families pass the twin runner, its mappings pass on the synthetic
logs, and the border check reports no dependency across the system's border other than external events.

## 4. The recipe for one subsystem

### 4.1 What a subsystem is made of

| Part | Path | Content |
|---|---|---|
| catalog | `systems/<S>/<sub>/catalog/` | entries (fixed part at most 256 bytes, at most one tail), lock file with its range lines (D33), lock test, and the tool declaration rows: each tool's name, title, description, input schema and annotations, byte for byte as today (K4). The rows are the `initial` content of the subsystem's `declare.rows` instance (constant selector `declare.table`, host 11.5). Lists the libraries `clock`, `call` (`call.asked`, `call.reply`), `declare` (`declare.row`) and those it uses; `call.request_<n>` and `endpoints.verdict` are in the system's foreign catalog (host 7.1, D36). Front's `notify` catalog has no tool rows: they are in Front's table |
| domain module | `systems/<S>/<sub>/<module>/` | state of one old event module (or a part of it) and its handlers: typed requests, inputs, `clock.tick`, `rt.started`. Emits facts, rejections and `answered`; takes "when" from `head->time_us` (section 4.10); bounds-checks every value it uses as an index, a size or a count (D33) |
| `ask` | `systems/<S>/<sub>/ask/` (or `ask_<group>`) | handles `call.asked` for its tool rows: reads the raw arguments with `lib/view/args` and the format readers (host 11.3) in the old order, runs the state checks the old tool ran before submitting, emits the typed request or `answered` (bad arguments, refused, or read) |
| view | `systems/<S>/<sub>/view/` (or `view_<group>`) | handles its own `answered` kind (D35): builds the reply text from `answered`, its own subsystem's state and shared selectors, emits one `call.reply` through `rows_prepare` and `rows_fill` (host 11.4) |
| generic | instances in `systems/<S>/system` | `declare.rows` and `call.unwrap_<n>` (n the system's number) in every tool subsystem of Venue, Money and Outside; `outcall.queue` in subsystems that call out (host 7.1); none in Front's `notify` (D7) |
| shared | `systems/<S>/shared/<module>/` | fold-only module, external entries only (D5, D6) |

The chain of one writing call, `people.update`:

```
Front step   mcpserve.serve ─▶ call.request_1 (call_request: ticket, starts, address, args_bytes; args tail) ──route──▶
Venue step   call.request_1 (foreign kind) ─▶ call.unwrap_1 of each tool subsystem; people's keeps it ─▶ call.asked ─▶ people/ask ─▶ people.update | people.answered(bad args)
             people.update ─▶ people/people ─▶ email_set, named, rejected … ─▶ people.answered(outcome, fields)
             people.answered ─▶ people/view ─▶ call.reply ──route──▶ Front (mcpserve.reply)
```

Every record of the chain carries the Front step's `time_us`, the admission time (D11). A handler sees every state
as of the event before the one it handles, and the cascade is breadth first
(`runtime.md` decision 1). `answered` is always emitted last by the handler that decides the outcome, so when the view
handles it every fact of the call is folded.

### 4.2 Task template

| Field | Content |
|---|---|
| Id | `T6NN` plus a letter, from the ranges of section 11 |
| Paths | exactly one module directory; a module task may also hold the one catalog directory it needs (H4) |
| Depends on | tasks by id |
| Reads | the old module(s) it replaces, their README and tests; this file; `arguments.md` for an `ask`; the catalog |
| Tests | one test per public behaviour, named after it; the ported old cases keep their names; tests run on the `evtest` bench and may link modules of the same subsystem, never of another (G7) |
| Modes | every test in release and under the sanitizers |
| Limits | frame §2: functions 20 lines, 4 parameters, nesting 3, complexity 10; files 500 lines; module 2,000 code lines; static memory; glue in the fixed shape of `runtime.md` §5.2 |
| Bounds and time | every value a fold or handler uses as an index, a size or a count is checked in code, and the fuzz target feeds stored payloads to folds and handlers (D33); "when" is `head->time_us`, never assumed to increase (section 4.10) |
| Model | Opus for a parser (every `ask`, every connector `parse`), an access decision or a file format (H5); Sonnet otherwise |
| Done | all tests pass in both modes; the lead re-runs them, the tree and `tools/wave5-check.sh`; the code line count goes into the task report |

### 4.3 Worked example: `people` (phase 3)

**Old code.** `people/people` (555 code lines: 9 types, one fold, one reactor), `people/peopletool` (541: 4 actions),
`root/app/src/caller.c` (the caller lookup and the add at first sign-in).

**New parts.** Lines are estimates by the rule of section 4.6.

| Part | Path | Content | Lines |
|---|---|---|---|
| catalog | `systems/venue/people/catalog/` | entries below; tool rows of the 4 tools | 400 |
| `venue.people` | `systems/venue/shared/people/` | the old `people_slice_t` fold (128 records) and `people_by_email` (ASCII case-insensitive, no trim), `people_exists`, `people_active`, `people_name`, `people_email`, `people_count` | 210 |
| `people` | `systems/venue/people/people/` | handlers of `people.add`, `update`, `remove`, `caller.ask`, `rt.started`, `people.seed_next` | 490 |
| `ask` | `systems/venue/people/ask/` | the 4 actions | 200 |
| `view` | `systems/venue/people/view/` | every reply and refusal text of `peopletool_text.c` | 270 |
| generic | `declare.rows`, `call.unwrap_1` | | host |

5 instances in the subsystem.

**Catalog** `venue.people` (scope 2; the subsystem catalog, named `<system>.<subsystem>`, not the shared module of
the same name, runtime 6.3):

| Entry | Fixed part | Tail | Border |
|---|---|---|---|
| `people.add` | `call_request` (host 11.1), name and email lengths | name, email (trimmed by `ask`) | internal |
| `people.update` | `call_request`, person, given flags for name and email, lengths | name, email | internal |
| `people.remove` | `call_request`, person | none | internal |
| `people.added` | person | name, email | external |
| `people.named` | person | name | external |
| `people.email_set` | person | email (empty clears) | external |
| `people.removed` | person | none | external |
| `people.rejected` | person, holder, request kind (add, update, remove, caller), reason (the old codes 1 to 7) | none | external |
| `people.answered` | `call_request`, outcome (read, changed, unchanged, refused, bad arguments), reason, person, holder, given flags | the argument error text, or the request's email for an `EMAIL_TAKEN` refusal (G6) | internal |
| `people.seed_next` | next person index | none | internal |
| `people.imported_call` | person, toolset, tool | none | internal (converter only, section 7) |
| listed libraries | `clock`, `call` (`call.asked`, `call.reply`), `declare` (`declare.row`), `caller` (`caller.ask`, `caller.known`, `caller.gone`, `caller.refused`); `call.request_1` and `endpoints.verdict` are in `systems/venue/foreign` | | host 3.3 to 3.5, 7.1, D36 |

**`ask` rules**, in the old order (arguments.md, people): the unknown-key check over the whole object first, with
the constant text per action (`unknown argument; the arguments are name and email`, …); then `name` (string,
trimmed, 1 to 64 bytes, `people_name_ok`), `email` (string, trimmed, at most 64 bytes, empty means none, else
`people_email_ok`), `person` (`json_get_u64`, 1 to 4294967295), `include_removed` (boolean); for update, `give name,
email or both` after all three. A failure emits `people.answered` (bad arguments) with the exact text. A read emits
`people.answered` (read, `include_removed`).

**Handler rules**, from `people_react.c`, `people_react_add.c` and `peopletool_tools.c`:

- `add`: an active person holds the email (ASCII case-insensitive) → `rejected` `EMAIL_TAKEN` with the holder; 128
  people → `FULL`; else `added` (id = count + 1; an empty name means the email's local part, as
  `people_react_add.c` line 53). One request carries name and email even above 68 bytes together (D9; Appendix B,
  2).
- `update`: email first, as `set_email`: no person → `NO_PERSON`; removed → `REMOVED`; taken → `EMAIL_TAKEN`; same →
  nothing. A refusal stops. Then the name, as `rename`. A refused rename after a changed email is refused and the
  `email_set` stays (`submit_update`).
- `remove`: no person → `NO_PERSON`; removed → unchanged; else `removed`.
- `caller.ask` (D21, J6): an active person holds the email → `caller.known` with the holder and the ticket; email
  not `people_email_ok` → `caller.refused` reason 1 (bad email); 128 people → reason 2 (full); any other refusal of
  the add → reason 3 (not added); else `added` with the name the ask carries, `caller.known` with the ticket's
  `conn`. Every `caller.refused` carries the email. A refusal also emits `people.rejected` (request kind caller), as the old
  sign-in add did through `PEOPLE_ADD`, so the fold's `n_rejected` matches.
- Every `added` with an email, every `email_set` and every `removed` also emits `caller.known` (`conn` 0) or
  `caller.gone`.
- `rt.started`: `caller.known` (`conn` 0) for the first 64 active people with an email and `people.seed_next` with
  the next index; `seed_next` continues by 64. 128 people take two steps. The directory is re-sent after every
  start (N7), also when Front is new next to an existing `people` state (M2 point 3).
- Every request ends with `people.answered`.

**View.** On `answered` it prints exactly the texts of `peopletool_text.c`: `Added.`, `Updated.`, `No change.`,
`Removed.`, `Already removed.` with the person line from `venue.people`; the five refusals (`Refused: the email
<email> already belongs to person <holder>.` with `<email>` the trimmed argument carried in `answered`); the
argument error text as carried; the list with its head line. `the list of people is not available` and `the change
could not be recorded` cannot occur (accepted differences 1 and 2).

**Tests.**

- `people`: `adds_a_person_with_an_email`, `an_empty_email_means_none`, `the_new_id_follows_the_highest_given`,
  `refuses_a_taken_email_whatever_the_case`, `a_removed_persons_email_is_free_again`, `refuses_the_129th_person`,
  `update_sets_email_then_name`, `a_refused_email_stops_the_rename`, `a_refused_rename_keeps_the_new_email`,
  `a_removed_person_cannot_be_changed`, `remove_twice_is_unchanged`, `caller_ask_for_a_known_email_answers_the_holder`,
  `caller_ask_compares_like_people_by_email`, `caller_named_as_the_ask_says`, `full_list_refuses_the_caller`,
  `every_email_change_emits_known_or_gone`, `start_seeds_the_directory_in_steps_of_64`,
  `every_request_ends_with_answered`, and every case of the old `people_react_*_test.c`.
- `venue.people`: one test per folded entry, `out_of_range_ids_are_counted_not_applied`, `by_email_finds_only_active_people`,
  `fill_to_128`, fuzz of the fold input.
- `ask`: every argument case of the 7 old `peopletool` test files with its text; `unknown_key_text_is_constant_per_action`;
  fuzz of the raw arguments.
- `view`: every reply case of those files with its text; `list_head_counts_active_and_removed`.

### 4.4 `reservations` (phase 3): what it needs

Old code: `reservations/resv` (1,788) and `resvtool` (1,444). The case for phase 3 because its 6 actions have
cross-field rules, state lookups, a check order a field table cannot give and texts that hold the value
(arguments.md §5.4 rows `reservations.*`).

| Need | How it is met in phase 3 |
|---|---|
| calendar state (`cal_event`, `cal_events_between`) | `venue.calendar` folds calendar's external facts. No calendar module runs in phase 3; the calendar catalog is locked in phase 3 (T601a). Parity cases start from a seed: an old log with calendar facts, replayed by the old runner and converted for the new one (the imported range, `runtime.md` §10.3), so both sides hold the same events |
| people names | `venue.people`, real (phase 3 ports `people`) |
| ticks | Venue's `clock.tick` (D23) drives `resv`'s timeouts of outbound changes (`RESV_TICK_FAILS`) |
| time | `resv.request`'s `at_utc` goes (section 4.10): `created_utc`, `updated_utc` and `cancelled_utc` are set from the request's `head->time_us`, the call's admission time, as `resv_effect.c` set them from `at_utc`; the ended-event check (`end_utc <= at_utc`) and the refusal of a request without a time (`at_utc <= 0`) read the head time, and an unknown time refuses as `at_utc <= 0` did |
| inputs from the website (`resv.put`, `put_cancelled`, `drop`, `apply`, `fail`) | owned by the reservations catalog (D22). In phase 3 only the `evtest` bench delivers them; end to end with the d1 connector in phase 4 (T677b re-runs the reservations cases) |
| facts read by Outside | `resv.requested`, `applied`, `failed`, `change_forgotten`, `set`, `removed` are external and locked in phase 3 |
| text parts | `resv.put_text` and `resv.request_text` become tails of `resv.put` and `resv.request`; `resv.text_set` stays as one event with the whole text when a text changes alone (D10) |
| state checks in `ask` | event lookup before the other fields in `book`, `date: <date> has <n> events; give event_id`, reservation existence for `get`, `update`, `cancel`, `reinstate`, the offset bound from the count of matching reservations in `list` |
| refusals in the handler | `TABLE_TAKEN` (echoes the table), the late party-size and arrival ranges (disagreement 12, kept) |

| Part | Path | Lines |
|---|---|---|
| catalog | `systems/venue/reservations/catalog/` | 700 |
| `resv` | `systems/venue/reservations/resv/`: state, website inputs, tick, outbound changes | 1,000 |
| `change` | `systems/venue/reservations/change/`: book, update, cancel, reinstate | 800 |
| `ask` | `systems/venue/reservations/ask/`: 6 actions | 560 |
| `view` | `systems/venue/reservations/view/`: list, get, history, answers | 880 |
| generic | `declare.rows`, `call.unwrap_1` | host |

6 instances. The phase 3 measurement is taken on `people` and `reservations` together and separately (section 4.9).

### 4.5 Every subsystem

Instances per subsystem, generic ones counted (F4). Lines by the rule of section 4.6. "Ask difficulty" summarises
arguments.md §5 for the subsystem's actions (§5.1–5.3 easy, otherwise the codes of §5.4).

**Venue** (5 subsystems; shared `venue.calendar` 360, `venue.people` 210, `venue.money` 350)

| Subsystem | Instances (lines) | Count | Catalog | Ask difficulty |
|---|---|---|---|---|
| calendar (1) | `cal` 520, `ask` 330, `view` 510, `declare.rows`, `call.unwrap_<n>` | 5 | 600 | series easy; upcoming S; find X+O, F1, S, the 62-night limit |
| people (2) | section 4.3 | 5 | 400 | list, remove easy; add F17, F18; update X |
| reservations (3) | section 4.4 | 6 | 700 | all six U; book and update O; list O, T |
| staff (4) | `shifts` 1,000, `assign` 1,030, `contracts` 1,300, `labourwatch` 940, `ask_shifts` 800, `ask_labour` 700, `view_shifts` 1,110, `view_report` 1,000, `view_records` 920, `declare.rows`, `call.unwrap_<n>` | 11 | 850 | shifts: list C, X, O; assign, unassign, add, remove X+O, S, M, D; set_defaults N; labour: set_contract X, O, D, S; report, coverage C, X |
| feedback (5) | `requests` 810, `ask` 560, `view` 770, `declare.rows`, `call.unwrap_<n>` | 5 | 650 | all U; W on texts; M+F36 ids; set_status X+O |

**Money** (5 subsystems; shared `money.sales_shared` 310, `money.ledger_shared` 460, `money.bank` 460, `money.invoices` 660,
`money.venue` 700)

| Subsystem | Instances (lines) | Count | Catalog | Ask difficulty |
|---|---|---|---|---|
| money (1) | `sales` 610, `forecast` 370, `ledger` 1,210, `ask_money` 380, `ask_cash` 900, `view_money` 850, `view_cash_books` 860, `view_cash_write` 780, `declare.rows`, `call.unwrap_<n>` | 10 | 850 | money.get X+O; list T; set_forecast X sum; cash.add O, X modes, D, C last; count N, X |
| pos (2) | `items` 1,600, `changes` 1,500, `ask` 600, `view_products` 520, `view_categories` 480, `declare.rows`, `call.unwrap_<n>` | 7 | 950 | list_categories easy; add_category F; products M, X, O, S |
| bank (3) | `cardpay` 570, `wallet` 950, `payreq` 530, `ask` 650, `view_card` 680, `view_requests` 640, `declare.rows`, `call.unwrap_<n>` | 8 | 700 | request_payment X+O, F22, N, S, T; card_income C, X |
| invoices (4) | `invoices` 1,100, `watch` 450, `ask` 900, `view_list` 820, `view_files` 760, `declare.rows`, `call.unwrap_<n>` | 7 | 550 | submit_reading N, X, W; get X after formats; link_payment X |
| books (5) | `bankbook` 1,280, `recon` 1,210, `fiscal` 1,100, `monthend` 800, `monthcheck` 1,170, `rules` 950, `planner` 1,250, `ask_lines` 950, `ask_match` 700, `ask_close` 1,100, `view_lines` 850, `view_match` 670, `view_status` 1,000, `view_pnl` 700, `view_devices` 760, `view_export` 780, `declare.rows`, `call.unwrap_<n>` | 18 | 1,100 | submit_lines N, W; match N, X; set_account, submit_statement X modes, O; monthend set_device, submit_fiscal_report N, X; confirm X |

`books` was 19 modules plus 2 or 3 generic instances in revision 1 (C20). It is re-split to 18: each old event
module keeps its state and handlers in one module (none passes 2,000 lines), the suggestion engine of `booktool`
(`_candidate.c`, `_plan.c`, `_rules.c`, `_rules_docs.c`) is the module `rules`, which answers `books.suggest` and
plans `books.apply_suggestions`; `planner` carries apply, match, unmatch and void (`_apply.c`, `_match.c`,
`_check.c`, `_commit.c`, `_unmatch.c`, `_void.c`). A suggestion and its application therefore run the same code
without a library. No module needs a timer: watches and connectors compare due times in `clock.tick` steps (D23).

**Outside** (4 subsystems; shared `outside.venue` 600, `outside.money` 700, `outside.status` 250)

| Subsystem | Instances (lines) | Count | Catalog |
|---|---|---|---|
| icash (1) | `sync` 1,120, `request` 900, `parse_menu` 880, `parse_receipts` 880, `outcall.queue` | 5 | 250 |
| d1 (2) | `sync` 940, `request` 1,100, `parse` 1,570, `outcall.queue` | 4 | 200 |
| viva (3) | `sync` 790, `request` 500, `parse` 1,560, `outcall.queue` | 4 | 150 |
| sync (4) | `ask` 120, `view` 240, `declare.rows`, `call.unwrap_<n>` | 4 | 300 |

**Front** (2 subsystems; shared `front.people` 200). Every host module of Front is in `mcp` (host D9, 7.1), the
key fetch included (ruling S2), so ruling P's `access` subsystem holds nothing and is not declared.

| Subsystem | Instances | Count | Catalog |
|---|---|---|---|
| mcp (1) | `http.route`, `mcpserve.serve`, `mcpserve.reply`, `caller.directory`, `endpoints.table`, `declare.rows` with the Front table, `signin.check`, `signin.fetch`, `outcall.queue` (all host) | 9 | 80 (lists the ten libraries of host 7.1 and `call.request_1` to `call.request_4`), plus the Front table `systems/front/mcp/families` 600 |
| notify (2) | `alerts` 700, `ask` 180, `view` 700 (no generic instance, host D36) | 3 | 260 |

The Front table holds the 15 family rows, the 99 action rows in registry order (Front's `notify` rows included,
host D7), the old tool names (`refuse_old_name`), the server row (name, version, instructions) and the `/mcp`
endpoint row (`/mcp`, `POST`, MCP; host D33, 5.5), from `root/app/src/registry.c` byte for byte (G4).
`mcpserve.serve`'s open slots 0 to 3 are bound to `mcp`'s `call.request_1` to `call.request_4`; slot 3 reaches
`notify`'s `ask` without a route.

### 4.6 Line estimates

Rules, applied per module and summed:

| Part | Rule | Total |
|---|---|---|
| domain modules (event, connector, wire) | old code lines − its `ev_type_t` table (to the catalog) − half its header lines (payload structs, to the catalog) − one third of the lines of its files that use `textparts` − the fold moved to a shared module (owners of shared state) − request signing (to host templates) + 150 to 250 lines of glue per module (`runtime.md` 5.2: thunks, rows, emit functions, accessors, descriptor) + 150 per parse walk; without `keysync` and `keywire`, now host code (S2) | 33,280 |
| `ask` and views (with `rules` and `planner`, which come from `booktool`) | old tool code lines − submit, serve and call files (1,221) − tool tables (1,412, to catalogs) − 4% for helper copies moved to `lib/view/args` + 60 per new module | 29,380 |
| shared modules | folds moved out of owners 2,460 + new copies of other systems 2,800 | 5,260 |
| catalogs | 25 lines per entry (struct, rows, lock test) + the tool rows moved; foreign catalogs; no Front `access` catalog | 9,670 |
| composition | 4 system declarations 1,100, `apps/club/app` 450, `apps/club/clubd` 250 | 1,800 |
| **ported application** | | **about 79,400** |

Against today's 70,386: about 13% more (79,390; revision 3 had 80,080). Gains: submit plumbing, the registry, duplicated helpers and `root/app`,
`clubd`, `route`, `hub`, `kit` (replaced by host libraries, which are not counted here). Costs: catalogs (9,670) and glue
(about 8,500), copies of other systems' state (2,800, today a direct call). The estimate is not a promise: phase 3
measures `people` and `reservations` and the lead compares before phase 4 (K8).

### 4.7 Connectors

**Operations, classified (J10, M6).** Verified in the code named in the last column. An unknown outcome is
`UNKNOWN` (in flight at a crash, or an `outcall.request` delivered again after a restart) or `LOST` (no answer by
the deadline) from `outcall.queue`. No operation is "neither".

| Connector | Operation (today's `op`) | Class | Handler of an unknown outcome | Verified in |
|---|---|---|---|---|
| icash | login (build table entry 0) | read only (session) | retry under the pacing rules | `icashwire_build.c` |
| icash | `ITEMS`, `COMPLETED`, `DELETED`, `OPEN`, `RECEIPT`, `GROUPS` | read only | retry with the doubling delay; `RECEIPT` counts a head attempt as today | `icashsync_ended.c` `fail` |
| icash | `ADD` (`add-sale-item`) | can be asked (the item list), does not deduplicate | set `pull_before_push`: list items before any further push; the listing links the item if it landed. Today this path runs for `TIMEOUT`, `UNREACHABLE`, `BAD_ANSWER`, `TOO_LARGE`; `UNKNOWN` and `LOST` join it | `icashsync_ended.c` `add_outcome_unknown` |
| icash | `UPDATE` (`update-sale-item` of a POS id) | deduplicates by key (sets the values of one id; a repeat converges) | retry with the doubling delay | `icashwire_build.c` line 45 |
| icash | `GROUP_ADD` (`add-sale-item-group`, no id) | can be asked (the group list), does not deduplicate | set `groups_before_push` | `icashsync_ended.c` |
| icash | `GROUP_UPDATE` (`add-sale-item-group` with an existing group id) | deduplicates by key | retry | `icashwire_groups_build.c` `update_ok` |
| d1 | `RESV_CHANGED`, `RESV_ALL`, `RESV_MISSING`, `EVENTS`, `SERIES`, `CHECK` | read only | retry with the delay | `d1wire_sql.c` (all `SELECT`) |
| d1 | `PUSH` | deduplicates by key (`INSERT` keyed by the reservation id; `UNIQUE constraint failed: reservations.id` is `UNSURE`; updates guarded by `WHERE id = ? AND status = …`) and can be asked (`CHECK`) | as today's `D1_DONE_UNSURE`: the change goes to the `CHECK` phase before anything else | `d1wire_sql.c`, `d1wire_error.c`, `d1sync_verdict.c` |
| viva | token call, `SALES`, `WALLETS`, `BENEFICIARIES`, `ACCOUNT_TXNS` | read only | retry | `vivawire.h` |
| every connector | any `outcall.request` delivered again (`again` set) | not performed | the HTTPS driver never sends it and pushes `outcall.answered` `AGAIN`, which `outcall.queue` reports as `UNKNOWN`; the operation's row above applies | `runtime.md` 9.3, 12.1; host 7.2 |

The key fetch (`FETCH`, read only) is host code now, `signin.fetch` (host 4.13, ruling S2), with today's pacing.

`Retry-After` stays capped at 3,600 s in every sync module (`ICASH_`, `D1_`, `VIVA_RETRY_AFTER_MAX_S`);
`outcall.queue` caps it too (host 11.8). This is the one behaviour change of the connectors:
today a call in flight at a crash is forgotten and sent again by the next tick; now it is handled as above
(decisions.md, J10, M2).

**Arguments (J11, M7).** Every codec argument stays 56 bytes (`d1_arg_change_t` with `notes_hash` at offset 40,
`icash_arg_t`, `viva_arg_t`), carried in `outcall.want` and `outcall.go` (host 3.8, 11.8). The
pull's reference time stays in `icash_arg_t` and `viva_arg_t` as `now_utc`: it is data that sets the window
(section 4.10).

**Bounded parse (G11, C16).** Pages are larger than 64 records of a kind (`ICASH_PAGE_ROWS` 100,
`VIVA_TXN_PAGE_ROWS` 500, `D1_SERIES_PAGE` 200, `D1_MISSING_PAGE` 128) and answers up to 1 MiB
(`APP_NET_BODY_BYTES`). So:

- A read operation that returns a page sets `to_blob` (host 11.8, 11.9). Small answers (writes, `CHECK`, the key
  fetch) stay inline.
- On `outcall.answered {in_blob 1, blob_hash}`, which follows `io.blob_stored`, the parse module reads the blob
  through `ev_view_blob` (installed by `evhost_set_blobs`, `runtime.md` 3.10), parses whole records from the
  start, emits at most 64 records of each kind and `<sub>.parse_next {go_seq, blob hash, offset, rows, phase}`,
  which its own state folds (the parse position, G11). No module handles `parse_next`: handling it in the same
  cascade would be a `cascade-cycle` (`runtime.md` 7.1, finding 22). The walk goes on in the next `clock.tick`
  steps, one slice of at most 64 records of each kind per tick, and ends with `outcall.result` and the counts.
  A page of 500 card transactions takes 8 steps, so 7 more seconds than today's one-pass parse (accepted
  difference 5); a page of 100 items, 2.
- Mirror input kinds have small tails (the largest is `resv.put`: name 128, phone 32, email 128, notes 1,024 and
  cancel reason 128 bytes, `resv.h`), so a slice of 64 records stays far below the step budget (section 4.8).
- A record never spans two steps: `offset` is always the start of an array element. Same blob, same records, same
  order as today's one-pass parse; tests compare the emitted inputs with the old parse output of the same answer.

**Secrets.** No secret or derived credential is in any event (J2, J12): icash signs with the HMAC template, its
login session and viva's OAuth token are captured by the HTTPS driver, d1's per-booking manage token is computed by
a template segment (`lib/fmt/cred`, host 4.11).

### 4.8 Composition

| Part | Path | Content | Grows |
|---|---|---|---|
| system declaration | `systems/<S>/system/` | state objects of every instance and shared module; initial content (`declare.table` = the tool rows); binds (Front: `mcpserve.serve`'s open slots 0 to 3 to `mcp`'s `call.request_1` to `call.request_4`); inputs and outlets as host 7.1 (`clock.tick` everywhere; Front's `http.*`, `signin.issuer`; `outcall.answered`, `io.blob_stored` in, `outcall.request`, `io.blob_*` out where a subsystem calls out, Front's `mcp` included); `inbox_inputs`, `inbox_bytes`, `step_bytes` as below | once per port step of the system |
| foreign catalog | `systems/<S>/foreign/` | other systems' external entries the system stores, with lock and lock test; in Venue, Money and Outside also `call.request_<n>` and `endpoints.verdict` (host D36) | same |
| application | `apps/club/app/` | the four systems, the routes of section 2.3 and host 7.1, plan table sizes, `club_wiring_test` (sizes, strict build and bound, a route removed fails) | after each system's step |
| system numbers | `apps/club/app/` | Venue 1, Money 2, Outside 3, Front 4: Venue's envelope is `call.request_1`, received by `call.unwrap_1` | fixed |
| binary | `apps/club/clubd/` | `main`: `root_main` (host 4.12, 7.2) with the club application; command line, refusals, exit codes and lines as `clubd` minus `import` | phase 3 |
| scopes | `tools/evscopes.toml` | the system's lines for the border check (C13), edited by the system declaration task | with the declaration |

Two tasks never edit `tools/evscopes.toml` or `apps/club/app` at once; section 11 orders them.

**Inboxes and budgets (rulings Q6, S1).** Inboxes are `host.md` 7.3's. Step budgets are host 7.3's for Front and
Outside; Venue's and Money's are raised, as host 7.3 lets this file do, because the static bound of a routed
envelope passes 2 MiB:

| System | `inbox_inputs` | `inbox_bytes` | `step_bytes` | Largest start kind and its bound |
|---|---|---|---|---|
| Front | 4 | 131,072 | 1,048,576 (host 7.3) | `clock.tick`: host 7.3's 855,376 plus `notify`'s cascade under a resumed `call.request_4` (two answer paths, so two `call.reply`, about 135,000); room 193,120 |
| Venue | 4 | 4,096 | 4,194,304 (host 7.3: 2,097,152) | routed `call.request_1`: at least 16 + 34 × 65,552 = 2,228,784 (the envelope, 5 `call.asked`, and 28 `call.reply`: 6 `ask` modules and 22 writing actions, D35), plus typed requests, `answered` records and facts; room 1,965,440 for those |
| Money | 4 | 4,096 | 8,388,608 (host 7.3: 2,097,152) | routed `call.request_2`: at least 16 + 48 × 65,552 = 3,146,512 (the envelope, 5 `call.asked`, 42 `call.reply`: 8 `ask` modules and 34 writing actions), plus requests, `answered` and facts (`books` emits up to 64 records of a kind); room 5,242,016 |
| Outside | 4 | 196,608 | 2,097,152 (host 7.3) | `clock.tick`: 4 parse slices (at most 64 records of each mirror kind, each record below 1,800 bytes), 3 sync modules and `outcall.queue`s, 8 `declare.row` of `sync`; about 1.1 MB by this estimate. Routed `call.request_3`: 16 + 4 × 65,552 = 262,224 plus `sync`'s small facts |

65,552 is `rec` of an entry with a full tail (`runtime.md` 7.2: `48 + round8(fixed + tail max)`; `call.request_<n>`,
`call.asked` and `call.reply` all have it). The static bound sums every branch a handler may take, so every
answer path of a system adds one `call.reply`, whichever action runs. The figures with "at least" are counted from
inventory §7 (99 actions, 58 writing); the rest depends on tail caps the catalog tasks fix, so each system
declaration task (T605b, T605e, T616b, T634b, T650b, T676b) reports its system's exact bound from `evplan` and, if
the bound plus 80 passes the budget, doubles the budget (at most 16 MiB, `EV_MAX_STEP_BYTES`) and recomputes the
marks below. Venue's and Money's ticks (5 `declare.rows` sending 8 rows each, 1,318,400, plus watches) and
`rt.started` steps stay well below their budgets.

The marks, by `runtime.md` 3.10 and 8.7 as host 7.3 computes them (block 4,096, slack 8,192, `group_bytes` the
largest `step_bytes`):

| Value | Club |
|---|---|
| `F = (16 + 32,768 + 40 + 8,192) + Σ (step_bytes + 40 + 8,192)` | 41,016 + 1,056,808 + 4,202,536 + 8,396,840 + 2,105,384 = 15,802,584 |
| `S = F + group_bytes + 40 + 8,192` | 15,802,584 + 8,396,840 = 24,199,424 |
| `D = Σ inbox_inputs × step_bytes` | 4 × (1,048,576 + 4,194,304 + 8,388,608 + 2,097,152) = 62,914,560 |
| `P = S + reserve_bytes`, `reserve_bytes = D` | 87,113,984 (83.1 MiB) |

So the club takes new inputs while about 83 MiB are free beyond its file, not host 7.3's 37 MiB; host 7.3, D34 and
1.2 take these figures when this file is ruled on (section 12).

### 4.9 Phase 3 measurement

Written to `plan/wave5/phase3-measure.md` by T609a, for `people`, `reservations` and both together:

- code lines: old (`people` 555 + `peopletool` 541 + `caller.c`; `resv` 1,788 + `resvtool` 1,444) against the new
  modules, catalogs and shared modules, glue counted separately;
- events per second and nanoseconds per event: replay of 1,000,000 stored events against `hub_replay` of the same
  facts; 100,000 calls end to end in simulation (`update_person`, `book_reservation`) against `app_serve`;
- stored bytes per request, per kind of request (J9): raw file bytes per call against the old log's;
- release build, one pinned core, best of 5.

### 4.10 Time

Ruling N1, as `runtime.md` decision 10 and §12.2 R8 state it: a driver input's step (`clock.tick`,
`http.received`, `outcall.answered`, `io.blob_stored`) and `rt.started` read the wall clock; a step started by a
routed record carries its origin's stamp; every record of a step carries the step's stamp. A call is admitted in
Front's `mcpserve.serve` step, so its `call.request_<n>`, `call.asked`, typed request, facts, `answered` and
`call.reply` all carry the admission time, in every system. The envelope holds no time (host 11.1, ruling P Q7).

**Payload time fields** (inventory §4: 120 fields in 67 payload pairs):

| Group | Fields | What happens |
|---|---|---|
| kit kinds the host replaces | 6: `club_tick` `now_utc`, `mono_ms`; `club_net_done` `retry_after_s`, `now_utc`; `club_called` `now_utc`; `club_net_wanted` `deadline_ms` | the kinds go: `clock.tick` (its head time; the tick has no time field, host 3.2), `outcall.result`, the head of the call's chain, `outcall.queue`'s deadline |
| removed: "when this happened" | 34: keysync `wanted.now_utc`, `started_utc`, `ended_utc` (now host `signin.fetch`, which keeps them out too, host D32); payreq `requested_utc`, `marked_utc`, `cancelled_utc`; bankbook void `decided_utc`; monthend mark, close, reopen `decided_utc`; recon member, dissolve `decided_utc`; d1 `started.now_utc`, `ended.now_utc`; requests open, edit, status, comment `at`; icash `ended.now_utc`; invoices `seen_utc` and reading, mark, payment `decided_utc`; forecast `made_utc`; ledger `recorded_utc`, `voided_utc`, `counted_utc`; notify `done_utc`, `opened.raised_utc`, `raise.raised_utc`; resv request `at_utc`; contracts approval `decided_utc`; shifts commit `since_utc`; viva `ended.now_utc` | the field leaves the payload; the fold or handler that read it reads `head->time_us` / 1,000,000 (for example `requests` sets `changed_utc` from the head, `d1` its `since_utc`); the converter puts the old value into the head (section 7.2) |
| kept: days, nights, months | 41: every `night`, `*_day`, `month_day` and `day` | data: the night or day a record is about |
| kept: durations | 10: 5 `retry_after_s` (a server's answer), `arrival_min` 2, `reference_months`, `daily_minutes`, `break_minutes`, `minutes` | data |
| kept: event and shift times | 6: calendar `start_utc`, `end_utc`; frozen `start_utc`, `end_utc`; planned rows `start_utc`, `end_utc` | data: when the event or shift is |
| kept: outside records' times | 10: card sale `ins_utc`, wallet txn `created_utc`, receipt `complete_utc`, icash and viva `newest_utc`, invoice file `modified_utc`, `resv_outside.updated_utc`, website `cancelled_utc`, reservation `created_utc`, `updated_utc` | data from outside; where a call sets `created_utc`, `updated_utc` or `cancelled_utc` (`resv_effect.c` copies `at_utc`), the handler copies the head time |
| kept: taken-up-to marks | 2: `cardpay` and `sales` `up_to_utc` | data: a point in the outside system's history |
| kept: pull windows | 10: icash `arg.from_utc`, `mark_utc`, `now_utc`; viva `arg.from_utc`, `to_utc`, `mark_utc`, `pass_to_utc`, `now_utc`; viva `done.from_utc`, `to_utc` | data: the window asked for; `arg.now_utc` is the pull's reference time inside the 56-byte argument (D26), set from the tick step that plans the pull |
| kept: balance time | 1: wallet `changed_utc` | data: the time of the balance reading, the pull's reference time |

So 34 fields go and 80 stay as data; the 6 kit fields go with their kinds.

**Nothing assumes time increases.** Checked in the old code (`grep` of every comparison and difference of a
time with "now" under `systems/club`, tests excluded):

- Due times and spacing (`icashsync_pick.c`, `vivasync_pick.c`, `d1sync_next.c`, `keysync_pace.c` (now host code), the
  `GIVE_UP` checks of `icashsync_react.c` and `vivasync_react.c`) are signed comparisons `now >= t + C` or
  `now < t`; `ICASH_CLOCK_BACK_S`, `VIVA_CLOCK_BACK_S` and `keysync_pace`'s `now_utc < since_utc` already treat a
  clock that went back. They stay as they are. The `t` they compare is set only in a step started by a driver
  input of the owner's own system (`clock.tick`, `outcall.answered`), and the comparison runs only in `clock.tick`
  steps (host D18). A routed step (a `sync.run` call; `signin.fetch_now` in Front) only sets a "wanted" flag.
- `d1sync_next.c`'s `now - since_utc < D1_STALE_S` is signed: a negative difference waits, as today.
- The watches (`labourwatch`, `payreq`, invoices `watch`, `monthcheck`) compare due times with the tick's time
  only.
- Folds that keep a time (`requests` `changed_utc`, ledger and notify times) store the head time of the record as
  the old code stored the payload field; lists sorted by such a time sort by value, as today.
- The lake partitions each row by its own `time_us` (section 8); the converter carries times forward without
  ordering them (section 7.2).

Each of these modules has a test `a_step_older_than_the_last_is_handled` that feeds a tick or a routed record with
a time below the state's latest time. A step with unknown time (`INT64_MIN`) sets no time and decides nothing that
needs one (D11).

## 5. Old and new side by side

**A. A bridge** (the old hub inside the new host, translating events both ways) is rejected: the hub's slice memory
is written in place and read directly by tool modules, so the bridge would be impure; twelve old modules read
`CLUB_SLICE_PEOPLE`, so a ported `people` would need a second fold of the same state; two log formats; the old code
would no longer be an untouched oracle; and nothing needs an early deployment (frame §1, §5).

**B. Behind the border, old untouched (chosen).** New systems grow in `systems/{venue,money,outside,front}` and
`apps/club`. A system whose peers are not ported runs with no link to them. Tests stand in for missing peers with
scripted events of the owners' locked entries. The old binary is not edited (G9) and is both production and the
parity oracle until phase 6.

| Cost | Plan |
|---|---|
| no end-to-end run of the whole binary until Outside is ported | each system end to end with stand-ins; T678a runs everything; the conformance script runs against `apps/club/clubd` then |
| stand-ins can drift from the owner | catalogs locked first (D3); when the owner lands, the reader's parity cases are re-run against it |
| code exists twice | old code frozen; a production fix to an old module needs a mirror task and a re-run of that family's parity |
| the converter meets real data late | each system's mapping is written during its step and checked on synthetic logs at once |

## 6. Parity proof

### 6.1 Twin runners

- `tools/parity/case/`: the case and transcript formats. A step at a simulated time is an MCP call (caller email,
  family, action, raw arguments), a clock tick, a scripted outside answer (service, operation, status, body file),
  a crash and restart, or a capture from the last reply with `$NAME` substitution. A transcript line is the step,
  `isError` and the exact text; plus `tools/list` and `initialize`.
- `tools/parity/old/`: runs a case on the old app through `app.h` with `simclock`, `simfs` and a scripted
  `app_https_t`. Edits no old code. Keeps the old log it wrote (the synthetic logs of section 7.4). A case may start
  from a seed log.
- `tools/parity/new/`: runs the same case on `apps/club/app` in `lib/sim/hostsim` (host 8, H11), with
  `hostsim_quiesce`. Callers sign in from phase 3 on: `signin.fetch` (host T566) fetches the keys of `hostsim`'s
  key fixture (T561) from the scripted HTTPS answer, and the case's callers carry fixture tokens. A seed log is
  converted by `tools/convert` and the new side opens the converted file.
- Between steps both run to quiescence: every queued input, every routed record and every driver request is
  handled before the next step. The comparison therefore relies on no order between systems (D27).

### 6.2 Where the cases come from

| Source | Covers |
|---|---|
| conformance script | its club sections translated by hand into case files per family, with captures: the `{}` call of every action and the 185 targeted calls |
| old tool tests | ported into the `ask` and view tests with names and expected strings (D24); a string-coverage script fails if an expected string of an old tool test is missing from the new tests; all 1,141 cases |
| sweeps (`tools/parity/sweep/`) | per tool from the golden `tools/list`: `{}`; each required argument missing; each wrong JSON type; an unknown key; integer and length bounds ± 1; empty and blank strings; an invalid escape; from empty, typical and full seeds |
| scripted outside answers | from the old `joint` tests' fixtures (invented data); crash-in-flight cases for every class of section 4.7, including a request delivered again after the restart, which is never sent |
| read sweeps on converted state (phase 5) | every read tool over every id and night of a full-size synthetic log, old app on the old log, new binary on the converted file |

### 6.3 The 698 error texts

Counted against `arguments.md` §4.2 (its last column: test files of the module that hold the text's fixed parts)
and against `tools/mcp-conformance.sh` (the text's longest fixed part, at least 8 bytes, found in the script):

| Covered by | Texts | How the port proves them |
|---|---|---|
| existing tests | 656 (48 of them also in the conformance script) | the old cases are ported with their expected strings into the `ask` and view tests; string coverage proves none is dropped |
| the conformance script only | 3: #114 (`money.set_forecast` date), #483 (`people.update` removed person), #591 (`feedback.comment` text type) | the translated conformance cases of the family |
| needing new cases | 39 | one new test each, in the `ask` or view (or handler) test of the owning subsystem, written by that module's task |

The 39, by family (`arguments.md` row numbers): people 498, 504, 515, 518 · reservations 20, 480, 481, 496, 527 ·
feedback 2 · shifts 45, 338, 389, 408, 570, 636 · labour 528 · money 115, 184, 653 · cash 252 · pos 430, 434, 522,
625 · bank 113, 131, 182 · books 60, 241, 264, 475, 596, 635 · monthend 258, 377, 499, 508, 509. Nine are in
phase 3 (people and reservations). A text the new runtime cannot reach (#338 "could not be recorded", the
"could not be computed" refusals when their state is consistent) gets a module test that feeds the state directly
and a line in `parity.md` saying it is unreachable end to end.

"Held by a test file" proves the text's shape is tested in that module, not that every action that uses the helper
is: the sweeps cover the per-action instances.

### 6.4 Comparison and accepted differences

Reply text and `isError` byte for byte per step; `tools/list` per tool (name, title, description, annotations and
every schema string byte for byte, order of tools, structure after sorting keys); `initialize` instructions byte
for byte. Golden files are written once by the old runner.

An accepted difference is a line in `plan/wave5/parity.md` (created by T608b) with case, old and new text, reason,
and the lead's initials and date. Expected:

| # | Difference | Why |
|---|---|---|
| 1 | `the change could not be recorded` and every "not recorded" outcome | the host stores before any reply; a failed write stops it |
| 2 | `the list of … is not available` and the other "slice not available" texts | a view always has its declared state |
| 3 | notification numbers when two systems raise in the same second | numbering follows the order Front takes routed records, which `runtime.md` §9.1 does not fix between systems (I port 5, D5) |
| 4 | a watcher or connector reacts at the next second instead of right after a write | no tick after a write (D23); no text changes |
| 5 | a pull of a large page ends up to 7 seconds later (one slice of 64 records per tick) | the bounded parse goes on in `clock.tick` steps (4.7); sync status texts change only in their timing |

The client-visible differences of the host (60 KiB bodies, 256-byte ids, the outcome-unknown answer after 100 s,
four requests at once) are `host.md`'s, section 1.1.

## 7. Data conversion

### 7.1 The converter

`tools/convert/` is an offline C program: `convert <old log> <raw event file>`.

- **Frame** (`tools/convert/frame/`): reads the old log with a vendored reader (header, CRC-32C per record, torn
  tail cut, corruption stops); groups records by `corr`; hands each record to its system's mapping; assigns `seq`
  from 1 per system; writes through `rawfile_open`, `rawfile_put_event`, `rawfile_seal`, `rawfile_put_body`,
  `rawfile_commit` (`runtime.md` 12.2 R6) to a temporary name. It creates the file with `import`, so the begun
  IMPORT mark is part of the write that creates it (ruling Q3); then the converted groups, then a group with the
  ended IMPORT mark; then it renames. A converter that dies leaves no file or one a host refuses. A host refuses a file with a begun
  mark and no ended mark (`EVHOST_LINKS`, decision 43), so a half-finished conversion is never served. The frame
  copies no raw file bytes into any event (§12.2 R6, ruling O).
- **Checks.** Every record it writes passes `evcat_layout` and `evcat_values`. A value outside its range stops the
  conversion with the kind, field and value. The fix is a catalog change that widens that range line in the lock
  (it may only widen, decision 23), made and merged before the conversion runs again; the data is never changed
  (ruling O, D33).
- **Mapping modules**, one per system with converted facts, pure: `tools/convert/venue/`, `tools/convert/money/`
  (money, pos, bank), `tools/convert/books/` (invoices, books), `tools/convert/front/` (notify). Each holds the
  vendored old payload structs of its kinds (`old/`) with their `_Static_assert`s; Outside has no stored facts.
- **Groups.** One old `corr` group becomes one group of EVENT records. Its deliveries (RECEIVED records, by the
  routes of `apps/club/app`) are written in the next group (C17, §12.2 R3), so every delivery is in a later group
  than its origin. The copies then equal what a live run would have folded.
- **Imported range.** Everything the converter writes is inside the imported range: recovery folds it, replay
  folds it and re-runs nothing, links never deliver it and nothing of it is redelivered (§10.3, decision 43).

### 7.2 Rules

- **Kind.** Each old stored kind maps to the new entry of the same name unless the table says otherwise. A
  `rejected` keeps its reason; its old command id maps to the new request kind.
- **`club.called`** becomes one `<subsystem>.imported_call` (person, toolset, tool) in each system with facts in
  the group: `people.imported_call` (Venue), `money.imported_call` (Money), `notify.imported_call` (Front). The
  group's facts get its `seq` as `cause`; other facts `cause` 0 (§12.2 R8 allows both inside the range).
- **Text joins.** Parts 0 to n − 1 of one owner and field after their record become that record's tail; a sequence
  alone becomes one text-set event with the whole text; a cut sequence maps to the record with `text_missing`
  (D12). Joined with `textparts_apply`'s rules.
- **Time** (ruling N1, section 4.10). Each head's `time_us` is the old record's stamp × 1,000,000: the removed
  "when" field of its kind where it has one (34 fields); else the group's `club.called` `now_utc`; else the time of
  the previous record of the same system; else `INT64_MIN` (unknown). A delivery keeps its origin's time. Every
  kind whose fold or handler reads the head time had a removed field, so it gets its exact old value. Times are
  not sorted and need not increase (§12.2 R8). Kept time fields are copied as they are.
- **Caller directory**: not converted; `people` re-sends it after every start, the first included (D21, N7).

| Old subsystem | Old stored kinds | New events | Text joined |
|---|---|---|---|
| root/kit | `club.called` | `<subsystem>.imported_call` per system; its `now_utc` becomes the group's head time | |
| calendar | 9: `event_set`, `event_named`, `event_slugged`, `brand_set`, `event_removed`, `event_series_set`, `series_set`, `series_removed`, `rejected` | same names | |
| people | 5: `added`, `named`, `email_set`, `removed`, `rejected` | same; `rejected` of `PEOPLE_ADD` maps to `people.add`, or to request kind caller when the group has no `club.called` (sign-in adds); `RENAME` and `SET_EMAIL` to `people.update` | |
| feedback | 8 | `opened` (title, body), `edited`, `status_set`, `commented` (text), `rejected` | title, body, comment parts |
| reservations | 11 | `set` with its texts, standalone `text_set`, `requested` with request texts, others same | `text_set`, `request_text_set` |
| staff/shifts | 8 | `defaults_set` with the staged rows since the last commit of that series, others same | staged rows |
| staff/contracts | 5 | same | |
| money/sales | 5 | same; plus one `sales.night_figures` per touched night, computed by the new `sales` code after the night's last converted fact | |
| money/forecast | 3 | same | |
| money/ledger | 5 | `entry_added`, `entry_voided`, `count_recorded` with their texts; `rejected` | `text_set` |
| pos | 17 | same | |
| bank/cardpay, wallet, payreq | 3, 5, 5 | same; `payreq.added` with its reason | `reason_set` |
| invoices | 7 | `reading_set`, `corrected` with texts; others same | `text_set` |
| books/bankbook, recon, fiscal, monthend | 6, 4, 3, 5 | record events with their texts; others same | `text_set` |
| notify | 4 | `opened`, `done` with the note, `rejected`; their deliveries to the raising system by the routes | `note_set` |
| icash, d1, viva, access | none stored | none: sync states start empty (D14); the key store is host state | |

119 old stored kinds. A mapping task depends on the catalogs of its kinds.

### 7.3 Proving state equivalence

- `tools/dump/old/`: replays an old log into a hub of the old modules and prints one canonical line per record of
  each of the 27 slices fed by stored facts, through the old selector functions, and checks the 4 sync slices are
  initial.
- `tools/dump/new/`: folds a raw event file with `evreplay_run` in `fold_only` mode and reads `evreplay_selector`
  and `evreplay_state` (§12.2 R7); prints the same lines from the new states, the shared modules included (a copy is
  printed with the subset of its owner's lines it holds).
- Equal outputs mean equivalent state. Then the read sweeps cover what views compute.

### 7.4 Data

- **Synthetic logs** come from case files run by the old runner. `tools/loggen/` writes long case files (simulated
  days, every write tool, invented menus, receipts, bookings and card sales; a variant that fills every state to
  its cap). Invented data only. Logs live under `/data`; a few under 1,000 records are committed as fixtures.
- **Size.** The owner gives the lead only counts per kind of the production log; the full-size synthetic log reaches
  at least those counts (decisions.md: generated logs of full size, not production data).
- **The real log** is converted and checked by the owner privately (I port 7), from the tag of section 9.

## 8. The lake

- **`tools/lake/print/`** (C): `lakeprint <raw file> <marks file>`. Opens the file with `rawfile_open` and
  `read_only`; its visit returns committed groups only, so a torn group is never read and no `seq` it held is ever
  printed (C18, `runtime.md` 12.2 R6). For each EVENT and RECEIVED record whose (system, `seq`) is above the mark of its system it
  prints one tab-separated line: system, kind, `seq`, `cause`, `time_us`, received flag, origin system, origin
  `seq`, payload as hex. Then it prints the new marks with the last group's COMMIT (offset, `group_number`, CRC).
  At its next run it first checks that the last group it printed still ends with that COMMIT and, if not, drops
  that group's rows from the batch before it is written (a group seen before its COMMIT was synced; decision 33,
  12.2 R6). It never writes the raw file and links nothing but `lib/rt/rawfile` and `lib/io`.
- **`tools/lake/parquet/`**: a shell script and one SQL file that run a pinned DuckDB through `uv` on the printed
  lines and write `<lake>/<system>/<kind>/<yyyy-mm-dd UTC>/part-<first seq>-<last seq>.parquet` under a temporary
  name, with each row in the day of its own `time_us` (a batch may hold rows of several days in any order, and
  rows of unknown time go to the day `unknown`), rename them, and only then replace the marks file. A crash before the rename repeats the batch; after it,
  nothing is lost or repeated.
- **Rigor** is lower by the owner's decision: house style and frame limits for the C printer, no gate grading for
  the script; no server target depends on either (checked by a test that queries reverse dependencies).
- **Tests (printer):** `prints_committed_groups_only`, `a_torn_group_is_never_printed`, `marks_skip_printed_records`,
  `the_raw_file_is_never_written` (simfs write count 0), `an_empty_and_a_64_KB_payload_print`,
  `received_records_name_their_origin`, `rows_out_of_time_order_go_to_their_own_day`,
  `a_last_group_whose_commit_changed_is_dropped`. **Script:** `duckdb_reads_every_column_back`, `a_rerun_after_a_crash_gives_each_row_once`
  on a small fixture.

## 9. Removal (phase 6)

T694a tags the last commit with the old code as `wave5-old-final`, records the old runner's transcripts of every
case file and the old dumps of every synthetic log as golden files, and switches the comparisons to them. Then:

| Step | Task | Deleted | Why this order |
|---|---|---|---|
| 1 | T695a | `tools/parity/old/` | links old code |
| 2 | T695b | `tools/dump/old/` | links old code |
| 3 | T696a | `systems/club/root/` | nothing depends on it |
| 4 | T696b | the 14 tool modules under `systems/club` | only `root` used them |
| 5 | T697a | `systems/club/{icash,d1,viva,access}` | nothing depends on them |
| 6 | T697b | `books/monthcheck`, `staff/contracts` | the two old modules that read across Venue and Money |
| 7 | T698a | the old Money event modules | Venue no longer depends on them |
| 8 | T698b | the old Venue event modules, `notify/alerts`, `base`, then `systems/club` | everything old included `kit.h` |
| 9 | T699a | each `lib/` module with no reverse dependency: expected `lib/rt/{rx,rxwire,rxindex,elog,sel}`, `lib/ds/textparts`, and `lib/rt/{ev,dlog,mbox}` only if `lib/sim/trace` and `lib/sim/simhost` no longer use them | decided by a reverse-dependency query, not by this list |

`lib/fmt/mcp`, `lib/fmt/httpsrv` and `lib/fmt/claims` stay: the host uses them (C26). After each step: the tree
builds; every test passes in both modes; the conformance script passes in managed mode against `apps/club/clubd`
(with the idle check changed as decided); parity cases match golden; dumps match golden; `tools/convert` builds
(it vendors its layouts and the old log reader). After step 8 the binary serves all 15 families.

## 10. Risk register

| # | Risk | How it would show | What the plan does |
|---|---|---|---|
| 1 | Argument texts differ: 95 of 99 actions need more than a field table | sweep and case transcripts differ | `ask` modules in the old order (D28); every old case ported; 39 new cases (6.3); sweeps |
| 2 | Size: `tools/list` 61,272 bytes against a 64 KB event; answers up to 1 MiB; bodies up to 64 KiB | list cut; parse sees half a page | the host builds `tools/list` from `endpoints.rows` (H3); blobs and bounded parse (4.7); longest cases in parity |
| 3 | A secret reaches the raw file or the lake | canary found | J2, J12, J13 in the host; every Outside case scans the raw file and the lake for canaries |
| 4 | Everything is stored: ticks (4 systems × 86,400 a day), reads, replies, answers | file too large, replay too slow | measured in phase 3 and on the full-size log; numbers to the lead before phases 4 and 6 |
| 5 | Lag across systems changes outcomes that were synchronous | duplicate raise; first call refused; push a tick later | D13 pending sets; caller answers by email (D21); quiescence in parity; nothing relies on cross-system order (D27) |
| 6 | Converter errors found only on the real log | dump differences | mapping per system during phase 4 on synthetic logs; fill-to-cap log; a wrong locked entry is replaced by a new one |
| 7 | Limits: 20 instances (books 18), 16 reads per module (`monthcheck`, `view_status`), 8 shared modules per system (Money 5) | wiring check fails | counts in 4.5; a module above 16 reads is split by the reads it needs |
| 8 | A catalog locked early is wrong | a field missing | catalog round reviewed by the lead; a correction is a new entry |
| 9 | A bounded parse cannot resume inside the JSON at an element start with `jpull` | parse tasks stall | the walk records the array path; if `jpull` cannot start at an element, the parse re-reads from the array start to the offset each step (at most 1 MiB per step) |
| 10 | Old code changes during the wave | parity passes, production differs | old code frozen; mirror task and parity re-run |
| 11 | 178 tasks for the port | slow rounds | four at a time; catalogs and shared modules first; lettered ids (D30) |
| 12 | Old data outside a range | the converter stops on a value | the range is widened in its lock before converting, never the data (D33, ruling O); the fill-to-cap synthetic log finds most cases in phase 4 |
| 13 | Time is not monotonic within a stream (N1) | a watch or connector waits or fires wrongly after an old routed time or a clock step back | due times set only in own driver-input steps and compared only on ticks; signed comparisons as today; a test per module (4.10) |

## 11. Tasks

Ranges of ruling H3. One module per task; a task may also hold the one catalog directory it needs (H4). Several
tasks share a number, told apart by a letter (D30, N2). Every row names every task it needs (ruling S5): runtime
tasks from `runtime.md` version 4 section 13 (T510–T529 with T515a, T515b, T519a, T519b), host tasks from
`host.md` section 10 (T530a–T566), port tasks from this section. The ranges do not clash. The runtime tasks a kind of
task needs: a catalog or foreign catalog T511, T512 and T522 (`evdecl`, `evcat`, `evlock.py`); a module T521
(`evtest`); a system declaration and an application T516 (`evplan`, the wiring check and the bound); a file tool
T514 (`rawfile`), T519b and T520 where it opens or replays a file. The host tasks: every catalog the library
catalogs it lists; every `ask` T540a–f; every view T541; every system declaration T557 and T558 (and T560 where a
subsystem calls out). At most four tasks run at once and no two share a path; tasks that edit
`tools/evscopes.toml`, a system declaration or `apps/club/app` are chained in the dependencies so they never run at
once (review finding 9).

### 11.1 Phase 3 (T600–T609)

| Id | Path | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T600a | `tools/parity/case/` | — | `reads_every_step_kind`; `a_bad_line_is_refused_with_its_number`; `captures_and_substitutes`; `transcript_lines_are_stable`; fuzz of the reader | Opus (parser) |
| T600b | `tools/parity/old/` | T600a | `a_case_runs_on_the_old_app_with_simulated_time`; `same_case_twice_same_transcript`; `writes_golden_tools_list_and_initialize`; `scripted_answers_reach_the_adapter`; `keeps_the_old_log`; `starts_from_a_seed_log` | Opus |
| T600c | `tools/parity/new/` | T600a, T605f, T606a, T561, T566 | `a_case_runs_on_the_new_app`; `runs_to_quiescence_between_steps`; `starts_from_a_converted_seed`; `a_fixture_token_signs_a_caller_in`; `same_case_twice_same_transcript` | Opus |
| T600d | `tools/parity/sweep/` | T600b | `writes_the_missing_required_cases`; `writes_every_wrong_type`; `writes_bounds`; `same_schema_same_cases` | Sonnet |
| T601a | `systems/venue/calendar/catalog/` | T511, T512, T522; T530a, T532, T533a | `lock_matches`; layout and value checks per entry; tool rows equal golden; fuzz of the value check | Sonnet |
| T601b | `systems/venue/people/catalog/` | T511, T512, T522; T530a, T532, T533a, T534a | as T601a; `call_and_caller_libraries_listed` | Sonnet |
| T601c | `systems/venue/reservations/catalog/` | T511, T512, T522; T530a, T532, T533a | as T601a; `texts_of_a_booking_fit_one_tail` | Sonnet |
| T602a | `systems/venue/shared/calendar/` | T521; T601a | every old `cal_fold` and `cal_select` case; `night_of_an_event_as_before` | Sonnet |
| T602b | `systems/venue/shared/people/` | T521; T601b | section 4.3 `venue.people` | Sonnet |
| T603a | `systems/venue/people/people/` | T521; T602b | section 4.3 `people` | Sonnet |
| T603b | `systems/venue/people/ask/` | T521; T540a–f; T602b | section 4.3 `ask`; the texts of 6.3 it emits | Opus (parser) |
| T603c | `systems/venue/people/view/` | T521; T541; T602b | section 4.3 `view`; the texts of 6.3 it emits (people 498, 504, 515, 518) | Sonnet |
| T604a | `systems/venue/reservations/resv/` | T521; T601c, T602a | every old `resv` fold and react case for website inputs and tick; `text_missing_shows_incomplete`; `unchanged_put_emits_nothing` | Opus (state machine of outbound changes) |
| T604b | `systems/venue/reservations/change/` | T521; T604a | every old react case of book, update, cancel, reinstate; `taken_table_is_refused_with_the_table` | Sonnet |
| T604c | `systems/venue/reservations/ask/` | T521; T540a–f; T604a, T602a | every argument case of the old `resvtool` tests; the texts of 6.3 it emits; `event_lookup_runs_before_other_fields` | Opus (parser) |
| T604d | `systems/venue/reservations/view/` | T521; T541; T604a, T602b | every reply case of the old `resvtool` tests; the texts of 6.3 it emits | Sonnet |
| T605a | `systems/venue/foreign/` | T511, T512, T522; T532, T533b | lock; lists `call.request_1` and `endpoints.verdict` (host D36) | Sonnet |
| T605b | `systems/venue/system/`, Venue lines of `tools/evscopes.toml` | T516; T557, T558; T602a, T602b, T603a–c, T604a–d, T605a | each instance's `state_bytes`; `call.unwrap_1` and `declare.rows` of each subsystem with the tool rows as initial content; inputs, outlets and budgets of section 4.8; the bound reported (`evplan`) and below `step_bytes`; a one-system build passes in bench mode | Sonnet |
| T605c | `systems/front/mcp/catalog/` | T511, T512, T522; T530a, T530b, T531, T532, T533a, T533b, T534a, T534b, T534c, T534d | lock; the ten libraries of host 7.1 listed with `call.request_1` to `call.request_4` | Sonnet |
| T605d | `systems/front/mcp/families/` | T542; T600b (golden) | `rows_equal_registry_c`; `old_tool_names_as_today`; `the_mcp_endpoint_is_a_row`; `tools_list_and_initialize_equal_golden` once wired | Sonnet |
| T605e | `systems/front/system/`, Front lines of `tools/evscopes.toml` | T516; T552 to T560, T566; T605b, T605c, T605d | as T605b; `mcpserve.serve`'s slot 0 bound to `call.request_1`; `signin.issuer` an input; Front's bound below 1,048,576 | Sonnet |
| T605f | `apps/club/app/` | T516; T605b, T605e | `club_wiring_test`: sizes, strict build and bound, a removed route fails; the marks of section 4.8 for the systems present | Sonnet |
| T605g | `apps/club/clubd/` | T551, T561; T605f | the start-up refusals and exit codes of `clubd` minus `import`; `serves_people_over_mcp_in_simulation` with a fixture token | Sonnet |
| T606a | `tools/convert/frame/` | T512, T514, T519b, T520 | `cuts_a_torn_tail`; `a_corrupt_record_stops`; `seq_starts_at_one_per_system`; `called_becomes_imported_call_per_system`; `deliveries_are_in_a_later_group`; `the_file_is_created_with_the_begun_mark`; `ended_mark_last`; `a_file_cut_before_the_ended_mark_is_refused_by_a_host`; `every_record_is_value_checked`; `a_value_out_of_range_stops_with_kind_field_and_value`; `head_time_is_the_old_stamp`; `no_raw_file_bytes_in_any_event`; `the_result_replays_same`; `an_unmapped_kind_stops_with_its_id`; `a_crash_at_every_write_point_leaves_no_output` | Opus (file format) |
| T606b | `tools/convert/venue/` (calendar, people, reservations) | T606a, T601a–c, T605f | one test per old kind; `sign_in_rejects_map_to_caller`; text joins and cut sequences; `vendored_layouts_equal_old_headers` | Opus (file format) |
| T607a | `tools/dump/old/` (frame; calendar, people, reservations) | — (old code only) | `an_empty_log_dumps_initial_states`; one line per record; `sync_slices_are_initial` | Sonnet |
| T607b | `tools/dump/new/` (frame; same subsystems and the shared modules `venue.calendar`, `venue.people`) | T520; T602a, T602b, T604a, T605f | `an_empty_file_dumps_initial_states`; `old_and_new_dumps_of_the_phase3_seed_are_equal` | Sonnet |
| T608a | `tools/parity/cases/people/` | T600b–d, T603a–c, T605g | conformance people (lines 1708–1741) and identity (1546–1610) cases, callers signed in with fixture tokens; sweeps; string coverage of `peopletool` | Sonnet |
| T608b | `tools/parity/cases/reservations/`, creates `plan/wave5/parity.md` | T600b–d, T604a–d, T606b, T605g | conformance reservation cases from a converted seed; sweeps; string coverage of `resvtool` | Sonnet |
| T609a | `tools/bench/phase3/`, writes `plan/wave5/phase3-measure.md` | T608a, T608b | section 4.9 | Opus |

**Where phase 3 can start, and its order four at a time.** T600a and T607a need nothing and can start now, beside
runtime round 1. The rest waits for the runtime and host tasks in its row; the last column names the round of
`runtime.md` 13 or `host.md` 10 whose merge it waits for, besides the port rounds before it.

| Round | Tasks | Waits for |
|---|---|---|
| 1 | T600a, T607a | nothing |
| 2 | T600b | T600a |
| 3 | T600d, T601a, T601b, T601c | T600b; runtime T511, T512, T522 (runtime round 3); host T530a, T532 (host round 4), T533a, T534a (host round 5) |
| 4 | T602a, T605a, T605c, T606a | T521 (runtime round 8); T533b (host round 8); T519b, T520 (runtime round 8); every library catalog (host round 8) |
| 5 | T602b, T604a, T605d | T542 (host round 12) for T605d |
| 6 | T603a, T603c, T604b, T604d | T541 (host round 9) |
| 7 | T603b, T604c | T540a–f (host round 11) |
| 8 | T605b | T557 (host round 14), T558 (host round 15) |
| 9 | T605e | T552 to T560 (host round 16), T566 (host round 17) |
| 10 | T605f | T605b, T605e |
| 11 | T600c, T605g, T606b, T607b | T551 (host round 16), T561 (host round 17) |
| 12 | T608a, T608b | the runners and both subsystems |
| 13 | T609a | both case sets |

So 7 of phase 3's 30 tasks (rounds 1 to 3) need nothing past runtime round 3 and host round 5; from round 4 on
phase 3 follows runtime round 8 and the host rounds, and its composition tasks from T605e on follow host round 17.

### 11.2 Venue (T610–T629)

| Id | Path | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T610a | `systems/venue/staff/catalog/` | T511, T512, T522; T530a, T532, T533a; T609a (go), T640a, T640e | lock; `staged_defaults_fit_one_tail` | Sonnet |
| T610b | `systems/venue/feedback/catalog/` | T511, T512, T522; T530a, T532, T533a; T609a | lock; `a_4096_byte_body_fits` | Sonnet |
| T611a | `systems/venue/calendar/cal/` | T521; T602a | every old `cal_react*` case; `gap_drops_remove_between_ids`; `full_refuses` | Sonnet |
| T611b | `systems/venue/calendar/ask/` | T521; T540a–f; T602a | every `caltool` argument case; `presence_rules_run_before_formats` | Opus |
| T611c | `systems/venue/calendar/view/` | T521; T541; T602a | every `caltool` reply case | Sonnet |
| T612a | `systems/venue/staff/shifts/` | T521; T610a, T602a, T602b | old `shifts` fold, select and position/default cases; `defaults_set_in_one_request` | Sonnet |
| T612b | `systems/venue/staff/assign/` | T521; T612a | old row, note and freeze cases | Sonnet |
| T612c | `systems/venue/staff/ask_shifts/` | T521; T540a–f; T612a | `shifttool` argument cases; the texts of 6.3 it emits | Opus |
| T612d | `systems/venue/staff/view_shifts/` | T521; T541; T612a | `shifttool` reply cases; the texts of 6.3 it emits, 338 as a module test (unreachable) | Sonnet |
| T613a | `systems/venue/staff/contracts/` | T521; T610a, T612a | old `contracts` fold and react cases; `approve_emits_planned_rows_then_approved` | Sonnet |
| T613b | `systems/venue/staff/labourwatch/` | T521; T613a, T614a | old watch cases; `raises_at_most_one_per_tick`; `pending_raise_is_not_repeated`; `a_rejected_raise_is_retried` | Opus |
| T613c | `systems/venue/staff/ask_labour/` | T521; T540a–f; T613a | `labourtool` argument cases | Opus |
| T613d | `systems/venue/staff/view_report/` | T521; T541; T613a, T614a | report and coverage cases | Sonnet |
| T613e | `systems/venue/staff/view_records/` | T521; T541; T613a | contracts, roles, approval, export cases; text 528 | Sonnet |
| T614a | `systems/venue/shared/money/` | T521; T616a | one test per copied entry; `night_figures_replace_the_night` | Sonnet |
| T615a | `systems/venue/feedback/requests/` | T521; T610b, T602b | old `requests` cases; `title_and_body_in_one_request` | Sonnet |
| T615b | `systems/venue/feedback/ask/` | T521; T540a–f; T615a | `reqtool` argument cases | Opus |
| T615c | `systems/venue/feedback/view/` | T521; T541; T615a | `reqtool` reply cases; text 2 | Sonnet |
| T616a | `systems/venue/foreign/` (Money, Front entries) | T511, T512, T522; T605a, T640a, T640e, T630a | lock | Sonnet |
| T616b | `systems/venue/system/` and its scopes | T516; T557, T558; T611a–T616a, T605e (the `tools/evscopes.toml` chain) | as T605a | Sonnet |
| T616c | `apps/club/app/` (Venue routes) | T516; T616b | `club_wiring_test` | Sonnet |
| T617a | `tools/convert/venue/` (feedback, staff) | T610a, T610b, T606b | one test per old kind; staged defaults joined | Sonnet |
| T617b | `tools/dump/old/` (Venue) | T607a | dumps of the Venue seed | Sonnet |
| T617c | `tools/dump/new/` (Venue) | T520; T607b, T616b | `old_and_new_dumps_equal` | Sonnet |
| T618a–d | `tools/parity/cases/{calendar,shifts,labour,feedback}/` (one each) | T600b–d, T616c and the family's modules (T611a–c, T612a–d, T613a–e, T615a–c in that order) | transcripts equal; string coverage; the last one runs the Venue border check | Sonnet |

### 11.3 Front (T630–T639)

| Id | Path | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T630a | `systems/front/notify/catalog/` | T511, T512, T522; T609a | lock; `a_raise_from_each_system_validates` | Sonnet |
| T631a | `systems/front/notify/alerts/` | T521; T630a | old `alerts` cases; `same_kind_and_subject_opens_once`; `cap_2048` | Sonnet |
| T631b | `systems/front/notify/ask/` | T521; T540a–f; T631a | `alerttool` argument cases | Opus |
| T631c | `systems/front/notify/view/` | T521; T541; T631a, T632a | `alerttool` reply cases | Sonnet |
| T632a | `systems/front/shared/people/` | T521; T634a | one test per people entry | Sonnet |
| T634a | `systems/front/foreign/` (Venue's people facts) | T511, T512, T522; T601b | lock | Sonnet |
| T634b | `systems/front/system/` and its scopes | T516; T631a–c, T632a, T634a, T616b (the `tools/evscopes.toml` chain) | as T605a | Sonnet |
| T634c | `apps/club/app/` (Front routes) | T516; T634b, T616c (the `apps/club/app` chain) | `club_wiring_test` | Sonnet |
| T635a | `tools/convert/front/` | T630a, T606a | one test per old kind; `opened_is_delivered_to_the_raiser` | Sonnet |
| T635b | `tools/dump/old/` (notify) | T607a | dumps | Sonnet |
| T635c | `tools/dump/new/` (notify) | T520; T607b, T634b | dumps equal | Sonnet |
| T636a | `tools/parity/cases/notifications/` | T600b–d, T634c, T613b | transcripts equal; a labour finding raised in Venue is listed by Front | Sonnet |

### 11.4 Money (T640–T669)

| Id | Path | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T640a–e | `systems/money/{money,pos,bank,invoices,books}/catalog/` (one each) | T511, T512, T522; T530a, T532, T533a; T609a | lock; money: `night_figures_layout`; books: `fifty_lines_fit_one_request` | Sonnet (money, books: Opus) |
| T641a | `lib/fmt/euro/` | — | the old `invoices_to_euro` cases | Sonnet |
| T642a–e | `systems/money/shared/{sales_shared,ledger_shared,bank,invoices,venue}/` (one each) | T521; `sales_shared` and `ledger_shared` T640a, `bank` T640c, `invoices` T640d, `venue` T650a | old fold and select cases of the folded states; copies: one test per entry | Sonnet |
| T643a | `systems/money/money/sales/` | T521; T642a | old `sales` cases; `night_figures_follow_each_changed_night` | Opus |
| T643b | `systems/money/money/forecast/` | T521; T640a | old `forecast` cases | Sonnet |
| T643c | `systems/money/money/ledger/` | T521; T642b, T642a | old `ledger` cases; `book_till_in_one_request` | Sonnet |
| T643d | `systems/money/money/ask_money/` | T521; T540a–f; T642a, T642e | `moneytool` argument cases; the texts of 6.3 it emits | Opus |
| T643e | `systems/money/money/ask_cash/` | T521; T540a–f; T642b | `ledgertool` argument cases; the texts of 6.3 it emits | Opus |
| T643f–h | `systems/money/money/{view_money,view_cash_books,view_cash_write}/` | T521; T541; T642a, T642b, T642e, T643b | the reply cases of the old tools | Sonnet |
| T644a | `systems/money/pos/items/` | T521; T640b | old pull, item and group cases | Opus |
| T644b | `systems/money/pos/changes/` | T521; T644a | old change, category and done/refused cases | Sonnet |
| T644c | `systems/money/pos/ask/` | T521; T540a–f; T644a | `postool` argument cases | Opus |
| T644d, e | `systems/money/pos/{view_products,view_categories}/` | T521; T541; T644a | reply cases; the texts of 6.3 they emit | Sonnet |
| T645a | `systems/money/bank/cardpay/` | T521; T642c, T642a | old `cardpay` cases | Opus |
| T645b | `systems/money/bank/wallet/` | T521; T640c | old `wallet` cases | Sonnet |
| T645c | `systems/money/bank/payreq/` | T521; T642c, T642d | old `payreq` cases; pending and retry of raises | Opus |
| T645d | `systems/money/bank/ask/` | T521; T540a–f; T642c, T642d | `banktool` argument cases; the texts of 6.3 it emits | Opus |
| T645e, f | `systems/money/bank/{view_card,view_requests}/` | T521; T541; T642c, T645b | reply cases | Sonnet |
| T646a | `systems/money/invoices/invoices/` | T521; T642d, T642b, T642c | old `invoices` cases | Sonnet |
| T646b | `systems/money/invoices/watch/` | T521; T642d | old tick cases; pending and retry | Opus |
| T646c | `systems/money/invoices/ask/` | T521; T540a–f; T642d | `invtool` argument cases | Opus |
| T646d, e | `systems/money/invoices/{view_list,view_files}/` | T521; T541; T642d | reply cases | Sonnet |
| T647a–e | `systems/money/books/{bankbook,recon,fiscal,monthend,monthcheck}/` (one each) | T521; T640e, T642a–e | old cases of each module; `monthcheck`: pending and retry | Sonnet (recon, monthcheck: Opus) |
| T648a | `systems/money/books/rules/` | T521; T647a, T647b | old candidate, plan and rule cases | Opus |
| T648b | `systems/money/books/planner/` | T521; T648a | old apply, match, unmatch, void cases; `a_failed_member_stops_with_the_old_words` | Opus |
| T648c–e | `systems/money/books/{ask_lines,ask_match,ask_close}/` (one each) | T521; T540a–f; T647a–e, T648a | `booktool` and `closetool` argument cases; the texts of 6.3 they emit | Opus |
| T649a–f | `systems/money/books/{view_lines,view_match,view_status,view_pnl,view_devices,view_export}/` (one each) | T521; T541; T647a–e, T648a | reply cases; the texts of 6.3 they emit | Sonnet |
| T650a | `systems/money/foreign/` | T511, T512, T522; T532, T533b; T601a, T601b, T610a, T630a | lock | Sonnet |
| T650b | `systems/money/system/` and its scopes | T516; T557, T558; T642a–e, T643a–h, T644a–e, T645a–f, T646a–e, T647a–e, T648a–e, T649a–f, T650a, T634b (the `tools/evscopes.toml` chain) | as T605a | Sonnet |
| T650c | `apps/club/app/` (Money routes) | T516; T650b, T634c (the `apps/club/app` chain) | `club_wiring_test` | Sonnet |
| T651a | `tools/convert/money/` (money, pos, bank) | T640a–c, T606a | one test per old kind; `night_figures_after_the_last_fact` | Opus |
| T651b | `tools/convert/books/` (invoices, books) | T640d, T640e, T606a | one test per old kind; text joins | Sonnet |
| T651c | `tools/dump/old/` (Money) | T607a | dumps | Sonnet |
| T651d | `tools/dump/new/` (Money) | T520; T607b, T650b | dumps equal | Sonnet |
| T652a–g | `tools/parity/cases/{money,cash,pos,bank,invoices,books,monthend}/` (one each) | T600b–d, T636a, T650c (after every Money module task) | transcripts equal; string coverage; the last one runs the Money border check and re-runs the labour cases | Sonnet |

### 11.5 Outside (T670–T689)

| Id | Path | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T670a–d | `systems/outside/{icash,d1,viva,sync}/catalog/` (one each) | T511, T512, T522; icash, d1, viva: T530a, T530b, T534d; sync: T530a, T532, T533a, T534c; T609a | lock | Sonnet |
| T671a | `systems/outside/shared/venue/` | T521; T676a | `outbound_change_as_resv_outbound`; `ids_and_counts_as_before` | Opus |
| T671b | `systems/outside/shared/money/` | T521; T676a | `next_waiting_as_pos_next_waiting`; `open_receipts_as_before`; `newest_marks_as_before` | Opus |
| T671c | `systems/outside/shared/status/` | T521; T670a–d | one test per status entry; `starts_empty_after_rt_started` | Sonnet |
| T672a | `systems/outside/icash/sync/` | T521; T560; T670a, T671a, T671b | old `icashsync` cases; `starts_empty`; the unknown-outcome rows of 4.7, `again` included; `a_step_older_than_the_last_is_handled` | Opus |
| T672b | `systems/outside/icash/request/` | T521; T538, T560; T670a, T671b | old build cases; `no_secret_in_any_event`; `args_are_56_bytes` | Opus |
| T672c | `systems/outside/icash/parse_menu/` | T521; T560; T670a, T676a | old item and group parse cases; `a_page_of_100_items_takes_two_steps`; `same_records_as_one_pass` | Opus (parser) |
| T672d | `systems/outside/icash/parse_receipts/` | T521; T560; T670a, T676a | old operation, receipt and survey parse cases; walk tests as T672c | Opus (parser) |
| T673a–c | `systems/outside/d1/{sync,request,parse}/` (one each) | T521; T538, T560; T670b, T671a, T676a | old `d1sync` and `d1wire` cases; `unknown_push_goes_to_check`; `manage_token_by_template_only`; walk tests | Opus |
| T674a–c | `systems/outside/viva/{sync,request,parse}/` (one each) | T521; T538, T560; T670c, T671b, T676a | old `vivasync` and `vivawire` cases; `token_never_in_an_event`; walk of 500 transactions | Opus |
| T675a | `systems/outside/sync/ask/` | T521; T540a–f; T670d, T671c | `synctool` argument cases | Opus |
| T675b | `systems/outside/sync/view/` | T521; T541; T671c | `synctool` reply cases | Sonnet |
| T676a | `systems/outside/foreign/` | T511, T512, T522; T532, T533b; T601a, T601c, T640a–c, T630a | lock | Sonnet |
| T676b | `systems/outside/system/` and its scopes | T516; T557, T558, T560; T671a–c, T672a–d, T673a–c, T674a–c, T675a, T675b, T676a, T650b (the `tools/evscopes.toml` chain) | as T605a | Sonnet |
| T676c | `apps/club/app/` (Outside routes) | T516; T676b, T650c (the `apps/club/app` chain) | `club_wiring_test` | Sonnet |
| T677a–d | `tools/parity/cases/{icash,d1,viva,sync}/` (one each) | T600b–d, T676c | transcripts equal with scripted answers; crash-in-flight cases; canaries absent; d1 re-runs the reservation cases; the last runs the Outside border check | Opus |
| T678a | `tools/parity/cases/all/` | T618a–d, T636a, T652a–g, T677a–d | every case file on the whole binary; `tools/list` and `initialize` equal golden; conformance script in managed mode | Opus |

### 11.6 Phases 5 and 6 (T690–T699)

| Id | Path | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T690a | `tools/loggen/` | T600b | `writes_n_days_of_cases`; `every_write_tool_appears`; `fill_variant_reaches_every_cap`; `same_seed_same_log` | Sonnet |
| T691a | `tools/convert/check/`, writes `plan/wave5/convert-report.md` | T606a, T606b, T607a, T607b, T617a–c, T635a–c, T651a–d, T690a | the full-size log converts; every record passes the value check; dumps equal; replay of the converted file is `SAME`; head times per kind (exact, from `club.called`, carried, unknown) | Opus |
| T692a | `tools/parity/readsweep/` | T691a | every read tool over every id and night, old and new equal | Sonnet |
| T693a | `tools/lake/print/` | T514 | section 8 | Opus (file format) |
| T693b | `tools/lake/parquet/` | T693a | section 8 | Sonnet |
| T694a | golden files under `tools/parity/golden/`, `tools/dump/golden/`; the tag | T678a, T691a, T692a, the owner | `parity_against_golden_passes`; `dumps_against_golden_pass` | Sonnet |
| T695a, b; T696a, b; T697a, b; T698a, b; T699a | the deletions of section 9 | the step before | the check of section 9 | Sonnet |

Counts: phase 3 30 tasks; Venue 28; Front 12; Money 65; Outside 27; phases 5 and 6 15. In all 177. No id clashes
with `host.md` (T530a–T566) or `runtime.md` (T510–T529); every id in a "Depends on" cell is a task of one of the
three files.

## 12. Open questions for the lead

The questions of revision 2 are ruled (N1 to N7) and stand as decisions. `host.md` and `runtime.md` version 4 now
give everything revision 3 listed as missing: the `/mcp` endpoint row (host D33, 5.5, 11.5) and the blob install
call `evhost_set_blobs` (`runtime.md` 3.10). One figure is not yet theirs:

| # | Item | Exact requirement | Owner |
|---|---|---|---|
| Q1 | The club's step budgets and free-space marks. Host 7.3 gives Venue and Money 2,097,152 bytes per step and computes `D` = 29,360,128 and `P` = 38,879,488 (about 37 MiB, also in host D34 and 1.2) | Venue `step_bytes` 4,194,304 and Money 8,388,608 (section 4.8, D37); with them `F` = 15,802,584, `S` = 24,199,424, `D` = `reserve_bytes` = 62,914,560, `P` = 87,113,984 (83.1 MiB), and the operator line of host 1.2 says about 83 MiB; if T605b or T650b measure a larger bound, the doubled budget and its marks | `host.md` 7.3, D34, 1.2, once the lead accepts D37 |

## Appendix A. What this plan uses from `runtime.md` and `host.md`

### A.1 Runtime facilities used

| Facility | Used for | `runtime.md` |
|---|---|---|
| catalog form, lock, value and layout checks, nested structs, `char` text fields | every catalog; `call_request` nested in requests | §4.1, §3.3, decisions 20, 23; §12.2 R1 |
| range lines in the lock: one per bounded field; ranges only widen; a tighter range is a new entry | every catalog (D33); widening before conversion | §3.3, decision 23; §12.2 "ranges" |
| bounds in code: a value used as an index, a size or a count is checked by the fold or handler; fuzz targets feed stored payloads to folds and handlers | every module (4.2, D33) | decision 47; §12.1 "bounds" |
| handler and fold shapes; reading through accessors; tails as bytes | every module | §4.8, §5.2, §12.1 |
| read rule: state as of the event before; breadth first | `answered` last (4.1); the caller answer | decision 1, §5.4; §12.2 R4 |
| emit limits: fixed part ≤ 256, event ≤ 65,536, `most` ≤ 64 per kind per call | the directory re-send (4.3); the bounded parse (4.7) | §12.1; §12.2 R9 |
| scratch | `ask` modules (the JSON arena of `lib/view/args`), parse modules | decision 15 |
| blobs (`ev_view_blob`, installed by `evhost_set_blobs` before the open; only a hash named in the handled payload) | parse walks of large answers | decision 16; 3.10; 12.1 "blobs" |
| library catalogs, generic instances, open slots and binds, fan-in, many-to-one routes | `declare.rows`, `call.unwrap_<n>`, `outcall.queue`; `call.asked`, `call.reply`, `declare.row`, `caller.*`, `clock.tick` | §6.1–§6.4, §4.7, decision 35 |
| system-scope selectors (fold only, external kinds, ≤ 8 per system, not a subsystem) | section 2.1 | §6.5, decision 40; §12.2 R2 |
| constant selectors, initial content | `declare.table` of every tool subsystem; the Front table | §6.6, decision 41 |
| foreign catalogs | `systems/<S>/foreign`, also holding `call.request_<n>` and `endpoints.verdict` (host D36) | decision 5, 6.3, 4.6 |
| inbox capped by inputs and bytes; free-space marks `F`, `S`, `P`; drain bound `D = Σ inbox_inputs × step_bytes` | section 4.8 budgets | decision 31, 3.13, 8.7; 12.1 "inbox"; 12.2 "free space" |
| the static step bound: `rec = 48 + round8(fixed + tail max)`, the cascade sum, routed +16, `step-budget-exceeded`, `inbox-too-small`; no cycles | section 4.8 budgets; the parse walk goes on in ticks (4.7) | 7.1 findings 22 to 24; 7.2 |
| names: system module `<subsystem>.<word>`, system-scope module `<system>.<word>`, own entry `<subsystem>.<word>` | D34, D36 | 6.3; 6.7 |
| routes: one to one, one to many, many to one, into an own kind; ≤ 256 | section 2.3 | §6.4 |
| `rt.started` (payload `starts`), stamped from the wall clock | sync resets (D14), the directory re-send, `declare.rows` | decision 42; §12.2 R5; ruling O |
| `rt.step_refused` | a defect; Front answers through the refusal outlet (H14) | §9.4 |
| outlets delivered at least once; `evhost_delivery {system, again, head, payload}`; a redelivered effect is never performed and gets its unknown-outcome result | connectors: `again` → `UNKNOWN` (4.7) | decision 27, §9.3; §12.1 "outlets", "redelivered effects" |
| input order: round robin over systems; link and inbox alternate inside a system, inbox first after open; nothing more | parity quiescence; nothing else (D27) | decision 38, §9.1; §12.1 |
| time: one stamp per step; driver inputs and `rt.started` read the wall clock; a routed step keeps its origin's stamp; not monotonic; `INT64_MIN` unknown | D11, section 4.10; converter head times | decision 10; §12.1 "time"; §12.2 R8 |
| `rawfile` offline: read-only visit of committed groups; writing a new file; no raw file bytes in an event; a last group seen before its COMMIT was synced is checked again | dumps, lake, converter | 12.2 R6, decision 33 |
| imported range: the file created with `import` (begun IMPORT mark in the creating write), converted groups, ended mark; a host refuses an unfinished import; nothing of it routed or redelivered; `evcat_layout` and `evcat_values` on every record; head time from the old stamp; deliveries in a later group | converter (7.1, 7.2) | decision 43, §10.3; §12.2 "converted files", R3, R8 |
| `imported_call` in a subsystem catalog | `people.`, `money.`, `notify.imported_call` | §12.2 |
| `evreplay_run` `fold_only`, `evreplay_selector`, `evreplay_state` | `tools/dump/new` | §12.2 R7 |
| `evtest` bench; tests link modules of their own subsystem | every module test | §3.12; §12.2 |
| limits: 16 systems, 5 subsystems, 20 instances, 64 handler rows, 8 selectors, 16 reads, 64 slots per module; state ≤ 64 MiB per instance; step ≤ 16 MiB | section 4.5; risk 7 | §12.1 |
| not given and not used: a read by `cause`, order beyond §9.1, snapshots | | §12.2 |

### A.2 What `host.md` provides

`host.md` section 11 is the list of what a subsystem author gets. Each need of this plan (rows H1 to H14 of
revision 2, kept so that `host.md` 11.10 still points at them), with the section that provides it:

| # | Need | Provided by `host.md` | Port uses it in |
|---|---|---|---|
| H1 | The envelope: one kind per target system, routed only there; ticket, start count, address, argument bytes; the arguments object as `strip_action` leaves it, nothing checked or converted (K2) | 11.1, 3.3: `call.request_<n>` with `call_request {call_ticket ticket; uint64_t starts; call_address address; uint32_t args_bytes;}`; the admission time is the head's `time_us` (D32 there, ruling P Q7) | D8, 4.1, 4.3 |
| H2 | `call.asked`: same fixed part and tail, one kind per subsystem; an envelope of another address or an earlier start dropped | 11.1, 3.3: `call.unwrap_<n>` (one instance per tool subsystem) | D8, 4.1 |
| H3 | Declarations: tool rows byte for byte, not driving checks; families, actions, old names, server row and the `/mcp` endpoint row in Front's table; `tools/list` and `initialize` byte-identical | 11.5, 3.4, 4.7: `declare_tool`, `declare_table`, `declare.rows` with constant selector `declare.table`, `declare.row`, `endpoints.table`, `endpoints.verdict`. `endpoints.rows`; the endpoint row `/mcp`, `POST`, MCP (D33, 5.5) | 4.1, 4.5 (Front), T605d |
| H4 | Replies: one per call, routed many-to-one to Front, rendered to today's text; the view keeps its budget | 11.4, 11.2, 4.6: `call.reply` through `rows_prepare` and `rows_fill`, text cap 32,768 | D29, 4.1 |
| H5 | The caller conversation, compared like `people_by_email`, the name `caller.c` computes, the refusal texts and order of `caller.c` | 11.6, 3.5, 4.8: `caller.ask`, `caller.known`, `caller.gone`, `caller.refused` (reasons 1 to 3, with the email); the re-send in steps of 64 (N7); 256 directory entries | D21, 4.3 |
| H6 | Clock: one `clock.tick` a second into each system that declares it; no timer | 11.7, 3.2: `clock.tick {missed}`, its time in the head, library `clock`; due times compared on ticks; no extra tick (N5) | D23, 4.10 |
| H7 | Outgoing calls: 56 argument bytes; old outcomes plus `UNKNOWN` and `LOST`; one call in flight per service; `Retry-After` ≤ 3,600 s; `attempts_max` 1; an "again" delivery never sent | 11.8, 3.8, 7.2: `outcall.want`, `go`, `result`, `done`, `request`, `answered`; `outcall.queue`; outcomes 0 to 8, `UNKNOWN` 9, `LOST` 10; the HTTPS driver's `AGAIN` | D26, 4.7 |
| H8 | Credentials: icash HMAC and login capture; d1 bearer and manage token; viva Basic and OAuth capture; secrets bound to hosts | 4.11 (`lib/fmt/cred`), `lib/drv/secrets`; `<NAME>_HOSTS` lines (ruling P Q8) | 4.7 |
| H9 | Blobs: a body stored as a blob, named in the answer, read with `ev_view_blob` | 11.9, 3.8: `to_blob`, `outcall.answered {in_blob, blob_hash}` after `io.blob_stored`; `ev_view_blob` through `evhost_set_blobs` (`runtime.md` 3.10) | D25, 4.7 |
| H10 | Key fetch: its status routed Front → Outside, with its times; a way for `sync.run` to ask for a fetch | 3.7, 4.13, 7.1: the key fetch is `signin.fetch` (T566) in Front's `mcp` (ruling S2); `signin.fetch_status` (no time field: the heads carry the times), `signin.fetch_now` from Outside | D20, 2.1, 4.5 (Front) |
| H11 | Simulation: simulated clock, socket input, scripted HTTPS answers, crash and restart, run to quiescence, exchange count, callers that sign in | 8: `lib/sim/hostsim`, `hostsim_quiesce`, the key fixture (T561) | 6.1, T600c, T608a |
| H12 | Binary: a root that `apps/club/clubd` calls; command line, refusals, exit codes and lines as `clubd` minus `import` | 4.12, 7.2: `root_main` (T551) | 4.8, T605g |
| H13 | Argument readers: one per format of `arguments.md` §3.3, differing copies kept; unknown-key rules; error texts; validity functions for F22, F27, F39 | 11.3, 4.9: `lib/view/args`, `argday`, `argnum`, `argtext`, `argcode`, `argpick` (T540a–f); `argcode_iban_valid`, `argcode_eik_valid`, `argtext_wallet_id_valid`; scratch `{arena[262144]; text[4096]}` | D15, D28, 4.3 |
| H14 | A refused step that handled an envelope answered by Front | 11.2, 6.4 | 6.4 |

Other host facts this plan relies on: Front is `mcp` and `notify`, every host module in `mcp` (host D9, ruling S2),
Front's own tool subsystem without `unwrap` (host D36); inputs, outlets and routes per system (host 7.1); inboxes
and budgets (host 7.3: `inbox_inputs` 4 in every system; `inbox_bytes` Front 131,072, Outside 196,608, Venue and
Money 4,096; `step_bytes` Front 1,048,576, the others 2,097,152, of which this file raises Venue's and Money's,
section 4.8); what each driver does with an "again" delivery (host 7.2).

## Appendix B. Known defects carried over unchanged

Listed so that nobody fixes them inside the port.

| # | Where | Defect |
|---|---|---|
| 1 | eight text-holding modules | a record can be stored with its text incomplete and is shown as incomplete (D12) |
| 2 | `people.add` | above 68 bytes of name and email together, the old tool stores an add and a rename; the new handler stores one add with the same final facts. Clients see no difference |
| 3 | `feedback` get, comment, edit, withdraw, set_status | schema types `id` and `duplicate_of` as `string`; the code also accepts an integer (arguments.md §7, 1) |
| 4 | `bank.request_payment` | `invoice_ids` has no `minItems` and no item `maximum`; the code refuses `[]` and ids above 999999999 (§7, 2) |
| 5 | `books.submit_statement` | the shared `to_date` description says 62 days; a statement may span 400 (§7, 3) |
| 6 | `books.set_account` | the description says to give `iban` to add; the code does not require it (§7, 4) |
| 7 | `books.submit_lines` | the `bank_ref` text names three formats; any printable 1 to 36 bytes is accepted and hashed (§7, 5) |
| 8 | `books.match` | the schema says `note` is required with reason other; a missing note is a state-stage refusal (§7, 6) |
| 9 | `monthend.set_device` | `fiscal_memory: give 1 to 16 letters and digits.` but `""` is accepted (§7, 7) |
| 10 | `monthend.confirm` | schema `note` has no `minLength`; the code refuses `""` (§7, 8) |
| 11 | `monthend.submit_fiscal_report` | schema `review` lists ten names; the code takes the five of the kind (§7, 9) |
| 12 | `people` update, remove | schema `person` has no `maximum`; the code refuses above 4294967295 (§7, 10) |
| 13 | `monthend.devices`, `monthend.fiscal` | `Not available: fiscal.` with `isError` false (unreachable) (§7, 11) |
| 14 | `reservations` update, book | party size 1 or 7 and hours 24 to 99 pass the argument step and are refused later with other texts (§7, 12) |
| 15 | helpers in several copies | the accepted sets differ (three IBAN rules, two account-id paths, three person references, two day ranges); each stays a separate reader (K3; arguments.md §3.2) |

## Changes in this revision

Revision 4 (rulings Q to S, `review-consistency-2.md`, `runtime.md` version 4, `host.md` as merged on 2026-12-02):

| Ruling or finding | Where it is handled now |
|---|---|
| S1, Q6 (inbox figures; only numbers that exist) | D37; section 4.8 (inbox and budget table, bounds, marks); A.2 closing note cites host 7.3's real figures; section 12, Q1 |
| S1 check of step bounds | section 4.8: Front holds at 1 MiB, Outside at 2 MiB; Venue (at least 2,228,784) and Money (at least 3,146,512) pass 2 MiB on a routed envelope and are raised to 4 MiB and 8 MiB; D35 (one `answered` per view) keeps the bound to one reply per answer path |
| Bound and cycles: the parse continuation | D25, section 4.7: `parse_next` is folded, not handled (a handler would be a `cascade-cycle`); the walk goes on in `clock.tick` steps; accepted difference 5 |
| S2 (key fetch is host code) | D4, D20; sections 2.1, 2.2 rows 27–28, 2.3, 4.5 (Front), 4.7, 4.10; port's `keyfetch` and T633a dropped; Front's `access` subsystem and catalog (T605d of revision 3) dropped; `signin.fetch_now` replaces `sync.requested`; T600c, T605g, T608a sign callers in with `hostsim`'s key fixture |
| S3 (module names unique in a system) | D36: `money.sales` → `money.sales_shared`, `money.ledger` → `money.ledger_shared` (2.1, 4.5, T642a–e); every system checked |
| S5 (exact dependencies) | section 11: every row names runtime (T510–T529) and host (T530a–T566) tasks; where phase 3 can start and its 13 rounds four at a time |
| Review finding 1 | section 4.8 states `inbox_inputs` and `inbox_bytes` per system; A.2 note corrected |
| Review finding 2 | superseded by S2: the keys come from `signin.fetch` (T566) and `hostsim`'s key fixture (T561) |
| Review finding 3 | D36 |
| Review finding 5 | section 11 (T601a–c: T511, T512, T522; T606a: T512, T514, T519b, T520; T607a needs nothing; T607b: T520) |
| Review finding 7 (stale citations) | header binds `runtime.md` version 4 and the current `host.md`; revision 3's open questions Q1 (endpoint row) and Q2 (blob install call) deleted, both provided; A.1 blobs, A.2 H3 and H9, section 4.5 note no longer say "not provided" |
| Review finding 9 (one-at-a-time tasks) | T605e after T605b; `tools/evscopes.toml` chain T605b → T605e → T616b → T634b → T650b → T676b; `apps/club/app` chain T605f → T616c → T634c → T650c → T676c |
| Short list: `venue.people` names two things | section 4.3 (the catalog) and T607b (prints the shared module) |
| Host D36 (fan-out through the foreign catalog; Front's own tool subsystem without `unwrap`) | D7, D8; sections 2.3, 4.1, 4.3, 4.5, 4.8; Venue's foreign catalog back in phase 3 (T605a); T616a, T650a, T676a list the envelope and `endpoints.verdict` |
| Host D9 (every host module of Front in `mcp`) | section 4.5: `mcp` 9 instances, `notify` 3, no `access` |
| Host 3.2, D32 (`clock.tick` without a time field) | section 4.10, A.2 H6 |
| Runtime 6.3 entry prefix | D34 |
| Runtime 12.2 R6 (lake re-check of the last group) and ruling Q3 (begun mark in the creating write) | sections 8, 7.1; T606a tests |
| Counts | phase 3 30, Venue 28, Front 12, Money 65, Outside 27, phases 5 and 6 15: 177 tasks; about 79,400 lines (without `keysync`, `keywire` and the `access` catalog) |

Revision 3 (alignment with `host.md` revision 2, `runtime.md` version 3, rulings M to P; ids and names as they were
then):

| Ruling or input | Where it is handled now |
|---|---|
| N1 (time follows the chain; overrides revision 2's D11) | D11; section 4.10 (34 payload fields removed, 80 kept as data, 6 kit fields gone with their kinds; the check that nothing assumes increasing time); 4.1 chain; 4.4 time row; 7.2 time rule; 8 partition; risk 13; A.1 |
| N2 (lettered task ids) | D30; section 11 intro |
| N3 (removal by dependency layer) | D31; section 9 |
| N4 (phase 3 size) | D32: 30 tasks, three fewer than ruled (no `http` catalog after P Q4; no foreign catalogs before phase 4) |
| N5 (no extra tick) | D23; accepted difference 4 |
| N6 (one `call.asked` per subsystem) | D8 |
| N7 (`people` re-sends the directory) | D21; section 4.3 |
| N8 (size about 80,000) | section 4.6: still about 80,000 (catalogs 9,770 after the `http` catalog goes) |
| M2 (redelivered effects never performed) | D26; section 4.7 new row; 6.2 crash cases; A.1 |
| M3 (ranges widen only; bounds in code) | D33; sections 4.1, 4.2; A.1 |
| M5 (import marks) | section 7.1; T606a tests; A.1 |
| M7 (alternating input order) | D27; A.1 |
| O (converter value-checks every record; widen ranges, never data; no raw file bytes in events) | D33; section 7.1; risk 12; T606a, T691a |
| P Q4 (Front is `mcp`, `access`, `notify`) | section 4.5 (Front); T605 renumbered (T605a–g) |
| P Q5 (no timer) | D7, D23; section 4.5 (connector instance counts 5, 4, 4; Front `access` 3) |
| P Q6 (the `/mcp` endpoint is a row) | section 4.5 (Front table); T605c test; section 12, Q1 (not yet in `host.md`) |
| P Q7 (no admission time in the envelope) | D11; sections 4.1, 4.3, 4.10 |
| P Q1 (blob install call) | section 12, Q2 (not yet in `runtime.md`) |
| `host.md` 11 names | everywhere: `call.request_<n>`, `call.unwrap_<n>`, `call.asked`, `call.reply`, `call_request`, `declare.rows`, `declare.table`, `declare.row`, `endpoints.table`, `endpoints.verdict`, `caller.*`, `clock.tick`, `outcall.*`, `outcall.queue`, `signin.*`, `lib/fmt/keyset`, `root_main`, `lib/sim/hostsim`; Appendix A.2 rewritten as a table of host sections |
| host task ids | section 11: "HOST" replaced by T530a–T565 ids; no clash; the dependency of the key fetch on `sync.requested` made explicit (T634a, catalog round) |

Revision 2 (ids and names as they were then):

| Ruling or finding | Where it is handled now |
|---|---|
| F1, F2 (system-scope selectors; no read of another subsystem) | D5, section 2.1 |
| F3 (copies are system-scope selectors; no `copies` directories) | D6, sections 2.1, 2.2 |
| F4 (≤ 20 instances counting generic; ≤ 5 subsystems) | D7, section 4.5 |
| G3 (envelope per system, `call.unwrap_<n>`, one closing `answered`) | D8, section 4.1, H1, H2 |
| G4 (families in Front's table) | section 4.5 (Front), T605c, H3 |
| G5 (host's caller conversation; port's dropped) | D21, section 4.3, H5 |
| G6 (request fields copied into `answered`) | D8, section 4.3 catalog |
| G8, G9 (paths; `systems/club` untouched) | D1, D2, section 4.8 |
| G10 (clock periodic binding) | D23, H6 |
| G11 (bounded-step parse) | D25, section 4.7 |
| G12 (composition tasks) | section 4.8; T605a–g, T616a–c, T634a–c, T650a–c, T676a–c |
| J10 (connector operations classified) | D26, section 4.7 |
| J11 (56-byte arguments) | D26, section 4.7, H7 |
| D4, D5 (no cross-system order beyond §9.1) | D27, section 6.1, accepted difference 3 |
| C9, I port 3 (lake: printer and existing engine) | D19, section 8 |
| I port 1, 2, 4, 5, 6, 7, 8 | D23; decisions.md (`import`); D12; D13; D5; section 7.4; D2 |
| H3, H4 (numbering, one module per task) | section 11, D30, D31 |
| H5 (stronger model) | section 4.2, model column of section 11 |
| K1 (`ask` modules in the subsystem) | D28, section 4.1 |
| K2 (Front checks nothing about arguments) | H1 |
| K3 (`lib/view/args`) | D15, D28, H13 |
| K4 (declaration rows byte for byte) | section 4.1, H3 |
| K5 (state checks stay where they are) | D28, section 4.4 |
| K6 (12 disagreements as known defects) | Appendix B, 3 to 14 |
| K7 (phase 3 = people and reservations, measured on both) | D4, sections 4.4, 4.9 |
| K8 (tool modules split into `ask` and views; size measured) | sections 4.5, 4.6 |
| C5 (reads across subsystems) | D5, section 2.1 |
| C6 (one request model) | D8, D28 |
| C7 (one caller design) | D21, section 4.3 |
| C8 (task ids clash) | section 11 (T600–T699) |
| C11 (tests reach their subsystem's state) | section 4.2 |
| C13 (evscopes edits per system) | section 4.8; T605a, T605e, T616b, T634b, T650b, T676b |
| C14 (composition) | section 4.8; G12 row |
| C15 (key fetch as a Front task; request to view; tick and order) | T633a, H10; D8; D23, D27 |
| C16 (parse budget) | section 4.7 |
| C17 (imported range, later group, named `imported_call`) | section 7.1, 7.2 |
| C18 (lake reads committed groups) | section 8 |
| C20 (books over the cap) | section 4.5 (18 instances) |
| C22 (old code frozen) | D2, section 5 |
| C23 (dump and convert tasks span two directories) | section 11: one directory each (T607a/b, T606a/b, T651a–d) |
| C25 (false counts: "338", 49 modules) | section 0, from inventory.md (52 directories; 240 types) |
| C26 (removal list) | section 9 |
| C28 (24,000-byte budget) | D29, H4 |
| M2 (caller directory) | section 4.3 (compare like `people`, known email answered with holder, seed on start), H5 |
| M6 (connector classes, unknown outcome) | section 4.7 |
| M7 (56-byte arguments) | section 4.7, H7 |
| M10 (who checks arguments) | D28 |
| m9 (calls from before a restart) | H1 (start count), H2 |
| task: parity of the 698 texts | section 6.3 |
| task: Appendix A replaced | Appendix A |
| task: counts from inventory.md and arguments.md | section 0; sections 4.5, 4.6, 6.3 |
