# Wave 5 design: the port (phases 3 to 6)

*2026-12-02 · revision 2 · status: design, for review · covers phases 3 to 6 of [plan/wave5.md](../wave5.md) · binds:
[rulings.md](rulings.md) (sections D, F to K), [runtime.md](runtime.md) section 12, [arguments.md](arguments.md),
[inventory.md](inventory.md)*

This file says how the 17 subsystems of `systems/club` move onto the target runtime, in what order, how each move
is proven, how the stored data is converted, how the lake is fed and how the old code is removed. It designs no part
of the runtime or of the host. Appendix A lists each runtime facility used, with its section of `runtime.md`, and
each requirement on `host.md`. Every count is taken from `inventory.md` (base commit `aa74b42`) or `arguments.md`
unless the row names another source.

Revision 2 applies every ruling of `rulings.md` that concerns the port and answers every finding of
`review-consistency.md` and `review-host.md` that names it. The last section lists where each is handled.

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

| # | Point | Choice | Settles |
|---|---|---|---|
| D1 | Paths | Systems `systems/{venue,money,outside,front}/<subsystem>/<module>`; system-scope modules `systems/<S>/shared/<module>`; system declaration `systems/<S>/system`; foreign catalog `systems/<S>/foreign`; the application `apps/club/app` (declaration, routes, wiring test) and `apps/club/clubd` (binary). `systems/club` is not edited before phase 6 | G8, G9, G12; C14, C22 |
| D2 | Old and new side by side | No bridge. New systems are built behind their borders; the old binary stays untouched and is the oracle until phase 6 (section 5) | C22 |
| D3 | Catalogs first | Every catalog of a system, and its foreign catalog, is locked before any module that emits or folds its entries. All Venue, Front `notify` and Money catalogs are locked in the first round of phase 4 | the Venue–Money cycle |
| D4 | Order | Phase 3: `people` and `reservations` (Venue) with the Venue and Front composition. Phase 4: rest of Venue, Front `notify` and key fetch, Money, Outside (section 3) | K7, frame §4 |
| D5 | Reads inside a system | A module reads the selectors of its own subsystem and the system-scope selectors of its system, nothing else. A state that another subsystem of the same system reads lives in a system-scope module, folded from its owner's external events; the owner's own modules read it there too, so it is folded once | F1, F2; C5 |
| D6 | Reads across systems | A copy of another system's state is a system-scope selector over that system's external events arriving on a link. Where the reader needs a computed figure, the owner publishes the figure as an external event computed by its own code. No `copies` directories | F3; C5 |
| D7 | Shape of a subsystem | A catalog directory (entries, lock, lock test and the tool declaration rows), domain modules (state and handlers), one pure `ask` module per tool group, view modules, and the generic instances of `host.md` (`declare`, `unwrap`; `outcall`, `timer` where the subsystem calls out). At most 20 instances, generic ones counted; at most 5 subsystems per system (section 4.5) | K1, K8, F4; C20 |
| D8 | The request chain | Front emits one call envelope per target system; the subsystem's `unwrap` re-emits it as `call.asked` (raw arguments in the tail); the `ask` module checks the arguments in the old order and emits the typed request, or the closing `<sub>.answered` with the argument error. The domain handler emits facts and then `<sub>.answered`. A read goes from `ask` straight to `answered`. The view renders on `answered` only. Every chain ends in exactly one `answered`, which carries the request fields the view prints | G3, G6, K1, K5; C6 |
| D9 | Multi-command tools | What a tool did with several `club_submit` calls becomes one request; the handler reproduces every partial outcome (an email set, then a rename refused) | architecture §12.2 |
| D10 | Text in events | Text-part sequences and staged lists (`shifts.defaults_staged`) become the tail of one event. Split facts that each answer one command (`pos.item_set`/`pos.item_named`, `cal.event_set`/`cal.event_named`, `wallet.beneficiary_set`/`_named`) stay separate | owner's rule on text parts |
| D11 | Time fields | Stamp fields stay in the payloads, as today. A stamp set from the call time is filled from the admission time the envelope carries (Appendix A, H1), so every step of one call writes the same second as today; a stamp set at a tick is filled from the tick step's `time_us`. A step whose time is unknown (`INT64_MIN`) sets no stamp and decides nothing that needs one | revision 1 D10, changed (Q5) |
| D12 | Text that did not fit | A record whose text could not be stored keeps a `text_missing` mark and the view prints the old words | I (port 4) |
| D13 | Notification dedupe | A raising module keeps its own raised and pending set from its `notify.raise` emits and Front's `notify.opened` and `notify.rejected` | I (port 5) |
| D14 | Sync state | The four sync states fold `rt.started` and reset on it, so they start empty after every start, as today | R5, J5 |
| D15 | Shared helpers | Format checks used outside argument reading (`wallet_iban_ok`, `wallet_id_from_text`, `invoices_eik_valid`) are readers of `lib/view/args` (F22, F39, F27); `invoices_to_euro` becomes `lib/fmt/euro` | K3 |
| D16 | Converter | Offline C under `tools/convert/`: a frame and one mapping module per system; it writes the imported range of `runtime.md` §10.3, deliveries in a later group, and `imported_call` entries in named subsystem catalogs (section 7) | C17 |
| D17 | State equivalence | Canonical dumps of the old slices and the new selectors, compared line for line; plus read sweeps | |
| D18 | Parity | Twin runners in simulation; exact compare of every reply (section 6) | |
| D19 | Lake | A small C printer that reads committed groups through `rawfile`, and a conversion to Parquet by DuckDB outside the server; no Parquet writer by hand (section 8) | C9, I (port 3); C18 |
| D20 | `sync` family | A fourth Outside subsystem `sync` holds its `ask` and view; statuses reach it through the system-scope selector `outside.status` | |
| D21 | Caller to person | `host.md`'s caller conversation, unchanged. The `people` handler answers `caller.ask` and emits `caller.known` and `caller.gone` on every email change; it seeds Front's directory after every start (section 4.3) | G5, J6; C7, M2 |
| D22 | Mirror inputs | The fed subsystem owns the input kinds (`cal.put_event`, `resv.put`, `sales.put_receipt`, `pos.put_item`, `cardpay.put_sale`, `wallet.put_txn` …). Outside lists them in its foreign catalog and emits them; a route delivers them | runtime §4.6 |
| D23 | Clock | Each system declares one `clock.tick` input; the clock driver's periodic binding pushes it once a second. The old extra tick after every writing request goes (open question Q4) | G10 |
| D24 | Ported tests | Every old test case of a moved module is ported with its name and its expected strings | |
| D25 | Large outside answers | Parsed as a walk of bounded steps: the answer body is a blob, the parse position is state folded from a continuation event, each step emits at most 64 records of a kind (section 4.7) | G11; C16 |
| D26 | Outgoing effects | Every connector operation is classified, with its handler for an unknown outcome (section 4.7). Connector arguments stay 56 bytes | J10, J11; M6, M7 |
| D27 | Order across systems | Nothing relies on an order between systems beyond `runtime.md` §9.1 | D4, D5; C15 |
| D28 | Arguments | Checked in the subsystem by `ask` modules, in today's order and with today's texts, through `lib/view/args`. A check that reads state stays where it is today: in `ask` when the old tool looked it up, in the handler when the old event module refused the command. The `ask` module builds the error text and carries it in `answered` | K1–K5; C6, M10 |
| D29 | Reply size | Each view keeps its tool's text budget (`*_TEXT_BUDGET` = 24,000 in seven tool modules) and its "more" line, so `reply.rows` never overflows | C28, J15 |
| D30 | Task ids | Ranges of ruling H3; one module per task; several tasks share a number with letter suffixes (open question Q1) | H3, H4 |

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
| Money | `money.sales` | money (sales facts) | `sales_night`, `sales_night_final`, `sales_nights_between`, `sales_taken_up_to`, `sales_frozen_up_to`, `sales_night_receipts`, `sales_month_register` | money, bank, books |
| Money | `money.ledger` | money (ledger facts) | `ledger_entry`, `ledger_counts_between` | money, invoices, bank, books |
| Money | `money.bank` | bank (`payreq`, `cardpay` facts) | `payreq_lookup`, `payreq_status`, `payreq_get`, `cardpay_*` | bank, invoices, books |
| Money | `money.invoices` | invoices | `invoices_exists`, `invoices_gross_cents`, `invoices_of_request`, `invoices_record`, `invoices_state` and the seven checklist selectors | invoices, bank, books |
| Money | `money.venue` | Venue's calendar, people and shifts facts (copy) | `cal_event*`, `people_by_email`, `people_exists`, `people_name`, `shifts_events_between`, `shifts_view` | money, bank, invoices, books |
| Outside | `outside.venue` | Venue's calendar and reservation facts (copy) | `cal_events_between`, `cal_series_list`, `resv_counts`, `resv_next_change`, `resv_record_ids`, `resv_outbound`, `resv_valid` | icash, d1, viva |
| Outside | `outside.money` | Money's pos change and group facts, `sales.receipt_set`, `sales.taken_up_to`, `cardpay.*`, `wallet.*` marks (copy) | `pos_next_waiting`, `pos_change_*`, `pos_category_*`, `pos_group_is_local`, `sales_open_receipts`, `sales_receipt`, `sales_status_of`, `cardpay_newest_utc`, `wallet_primary` … | icash, viva |
| Outside | `outside.status` | each connector's status facts; Front's key-fetch status (copy) | each adapter's `status()` | sync |
| Front | `front.people` | Venue's people facts (copy) | `people_name` in `alerttool` | notify |

Inside one subsystem nothing changes in form: `shifts` and `contracts` are both in `staff`; `sales`, `forecast` and
`ledger` in `money`; `bankbook`, `recon`, `fiscal`, `monthend` and `monthcheck` in `books`. The pure helpers
`invoices_to_euro`, `invoices_eik_valid`, `wallet_iban_ok` and `wallet_id_from_text` become libraries (D15).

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
| 23 | Outside `vivawire` parse | Money `bank` | issues `CARDPAY_PUT_*`, `WALLET_PUT_*`; `wallet_iban_ok`, `wallet_id_from_text` | Money-owned input kinds (D22); the helpers from `lib/view/args` (D15) |
| 24 | Outside `vivasync` | Front `notify` | raise "adapter failing" | as row 4 |
| 25 | Front `root/app` caller | Venue `people` | by email, count, email check; `PEOPLE_ADD` | `host.md`'s `caller.*` conversation (D21) |
| 26 | Front `alerttool` | Venue `people` | names | people facts routed to Front; `front.people` |
| 27 | Front `root/synctool` | Outside, Front `access` | each adapter's status | the view moves to `outside/sync`; Front's key-fetch status routed to Outside; `outside.status` |
| 28 | Front `root/app` (sync now) | Outside, Front `access` | `CLUB_SYNC_NOW` | `sync.run` in Outside; `sync.requested` routed to Front for the key fetch |

### 2.3 Routes per pair of systems

| From → to | Entries |
|---|---|
| Front → Venue, Money, Outside | the call envelope of that system (one kind each, G3); Front → Venue also `caller.ask`; Front → each raising system `notify.opened`, `notify.rejected`; Front → Outside the key-fetch status kinds |
| Venue → Front | `reply.rows`; `caller.known`, `caller.gone`, `caller.refused`; people facts; `notify.raise` |
| Venue → Money | `cal.*`, people and shifts facts listed in row 5, 6, 8 |
| Venue → Outside | `cal.*` and `resv.*` facts of rows 15, 16 |
| Money → Front | `reply.rows`; `notify.raise` |
| Money → Venue | `sales.night_figures`, `fiscal.device_set` |
| Money → Outside | facts of rows 19, 20, 22 |
| Outside → Venue, Money | the owned input kinds of rows 17, 21, 23 |
| Outside → Front | `reply.rows`; `notify.raise`; `sync.requested` |

`reply.rows` from many subsystems is a many-to-one route into Front's one kind (`runtime.md` §6.4). The route table
lives in `apps/club/app` and grows with each system (section 4.8); it stays under the 256 routes of §12.1.

## 3. The order of the port

| Step | Phase | What | Needs before it starts |
|---|---|---|---|
| 1 | 3 | `people` and `reservations`; the calendar catalog and `venue.calendar` (no calendar module); the Venue and Front composition with `apps/club`; the twin runners; the converter frame and its Venue mapping (calendar, people, reservations); the dumps; the measurement | phase 2 exit |
| 2 | 4 | Catalog round: every Venue, Front `notify` and Money catalog, and the foreign catalogs they need | step 1 measured, the lead's go |
| 3 | 4 | Venue: calendar, staff, feedback, `venue.money` | step 2 |
| 4 | 4 | Front: `notify`, `front.people`, the key fetch | step 2 |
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
| catalog | `systems/<S>/<sub>/catalog/` | entries (fixed part at most 256 bytes, at most one tail), lock file, lock test, and the tool declaration rows: each tool's name, title, description, input schema and annotations, byte for byte as today (K4). The rows are the `initial` content of the subsystem's `declare` and `unwrap` instances |
| domain module | `systems/<S>/<sub>/<module>/` | state of one old event module (or a part of it) and its handlers: typed requests, inputs, `clock.tick`, `rt.started`. Emits facts, rejections and `answered` |
| `ask` | `systems/<S>/<sub>/ask/` (or `ask_<group>`) | handles `call.asked` for its tool rows: reads the raw arguments with `lib/view/args` in the old order, runs the state checks the old tool ran before submitting, emits the typed request or `answered` (bad arguments, refused, or read) |
| view | `systems/<S>/<sub>/view/` (or `view_<group>`) | handles `answered`: builds the reply text from `answered`, its own subsystem's state and shared selectors, emits one `reply.rows` |
| generic | instances in `systems/<S>/system` | `declare`, `unwrap`; `outcall`, `timer` in subsystems that call out |
| shared | `systems/<S>/shared/<module>/` | fold-only module, external entries only (D5, D6) |

The chain of one writing call, `people.update`:

```
Front step      call envelope (ticket, address, tool row, person, admission time, start count; args tail) ──route──▶
Venue step      envelope ─▶ people/unwrap ─▶ call.asked ─▶ people/ask ─▶ people.update | people.answered(bad args)
                people.update ─▶ people/people ─▶ email_set, named, rejected … ─▶ people.answered(outcome, fields)
                people.answered ─▶ people/view ─▶ reply.rows ──route──▶ Front
```

A handler sees every state as of the event before the one it handles, and the cascade is breadth first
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
| generic | `declare`, `unwrap` | | host |

5 instances in the subsystem.

**Catalog** `venue.people` (scope 2):

| Entry | Fixed part | Tail | Border |
|---|---|---|---|
| `people.add` | call prefix (H1), name and email lengths | name, email (trimmed by `ask`) | internal |
| `people.update` | call prefix, person, given flags for name and email, lengths | name, email | internal |
| `people.remove` | call prefix, person | none | internal |
| `people.added` | person | name, email | external |
| `people.named` | person | name | external |
| `people.email_set` | person | email (empty clears) | external |
| `people.removed` | person | none | external |
| `people.rejected` | person, holder, request kind (add, update, remove, caller), reason (the old codes 1 to 7) | none | external |
| `people.answered` | call prefix, outcome (read, changed, unchanged, refused, bad arguments), reason, person, holder, given flags | the argument error text, or the request's email for an `EMAIL_TAKEN` refusal (G6) | internal |
| `people.seed_next` | next person index | none | internal |
| `people.imported_call` | person, toolset, tool | none | internal (converter only, section 7) |
| listed library entries | `call.asked`, `reply.rows`, `caller.ask`, `caller.known`, `caller.gone`, `caller.refused` | | as `host.md` |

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
  not `people_email_ok` → `caller.refused` `BAD_EMAIL`; 128 people → `FULL`; else `added` with the name the ask
  carries, `caller.known` with the ticket. A refusal also emits `people.rejected` (request kind caller), as the old
  sign-in add did through `PEOPLE_ADD`, so the fold's `n_rejected` matches.
- Every `added` with an email, every `email_set` and every `removed` also emits `caller.known` (ticket 0) or
  `caller.gone`.
- `rt.started`: `caller.known` (ticket 0) for the first 64 active people with an email and `people.seed_next` with
  the next index; `seed_next` continues by 64. 128 people take two steps. Front's directory is seeded after every
  start, also when Front is new next to an existing `people` state (M2 point 3).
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
| generic | `declare`, `unwrap` | host |

6 instances. The phase 3 measurement is taken on `people` and `reservations` together and separately (section 4.9).

### 4.5 Every subsystem

Instances per subsystem, generic ones counted (F4). Lines by the rule of section 4.6. "Ask difficulty" summarises
arguments.md §5 for the subsystem's actions (§5.1–5.3 easy, otherwise the codes of §5.4).

**Venue** (5 subsystems; shared `venue.calendar` 360, `venue.people` 210, `venue.money` 350)

| Subsystem | Instances (lines) | Count | Catalog | Ask difficulty |
|---|---|---|---|---|
| calendar (1) | `cal` 520, `ask` 330, `view` 510, `declare`, `unwrap` | 5 | 600 | series easy; upcoming S; find X+O, F1, S, the 62-night limit |
| people (2) | section 4.3 | 5 | 400 | list, remove easy; add F17, F18; update X |
| reservations (3) | section 4.4 | 6 | 700 | all six U; book and update O; list O, T |
| staff (4) | `shifts` 1,000, `assign` 1,030, `contracts` 1,300, `labourwatch` 940, `ask_shifts` 800, `ask_labour` 700, `view_shifts` 1,110, `view_report` 1,000, `view_records` 920, `declare`, `unwrap` | 11 | 850 | shifts: list C, X, O; assign, unassign, add, remove X+O, S, M, D; set_defaults N; labour: set_contract X, O, D, S; report, coverage C, X |
| feedback (5) | `requests` 810, `ask` 560, `view` 770, `declare`, `unwrap` | 5 | 650 | all U; W on texts; M+F36 ids; set_status X+O |

**Money** (5 subsystems; shared `money.sales` 310, `money.ledger` 460, `money.bank` 460, `money.invoices` 660,
`money.venue` 700)

| Subsystem | Instances (lines) | Count | Catalog | Ask difficulty |
|---|---|---|---|---|
| money (1) | `sales` 610, `forecast` 370, `ledger` 1,210, `ask_money` 380, `ask_cash` 900, `view_money` 850, `view_cash_books` 860, `view_cash_write` 780, `declare`, `unwrap` | 10 | 850 | money.get X+O; list T; set_forecast X sum; cash.add O, X modes, D, C last; count N, X |
| pos (2) | `items` 1,600, `changes` 1,500, `ask` 600, `view_products` 520, `view_categories` 480, `declare`, `unwrap` | 7 | 950 | list_categories easy; add_category F; products M, X, O, S |
| bank (3) | `cardpay` 570, `wallet` 950, `payreq` 530, `ask` 650, `view_card` 680, `view_requests` 640, `declare`, `unwrap` | 8 | 700 | request_payment X+O, F22, N, S, T; card_income C, X |
| invoices (4) | `invoices` 1,100, `watch` 450, `ask` 900, `view_list` 820, `view_files` 760, `declare`, `unwrap` | 7 | 550 | submit_reading N, X, W; get X after formats; link_payment X |
| books (5) | `bankbook` 1,280, `recon` 1,210, `fiscal` 1,100, `monthend` 800, `monthcheck` 1,170, `rules` 950, `planner` 1,250, `ask_lines` 950, `ask_match` 700, `ask_close` 1,100, `view_lines` 850, `view_match` 670, `view_status` 1,000, `view_pnl` 700, `view_devices` 760, `view_export` 780, `declare`, `unwrap` | 18 | 1,100 | submit_lines N, W; match N, X; set_account, submit_statement X modes, O; monthend set_device, submit_fiscal_report N, X; confirm X |

`books` was 19 modules plus 2 or 3 generic instances in revision 1 (C20). It is re-split to 18: each old event
module keeps its state and handlers in one module (none passes 2,000 lines), the suggestion engine of `booktool`
(`_candidate.c`, `_plan.c`, `_rules.c`, `_rules_docs.c`) is the module `rules`, which answers `books.suggest` and
plans `books.apply_suggestions`; `planner` carries apply, match, unmatch and void (`_apply.c`, `_match.c`,
`_check.c`, `_commit.c`, `_unmatch.c`, `_void.c`). A suggestion and its application therefore run the same code
without a library. No watch needs `timer`: watches handle `clock.tick`.

**Outside** (4 subsystems; shared `outside.venue` 600, `outside.money` 700, `outside.status` 250)

| Subsystem | Instances (lines) | Count | Catalog |
|---|---|---|---|
| icash (1) | `sync` 1,120, `request` 900, `parse_menu` 880, `parse_receipts` 880, `outcall`, `timer` | 6 | 250 |
| d1 (2) | `sync` 940, `request` 1,100, `parse` 1,570, `outcall`, `timer` | 5 | 200 |
| viva (3) | `sync` 790, `request` 500, `parse` 1,560, `outcall`, `timer` | 5 | 150 |
| sync (4) | `ask` 120, `view` 240, `declare`, `unwrap` | 4 | 300 |

**Front** (4 subsystems; shared `front.people` 200)

| Subsystem | Instances | Count | Catalog |
|---|---|---|---|
| http (1) | `http` (host) | 1 | 60 |
| mcp (2) | `mcpserve`, `mcpcall`, `endpoints`, `timer`, `declare` with the Front table (host) | 5 | 80, plus the Front table `systems/front/mcp/families` 600 |
| access (3) | `access` (host), `keyfetch` 590 (port: `keysync`'s pacing and the codec of `lib/fmt/keywire`), `outcall`, `timer` | 4 | 100 |
| notify (4) | `alerts` 700, `ask` 180, `view` 700, `declare`, `unwrap` | 5 | 260 |

The Front table holds the 15 family rows, the 99 action rows in registry order, the old tool names
(`refuse_old_name`), the server row (name, version, instructions) and the `/mcp` endpoint row, from
`root/app/src/registry.c` byte for byte (G4).

### 4.6 Line estimates

Rules, applied per module and summed:

| Part | Rule | Total |
|---|---|---|
| domain modules (event, connector, wire) | old code lines − its `ev_type_t` table (to the catalog) − half its header lines (payload structs, to the catalog) − one third of the lines of its files that use `textparts` − the fold moved to a shared module (owners of shared state) − request signing (to host templates) + 150 to 250 lines of glue per module (`runtime.md` §5.2: thunks, rows, emit functions, accessors, descriptor) + 150 per parse walk | 33,870 |
| `ask` and views (with `rules` and `planner`, which come from `booktool`) | old tool code lines − submit, serve and call files (1,221) − tool tables (1,412, to catalogs) − 4% for helper copies moved to `lib/view/args` + 60 per new module | 29,380 |
| shared modules | folds moved out of owners 2,460 + new copies of other systems 2,800 | 5,260 |
| catalogs | 25 lines per entry (struct, rows, lock test) + the tool rows moved; foreign catalogs | 9,830 |
| composition | 4 system declarations 1,100, `apps/club/app` 450, `apps/club/clubd` 250 | 1,800 |
| **ported application** | | **about 80,000** |

Against today's 70,386: about 14% more. Gains: submit plumbing, the registry, duplicated helpers and `root/app`,
`clubd`, `route`, `hub`, `kit` (replaced by host libraries, which are not counted here). Costs: catalogs (9,830) and glue
(about 8,500), copies of other systems' state (2,800, today a direct call). The estimate is not a promise: phase 3
measures `people` and `reservations` and the lead compares before phase 4 (K8).

### 4.7 Connectors

**Operations, classified (J10, M6).** Verified in the code named in the last column. An unknown outcome is
`UNKNOWN` (in flight at a crash) or `LOST` (no answer by the deadline) from `outcall`. No operation is "neither".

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
| Front key fetch | `FETCH` | read only | retry under `keysync`'s pacing | `keywire.h` |

`Retry-After` stays capped at 3,600 s in every sync module (`ICASH_`, `D1_`, `VIVA_RETRY_AFTER_MAX_S`, `keysync`'s
`RETRY_AFTER_CAP_S`); `outcall` caps it too (H7). This is the one behaviour change of the connectors: today a call
in flight at a crash is forgotten and sent again by the next tick; now it is handled as above (decisions.md, J10).

**Arguments (J11, M7).** Every codec argument stays 56 bytes (`d1_arg_change_t` with `notes_hash` at offset 40,
`icash_arg_t`, `viva_arg_t`, `keywire_arg_t`), carried in `outcall.want` and `outcall.go` (H7).

**Bounded parse (G11, C16).** Pages are larger than 64 records of a kind (`ICASH_PAGE_ROWS` 100,
`VIVA_TXN_PAGE_ROWS` 500, `D1_SERIES_PAGE` 200, `D1_MISSING_PAGE` 128) and answers up to 1 MiB
(`APP_NET_BODY_BYTES`). So:

- A read operation that returns a page asks the HTTPS driver to store the body as a blob (H9). Small answers (writes,
  `CHECK`, the key fetch) stay inline.
- On `https.answered` the parse module emits `<sub>.parse_next {go_seq, blob hash, offset, rows, phase}`. Its
  state folds the continuation (the parse position, G11). Each `parse_next` step reads the blob through
  `ev_view_blob`, parses whole records from `offset`, emits at most 64 records of each kind and the next
  `parse_next`, or at the end `outcall.result` with the counts.
- A record never spans two steps: `offset` is always the start of an array element. Same blob, same records, same
  order as today's one-pass parse; tests compare the emitted inputs with the old parse output of the same answer.

**Secrets.** No secret or derived credential is in any event (J2, J12): icash signs with the HMAC template, its
login session and viva's OAuth token are captured by the HTTPS driver, d1's per-booking manage token is computed by
a template segment (H8).

### 4.8 Composition

| Part | Path | Content | Grows |
|---|---|---|---|
| system declaration | `systems/<S>/system/` | state objects of every instance and shared module, initial content (tool rows of `declare`, `unwrap`), binds (`unwrap`'s open slots), inputs (`clock.tick`; the envelope arrives by route), outlets, budgets | once per port step of the system |
| foreign catalog | `systems/<S>/foreign/` | other systems' external entries the system stores, with lock and lock test | same |
| application | `apps/club/app/` | the four systems, the routes of section 2.3, plan table sizes, `club_wiring_test` (sizes, strict build and bound, a route removed fails) | after each system's step |
| binary | `apps/club/clubd/` | `main`: the host's root with the club application; command line, refusals, exit codes and lines as `clubd` minus `import` (H12) | phase 3 |
| scopes | `tools/evscopes.toml` | the system's lines for the border check (C13), edited by the system declaration task | with the declaration |

Two tasks never edit `tools/evscopes.toml` or `apps/club/app` at once.

### 4.9 Phase 3 measurement

Written to `plan/wave5/phase3-measure.md` by T609a, for `people`, `reservations` and both together:

- code lines: old (`people` 555 + `peopletool` 541 + `caller.c`; `resv` 1,788 + `resvtool` 1,444) against the new
  modules, catalogs and shared modules, glue counted separately;
- events per second and nanoseconds per event: replay of 1,000,000 stored events against `hub_replay` of the same
  facts; 100,000 calls end to end in simulation (`update_person`, `book_reservation`) against `app_serve`;
- stored bytes per request, per kind of request (J9): raw file bytes per call against the old log's;
- release build, one pinned core, best of 5.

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
- `tools/parity/new/`: runs the same case on `apps/club/app` in `host.md`'s simulation (H11). A seed log is
  converted by `tools/convert` and the new side opens the converted file.
- Between steps both run to quiescence: every queued input, every routed record and every driver request is
  handled before the next step. The comparison therefore relies on no order between systems (D27).

### 6.2 Where the cases come from

| Source | Covers |
|---|---|
| conformance script | its club sections translated by hand into case files per family, with captures: the `{}` call of every action and the 185 targeted calls |
| old tool tests | ported into the `ask` and view tests with names and expected strings (D24); a string-coverage script fails if an expected string of an old tool test is missing from the new tests; all 1,141 cases |
| sweeps (`tools/parity/sweep/`) | per tool from the golden `tools/list`: `{}`; each required argument missing; each wrong JSON type; an unknown key; integer and length bounds ± 1; empty and blank strings; an invalid escape; from empty, typical and full seeds |
| scripted outside answers | from the old `joint` tests' fixtures (invented data); crash-in-flight cases for every class of section 4.7 |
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

The client-visible differences of the host (60 KiB bodies, 256-byte ids, the outcome-unknown answer after 100 s,
four requests at once) are `host.md`'s, section 1.1.

## 7. Data conversion

### 7.1 The converter

`tools/convert/` is an offline C program: `convert <old log> <raw event file>`.

- **Frame** (`tools/convert/frame/`): reads the old log with a vendored reader (header, CRC-32C per record, torn
  tail cut, corruption stops); groups records by `corr`; hands each record to its system's mapping; assigns `seq`
  from 1 per system; writes through `rawfile_open`, `rawfile_put_event`, `rawfile_seal`, `rawfile_put_body`,
  `rawfile_commit` (`runtime.md` §12.2 R6) to a temporary name, then the IMPORT group, then renames.
- **Mapping modules**, one per system with converted facts, pure: `tools/convert/venue/`, `tools/convert/money/`
  (money, pos, bank), `tools/convert/books/` (invoices, books), `tools/convert/front/` (notify). Each holds the
  vendored old payload structs of its kinds (`old/`) with their `_Static_assert`s; Outside has no stored facts.
- **Groups.** One old `corr` group becomes one group of EVENT records. Its deliveries (RECEIVED records, by the
  routes of `apps/club/app`) are written in the next group (C17, §12.2 R3), so every delivery is in a later group
  than its origin. The copies then equal what a live run would have folded.
- **Imported range.** Everything the converter writes is inside the imported range: recovery folds it, replay
  folds it and re-runs nothing, links never deliver it (§10.3).

### 7.2 Rules

- **Kind.** Each old stored kind maps to the new entry of the same name unless the table says otherwise. A
  `rejected` keeps its reason; its old command id maps to the new request kind.
- **`club.called`** becomes one `<subsystem>.imported_call` (person, toolset, tool) in each system with facts in
  the group: `people.imported_call` (Venue), `money.imported_call` (Money), `notify.imported_call` (Front). The
  group's facts get its `seq` as `cause`; other facts `cause` 0 (§12.2 R8 allows both inside the range).
- **Text joins.** Parts 0 to n − 1 of one owner and field after their record become that record's tail; a sequence
  alone becomes one text-set event with the whole text; a cut sequence maps to the record with `text_missing`
  (D12). Joined with `textparts_apply`'s rules.
- **Stamps** are copied as they are (D11). **`time_us`**: the group's `club.called` `now_utc` × 1,000,000, else
  the last time of an earlier record of the same system, else the first known time. It need not increase (§12.2 R8).
- **Caller directory**: not converted; `people` seeds it at the first start (D21).

| Old subsystem | Old stored kinds | New events | Text joined |
|---|---|---|---|
| root/kit | `club.called` | `<subsystem>.imported_call` per system | |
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
| icash, d1, viva, access | none stored | none: sync states start empty (D14) | |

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
  printed (C18, §12.2 R6). For each EVENT and RECEIVED record whose (system, `seq`) is above the mark of its system it
  prints one tab-separated line: system, kind, `seq`, `cause`, `time_us`, received flag, origin system, origin
  `seq`, payload as hex. Then it prints the new marks. It never writes the raw file and links nothing but
  `lib/rt/rawfile` and `lib/io`.
- **`tools/lake/parquet/`**: a shell script and one SQL file that run a pinned DuckDB through `uv` on the printed
  lines and write `<lake>/<system>/<kind>/<yyyy-mm-dd UTC>/part-<first seq>-<last seq>.parquet` under a temporary
  name, rename them, and only then replace the marks file. A crash before the rename repeats the batch; after it,
  nothing is lost or repeated.
- **Rigor** is lower by the owner's decision: house style and frame limits for the C printer, no gate grading for
  the script; no server target depends on either (checked by a test that queries reverse dependencies).
- **Tests (printer):** `prints_committed_groups_only`, `a_torn_group_is_never_printed`, `marks_skip_printed_records`,
  `the_raw_file_is_never_written` (simfs write count 0), `an_empty_and_a_64_KB_payload_print`,
  `received_records_name_their_origin`. **Script:** `duckdb_reads_every_column_back`, `a_rerun_after_a_crash_gives_each_row_once`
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
| 2 | Size: `tools/list` 61,272 bytes against a 64 KB event; answers up to 1 MiB; bodies up to 64 KiB | list cut; parse sees half a page | host pages `tools/list` (H3); blobs and bounded parse (4.7); longest cases in parity |
| 3 | A secret reaches the raw file or the lake | canary found | J2, J12, J13 in the host; every Outside case scans the raw file and the lake for canaries |
| 4 | Everything is stored: ticks (4 systems × 86,400 a day), reads, replies, answers | file too large, replay too slow | measured in phase 3 and on the full-size log; numbers to the lead before phases 4 and 6 |
| 5 | Lag across systems changes outcomes that were synchronous | duplicate raise; first call refused; push a tick later | D13 pending sets; caller answers by email (D21); quiescence in parity; nothing relies on cross-system order (D27) |
| 6 | Converter errors found only on the real log | dump differences | mapping per system during phase 4 on synthetic logs; fill-to-cap log; a wrong locked entry is replaced by a new one |
| 7 | Limits: 20 instances (books 18), 16 reads per module (`monthcheck`, `view_status`), 8 shared modules per system (Money 5) | wiring check fails | counts in 4.5; a module above 16 reads is split by the reads it needs |
| 8 | A catalog locked early is wrong | a field missing | catalog round reviewed by the lead; a correction is a new entry |
| 9 | A bounded parse cannot resume inside the JSON at an element start with `jpull` | parse tasks stall | the walk records the array path; if `jpull` cannot start at an element, the parse re-reads from the array start to the offset each step (at most 1 MiB per step) |
| 10 | Old code changes during the wave | parity passes, production differs | old code frozen; mirror task and parity re-run |
| 11 | 181 tasks for the port | slow rounds | four at a time; catalogs and shared modules first; open question Q1 |

## 11. Tasks

Ranges of ruling H3. One module per task; a task may also hold the one catalog directory it needs (H4). Several
tasks share a number, told apart by a letter (Q1). "RT" is phase 1; "HOST" is phase 2 (generic modules, drivers,
`lib/view/args`, simulation). At most four tasks run at once and no two share a path; tasks that edit
`tools/evscopes.toml`, a system declaration or `apps/club/app` run one at a time.

### 11.1 Phase 3 (T600–T609)

| Id | Path | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T600a | `tools/parity/case/` | — | `reads_every_step_kind`; `a_bad_line_is_refused_with_its_number`; `captures_and_substitutes`; `transcript_lines_are_stable`; fuzz of the reader | Opus (parser) |
| T600b | `tools/parity/old/` | T600a | `a_case_runs_on_the_old_app_with_simulated_time`; `same_case_twice_same_transcript`; `writes_golden_tools_list_and_initialize`; `scripted_answers_reach_the_adapter`; `keeps_the_old_log`; `starts_from_a_seed_log` | Opus |
| T600c | `tools/parity/new/` | T600a, T605i, T606a, HOST | `a_case_runs_on_the_new_app`; `runs_to_quiescence_between_steps`; `starts_from_a_converted_seed`; `same_case_twice_same_transcript` | Opus |
| T600d | `tools/parity/sweep/` | T600b | `writes_the_missing_required_cases`; `writes_every_wrong_type`; `writes_bounds`; `same_schema_same_cases` | Sonnet |
| T601a | `systems/venue/calendar/catalog/` | RT | `lock_matches`; layout and value checks per entry; tool rows equal golden; fuzz of the value check | Sonnet |
| T601b | `systems/venue/people/catalog/` | RT | as T601a; `call_asked_and_caller_entries_listed_from_their_libraries` | Sonnet |
| T601c | `systems/venue/reservations/catalog/` | RT | as T601a; `texts_of_a_booking_fit_one_tail` | Sonnet |
| T602a | `systems/venue/shared/calendar/` | T601a | every old `cal_fold` and `cal_select` case; `night_of_an_event_as_before` | Sonnet |
| T602b | `systems/venue/shared/people/` | T601b | section 4.3 `venue.people` | Sonnet |
| T603a | `systems/venue/people/people/` | T602b | section 4.3 `people` | Sonnet |
| T603b | `systems/venue/people/ask/` | T602b, HOST | section 4.3 `ask`; the texts of 6.3 it emits | Opus (parser) |
| T603c | `systems/venue/people/view/` | T602b | section 4.3 `view`; the texts of 6.3 it emits (people 498, 504, 515, 518) | Sonnet |
| T604a | `systems/venue/reservations/resv/` | T601c, T602a | every old `resv` fold and react case for website inputs and tick; `text_missing_shows_incomplete`; `unchanged_put_emits_nothing` | Opus (state machine of outbound changes) |
| T604b | `systems/venue/reservations/change/` | T604a | every old react case of book, update, cancel, reinstate; `taken_table_is_refused_with_the_table` | Sonnet |
| T604c | `systems/venue/reservations/ask/` | T604a, T602a, HOST | every argument case of the old `resvtool` tests; the texts of 6.3 it emits; `event_lookup_runs_before_other_fields` | Opus (parser) |
| T604d | `systems/venue/reservations/view/` | T604a, T602b | every reply case of the old `resvtool` tests; the texts of 6.3 it emits | Sonnet |
| T605a | `systems/venue/foreign/` | T601b | lock; lists the envelope and `caller.ask` | Sonnet |
| T605b | `systems/venue/system/`, Venue lines of `tools/evscopes.toml` | T602a, T602b, T603a–c, T604a–d, T605a | each instance's `state_bytes`; binds of `unwrap`; inputs and outlets; a one-system build passes in bench mode | Sonnet |
| T605c | `systems/front/http/catalog/` | HOST | lock | Sonnet |
| T605d | `systems/front/mcp/catalog/` | HOST | lock | Sonnet |
| T605e | `systems/front/mcp/families/` | HOST, T600b (golden) | `rows_equal_registry_c`; `old_tool_names_as_today`; `tools_list_and_initialize_equal_golden` once wired | Sonnet |
| T605f | `systems/front/access/catalog/` | HOST | lock | Sonnet |
| T605g | `systems/front/foreign/` | T601b | lock; lists `reply.rows`, `caller.known`, `caller.gone`, `caller.refused` as routed | Sonnet |
| T605h | `systems/front/system/`, Front lines of `tools/evscopes.toml` | T605c–g | as T605b | Sonnet |
| T605i | `apps/club/app/` | T605b, T605h | `club_wiring_test`: sizes, strict build and bound, a removed route fails | Sonnet |
| T605j | `apps/club/clubd/` | T605i | the start-up refusals and exit codes of `clubd` minus `import`; `serves_people_over_mcp_in_simulation` | Sonnet |
| T606a | `tools/convert/frame/` | RT | `cuts_a_torn_tail`; `a_corrupt_record_stops`; `seq_starts_at_one_per_system`; `called_becomes_imported_call_per_system`; `deliveries_are_in_a_later_group`; `ends_with_one_import_group`; `the_result_replays_same`; `an_unmapped_kind_stops_with_its_id`; `a_crash_at_every_write_point_leaves_no_output` | Opus (file format) |
| T606b | `tools/convert/venue/` (calendar, people, reservations) | T606a, T601a–c, T605i | one test per old kind; `sign_in_rejects_map_to_caller`; text joins and cut sequences; `vendored_layouts_equal_old_headers` | Opus (file format) |
| T607a | `tools/dump/old/` (frame; calendar, people, reservations) | RT | `an_empty_log_dumps_initial_states`; one line per record; `sync_slices_are_initial` | Sonnet |
| T607b | `tools/dump/new/` (frame; same subsystems and shared modules) | RT, T602a, T602b, T604a | `an_empty_file_dumps_initial_states`; `old_and_new_dumps_of_the_phase3_seed_are_equal` | Sonnet |
| T608a | `tools/parity/cases/people/` | T600b–d, T603a–c, T605j | conformance people (lines 1708–1741) and identity (1546–1610) cases; sweeps; string coverage of `peopletool` | Sonnet |
| T608b | `tools/parity/cases/reservations/`, creates `plan/wave5/parity.md` | T600b–d, T604a–d, T606b, T605j | conformance reservation cases from a converted seed; sweeps; string coverage of `resvtool` | Sonnet |
| T609a | `tools/bench/phase3/`, writes `plan/wave5/phase3-measure.md` | T608a, T608b | section 4.9 | Opus |

### 11.2 Venue (T610–T629)

| Id | Path | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T610a | `systems/venue/staff/catalog/` | T609a (go), T640a, T640e | lock; `staged_defaults_fit_one_tail` | Sonnet |
| T610b | `systems/venue/feedback/catalog/` | T609a | lock; `a_4096_byte_body_fits` | Sonnet |
| T611a | `systems/venue/calendar/cal/` | T602a | every old `cal_react*` case; `gap_drops_remove_between_ids`; `full_refuses` | Sonnet |
| T611b | `systems/venue/calendar/ask/` | T602a | every `caltool` argument case; `presence_rules_run_before_formats` | Opus |
| T611c | `systems/venue/calendar/view/` | T602a | every `caltool` reply case | Sonnet |
| T612a | `systems/venue/staff/shifts/` | T610a, T602a, T602b | old `shifts` fold, select and position/default cases; `defaults_set_in_one_request` | Sonnet |
| T612b | `systems/venue/staff/assign/` | T612a | old row, note and freeze cases | Sonnet |
| T612c | `systems/venue/staff/ask_shifts/` | T612a | `shifttool` argument cases; the texts of 6.3 it emits | Opus |
| T612d | `systems/venue/staff/view_shifts/` | T612a | `shifttool` reply cases; the texts of 6.3 it emits, 338 as a module test (unreachable) | Sonnet |
| T613a | `systems/venue/staff/contracts/` | T610a, T612a | old `contracts` fold and react cases; `approve_emits_planned_rows_then_approved` | Sonnet |
| T613b | `systems/venue/staff/labourwatch/` | T613a, T614a | old watch cases; `raises_at_most_one_per_tick`; `pending_raise_is_not_repeated`; `a_rejected_raise_is_retried` | Opus |
| T613c | `systems/venue/staff/ask_labour/` | T613a | `labourtool` argument cases | Opus |
| T613d | `systems/venue/staff/view_report/` | T613a, T614a | report and coverage cases | Sonnet |
| T613e | `systems/venue/staff/view_records/` | T613a | contracts, roles, approval, export cases; text 528 | Sonnet |
| T614a | `systems/venue/shared/money/` | T640a, T640e | one test per copied entry; `night_figures_replace_the_night` | Sonnet |
| T615a | `systems/venue/feedback/requests/` | T610b, T602b | old `requests` cases; `title_and_body_in_one_request` | Sonnet |
| T615b | `systems/venue/feedback/ask/` | T615a | `reqtool` argument cases | Opus |
| T615c | `systems/venue/feedback/view/` | T615a | `reqtool` reply cases; text 2 | Sonnet |
| T616a | `systems/venue/foreign/` (Money, Front entries) | T640a, T640e, T630a | lock | Sonnet |
| T616b | `systems/venue/system/` and its scopes | T611a–T616a | as T605b | Sonnet |
| T616c | `apps/club/app/` (Venue routes) | T616b | `club_wiring_test` | Sonnet |
| T617a | `tools/convert/venue/` (feedback, staff) | T610a, T610b, T606b | one test per old kind; staged defaults joined | Sonnet |
| T617b | `tools/dump/old/` (Venue) | T607a | dumps of the Venue seed | Sonnet |
| T617c | `tools/dump/new/` (Venue) | T607b, T616b | `old_and_new_dumps_equal` | Sonnet |
| T618a–d | `tools/parity/cases/{calendar,shifts,labour,feedback}/` (one each) | the family's modules, T616c | transcripts equal; string coverage; the last one runs the Venue border check | Sonnet |

### 11.3 Front (T630–T639)

| Id | Path | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T630a | `systems/front/notify/catalog/` | T609a | lock; `a_raise_from_each_system_validates` | Sonnet |
| T631a | `systems/front/notify/alerts/` | T630a | old `alerts` cases; `same_kind_and_subject_opens_once`; `cap_2048` | Sonnet |
| T631b | `systems/front/notify/ask/` | T631a | `alerttool` argument cases | Opus |
| T631c | `systems/front/notify/view/` | T631a, T632a | `alerttool` reply cases | Sonnet |
| T632a | `systems/front/shared/people/` | T601b | one test per people entry | Sonnet |
| T633a | `systems/front/access/keyfetch/` | T605f, HOST (status kinds, `lib/fmt/keywire`) | old `keysync` cases; `keys_wanted_starts_a_fetch`; `sync_requested_starts_a_fetch`; `status_is_published`; `retry_after_capped_at_3600` | Opus (access) |
| T634a | `systems/front/foreign/` (notify raisers, key status) | T630a | lock | Sonnet |
| T634b | `systems/front/system/` and its scopes | T631a–T634a | as T605b | Sonnet |
| T634c | `apps/club/app/` (Front routes) | T634b | `club_wiring_test` | Sonnet |
| T635a | `tools/convert/front/` | T630a, T606a | one test per old kind; `opened_is_delivered_to_the_raiser` | Sonnet |
| T635b | `tools/dump/old/` (notify) | T607a | dumps | Sonnet |
| T635c | `tools/dump/new/` (notify) | T607b, T634b | dumps equal | Sonnet |
| T636a | `tools/parity/cases/notifications/` | T634c, T613b | transcripts equal; a labour finding raised in Venue is listed by Front | Sonnet |

### 11.4 Money (T640–T669)

| Id | Path | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T640a–e | `systems/money/{money,pos,bank,invoices,books}/catalog/` (one each) | T609a | lock; money: `night_figures_layout`; books: `fifty_lines_fit_one_request` | Sonnet (money, books: Opus) |
| T641a | `lib/fmt/euro/` | — | the old `invoices_to_euro` cases | Sonnet |
| T642a–e | `systems/money/shared/{sales,ledger,bank,invoices,venue}/` (one each) | their catalogs; `venue`: T601a, T601b, T610a | old fold and select cases of the folded states; copies: one test per entry | Sonnet |
| T643a | `systems/money/money/sales/` | T642a | old `sales` cases; `night_figures_follow_each_changed_night` | Opus |
| T643b | `systems/money/money/forecast/` | T640a | old `forecast` cases | Sonnet |
| T643c | `systems/money/money/ledger/` | T642b, T642a | old `ledger` cases; `book_till_in_one_request` | Sonnet |
| T643d | `systems/money/money/ask_money/` | T642a, T642e | `moneytool` argument cases; the texts of 6.3 it emits | Opus |
| T643e | `systems/money/money/ask_cash/` | T642b | `ledgertool` argument cases; the texts of 6.3 it emits | Opus |
| T643f–h | `systems/money/money/{view_money,view_cash_books,view_cash_write}/` | the states read | the reply cases of the old tools | Sonnet |
| T644a | `systems/money/pos/items/` | T640b | old pull, item and group cases | Opus |
| T644b | `systems/money/pos/changes/` | T644a | old change, category and done/refused cases | Sonnet |
| T644c | `systems/money/pos/ask/` | T644a | `postool` argument cases | Opus |
| T644d, e | `systems/money/pos/{view_products,view_categories}/` | T644a | reply cases; the texts of 6.3 they emit | Sonnet |
| T645a | `systems/money/bank/cardpay/` | T642c, T642a | old `cardpay` cases | Opus |
| T645b | `systems/money/bank/wallet/` | T640c | old `wallet` cases | Sonnet |
| T645c | `systems/money/bank/payreq/` | T642c, T642d | old `payreq` cases; pending and retry of raises | Opus |
| T645d | `systems/money/bank/ask/` | T642c, T642d | `banktool` argument cases; the texts of 6.3 it emits | Opus |
| T645e, f | `systems/money/bank/{view_card,view_requests}/` | the bank states | reply cases | Sonnet |
| T646a | `systems/money/invoices/invoices/` | T642d, T642b, T642c | old `invoices` cases | Sonnet |
| T646b | `systems/money/invoices/watch/` | T642d | old tick cases; pending and retry | Opus |
| T646c | `systems/money/invoices/ask/` | T642d | `invtool` argument cases | Opus |
| T646d, e | `systems/money/invoices/{view_list,view_files}/` | T642d | reply cases | Sonnet |
| T647a–e | `systems/money/books/{bankbook,recon,fiscal,monthend,monthcheck}/` (one each) | T640e and the shared modules read | old cases of each module; `monthcheck`: pending and retry | Sonnet (recon, monthcheck: Opus) |
| T648a | `systems/money/books/rules/` | T647a, T647b | old candidate, plan and rule cases | Opus |
| T648b | `systems/money/books/planner/` | T648a | old apply, match, unmatch, void cases; `a_failed_member_stops_with_the_old_words` | Opus |
| T648c–e | `systems/money/books/{ask_lines,ask_match,ask_close}/` (one each) | the books states | `booktool` and `closetool` argument cases; the texts of 6.3 they emit | Opus |
| T649a–f | `systems/money/books/{view_lines,view_match,view_status,view_pnl,view_devices,view_export}/` (one each) | the books states | reply cases; the texts of 6.3 they emit | Sonnet |
| T650a | `systems/money/foreign/` | T601a, T601b, T610a, T630a | lock | Sonnet |
| T650b | `systems/money/system/` and its scopes | every Money module task | as T605b | Sonnet |
| T650c | `apps/club/app/` (Money routes) | T650b | `club_wiring_test` | Sonnet |
| T651a | `tools/convert/money/` (money, pos, bank) | T640a–c, T606a | one test per old kind; `night_figures_after_the_last_fact` | Opus |
| T651b | `tools/convert/books/` (invoices, books) | T640d, T640e, T606a | one test per old kind; text joins | Sonnet |
| T651c | `tools/dump/old/` (Money) | T607a | dumps | Sonnet |
| T651d | `tools/dump/new/` (Money) | T607b, T650b | dumps equal | Sonnet |
| T652a–g | `tools/parity/cases/{money,cash,pos,bank,invoices,books,monthend}/` (one each) | the family's modules, T650c, T636a | transcripts equal; string coverage; the last one runs the Money border check and re-runs the labour cases | Sonnet |

### 11.5 Outside (T670–T689)

| Id | Path | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T670a–d | `systems/outside/{icash,d1,viva,sync}/catalog/` (one each) | Venue and Money catalogs | lock | Sonnet |
| T671a | `systems/outside/shared/venue/` | T601a, T601c | `outbound_change_as_resv_outbound`; `ids_and_counts_as_before` | Opus |
| T671b | `systems/outside/shared/money/` | T640a–c | `next_waiting_as_pos_next_waiting`; `open_receipts_as_before`; `newest_marks_as_before` | Opus |
| T671c | `systems/outside/shared/status/` | T670a–c, T633a | one test per status entry; `starts_empty_after_rt_started` | Sonnet |
| T672a | `systems/outside/icash/sync/` | T670a, T671a, T671b | old `icashsync` cases; `starts_empty`; the unknown-outcome rows of 4.7 | Opus |
| T672b | `systems/outside/icash/request/` | T670a, T671b, HOST | old build cases; `no_secret_in_any_event`; `args_are_56_bytes` | Opus |
| T672c | `systems/outside/icash/parse_menu/` | T670a, T640b, HOST (blobs) | old item and group parse cases; `a_page_of_100_items_takes_two_steps`; `same_records_as_one_pass` | Opus (parser) |
| T672d | `systems/outside/icash/parse_receipts/` | T670a, T640a | old operation, receipt and survey parse cases; walk tests as T672c | Opus (parser) |
| T673a–c | `systems/outside/d1/{sync,request,parse}/` (one each) | T670b, T671a | old `d1sync` and `d1wire` cases; `unknown_push_goes_to_check`; `manage_token_by_template_only`; walk tests | Opus |
| T674a–c | `systems/outside/viva/{sync,request,parse}/` (one each) | T670c, T671b | old `vivasync` and `vivawire` cases; `token_never_in_an_event`; walk of 500 transactions | Opus |
| T675a | `systems/outside/sync/ask/` | T671c | `synctool` argument cases | Opus |
| T675b | `systems/outside/sync/view/` | T671c | `synctool` reply cases | Sonnet |
| T676a | `systems/outside/foreign/` | Venue and Money catalogs, T630a | lock | Sonnet |
| T676b | `systems/outside/system/` and its scopes | every Outside module task | as T605b | Sonnet |
| T676c | `apps/club/app/` (Outside routes) | T676b | `club_wiring_test` | Sonnet |
| T677a–d | `tools/parity/cases/{icash,d1,viva,sync}/` (one each) | T676c | transcripts equal with scripted answers; crash-in-flight cases; canaries absent; d1 re-runs the reservation cases; the last runs the Outside border check | Opus |
| T678a | `tools/parity/cases/all/` | every phase 4 task | every case file on the whole binary; `tools/list` and `initialize` equal golden; conformance script in managed mode | Opus |

### 11.6 Phases 5 and 6 (T690–T699)

| Id | Path | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T690a | `tools/loggen/` | T600b | `writes_n_days_of_cases`; `every_write_tool_appears`; `fill_variant_reaches_every_cap`; `same_seed_same_log` | Sonnet |
| T691a | `tools/convert/check/`, writes `plan/wave5/convert-report.md` | T690a, every convert and dump task | the full-size log converts; dumps equal; replay of the converted file is `SAME`; times carried, per kind | Opus |
| T692a | `tools/parity/readsweep/` | T691a | every read tool over every id and night, old and new equal | Sonnet |
| T693a | `tools/lake/print/` | RT | section 8 | Opus (file format) |
| T693b | `tools/lake/parquet/` | T693a | section 8 | Sonnet |
| T694a | golden files under `tools/parity/golden/`, `tools/dump/golden/`; the tag | T678a, T691a, T692a, the owner | `parity_against_golden_passes`; `dumps_against_golden_pass` | Sonnet |
| T695a, b; T696a, b; T697a, b; T698a, b; T699a | the deletions of section 9 | the step before | the check of section 9 | Sonnet |

Counts: phase 3 33 tasks; Venue 28; Front 13; Money 65; Outside 27; phases 5 and 6 15. In all 181.

## 12. Open questions for the lead

| # | Question | Recommendation |
|---|---|---|
| Q1 | **Ruling H3 cannot hold ruling H4 as written.** One module per task gives 181 port tasks; H3 gives 100 numbers (phase 3 alone needs 33 against 10). Applied instead: each number holds related tasks told apart by a letter (`T603a`); each lettered task is one module, one worktree, one branch | Accept the letters. The alternative is a second range (for example `T700`–`T799`) |
| Q2 | **Removal tasks delete several directories.** Deleting one module per task would need about 45 tasks; each step of section 9 deletes one dependency layer, so the tree builds after every merge | Accept as a standing exception for deletions |
| Q3 | Phase 3 is not small: K7 and G12 together put 33 tasks in it (people, reservations, the calendar catalog and `venue.calendar`, the Venue and Front composition, the runners, the converter frame, the dumps) | Accept; all of it is needed again in phase 4, and the converter seed is the only way both runners hold the same calendar |
| Q4 | Ruling G10 drops today's extra tick after a writing request (`clubd/src/loop.c` line 120): watchers and connectors react at the next second | Accept; record it with the idle-check decision for the owner |
| Q5 | Stamp fields stay in payloads, filled from the admission time the envelope carries (D11), instead of moving to `time_us` as revision 1 proposed | Accept: exact old seconds, and the converter copies stamps unchanged |
| Q6 | `unwrap` re-emits one `call.asked` kind per subsystem (the `ask` modules pick their tool rows), not one kind per tool through open slots | Accept; it saves 99 catalog entries. `host.md` confirms the entry |
| Q7 | `people` re-sends the caller directory after every start (at most 128 `caller.known` in two steps) | Accept: a few kilobytes per start, and it covers a new Front next to an old `people` |

## Appendix A. What this plan uses from `runtime.md` and needs from `host.md`

### A.1 Runtime facilities used

| Facility | Used for | `runtime.md` |
|---|---|---|
| catalog form, lock, value and layout checks, nested structs, `char` text fields | every catalog; the call prefix nested in requests | §4.1, §3.3, decisions 20, 23; §12.2 R1 |
| handler and fold shapes; reading through accessors; tails as bytes | every module | §4.8, §5.2, §12.1 |
| read rule: state as of the event before; breadth first | `answered` last (4.1); the caller answer | decision 1, §5.4; §12.2 R4 |
| emit limits: fixed part ≤ 256, event ≤ 65,536, `most` ≤ 64 per kind per call | the seed walk (4.3); the bounded parse (4.7) | §12.1; §12.2 R9 |
| scratch | `ask` modules (the JSON arena of `lib/view/args`), parse modules | decision 15 |
| blobs (`ev_view_blob`, installed in phase 2) | parse walks of large answers | decision 16 |
| library catalogs, generic instances, open slots and binds, fan-in | `declare`, `unwrap`, `outcall`, `timer`; `call.asked`, `reply.rows`, `caller.*`, `clock.tick` | §6.1–§6.3, §4.7, decision 35 |
| system-scope selectors (fold only, external kinds, ≤ 8 per system, not a subsystem) | section 2.1 | §6.5, decision 40; §12.2 R2 |
| constant selectors, initial content | tool rows of `declare` and `unwrap`; the Front table | §6.6, decision 41 |
| foreign catalogs | `systems/<S>/foreign` | decision 5, §4.6 |
| routes: one to one, one to many, many to one, into an own kind; ≤ 256 | section 2.3 | §6.4 |
| `rt.started` (payload `starts`) | sync resets (D14), the caller seed, `declare` | decision 42; §12.2 R5 |
| `rt.step_refused` | a defect; Front answers through the refusal outlet (H14) | §9.4 |
| input order: only §9.1 | parity quiescence; nothing else (D27) | §9.1; §12.1 |
| time unknown `INT64_MIN` | no stamp and no decision on an unknown time (D11) | decision 10 |
| `rawfile` offline: read-only visit of committed groups; writing a new file | dumps, lake, converter | §12.2 R6, decision 33 |
| imported range; IMPORT record; deliveries in a later group | converter | §10.3; §12.2 R3, R8 |
| `imported_call` in a subsystem catalog | `people.`, `money.`, `notify.imported_call` | §12.2 |
| `evreplay_run` `fold_only`, `evreplay_selector`, `evreplay_state` | `tools/dump/new` | §12.2 R7 |
| `evtest` bench; tests link modules of their own subsystem | every module test | §3.12; §12.2 |
| limits: 16 systems, 5 subsystems, 20 instances, 64 handler rows, 8 selectors, 16 reads, 64 slots per module; state ≤ 64 MiB per instance; step ≤ 16 MiB | section 4.5; risk 7 | §12.1 |
| not given and not used: a read by `cause`, cross-system order beyond §9.1, snapshots | | §12.2 |

### A.2 Requirements on `host.md`

Names are the host designer's to fix; the content is what the port relies on.

| # | Requirement |
|---|---|
| H1 | **Envelope.** One kind per target system, routed only there (G3). Fixed part: the address `{system, slot}` (J1), the tool row, the ticket, the caller's person id (0 when none) and reader flag, the admission time in microseconds (the `time_us` of the Front step that admitted the call), the start count of that step (m9). Tail: the `arguments` object after `strip_action`, as `arguments.md` §1 row 8 describes; nothing else is checked, trimmed or converted (K2) |
| H2 | **`call.asked`.** A library entry each tool subsystem lists; `unwrap` re-emits its own address's envelope as `call.asked` with the same fixed part and tail, refuses one from an earlier start (J16), and is silent for other addresses |
| H3 | **Declarations.** Tool rows carry name, title, description, input schema and annotations byte for byte and do not drive checking (K4). Front's table holds the families, actions, old names, server and endpoint rows (G4). `tools/list` (61,272 bytes today) and `initialize` reach the client byte-identical although `tools/list` is larger than one event |
| H4 | **Replies.** `reply.rows` is a library entry each subsystem lists, routed many-to-one to Front; one per call, carrying the ticket and `isError`; rendered to exactly today's `tools/call` result text. The view keeps its budget, so a reply never overflows (D29); `reply_emit`'s fixed error row on overflow is a host safety net |
| H5 | **Caller.** `caller.ask`, `caller.known`, `caller.gone`, `caller.refused` as host.md §3.2 with ruling J6: the directory compares emails like `people_by_email` (ASCII case-insensitive, no trim); a `caller.known` resumes every call parked on that email; a `caller.known` with ticket 0 replaces the directory entry; `caller.ask` carries the name `caller.c` computes (local part, or `Invoice reader` for the reader client); the refusal texts and their order are `caller.c`'s |
| H6 | **Clock.** A periodic binding that pushes one `clock.tick` per second into each system that declares it (Venue, Money, Outside, Front); a library entry each system lists once |
| H7 | **Outgoing calls.** `outcall.want` and `outcall.go` carry 56 argument bytes (J11); outcomes as `club_net_outcome_t` plus `UNKNOWN` and `LOST`; one call in flight per service; `Retry-After` capped at 3,600 s; every club operation `attempts_max` 1; `UNKNOWN` and `LOST` delivered to the sync module like any outcome, so the handlers of section 4.7 apply |
| H8 | **Credentials** (J12, J13). Templates that express: icash's HMAC signature (`icashwire_sign.c`) and login session capture; d1's bearer token and the per-booking manage token `base64url(HMAC-SHA256(hex-decode(D1_MANAGE_KEY), uuid))[0..18)` as a JSON string; viva's Basic authorization and OAuth token capture and fill; each secret bound to its hosts |
| H9 | **Blobs.** `https.request` can ask that the body be stored as a blob; `https.answered` then names the blob; `ev_view_blob` returns it to a module whose handled event names it |
| H10 | **Key fetch.** The status kinds of a key fetch (started, ended with outcome and time) as external entries Front routes to Outside; `keys.wanted` and `keys.fetched` as host.md §3.8; `lib/fmt/keywire` usable by `keyfetch` |
| H11 | **Simulation** for `tools/parity/new`: simulated clock, socket input, scripted HTTPS answers by service and operation, a crash and restart, a call that runs everything to quiescence, a count of exchanges per logical request |
| H12 | **Binary.** A root library that `apps/club/clubd` calls with the club application: command line, start-up refusals, exit codes and output lines as `clubd` minus `import`; the raw event file's name for the changed idle check |
| H13 | **`lib/view/args`.** A reader per format of `arguments.md` §3.3 (62), one copy each, differing copies kept as separate readers; the six unknown-key rules with the echo rules of §2; required, optional and default handling; two JSON types for one field; the error-text builders; and plain validity functions for F22 (IBAN with mod-97), F27 (EIK with check digits) and F39 (wallet id) that modules other than `ask` call (D15) |
| H14 | **Refused steps.** When a step in Venue, Money or Outside that handles an envelope is refused, the refusal routed back to Front (`runtime.md` §9.4) is turned into a reply for that call's connection (J15) |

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

| Ruling or finding | Where it is handled now |
|---|---|
| F1, F2 (system-scope selectors; no read of another subsystem) | D5, section 2.1 |
| F3 (copies are system-scope selectors; no `copies` directories) | D6, sections 2.1, 2.2 |
| F4 (≤ 20 instances counting generic; ≤ 5 subsystems) | D7, section 4.5 |
| G3 (envelope per system, `unwrap`, one closing `answered`) | D8, section 4.1, H1, H2 |
| G4 (families in Front's table) | section 4.5 (Front), T605e, H3 |
| G5 (host's caller conversation; port's dropped) | D21, section 4.3, H5 |
| G6 (request fields copied into `answered`) | D8, section 4.3 catalog |
| G8, G9 (paths; `systems/club` untouched) | D1, D2, section 4.8 |
| G10 (clock periodic binding) | D23, H6, Q4 |
| G11 (bounded-step parse) | D25, section 4.7 |
| G12 (composition tasks) | section 4.8; T605a–j, T616a–c, T634a–c, T650a–c, T676a–c |
| J10 (connector operations classified) | D26, section 4.7 |
| J11 (56-byte arguments) | D26, section 4.7, H7 |
| D4, D5 (no cross-system order beyond §9.1) | D27, section 6.1, accepted difference 3 |
| C9, I port 3 (lake: printer and existing engine) | D19, section 8 |
| I port 1, 2, 4, 5, 6, 7, 8 | D23 and Q4; decisions.md (`import`); D12; D13; D5; section 7.4; D2 |
| H3, H4 (numbering, one module per task) | section 11, Q1, Q2 |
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
| C13 (evscopes edits per system) | section 4.8; T605b, T605h, T616b, T634b, T650b, T676b |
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
