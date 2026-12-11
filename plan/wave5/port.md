# Wave 5 design: the port (phases 3 to 6)

*2026-12-03 · revision 6 · status: design, for a short second review (AI1) · covers phases 3 to 6 of
[plan/wave5.md](../wave5.md) · binds: [rulings.md](rulings.md) (sections D, F to AI), [decisions.md](decisions.md) as
merged at `acbd7ab` (its notes from T520 to T558 and T525c included), [review-port-5.md](review-port-5.md) (findings 1
to 22), [runtime.md](runtime.md) as merged at `8308f8f` (sections 3.12, 4.6, 4.8, 8.6, 9.3, 9.4, 11, 12, 13),
[host.md](host.md) sixteenth pass at `b86b20b` (sections 1, 3.8, 3.10, 3.11, 4.6, 4.7, 4.9, 4.13, 5, 6.7, 7, 8, 10, 11),
[arguments.md](arguments.md), [inventory.md](inventory.md), and the merged tools `tools/evborders.py`,
`tools/evlock.py`, `tools/evlimits.py`, `tools/evscopes.toml` at `acbd7ab`*

This file says how the 17 subsystems of `systems/club` move onto the target runtime, in what order, how each move
is proven, how the stored data is converted, how the lake is fed and how the old code is removed. It designs no part
of the runtime or of the host. Appendix A lists each runtime facility used, with its section of `runtime.md`, and
each requirement on `host.md`. Every count is taken from `inventory.md` (base commit `aa74b42`) or `arguments.md`
unless the row names another source.

Revision 2 applied the rulings up to K, revision 3 rulings M to P, revision 4 rulings Q to S. Revision 5 is a full
pass over rulings T to AG and the notes of `decisions.md`: every conversation of a ported module follows the module's
own records (AE1), every deadline is a count of seconds left counted by ticks (AE2), every forward across a border
is remembered by its own record and answered when the other system refuses it (AE5, AE6), every value read from
state is checked before arithmetic (T1), every reply is answered once (T3, T4); the connectors follow `outcall` as
host 3.8 now has it; the tick bindings are settled (AC4); and section 11 is rewritten so that phase 3 can start
without another pass. Revision 6 answers the review of revision 5 finding by finding (rulings AI1 to AI4): the
exact lines of the scope file the lead adds before phase 3 (section 4.8), a package directory name unique across the
application (D50), Front's table in `systems/front/system`, parity that compares the folded state after every case
(D18), the caller rules of `caller.c` exactly (4.3), a lake that never prints the last group, a removal order that
builds at every step, the connector polls in the idle figure, and phase 3's rounds checked again. The last section
lists where each item is handled.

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
| Old modules that react to the tick | 11: `keysync` (now host code), `payreq`, `monthcheck`, `d1sync`, `icashsync`, `invoices`, `resv`, `contracts`, `shifts`, `vivasync`, and `root/app` | `grep -l CLUB_TICK` outside tests |
| Old time fields in sync states | `d1sync` 9, `icashsync` 16, `vivasync` 16 `*_utc` fields (due times, retries, marks, windows) | the three `*sync.h` |

The old log holds only `DURABLE` facts and `club.called` (person, toolset, tool, wall time), which `root` writes
before the facts of every writing call and links to them through `corr`. Requests, reads, replies, ticks, sync
state and outside answers are not stored.

## 1. Decisions

In the last column, rulings come before the semicolon and review findings after it (C from
`review-consistency.md`, M and m from `review-host.md`); "host" points into `host.md`, "runtime" into `runtime.md`.

| # | Point | Choice | Settles |
|---|---|---|---|
| D1 | Paths | Systems `systems/{venue,money,outside,front}/<subsystem>/<module>`; system-scope modules `systems/<S>/shared/<module>`; system declaration `systems/<S>/system` (Front's tool table included, AI3); foreign catalog `systems/<S>/foreign`; the application `apps/club/app` (declaration, routes, template `evhost_config`, root bindings, wiring test) and `apps/club/clubd` (binary). Every module directory's last name is unique (D50). The club application and its four system roots are declared in `tools/evscopes.toml` once, by the lead, before phase 3, with the lines of 4.8 (AI2); no port task edits that file. `systems/club` is not edited before phase 6 | G8, G9, G12, AI2, AI3; C14, C22 |
| D2 | Old and new side by side | No bridge. New systems are built behind their borders; the old binary stays untouched and is the oracle until phase 6 (section 5) | C22 |
| D3 | Catalogs first | Every catalog of a system, and its foreign catalog, is locked before any module that emits or folds its entries. All Venue, Front `notify` and Money catalogs are locked in the first round of phase 4 | the Venue–Money cycle |
| D4 | Order | Phase 3: `people` and `reservations` (Venue) with the Venue and Front composition. Phase 4: rest of Venue, Front `notify`, Money, Outside (section 3). The key fetch is host code (`signin.fetch`, host T566), built in phase 2 | K7, frame §4, S2 |
| D5 | Reads inside a system | A module reads the selectors of its own subsystem and the system-scope selectors of its system, nothing else. A state that another subsystem of the same system reads lives in a system-scope module, folded from its owner's external events; the owner's own modules read it there too, so it is folded once | F1, F2; C5 |
| D6 | Reads across systems | A copy of another system's state is a system-scope selector over that system's external events arriving on a link. Where the reader needs a computed figure, the owner publishes the figure as an external event computed by its own code. No `copies` directories | F3; C5 |
| D7 | Shape of a subsystem | A catalog directory (entries, lock, lock test and the tool declaration rows), domain modules (state and handlers), one pure `ask` module per tool group, view modules, and the generic instances of `host.md` (`declare.rows`, `call.unwrap_<n>`; `outcall.queue` where the subsystem calls out; no timer module). A tool subsystem of Front itself (`notify`) has no generic instance: its `ask` (`notify_ask`) handles `mcp`'s `call.request_4`, its view (`notify_view`) emits `mcp`'s `call.reply`, its tool rows are in Front's table (host D36). At most 20 instances, generic ones counted; at most 5 subsystems per system (section 4.5). Every module carries the tests of section 4.2 for the rules that apply to it | K1, K8, F4, T1, AE1, AE5; C20 |
| D8 | The request chain | Front's `mcpserve.serve` emits the envelope `call.request_<n>`, routed into system `n`'s foreign kind (host D36); each tool subsystem's `call.unwrap_<n>` keeps its own address and re-emits it as `call.asked`, one kind per subsystem (raw arguments in the tail); the `ask` module checks the arguments in the old order and emits the typed request, or the closing `<sub>.answered` with the argument error. The domain handler emits facts and then `<sub>.answered`. A read goes from `ask` straight to `answered`. The view renders on `answered` only and emits one `call.reply`. Every typed request and every `answered` starts with `call_request`; every chain ends in exactly one `answered`, which carries the request fields the view prints. The whole chain runs in the one step of the routed envelope, so a tool subsystem holds no conversation for a call: a refused step drops every output, and Front answers the client from the refusal routed back (host D26, 6.4) | G3, G6, K1, K5, N6, AE1; C6 |
| D9 | Multi-command tools | What a tool did with several `club_submit` calls becomes one request; the handler reproduces every partial outcome (an email set, then a rename refused) | architecture §12.2 |
| D10 | Text in events | Text-part sequences and staged lists (`shifts.defaults_staged`) become the tail of one event. Split facts that each answer one command (`pos.item_set`/`pos.item_named`, `cal.event_set`/`cal.event_named`, `wallet.beneficiary_set`/`_named`) stay separate | owner's rule on text parts |
| D11 | Time | Time follows the chain: a driver input (and `rt.started`) is stamped from the wall clock; a step started by a routed record keeps its origin's `time_us`, so a call carries its admission time in the head of every event of its chain, in every system. Payloads keep a time field only where the time is data; every "when this happened" field goes, and handlers and folds read `head->time_us` instead (section 4.10). Time within a stream is not monotonic and nothing assumes it is. A step whose time is unknown (`INT64_MIN`) sets nothing from it and decides nothing that needs it; a tick of unknown time still counts its seconds (host D18) | N1, AE2 |
| D12 | Text that did not fit | A record whose text could not be stored keeps a `text_missing` mark and the view prints the old words | I (port 4) |
| D13 | Notification dedupe | A raising module keeps its own raised and pending set: the fold of its own `notify.raise` marks the (kind, subject) pending and keeps the record's `seq` (AE6). The folds of Front's `notify.opened` and `notify.rejected`, which it owes no answer, end the pending mark (D38: an end where nothing is owed): `opened` marks the pair raised; `rejected` leaves it unraised, so the watch of a later tick raises it again if its condition still holds, as today's raisers do when `notify_raised` finds nothing. A routed refusal of the raise is answered by the module's own `<sub>.raise_refused {kind, subject}`, whose fold ends the pending mark the same way; the handler emits nothing else (D40) | I (port 5), AE1, AE6; review 14 |
| D14 | Sync state | The three sync modules (`icash`, `d1`, `viva`) fold `rt.started` and reset on it, as today, with one exception that ruling W2 forces: the calls they asked for and have no `outcall.done` for are kept, because `outcall.queue` keeps a queued want across a restart and answers every want exactly once (`UNKNOWN` in the `rt.started` step for a call in flight, the real outcome later for a want still queued). So a write queued before a restart is matched to its done and never sent twice by the sync's own retry | R5, J5, W2 |
| D15 | Shared helpers | Format checks used outside argument reading (`wallet_iban_ok`, `wallet_id_from_text`, `invoices_eik_valid`) are `argcode_iban_valid`, `argtext_wallet_id_valid` and `argcode_eik_valid` of `lib/view/argcode` and `argtext`; `invoices_to_euro` becomes `lib/fmt/euro` | K3; host 11.3 |
| D16 | Converter | Offline C under `tools/convert/`: a frame and one mapping module per system; it writes the imported range of `runtime.md` §10.3, deliveries in a later group, and `imported_call` entries in named subsystem catalogs (section 7). The vendored old payload structs carry the prefix `old_` (`old_people_add_t`), so a mapping may link new code (7.2, night figures) without a clash | C17; review 21 |
| D17 | State equivalence | Canonical dumps of the old slices and the new selectors, compared line for line; every new selector is classified as compared, derived from old state, or starting empty, and a selector in no class stops the dump (7.3); plus read sweeps | review 13 |
| D18 | Parity (AI4) | Twin runners in simulation, two separate programs; a case passes when every reply is byte-identical AND, after the case, the old runner's log and the new runner's file dump equal on every compared and derived selector of 7.3 (section 6). An accepted difference is an exact (case, step or dump line, old bytes, new bytes) entry, never a pattern | AI4; review 4, 19, 20 |
| D19 | Lake | A small C printer that reads committed groups through `rawfile`, and a conversion to Parquet by DuckDB outside the server; no Parquet writer by hand (section 8) | C9, I (port 3); C18 |
| D20 | `sync` family | A fourth Outside subsystem `sync` holds its `ask` and view; statuses reach it through the system-scope selector `outside.status`, the key fetch's as `signin.fetch_status` with its times from the heads; `sync.run` asks for a key fetch with `signin.fetch_now` (host 3.7), which `signin.fetch`'s pace folds as a want, and marks each connector's pull wanted through `sync.run_wanted`, which each sync module folds (a fold-only bind to another subsystem's kind) | S2 |
| D21 | Caller to person | `host.md`'s caller conversation, unchanged (host 3.5, 11.6). The `people` handler answers `caller.ask` in its step and emits `caller.known` and `caller.gone` on every email change; it re-sends the directory after every start, 64 at a time, one batch per tick (section 4.3) | G5, J6, N7; C7, M2 |
| D22 | Mirror inputs | The fed subsystem owns the input kinds (`cal.put_event`, `resv.put`, `sales.put_receipt`, `pos.put_item`, `cardpay.put_sale`, `wallet.put_txn` …). Outside lists them in its foreign catalog and emits them; a route delivers them; the fed subsystem's handler does the work | runtime §4.6 |
| D23 | Clock | One `clock.tick` binding per subsystem with an instance that handles `clock.tick` (D42), pushed once a second by the clock driver. No timer module: every deadline is a count of seconds left (D39). The old extra tick after every writing request is dropped; watchers and connectors react at the next second | G10, N5, P Q5, AC4, AE2 |
| D24 | Ported tests | Every old test case of a moved module is ported with its name and its expected strings | |
| D25 | Large outside answers | Parsed as a walk of bounded steps: the answer body is a blob (`to_blob`); the first slice runs in the `outcall.answered` step, each next one in a `clock.tick` step (a continuation handled in its own cascade would be a `cascade-cycle`); the walk is opened by the fold of the parse module's own first `<sub>.parse_next` and closed by the fold of its own `outcall.result`; each step emits at most 64 records of a kind and reads one blob window. A walk is at most 13 slices, so its result comes within `outcall`'s 35 seconds (section 4.7). A walk open at `rt.started` is dropped: the queue has already answered its call `UNKNOWN` | G11, AC5, AE1; C16 |
| D26 | Outgoing effects | Every connector operation is classified (J10) with its handler for an unknown outcome (section 4.7). `outcall` repeats nothing (`attempts_max` 1 for every club operation, host 11.8); an effect whose outcome is unknown (`UNKNOWN`, `LOST`, or a failure after `exchanged` 1) is never repeated by the sync module on its own: it asks first where the class says so and repeats only an operation that is safe to repeat (V1). An `outcall.request` delivered again is never sent: it comes back as `UNKNOWN` and the same handler applies. Connector arguments stay 56 bytes | J10, J11, M2, V1, W2; M6, M7 |
| D27 | Order | Nothing relies on an order beyond `runtime.md` §9.1: round robin over systems, and inside a system link and inbox alternate. A copy is not guaranteed to be updated before the next tick | D4, D5, M7; C15 |
| D28 | Arguments | Checked in the subsystem by `ask` modules, in today's order and with today's texts, through `lib/view/args`. A check that reads state stays where it is today: in `ask` when the old tool looked it up, in the handler when the old event module refused the command. The `ask` module builds the error text and carries it in `answered` | K1–K5; C6, M10 |
| D29 | Reply size | Each view keeps its tool's text budget (`*_TEXT_BUDGET` = 24,000 in seven tool modules) and its "more" line under the 32,768-byte cap of `lib/view/rows`, so `call.reply` never overflows | C28, J15 |
| D30 | Task ids | Ranges of ruling H3; one module per task; related tasks share a number told apart by a letter (`T603a`); each lettered task is one module, one worktree, one branch | H3, H4, N2 |
| D31 | Removal tasks | Each removal task deletes one dependency layer, so the tree builds after every merge (section 9) | N3 |
| D32 | Phase 3 | 32 tasks (section 11.1), all needed again in phase 4: revision 5's 30, the key fixture (T600e) and the basename check (T600f) | N4, P Q4, S2; review 2, 9 |
| D33 | Ranges | Each bounded field's range is set from what the old code accepts and may only widen. A value a fold or handler uses as an index, a size or a count is bounds-checked in code (D41), and every module's fuzz target folds stored records with extreme values first and then delivers. Where old data lies outside a range, the range is widened before conversion; data is never changed | M3, O, T1 |
| D34 | Entry names | This file writes entries with the old event family as prefix (`cal.*`, `resv.*`, `sales.*` …) so that each can be found in the old code. In the catalogs an own entry is `<subsystem>.<word>` (`runtime.md` 6.3): where the family is the subsystem's only old event module the family is replaced by the subsystem (`cal.event_set` → `calendar.event_set`, `resv.put` → `reservations.put`, `requests.opened` → `feedback.opened`; `pos.*`, `people.*`, `notify.*`, `invoices.*` unchanged); otherwise the family becomes the first word (`sales.night_figures` → `money.sales_night_figures`, `shifts.row_set` → `staff.shifts_row_set`, `cardpay.sale_set` → `bank.cardpay_sale_set`, `fiscal.device_set` → `books.fiscal_device_set`). Library entries keep their library's name | runtime 6.3 |
| D35 | One `answered` per view | A subsystem with one view has `<sub>.answered`; one with several has one kind per view (`staff.answered_shifts`, `staff.answered_report`, `staff.answered_records`), each handled by its view alone. The static step bound then counts one `call.reply` per answer path, not one per view | runtime 7.2 |
| D36 | Module names | A module name is unique within a system, across its subsystems and its system scope. Money's subsystem `money` has modules `sales` and `ledger` (`money.sales`, `money.ledger`), so the Money shared modules are `money.sales_shared` and `money.ledger_shared`. No other system has a subsystem named like itself. A module's name is not its directory: the directory, which gives the C prefix, follows D50 (`people.ask` lives in `people_ask`) | S3, AI3 |
| D37 | Budgets | Inboxes as `host.md` 7.3 (`inbox_inputs` 4 each); step budgets Front 1 MiB, Outside 2 MiB, Venue 4 MiB, Money 8 MiB (`decisions.md`); the marks with the saved cut of ruling AA2 are host 7.3's: `F` 24,199,472, `S` 32,596,312, `D` 62,914,560, `P` 95,510,872 bytes (91.1 MiB) | S1, Q6, AA2 |
| D38 | Conversations (AE1, AE4) | A module changes the state of a conversation (opens, advances or closes it, or decides what a later input is answered) only in folds of records emitted by its own subsystem in a step: its own records and those of sibling instances of the same cascade, which a refused step drops together. The fold of the step's input, which a refused step keeps, records only that the input was seen; it may end a conversation only where nothing is owed in answer to that input (host 3.11). Every conversation of the port, with the records that open and close it, is in the table of 4.5; each module that holds one carries `a_refused_step_leaves_the_conversation_open` (runtime 4.8 item 11) | AE1, AE4, T5 |
| D39 | Deadlines (AE2, AF1) | Every deadline, hold, retry, back-off, period, give-up and age of a ported module is a count of seconds in the module's state, set by the fold of the module's own record and lowered (or, for an age, raised) by `1 + missed` in the fold of every `clock.tick`, saturating; the wait ends in the tick step whose count reaches its end, judged by the handler with the same function (host D18). No decision compares two wall-clock stamps. A comparison of the step's time with a time that is data, never a deadline, stays as today, as AF1 keeps a token's `exp` and `nbf`: the local day or night of a tick, an event's or shift's start and end, a pull window into an outside system's history, a mark in that history. Section 4.10 classifies every old time comparison | AE2, AF1 |
| D40 | Forwards across a border (AE5, AE6) | A record is a forward when the receiving system does the work in the handler of the routed record (the step that takes it), so that a refused step there loses the work: `notify.raise` (to Front's `alerts`), and Outside's mirror inputs and push results (to Venue and Money). The forwarding module folds its own forwarded record and keeps its `seq` under the request its payload names; it handles the routed `rt.step_refused` (kind 0, after T516c), checks `origin_system` against `ev_view_system`, and completes the conversation once, forwarding nothing in answer (the T516c note: a forward in answer to a refusal is the ping-pong T3 and T4 forbid). Raisers emit their own `<sub>.raise_refused` and the next tick's watch raises again if its condition holds (D13); connectors apply the operation's unknown-outcome handler, which only folds marks and plans a later pull or push. A fact routed to a copy (D6) is not a forward: the copy folds it, and the fold of a refused step's input still runs (AE4), so nothing is lost and the sender handles no refusal. A walk's puts are remembered as the range of their own `seq`s (section 4.7, D25) | AE5, AE6, T3 |
| D41 | Values from state and replies (T1, T3, T4) | A handler or fold checks every value it reads from state or from an event before it uses it as an index, a size or a count and before arithmetic, so no signed operation overflows and no unsigned one wraps unnoticed; counts floor at 0 and saturate (T2). Every handler of a reply from another system or a driver has a branch for a value it does not know that still completes the conversation (T3), and answers a reply only when its conversation is open (T4). Section 4.2 names the tests | T1, T2, T3, T4 |
| D42 | Tick bindings (AC4) | A `clock.tick` kind belongs to one subsystem (the `clock` library listed by its catalog) and no handler binds across subsystems (host D36), so each subsystem with an instance that handles `clock.tick` has its own binding, and no other subsystem has one (an input nobody handles is `event-without-subscriber` in strict mode): Venue 5 (every tool subsystem has `declare.rows`), Money 5, Outside 4 (`icash`, `d1`, `viva`, `sync`), Front 1 (`mcp`; `notify` handles no tick): 15 in all, 15 tick records a second. In phase 3: Venue 2 (`people`, `reservations`; calendar's catalog lists `clock` but has no instance yet), Front 1. Revision 4's "one tick input per system" is withdrawn; host 7.3's per-subsystem rows stand. With `inbox_inputs` 4, a fifth tick of Venue or Money waits one loop turn with its `missed` count (host 4.1, ruling W6) | AC4, W6 |
| D43 | User texts in replies (T541b, T541c) | A view writes a user's text with the cell its old tool's helper matches byte for byte: `rows_text_spaced` (tag 7) for `resvtool_put_value`; `rows_text_masked` (tag 8) rule `ROWS_MASK_SPACE` for `postool_put_text` and `caltool_put_plain`, rule `ROWS_MASK_QUESTION` for `shifttool_put_shown`; `rows_text` for every other tool. A view task whose tool writes a byte differently from all of these stops and reports; it adds no cell kind | T541b note, W1 |
| D44 | A tool name is declared once (T556 note, T542b) | The first declarer of a tool name owns it in `endpoints.table`, so a mis-declared table would send calls to the wrong subsystem. `club_wiring_test` (T605f and each `apps/club/app` task after it) passes every table of the application, each `declare.rows` instance's `declare.table` and Front's, to `declare_tables_check` (`lib/view/declare`, T542b, host 4.7 "Across the tables of an application"), with the test `every_tool_is_declared_once_and_run_by_one_action`: `DECLARE_OK`, so no tool name is in two tables (`DECLARE_E_SHARED`) and every tool is run by exactly one action and every action names a declared tool (`DECLARE_E_UNRUN`). With D45 this holds at every port step, since Front's table holds the actions of the subsystems that exist and no other | T556 note, T542b |
| D45 | Front's table and bindings grow by step | Front's table lives in `systems/front/system/`, beside the `declare.rows` instance whose `initial` it is, as host 5.5 puts the demo's in `systems/demo_front/system` (AI3: a table is not a module; under `systems/front/mcp/` the border check would take it for a module without glue, `evborders.py` lines 109-117 and 700-710). It holds the family and action rows of the subsystems that exist, plus the server and `/mcp` endpoint rows. Every task on that path is one chain: T605d (people, reservations), T605e (Front's declaration), T619a (Venue's other families), T634b (notifications), T650d (Money's families), T676d (sync). `mcpserve.serve`'s open slot `n - 1` is bound to `call.request_<n>` only once system `n` exists, since an emitted kind with no route is `event-without-subscriber` (finding 22): T605e binds Venue's, T634b Front's own (`notify`), T650d Money's, T676d Outside's | D33 host, D36 host, finding 22, AI3 |
| D46 | Blobs (AC5, V2) | Only the parse modules read blobs, one window per handler call (the page of the walk). No ported module writes a blob stream: the HTTPS driver stores a `to_blob` answer itself, so no port module owns an `io.blob_stored` wait (host 3.11's last row has no member in this wave) | AC3, AC5, V2 |
| D47 | What of an outside answer is stored (X, AB, AE3) | Connectors see only what the HTTPS driver stores: the body (inline or a blob) and the plain fields of capture rules, each searched for a run shared with a held secret or a form the driver sent; on a hit the outcome is `BAD_ANSWER` with the status where the record has a field for it and nothing of the body. A connector treats that `BAD_ANSWER` by its operation's class (4.7). No secret and no derived credential is in any event or any connector state | X1–X3, AB1–AB4, AE3, J2, J12 |
| D48 | `call.unwrap_<n>` (T558, AF2) | Venue uses `call_module` (unwrap 1), Money `call_2_module`, Outside `call_3_module` (the names after T558b, AP2; each in its own checked glue file `src/call_glue_<n>.c`). A malformed envelope is dropped and Front answers at its 100 seconds (AF2) | T558 note, AF2 |
| D49 | What a fold may know (AD1) | A fold of a ported module reads its own selector's part, the record's head and payload, nothing else. A value a decision needs (an own address, a configured limit) is a field of the folded part set from the instance's `initial` object and checked by the system's wiring test; a decision a handler and a fold share is one function of (part, record) over one selector | AD1 |
| D50 | Package directory names (AI3) | The border check takes a module's C prefix `<m>` from its directory's last name: the glue file `src/<m>_glue.c` and the external symbols `<m>_module`, `<m>_emit_*`, `<m>_read_*`, `<m>_on_*` the type `<m>_state` and the slot constants `<M>_SLOT_*` (`evborders.py` lines 471-497, 600-618, 700-710), and the application is one link. So every module, shared and generic package that one application links has a last name of its own: a domain module keeps its old word where no other package has it (`people`, `resv`, `cal`, `shifts`, `invoices`; a domain module may share its subsystem's name, as the merged demo's `systems/demo_kiosk/desk/desk` does); an `ask` or view module is `<subsystem>_ask`, `<subsystem>_view` (host 5.1's `people_ask`), or keeps its unique group name (`ask_shifts`, `view_report`); a shared module is its name with `_` for the dot (`venue.people` in `systems/venue/shared/venue_people`); a connector module is `<connector>_<role>` (`icash_sync`, `d1_parse`). No module takes the name of a library (`call`, `caller`, `clock`, `declare`, `endpoints`, `http`, `io`, `mcpserve`, `outcall`, `signin`, `roll`). Catalog, foreign and system packages are not modules and keep `catalog`, `foreign`, `system`; a catalog's name follows its subsystem directory (`venue.people` in `systems/venue/people/catalog`, `evlock.py` lines 921-933). A catalog's C names are `<subsystem>_<entry word>` (its payload types and `_entry` objects) and `<subsystem>_catalog`; a module's are `<m>_module`, `<m>_state`, `<m>_<selector>` (the part's type, as the demo's `counter_totals`), `<m>_emit_*`, `<m>_read_*`, `<m>_on_*`, `<m>_<selector>_on_*` and `<M>_SLOT_*`. They meet only where a module's last name is its subsystem's (`people`, `invoices`) and an entry word is `module`, `state` or a selector's name, or begins with `emit_`, `read_`, `on_` or `<selector>_on_`; or where a module is `<subsystem>_<word>` and an entry word begins with `<word>_`. No entry named in this file does (`people.seed_next` against the selector `seed` gives `people_seed_next` and `people_seed`, two names); every catalog task checks its entry words against the module names of its subsystem. Checked for every module path of section 11: 89 last names, none twice, none a library's or another subsystem's name. T600f adds the finding `module-basename-twice` to `tools/evborders.py`, so a clash stops at the merge check, not at a link | AI3; review 2 |

## 2. The dependency map

### 2.1 Reads inside one system, now system-scope selectors

The old `reads` arrays and selector calls inside a target system (inventory §6a, §6b) become reads of these
system-scope modules (name `<system>.<word>`, directory `systems/<S>/shared/<system>_<word>` by D50:
`systems/venue/shared/venue_people`, `systems/money/shared/money_sales_shared`, `systems/outside/shared/outside_venue`,
`systems/front/shared/front_people`). At most 8 per system
(`runtime.md` §12.1); none counts as a subsystem. A copy of another system's facts (D6) folds a refused step's input
like any input (AE4), so a fact is never lost to a refused step in the copying system; each copy task has the test
`a_refused_step_still_copies_the_fact`.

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
| Outside | `outside.status` | each connector's own status records (`<sub>.started`, `<sub>.ended`); Front's `signin.fetch_status` (copy; one record when a fetch starts and one when it ends, its time taken from the head, host D32; Outside's `sync` catalog lists the `signin` library) | each adapter's `status()` | sync |
| Front | `front.people` | Venue's people facts (copy) | `people_name` in `alerttool` | notify |

Inside one subsystem nothing changes in form: `shifts` and `contracts` are both in `staff`; `sales`, `forecast` and
`ledger` in `money`; `bankbook`, `recon`, `fiscal`, `monthend` and `monthcheck` in `books`. The pure helpers
`invoices_to_euro`, `invoices_eik_valid`, `wallet_iban_ok` and `wallet_id_from_text` become library functions (D15).

### 2.2 Across a system border

28 module pairs (inventory §14). Each row says how it is resolved: a copy (D6), a route into an owned input kind
(D22), or a published figure; the last column says whether the record is a forward whose refusal the sender handles
(D40).

| # | Reader | Owner | What it reads or sends | Resolution | Forward (D40) |
|---|---|---|---|---|---|
| 1 | Venue `contracts` (watch, coverage) | Money `sales` | night figures, registers, split, final flag | Money's `sales` publishes `sales.night_figures` (new, computed by its own code when a night changes); route to Venue; `venue.money` | no: a copy |
| 2 | Venue `labourtool` | Money `fiscal` | `fiscal_active`, `fiscal_device` | `fiscal.device_set` external; route to Venue; `venue.money` | no |
| 3 | Venue `labourtool` | Money `sales` | the slice through `contracts_coverage` | as row 1 | no |
| 4 | Venue `contracts` (watch) | Front `notify` | raise | `notify.raise` in Venue's foreign catalog, routed to Front; `notify.opened`/`rejected` routed back; D13 | yes: `staff.labourwatch` (answers a routed refusal with its own `staff.raise_refused`, D13) |
| 5 | Money `moneytool` | Venue `calendar` | events of a night | `cal.*` facts routed to Money; `money.venue` | no |
| 6 | Money `monthcheck` | Venue `shifts` | `shifts_events_between`, `shifts_view` | `shifts.row_set`, `row_dropped`, `event_frozen` routed to Money; `money.venue` | no |
| 7 | Money `closetool` | Venue `calendar`, `shifts`, `people` | through `monthcheck_check`; names | rows 5, 6, 8 | no |
| 8 | Money `booktool` | Venue `people` | by email, exists, name | `people.added`, `named`, `email_set`, `removed` routed to Money; `money.venue` | no |
| 9 | Money `banktool` | Venue `people` | names | row 8 | no |
| 10 | Money `invtool` | Venue `people` | names | row 8 | no |
| 11 | Money `ledgertool` | Venue `people` | names | row 8 | no |
| 12 | Money `payreq` (watch) | Front `notify` | raise | as row 4 | yes: `bank.payreq` |
| 13 | Money `invoices` (tick) | Front `notify` | raise | as row 4 | yes: `invoices.watch` |
| 14 | Money `monthcheck` (watch) | Front `notify` | raise | as row 4 | yes: `books.monthcheck` |
| 15 | Outside `d1sync` | Venue `calendar` | nights and series to pull | `cal.*` routed to Outside; `outside.venue` | no |
| 16 | Outside `d1sync`, `d1wire` build | Venue `reservations` | waiting changes, ids, counts, `resv_valid` | `resv.requested`, `applied`, `failed`, `change_forgotten`, `set`, `removed` routed to Outside; `outside.venue` (with `resv_valid` as its read function) | no: Outside acts from its copy at a tick |
| 17 | Outside `d1wire` parse | Venue `calendar`, `reservations` | issues `CAL_PUT_*`, `CAL_DROP_*`, `RESV_PUT*`, `RESV_DROP`, `RESV_APPLY`, `RESV_FAIL` | Venue-owned input kinds, listed in Outside's foreign catalog, routed to Venue (D22); texts in the tail of `resv.put` | yes: `d1.parse` (puts), `d1.sync` (apply, fail) |
| 18 | Outside `icashsync`, `vivasync` | Venue `calendar` | events between | row 15 | no |
| 19 | Outside `icashsync`, `icashwire` build | Money `pos` | waiting changes, categories, groups | `pos.change_*`, `pos.category_*`, `pos.group_*` routed to Outside; `outside.money` | no |
| 20 | Outside `icashsync`, `icashwire` | Money `sales` | open receipts, receipt, taken-up-to | `sales.receipt_set`, `sales.taken_up_to` routed to Outside; `outside.money` | no |
| 21 | Outside `icashwire` parse | Money `pos`, `sales` | issues `POS_PUT_*`, `POS_PULL_COMPLETE`, `POS_CHANGE_*`, `POS_CATEGORY_*`, `SALES_PUT_*` | Money-owned input kinds via Outside's foreign catalog (D22) | yes: `icash.parse_menu`, `icash.parse_receipts` (puts), `icash.sync` (change and category results) |
| 22 | Outside `vivasync` | Money `cardpay`, `wallet` | newest times, primary wallet | `cardpay.sale_set`, `taken_up_to`, `wallet.txn_set`, `balance_set` routed to Outside; `outside.money` | no |
| 23 | Outside `vivawire` parse | Money `bank` | issues `CARDPAY_PUT_*`, `WALLET_PUT_*`; `wallet_iban_ok`, `wallet_id_from_text` | Money-owned input kinds (D22); `argcode_iban_valid`, `argtext_wallet_id_valid` (D15) | yes: `viva.parse` |
| 24 | Outside `vivasync` | Front `notify` | raise "adapter failing" | as row 4 | yes: `viva.sync` |
| 25 | Front `root/app` caller | Venue `people` | by email, count, email check; `PEOPLE_ADD` | `host.md`'s `caller.*` conversation (D21) | Front's: `mcpserve` handles the refusal of `caller.ask` (host 3.11) |
| 26 | Front `alerttool` | Venue `people` | names | people facts routed to Front; `front.people` | no |
| 27 | Front `root/synctool` | Outside, Front `access` (now host `signin.fetch`) | each adapter's status | the view moves to `systems/outside/sync/sync_view`; Front's `signin.fetch_status` routed to Outside; `outside.status` | no |
| 28 | Front `root/app` (sync now) | Outside, Front `access` (now host `signin.fetch`) | `CLUB_SYNC_NOW` | `sync.run` in Outside; `signin.fetch_now` routed to Front's `mcp` (host 3.7), folded there as a want | no: Front's pace folds it |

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
6.4). Front's own `notify` gets no route: its `notify_ask` handles `mcp`'s `call.request_4` (host D36). A refused step's
`rt.step_refused` is routed back to the system its `origin_system` names by the runtime, with no declared route
(runtime 9.4). The route table lives in `apps/club/app` and grows with each system (section 4.8); it stays under the
256 routes of `runtime.md` 12.1. In phase 3 it holds only Front ↔ Venue: `call.request_1`, `endpoints.verdict`,
`caller.ask` one way, `call.reply`, `declare.row`, `caller.known`, `caller.gone`, `caller.refused` the other.

## 3. The order of the port

| Step | Phase | What | Needs before it starts |
|---|---|---|---|
| 1 | 3 | `people` and `reservations`; the calendar catalog and `venue.calendar` (the calendar subsystem declared with no instance); the Venue and Front composition with `apps/club`; the twin runners; the converter frame and its Venue mapping (calendar, people, reservations); the dumps; the measurement | the runtime and host tasks each phase 3 task names (section 11.1), not the whole phase 2 exit |
| 2 | 4 | Catalog round: every Venue, Front `notify` and Money catalog, and the foreign catalogs they need | step 1 measured, the lead's go |
| 3 | 4 | Venue: calendar, staff, feedback, `venue.money` | step 2 |
| 4 | 4 | Front: `notify`, `front.people` | step 2 |
| 5 | 4 | Money: money, pos, bank, invoices, books | steps 3 and 4 |
| 6 | 4 | Outside: icash, d1, viva, sync, the full parity | steps 3 and 5; host's HTTPS client (T550), outgoing calls (T560b), secrets, blobs (T548b), `T558b` |
| 7 | 5 | Full-size conversion, read sweeps, lake | step 6 |
| 8 | 6 | Removal | phase 5 exit, the owner's agreement |

| Port of | Must exist first |
|---|---|
| any subsystem | its catalog locked; every external entry it folds or emits locked in its owner's catalog (stand-ins in tests are scripted events of those entries) |
| a module that reads a shared selector | that shared module |
| a raiser (`labourwatch`, `payreq`, invoices `watch`, `monthcheck`, viva `sync`) | `notify.raise`, `notify.opened`, `notify.rejected` locked; `notify` ported before its family's end-to-end parity |
| `staff` | `sales.night_figures` and `fiscal.device_set` locked (step 2) |
| Outside | the input kinds it emits and the facts it copies, ported in Venue and Money |
| a step's parity | its families in Front's table (D45) and `mcpserve.serve`'s slot for its system bound |

A step ends when every task in it is merged, its families pass the twin runner, its mappings pass on the synthetic
logs, and the border check reports no dependency across the system's border other than external events.

## 4. The recipe for one subsystem

### 4.1 What a subsystem is made of

| Part | Path | Content |
|---|---|---|
| catalog | `systems/<S>/<sub>/catalog/` | entries (fixed part at most 256 bytes, at most one tail), lock file with its range lines (D33), lock test, and the tool declaration rows: each tool's name, title, description, input schema and annotations, byte for byte as today (K4). The rows are the `initial` content of the subsystem's `declare.rows` instance (constant selector `declare.table`, host 11.5), with its own address (`declare.progress.own`, host 3.10). Lists the libraries `clock`, `call` (`call.asked`, `call.reply`), `declare` (`declare.row`) and those it uses; `call.request_<n>` and `endpoints.verdict` are in the system's foreign catalog (host 7.1, D36). Front's `notify` catalog has no tool rows: they are in Front's table |
| domain module | `systems/<S>/<sub>/<module>/` (a last name unique in the application, D50) | state of one old event module (or a part of it) and its handlers: typed requests, inputs, `clock.tick`, `rt.started`, and a routed `rt.step_refused` where it forwards (D40). Emits facts, rejections and `answered`; takes "when" from `head->time_us` (section 4.10); counts its deadlines in seconds (D39); checks every value from state or events (D41) |
| `ask` | `systems/<S>/<sub>/<sub>_ask/` (or a unique `ask_<group>`, D50) | handles `call.asked` for its tool rows: reads the raw arguments with `lib/view/args` and the format readers (host 11.3) in the old order, runs the state checks the old tool ran before submitting, emits the typed request or `answered` (bad arguments, refused, or read) |
| view | `systems/<S>/<sub>/<sub>_view/` (or a unique `view_<group>`, D50) | handles its own `answered` kind (D35): builds the reply text from `answered`, its own subsystem's state and shared selectors, emits one `call.reply` through `rows_prepare` and `rows_fill` (host 11.4), user texts with the cell of D43 |
| generic | instances in `systems/<S>/system` | `declare.rows` and `call.unwrap_<n>` (D48) in every tool subsystem of Venue, Money and Outside; `outcall.queue` in subsystems that call out (host 7.1); none in Front's `notify` (D7) |
| shared | `systems/<S>/shared/<system>_<word>/` | fold-only module, external entries only (D5, D6) |

The chain of one writing call, `people.update`, all in the step of the routed envelope (D8):

```
Front step   mcpserve.serve ─▶ call.request_1 (call_request: ticket, starts, address, args_bytes; args tail) ──route──▶
Venue step   call.request_1 (foreign kind) ─▶ call.unwrap_1 of each tool subsystem; people's keeps it ─▶ call.asked ─▶ people_ask ─▶ people.update | people.answered(bad args)
             people.update ─▶ people ─▶ email_set, named, rejected … ─▶ people.answered(outcome, fields)
             people.answered ─▶ people_view ─▶ call.reply ──route──▶ Front (mcpserve.reply)
```

Every record of the chain carries the Front step's `time_us`, the admission time (D11). A handler sees every state
as of the event before the one it handles, and the cascade is breadth first (`runtime.md` decision 1). `answered`
is always emitted last by the handler that decides the outcome, so when the view handles it every fact of the call
is folded. If any handler of the Venue step breaks its contract, the step is refused: the envelope is stored and
folded (only `call.unwrap_1`'s start mark folds anything of it), every output is dropped, and the refusal is routed
back to Front, which answers the client with today's internal-failure text at its next tick (host D26, 6.4).

**The six shapes of a conversation.** Every conversation of the port has one of these shapes; the table of 4.5
names each one with its records. "Own" means emitted by the subsystem in the step (D38).

| Shape | Example | Opened by the fold of | Closed by the fold of | After a refused step | Tests (beyond those of every module) |
|---|---|---|---|---|---|
| A. a tool call | every `ask`, domain handler and view | nothing: one step | nothing | outputs gone, Front answers the client | none beyond the ported cases |
| B. a continuation over ticks | `people.seed_next`, a parse walk, `resv`'s incomplete-text failures, `shifts`' freeze | the own continuation record (`people.seed_next {next}`) | the own record that reaches the end (`next` past the list) | the position stays; the next tick does the same batch again (each batch is idempotent) | `a_refused_step_leaves_the_conversation_open` (a refused tick, then the same batch at the next tick) |
| C. a forward with an answer from another system | a raise to Front; a mirror input or push result to Venue or Money | the own forwarded record, its `seq` kept (AE6) | the answer, folded as a mark when nothing is owed for it (`notify.opened`), or the own record that answers a routed refusal (`<sub>.unsure`, `<sub>.raise_refused`) | the forward is gone: the conversation is as before the step; a refusal in the other system comes back and is answered once | `a_refused_step_leaves_the_conversation_open`, `a_refusal_routed_back_is_answered`, `the_book_remembers_the_seq_of_its_own_<record>`, `a_second_refusal_for_the_same_forward_answers_nothing`, `a_refusal_from_another_system_number_answers_nothing`, T4's two |
| D. a fact to a copy | `resv.requested` to `outside.venue`, people facts to `money.venue` | (the copy's fold) | | the copy still folds the fact (AE4); the sender handles no refusal | in the copy: `a_refused_step_still_copies_the_fact` |
| E. an outbound change waiting for Outside | `resv`'s change, `pos`'s change | the own `resv.requested` | the own `resv.applied` or `resv.failed`, emitted on Outside's `resv.apply`, `resv.fail` | the change stays waiting; Outside, acting from its copy, pushes it at a later tick | `a_refused_step_leaves_the_conversation_open`, T4's two on the result inputs |
| F. a wait for a driver's answer through `outcall` | each sync module's calls | the own `<sub>.started` (with its `outcall.want`) | the own `<sub>.ended`, emitted on the queue's `outcall.done` | the call stays as it was; the queue's `LOST` count ends it | runtime 4.8 item 9's three with `outcall.done {UNKNOWN}`, `{LOST}` and a second done as answers; host 6.7's three clock tests; `a_refused_step_leaves_the_conversation_open`; `a_want_queued_at_a_restart_is_matched_to_its_done` (D14) |

### 4.2 Task template

| Field | Content |
|---|---|
| Id | `T6NN` plus a letter, from the ranges of section 11 |
| Paths | exactly one module directory, whose last name no other package of the application has (D50), its whole `tests/` directory included (ruling AG1: a ruled change of a mark breaks the module's own older tests, which the task then corrects, each changed expectation listed with old value, new value and the ruling it follows; no test is deleted); a module task may also hold the one catalog directory it needs (H4). A test file of another package that the change breaks joins the paths only by a ruling, as AG1 did for T525c |
| Depends on | tasks by id |
| Reads | the old module(s) it replaces, their README and tests; this file; `arguments.md` for an `ask`; the catalog; `runtime.md` 4.6 (the desk, the pattern of shapes C and the routed refusal) and 4.8 (the module author's checklist, items 1 to 12) |
| Tests | one test per public behaviour, named after it; the ported old cases keep their names; tests run on the bench kit (`runtime.md` 3.12: `evtest_kit_*`, `system_number` set to the module's system) and may link modules of the same subsystem, never of another (G7) |
| Modes | every test in release and under the sanitizers |
| Limits | frame §2: functions 20 lines, 4 parameters, nesting 3, complexity 10; files 500 lines; module 2,000 code lines; static memory; glue in the fixed shape of `runtime.md` §5.2; checked by `tools/evlimits.py` and `tools/wave5-check.sh` |
| Model | Opus for a parser (every `ask`, every connector `parse`), an access decision, a file format or money (H5: a module that computes or books money amounts); Sonnet otherwise |
| Done | all tests pass in both modes; the lead re-runs them, the tree, `tools/wave5-check.sh` and the module's fuzz target; the code line count goes into the task report |

**Rules every module task proves, and the tests it writes for them.** A row applies when its first column does;
the test names are the runtime's (`runtime.md` 4.8) with the module's own words where `<…>` stands.

| Applies to | Rule | Tests |
|---|---|---|
| every module | T1, D41: a value from state or an event is checked before use as an index, a size or a count and before arithmetic; counts floor at 0 and saturate (T2) | `stored_fold_outside_the_array_changes_nothing_in_a_full_state`; for each sum or difference of a stored value, `<operation>_on_a_stored_<value>_past_the_limit_is_refused` (both signs, under the sanitizers); a fuzz target that folds up to 12 stored records with extreme fields (`INT64_MAX`, `INT64_MIN`, one past each range, indices past each array) and only then delivers or folds one payload, `stored` on and off, its model in standard C |
| every module with a fold | AD1, D49: the fold reads its part and the record only | `refold_gives_the_same_state` (`evtest_kit_refold` after a run of deliveries and folds) |
| a module that holds a conversation (4.5) | AE1, D38: changed only by folds of own records | `a_refused_step_leaves_the_conversation_open` (runtime 4.8 item 11: a test-only instance in the bench's subsystem that refuses on one of the module's own emitted kinds, switched on for one `evtest_kit_step`; the state equals the state before except what the input's fold records; with the flag off the retry, or the next tick, completes the conversation as it would have) |
| a module that handles a reply from another system or a driver | T3, T4 | `a_reply_this_module_does_not_know_still_completes_the_conversation`, `a_repeated_reply_is_not_answered_again`, `a_reply_to_a_request_never_asked_is_not_answered`, `a_reply_after_a_stored_answer_is_not_answered`, `a_first_reply_for_an_open_request_is_answered` |
| a module that forwards (D40) | AE5, AE6 | `a_refusal_routed_back_is_answered` (forward with `evtest_kit_step`, read the forwarded record's `seq` from the outputs by kind, deliver an `rt.step_refused` naming it with `evtest_kit_deliver`, fold the delivery: one answer, the conversation closed), `the_book_remembers_the_seq_of_its_own_<record>`, `a_second_refusal_for_the_same_forward_answers_nothing`, `a_refusal_for_a_request_never_forwarded_answers_nothing` (a `seq` no book holds, and `origin_seq` 0), `a_refusal_from_another_system_number_answers_nothing`, `a_refusal_routed_back_forwards_nothing` (the handler's outputs hold no record routed out of the system, D40) |
| a module with a deadline or an age (D39) | AE2 | `a_wall_clock_set_back_does_not_delay_a_deadline`, `a_wall_clock_set_forward_does_not_end_one_early`, `a_long_stall_ends_every_deadline_at_the_first_tick`, `a_count_set_outside_a_tick_starts_at_the_next_tick` |
| a module that waits for a driver's answer (through `outcall`) | V1, W2, D14, D26 | `a_wait_open_at_a_restart_is_settled`, `a_wait_with_no_answer_ends_at_its_deadline`, `an_answer_after_the_wait_ended_changes_nothing` (answers `outcall.done {UNKNOWN}`, `{LOST}` and a second done), `a_want_queued_at_a_restart_is_matched_to_its_done`, `an_unknown_effect_is_never_repeated_on_its_own` |
| a module that compares the step's time with a data time (D39) | D11 | `a_step_older_than_the_last_is_handled`, `a_step_of_unknown_time_decides_nothing_that_needs_it` |
| a module that reads blobs (D46) | AC5 | `the_page_is_read_through_one_window_per_call`, `a_missing_blob_ends_the_walk_as_a_failed_read` |
| a copy (shared module of another system's facts) | AE4 | `a_refused_step_still_copies_the_fact` |
| a view | D43, D29 | `user_texts_are_written_as_<tool>_wrote_them` (every byte value 0 to 255 in a user text), `the_budget_line_appears_at_the_old_place` where the tool had a budget |

### 4.3 Worked example: `people` (phase 3)

**Old code.** `people/people` (555 code lines: 9 types, one fold, one reactor), `people/peopletool` (541: 4 actions),
`root/app/src/caller.c` (85: the caller lookup and the add at first sign-in).

**New parts.** Lines are estimates by the rule of section 4.6.

| Part | Path | Content | Lines |
|---|---|---|---|
| catalog | `systems/venue/people/catalog/` | entries below; tool rows of the 4 tools | 400 |
| `venue.people` | `systems/venue/shared/venue_people/` | the old `people_slice_t` fold (128 records) and `venue_people_by_email` (ASCII case-insensitive, no trim), `_exists`, `_active`, `_name`, `_email`, `_count` | 210 |
| `people.people` | `systems/venue/people/people/` (C prefix `people`, as the demo's `desk/desk`) | handlers of `people.add`, `update`, `remove`, `caller.ask`, `rt.started`, `clock.tick`; the selector `people.seed`; `people_email_ok`, today's shape check of an email (`people_value.c` lines 58-66) byte for byte, used by the caller rules and before every announcement | 510 |
| `people.ask` | `systems/venue/people/people_ask/` | the 4 actions | 200 |
| `people.view` | `systems/venue/people/people_view/` | every reply and refusal text of `peopletool_text.c` | 270 |
| generic | `declare.rows`, `call.unwrap_1` (`call_module`) | | host |

5 instances in the subsystem; slot 2 of Venue (calendar 1, people 2, reservations 3, staff 4, feedback 5, fixed from
phase 3 so that no kind moves later).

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
| `people.answered` | `call_request`, outcome (read, changed, unchanged, refused, bad arguments), reason, person, holder, given flags, `include_removed` (0..1, the list read's flag, host 5.1) | the argument error text; the request's email for an `EMAIL_TAKEN` refusal (G6); for outcome refused with reason 0, the module's internal-failure text (host 5.1's `people_ask_broken`) | internal |
| `people.seed_next` | next person index 0..128, `done` 0..1 | none | internal |
| `people.imported_call` | person, toolset, tool | none | internal (converter only, section 7) |
| listed libraries | `clock`, `call` (`call.asked`, `call.reply`), `declare` (`declare.row`), `caller` (`caller.ask`, `caller.known`, `caller.gone`, `caller.refused`); `call.request_1` and `endpoints.verdict` are in `systems/venue/foreign` | | host 3.3 to 3.5, 7.1, D36 |

**`ask` rules**, in the old order (arguments.md, people): the unknown-key check over the whole object first, with
the constant text per action (`unknown argument; the arguments are name and email`, …); then `name` (string,
trimmed, 1 to 64 bytes, `argtext_person_name`), `email` (string, trimmed, at most 64 bytes, empty means none, else
`argtext_person_email`), `person` (`args_u64`, 1 to 4294967295), `include_removed` (`args_bool`); for update, `give
name, email or both` after all three, by `args_fail`. A failure emits `people.answered` (bad arguments) with the exact
text. A read emits `people.answered` (read, `include_removed`). Host 5.1 is this module's shape.

**Handler rules**, from `people_react.c`, `people_react_add.c` and `peopletool_tools.c`:

- `add`: an active person holds the email (ASCII case-insensitive) → `rejected` `EMAIL_TAKEN` with the holder; 128
  people → `FULL`; else `added` (id = count + 1, the count checked below 128 before the addition, T1; an empty name
  means the email's local part, as `people_react_add.c` line 53). One request carries name and email even above 68
  bytes together (D9; Appendix B, 2).
- `update`: email first, as `set_email`: no person → `NO_PERSON`; removed → `REMOVED`; taken → `EMAIL_TAKEN`; same →
  nothing. A refusal stops. Then the name, as `rename`. A refused rename after a changed email is refused and the
  `email_set` stays (`submit_update`).
- `remove`: no person → `NO_PERSON`; removed → unchanged; else `removed`.
- `caller.ask` (D21, J6), answered in its own step, in the order of today's `caller.c` (`find_caller` and
  `add_caller`, lines 41-77):
  1. an active person holds the email (`venue_people_by_email`, ASCII case-insensitive) → `caller.known` with the
     holder and the ticket;
  2. `people_email_ok` fails (line 44) → `caller.refused` reason 1 (bad email);
  3. 128 people, removed ones counted (`people_count`, line 47) → reason 2 (full);
  4. the add's own limits, as `people_make_add` (`people_make.c` lines 18-23, line 50 of `caller.c`): name above 64
     bytes, email above 64, or the stored name (empty when it equals the email's local part) and the email together
     above 68 bytes (`PEOPLE_ADD_TEXT_BYTES`) → reason 1 (bad email). Only the reader caller, named `Invoice reader`
     (14 bytes), meets the last one, with an email above 54 bytes;
  5. else the add, decided by the same function as the `people.add` handler: a refusal → `people.rejected`
     (request kind caller) and `caller.refused` reason 3 (not added), as today's `PEOPLE_ADD` run stores its
     rejection; else `added` with the name the ask carries (the local part is stored empty, as today) and
     `caller.known` with the ticket's `conn`.

  Reasons 1 and 2 are decided before any add exists, as today (lines 44, 47 and 50 return before line 53 runs the
  command), so they store no `people.rejected` and the fold's `n_rejected` stays as the old one. Every
  `caller.refused` carries the email.
- Announcements (the `decisions.md` duty from T555): every `added` with an email and every `email_set` emits
  `caller.known` (`conn` 0) only for an email that passes `people_email_ok` and for which `venue_people_by_email`
  answers this person, so never for an email another active person holds (today's `EMAIL_TAKEN` makes that hold for
  every tool path; the check guards the re-send over converted data); an `email_set` to an empty or invalid email, and
  every `removed`, emits `caller.gone` for the old email, so Front never keeps an email the person no longer has.
- The directory re-send (N7, shape B): the fold of `rt.started` sets `people.seed` to `{next 0, done 0}`, the open
  state of the re-send (a start is owed nothing, and every module resets at it); the `rt.started` handler emits
  `caller.known` (`conn` 0) for the first 64 active people whose email passes the announcement check and its own
  `people.seed_next {next, done}`, whose fold stores the position. Each `clock.tick` handler with `done` 0 sends the
  next batch of at most 64 from `next` and emits `people.seed_next` again; a `next` read from state above 128 sends
  nothing and emits `done` 1 (T1). A handler of `people.seed_next` would be a cascade cycle, hence the tick. 128
  people take the start step and one tick. The directory is re-sent after every start, also when Front is new next
  to an existing `people` state (M2 point 3). A refused start step leaves `{0, 0}` and the first tick sends from 0; a
  refused tick step leaves `next` as it was and the next tick sends the same batch; `caller.known` is idempotent in
  Front's directory.
- Every request ends with `people.answered`.

**Conversations, deadlines, borders.** One conversation, the re-send (shape B): its open state `{0, 0}` is set by the
fold of `rt.started` (review 15: the start is the one input whose fold opens it, and nothing is owed to it), advanced by
each own `people.seed_next`, closed by the own `people.seed_next {done 1}`. No deadline (it ends after at most two
batches). Tool calls are shape A. `people` forwards nothing: it answers Front's `caller.ask` in its step and sends facts
(`caller.*` to Front's directory, people facts to the copies of Money and Front in phase 4); if Front's step on one of
them is refused, Front's own deadline covers its client (host 3.11), so `people` handles no routed refusal. It handles
no reply from another system, so T3 and T4 do not apply.

**View.** On `answered` it prints exactly the texts of `peopletool_text.c`: `Added.`, `Updated.`, `No change.`,
`Removed.`, `Already removed.` with the person line from `venue.people`; the five refusals (`Refused: the email
<email> already belongs to person <holder>.` with `<email>` the trimmed argument carried in `answered`); the
argument error text as carried; the list with its head line. User texts with `rows_text` (D43). Host 5.3 is its test
table. `the list of people is not available` and `the change could not be recorded` cannot occur (accepted
differences 1 and 2).

**Tests.**

- `people` (T603a): `adds_a_person_with_an_email`, `an_empty_email_means_none`, `the_new_id_follows_the_highest_given`,
  `refuses_a_taken_email_whatever_the_case`, `a_removed_persons_email_is_free_again`, `refuses_the_129th_person`,
  `update_sets_email_then_name`, `a_refused_email_stops_the_rename`, `a_refused_rename_keeps_the_new_email`,
  `a_removed_person_cannot_be_changed`, `remove_twice_is_unchanged`, `caller_ask_for_a_known_email_answers_the_holder`,
  `caller_ask_compares_like_people_by_email`, `caller_named_as_the_ask_says`, `full_list_refuses_the_caller`,
  `a_refused_caller_stores_no_rejected_fact` (reasons 1 and 2: no `people.rejected`, `n_rejected` unchanged),
  `a_reader_with_a_long_email_is_refused_as_today` (`Invoice reader` with a 55-byte email: reason 1; with 54 bytes:
  added), `a_refused_add_of_a_caller_stores_its_rejection` (reason 3), `every_email_change_emits_known_or_gone`,
  `never_announces_an_email_held_by_another_active_person` (two active people on one email in a preset state: the start,
  the tick and an `email_set` announce only the one `venue_people_by_email` answers),
  `never_announces_an_empty_or_invalid_email` (an `email_set` to an empty or invalid email in a preset state emits
  `caller.gone` for the old email and no `caller.known`; the re-send skips such a person),
  `start_seeds_the_directory_in_steps_of_64`, `the_resend_goes_on_at_the_next_tick`, `the_resend_ends_with_done`,
  `a_start_during_a_resend_starts_it_again`, `a_refused_step_leaves_the_conversation_open` (the first tick's step
  refused on `caller.known`: `people.seed` as before; the next tick sends persons 65 to 128),
  `add_on_a_stored_count_past_the_limit_is_refused_full`, `stored_seed_next_past_the_list_sends_nothing`,
  `stored_fold_outside_the_array_changes_nothing_in_a_full_state`, `refold_gives_the_same_state`,
  `every_request_ends_with_answered`, and every case of the old `people_react_*_test.c`; fuzz `people_fuzz` (stored
  extremes of `people.seed_next` and of the `venue.people` facts first).
- `venue.people` (T602b): one test per folded entry, `out_of_range_ids_are_counted_not_applied`,
  `by_email_finds_only_active_people`, `fill_to_128`, `rejected_count_saturates`, `refold_gives_the_same_state`, fuzz of
  the fold input with stored extremes.
- `people_ask` (T603b): every argument case of the 7 old `peopletool` test files with its text;
  `unknown_key_text_is_constant_per_action`; the texts of 6.3 it emits (people 498, 504, 515, 518 where they are
  argument texts); fuzz of the raw arguments.
- `people_view` (T603c): host 5.3's table; every reply case of those files with its text;
  `list_head_counts_active_and_removed` (from `answered.include_removed`);
  `user_texts_are_written_as_peopletool_wrote_them`.

### 4.4 `reservations` (phase 3): what it needs

Old code: `reservations/resv` (1,788) and `resvtool` (1,444). The case for phase 3 because its 6 actions have
cross-field rules, state lookups, a check order a field table cannot give and texts that hold the value
(arguments.md §5.4 rows `reservations.*`; host 5.4 gives `book`'s ask step by step).

| Need | How it is met in phase 3 |
|---|---|
| calendar state (`cal_event`, `cal_events_between`) | `venue.calendar` folds calendar's external facts. No calendar module runs in phase 3: Venue declares the calendar subsystem with its catalog and no instance (a zero-instance subsystem passes the declaration checks, `lib/rt/evwire/src/evwire_args.c`); the calendar catalog is locked in phase 3 (T601a). Parity cases start from a seed: an old log with calendar facts, replayed by the old runner and converted for the new one (the imported range, `runtime.md` §10.3), so both sides hold the same events. If strict wiring refuses the zero-instance subsystem, T605b stops and reports |
| people names | `venue.people`, real (phase 3 ports `people`) |
| ticks | Reservations' own `clock.tick` binding (D42) drives the failure of waiting changes whose texts are incomplete (`RESV_TICK_FAILS`, at most 2 a tick, as `resv_tick_react` does): a count per tick, no time |
| time | `resv.request`'s `at_utc` goes (section 4.10): `created_utc`, `updated_utc` and `cancelled_utc` are set from the request's `head->time_us`, the call's admission time, as `resv_effect.c` set them from `at_utc`; the ended-event check (`end_utc <= at_utc`) compares the head time with the event's end, a data time (D39), and the refusal of a request without a time (`at_utc <= 0`) reads the head time: an unknown time refuses as `at_utc <= 0` did |
| inputs from the website (`resv.put`, `put_cancelled`, `drop`, `apply`, `fail`) | owned by the reservations catalog (D22). In phase 3 only the bench kit delivers them (steps with `stored` true and the origin's time, runtime 3.12 "routed input"); end to end with the d1 connector in phase 4 (T677b re-runs the reservations cases) |
| facts read by Outside | `resv.requested`, `applied`, `failed`, `change_forgotten`, `set`, `removed` are external and locked in phase 3 |
| text parts | `resv.put_text` and `resv.request_text` become tails of `resv.put` and `resv.request`; `resv.text_set` stays as one event with the whole text when a text changes alone (D10) |
| state checks in `ask` | event lookup before the other fields in `book`, `date: <date> has <n> events; give event_id`, reservation existence for `get`, `update`, `cancel`, `reinstate`, the offset bound from the count of matching reservations in `list` |
| refusals in the handler | `TABLE_TAKEN` (echoes the table), the late party-size and arrival ranges (disagreement 12, kept) |
| user texts in replies | `rows_text_spaced` (tag 7), which is `resvtool_put_value` byte for byte (D43) |

**Conversations, deadlines, borders.**

| Conversation | Shape | Opened by the fold of | Closed by the fold of | Deadline | Border |
|---|---|---|---|---|---|
| an outbound change (book, update, cancel, reinstate sent to the website) | E | the own `resv.requested`, emitted by `resv_change` (a sibling in the same step), folded by `resv`'s state: the change `WAITING` | the own `resv.applied` or `resv.failed`, emitted by `resv` on Outside's `resv.apply` or `resv.fail`, or by the tick for incomplete texts | none in seconds: the website's answer comes through `d1`, which counts its own (4.7); 2 failures a tick for incomplete texts | `resv.requested` and the facts go to `outside.venue`, a copy (shape D): not a forward, no refusal handled |
| the incomplete-text failures | B | the own `resv.failed` of each batch | the batch that finds none | none | none |

`resv.change_forgotten` ends no conversation: today it is emitted only to free the slot of a change that is already
`APPLIED` or, failing that, `FAILED` (`resv_react_request.c` lines 77-95, `forgettable_change`); a waiting change is
never forgotten, and a request that finds no such slot is refused `RESV_REJECT_CHANGES_FULL`. Its fold (an own record)
frees the slot of a conversation that was closed before.

`resv.apply` and `resv.fail` are replies from another system (T3, T4). The old handler emits `resv.rejected`
(`RESV_REJECT_NOT_WAITING`, or no such change) for a result whose change is not waiting; that is today's behaviour
and stays: the rejected fact is a record of a refused command, not a second answer, so the rule "answered once" means
no second `resv.applied` or `resv.failed`. A `resv.fail` reason is text. An enumerated field of `resv.apply` or
`resv.fail` with a value the module does not know (only a stored record can hold one, as the fuzz folds) gets today's
rejection for the field and also ends the waiting change as a `resv.fail` with the record's reason would (T3: the
conversation is completed whatever the reply says); a `resv.put` with such a value is an input, not a reply, and keeps
today's rejection.

| Part | Path | Lines |
|---|---|---|
| catalog | `systems/venue/reservations/catalog/` | 700 |
| `reservations.resv` | `systems/venue/reservations/resv/`: state, website inputs, tick, outbound changes | 1,000 |
| `reservations.change` | `systems/venue/reservations/resv_change/`: book, update, cancel, reinstate | 800 |
| `reservations.ask` | `systems/venue/reservations/reservations_ask/`: 6 actions | 560 |
| `reservations.view` | `systems/venue/reservations/reservations_view/`: list, get, history, answers | 880 |
| generic | `declare.rows`, `call.unwrap_1` (`call_module`) | host |

6 instances. The phase 3 measurement is taken on `people` and `reservations` together and separately (section 4.9).

**Tests beyond the ported cases** (task rows of 11.1): `resv` (T604a)
`a_refused_tick_fails_the_same_changes_at_the_next_tick`, `a_repeated_reply_is_not_answered_again` (a second
`resv.apply`: today's rejection, no second `applied`), `a_reply_to_a_request_never_asked_is_not_answered`,
`a_first_reply_for_an_open_request_is_answered`, `a_reply_this_module_does_not_know_still_completes_the_conversation` (a
stored `resv.apply` whose enumerated `kind` lies past its range, for a waiting change: today's rejection for the field
and the change ended as a `resv.fail` with the record's reason would end it, so it never waits for ever; no
`resv.applied`), `a_reply_after_a_stored_answer_is_not_answered` (a stored `resv.fail` for a change that a stored
`resv.failed` closed: nothing new), `a_forgotten_change_was_closed_before` (`resv.change_forgotten` names only an
`APPLIED` or `FAILED` change), `booking_count_at_the_cap_from_a_stored_state_is_refused_full` (records plus waiting
bookings summed with a check), `stored_change_index_past_the_array_changes_nothing`,
`a_step_older_than_the_last_is_handled`, `a_step_of_unknown_time_decides_nothing_that_needs_it`,
`refold_gives_the_same_state`; `resv_change` (T604b) `a_refused_step_leaves_the_conversation_open` (a `resv.book` step
refused on `resv.requested`: no change waiting, no record; the retried call books it); `reservations_view` (T604d)
`user_texts_are_written_as_resvtool_wrote_them`.

### 4.5 Every subsystem

Instances per subsystem, generic ones counted (F4). Lines by the rule of section 4.6. "Ask difficulty" summarises
arguments.md §5 for the subsystem's actions (§5.1–5.3 easy, otherwise the codes of §5.4). Slots are fixed from phase
3 so that no kind moves. Instances are written by the last name of their directory (D50): each is unique across the
application, and none is a library's name; a shared module's directory is its name with `_` for the dot.

**Venue** (5 subsystems; shared `venue.calendar` 360, `venue.people` 210, `venue.money` 350)

| Subsystem (slot) | Instances (lines) | Count | Catalog | Ask difficulty |
|---|---|---|---|---|
| calendar (1) | `cal` 520, `calendar_ask` 330, `calendar_view` 510, `declare.rows`, `call.unwrap_1` | 5 | 600 | series easy; upcoming S; find X+O, F1, S, the 62-night limit |
| people (2) | section 4.3 | 5 | 400 | list, remove easy; add F17, F18; update X |
| reservations (3) | section 4.4 | 6 | 700 | all six U; book and update O; list O, T |
| staff (4) | `shifts` 1,000, `assign` 1,030, `contracts` 1,300, `labourwatch` 1,000, `ask_shifts` 800, `ask_labour` 700, `view_shifts` 1,110, `view_report` 1,000, `view_records` 920, `declare.rows`, `call.unwrap_1` | 11 | 870 | shifts: list C, X, O; assign, unassign, add, remove X+O, S, M, D; set_defaults N; labour: set_contract X, O, D, S; report, coverage C, X |
| feedback (5) | `requests` 810, `feedback_ask` 560, `feedback_view` 770, `declare.rows`, `call.unwrap_1` | 5 | 650 | all U; W on texts; M+F36 ids; set_status X+O |

**Money** (5 subsystems; shared `money.sales_shared` 310, `money.ledger_shared` 460, `money.bank` 460, `money.invoices`
660, `money.venue` 700)

| Subsystem (slot) | Instances (lines) | Count | Catalog | Ask difficulty |
|---|---|---|---|---|
| money (1) | `sales` 610, `forecast` 370, `ledger` 1,210, `ask_money` 380, `ask_cash` 900, `view_money` 850, `view_cash_books` 860, `view_cash_write` 780, `declare.rows`, `call.unwrap_2` | 10 | 850 | money.get X+O; list T; set_forecast X sum; cash.add O, X modes, D, C last; count N, X |
| pos (2) | `items` 1,600, `changes` 1,500, `pos_ask` 600, `view_products` 520, `view_categories` 480, `declare.rows`, `call.unwrap_2` | 7 | 950 | list_categories easy; add_category F; products M, X, O, S |
| bank (3) | `cardpay` 570, `wallet` 950, `payreq` 590, `bank_ask` 650, `view_card` 680, `view_requests` 640, `declare.rows`, `call.unwrap_2` | 8 | 720 | request_payment X+O, F22, N, S, T; card_income C, X |
| invoices (4) | `invoices` 1,100, `watch` 510, `invoices_ask` 900, `view_list` 820, `view_files` 760, `declare.rows`, `call.unwrap_2` | 7 | 570 | submit_reading N, X, W; get X after formats; link_payment X |
| books (5) | `bankbook` 1,280, `recon` 1,210, `fiscal` 1,100, `monthend` 800, `monthcheck` 1,230, `rules` 950, `planner` 1,250, `ask_lines` 950, `ask_match` 700, `ask_close` 1,100, `view_lines` 850, `view_match` 670, `view_status` 1,000, `view_pnl` 700, `view_devices` 760, `view_export` 780, `declare.rows`, `call.unwrap_2` | 18 | 1,120 | submit_lines N, W; match N, X; set_account, submit_statement X modes, O; monthend set_device, submit_fiscal_report N, X; confirm X |

`books` is 18 instances: each old event module keeps its state and handlers in one module (none passes 2,000 lines),
the suggestion engine of `booktool` (`_candidate.c`, `_plan.c`, `_rules.c`, `_rules_docs.c`) is the module `rules`,
which answers `books.suggest` and plans `books.apply_suggestions`; `planner` carries apply, match, unmatch and void
(`_apply.c`, `_match.c`, `_check.c`, `_commit.c`, `_unmatch.c`, `_void.c`). No module needs a timer: watches compare
the local day of a tick (a data time) and connectors count seconds (D39). The aligned lines of `closetool` put their
column at `rows_column(builder) + 10`, not at a fixed 45 (T541b note), in `view_status` and `view_export`.

**Outside** (4 subsystems; shared `outside.venue` 600, `outside.money` 700, `outside.status` 250)

| Subsystem (slot) | Instances (lines) | Count | Catalog |
|---|---|---|---|
| icash (1) | `icash_sync` 1,200, `icash_request` 900, `icash_parse_menu` 940, `icash_parse_receipts` 940, `outcall.queue` | 5 | 280 |
| d1 (2) | `d1_sync` 1,020, `d1_request` 1,100, `d1_parse` 1,630, `outcall.queue` | 4 | 230 |
| viva (3) | `viva_sync` 870, `viva_request` 500, `viva_parse` 1,620, `outcall.queue` | 4 | 180 |
| sync (4) | `sync_ask` 120, `sync_view` 240, `declare.rows`, `call.unwrap_3` | 4 | 320 (with the external `sync.run_wanted`, D20) |

**Front** (2 subsystems; shared `front.people` 200). Every host module of Front is in `mcp` (host D9, 7.1), the key
fetch included (ruling S2), so ruling P's `access` subsystem holds nothing and is not declared.

| Subsystem (slot) | Instances | Count | Catalog |
|---|---|---|---|
| mcp (1) | `http.route`, `mcpserve.serve`, `mcpserve.reply`, `caller.directory`, `endpoints.table`, `declare.rows` with Front's table, `signin.check`, `signin.fetch`, `outcall.queue` (all host, host 7.1) | 9 | 80: lists the ten libraries of host 7.1 in their order (`clock`, `io`, `http`, `call`, `declare`, `endpoints`, `caller`, `mcpserve`, `signin`, `outcall`), so its kinds are host 3.9's, 4096 to 4141; plus Front's table in `systems/front/system` 600 (AI3) |
| notify (2) | `alerts` 700, `notify_ask` 180, `notify_view` 700 (no generic instance, host D36) | 3 | 260 |

Front's table holds the family and action rows of the subsystems that exist (D45; all 15 families and 99 action rows in
registry order once Outside is ported, Front's `notify` rows included, host D7), the server row (name, version,
instructions) and the `/mcp` endpoint row (`/mcp`, `POST`, MCP; host D33, 5.5), from `root/app/src/registry.c` byte for
byte (G4), proven against T600b's golden rows (6.1), since no test under `systems/` may read `systems/club`. There is no
row of old names: an old tool name reaches clients through an action's `tool` field (host 11.5). `mcpserve.serve`'s open
slots 0 to 3 are bound to `mcp`'s `call.request_1` to `call.request_4` as each system comes (D45); slot 3 reaches
`notify_ask` without a route. Front's `endpoints.table` and `declare.rows` have `own` = Front's `mcp` address (4, 1) in
their `initial` objects (host 3.10).

**Conversations, deadlines and borders, per subsystem** (D38 to D40; shapes of 4.1). Every tool call is shape A and
is not listed. "Count" is a count of seconds in state (D39), set by the fold of the record named and counted by ticks.

| Subsystem | Conversation (shape) | Opened by the fold of | Closed by the fold of | Counts in seconds | Forwards (D40) and the routed refusal |
|---|---|---|---|---|---|
| calendar | none (inputs from Outside answered in their step) | | | none | none; its facts go to copies (D) |
| people | directory re-send (B) | own `people.seed_next` | own `people.seed_next {done 1}` | none | none |
| reservations | outbound change (E); incomplete-text failures (B) | own `resv.requested`; own `resv.failed` batch | own `resv.applied` / `resv.failed` | none | none: `resv.requested` goes to a copy (D) |
| staff | shifts freeze, at most 2 events a tick (B); a labour raise (C) | own `staff.shifts_event_frozen`; own `notify.raise` (pending, `seq` kept) | the batch that finds none; `notify.opened` or `notify.rejected` seen, or the own `staff.raise_refused` | none; the freeze compares event starts with the tick's time (data, 31-day lookback) | `labourwatch`: `notify.raise` to Front; a routed refusal is answered by the own `staff.raise_refused` and nothing else, and the next tick's watch raises again if the finding holds (D13) |
| feedback | none | | | none | none |
| money | none (`sales.night_figures` is published in the step that changes a night) | | | none | none: facts to copies (D) |
| pos | outbound change (E: pos changes, categories, groups waiting for iCash) | own change record | own done or refused fact, emitted on Outside's `pos.change_done`, `pos.change_refused`, `pos.category_done`, `pos.category_refused` | none | none: changes go to a copy (D) |
| bank | a payment-request raise (C) | own `notify.raise` | as staff | none; the watch compares nights with the tick's local day (data) | `payreq`: `notify.raise` to Front |
| invoices | an invoice raise (C) | own `notify.raise` | as staff | none; due dates against the tick's local day (data) | `watch`: `notify.raise` to Front |
| books | a month-check raise (C) | own `notify.raise` | as staff | none; month ends against the tick's local day (data) | `monthcheck`: `notify.raise` to Front |
| icash | each call (F); a pull or push cycle; a walk (B) per parse module | own `icash.started`; own `icash.parse_next` | own `icash.ended`; own `outcall.result` | retry 60 doubling to 900, limited 10 doubling, config retry 900, catalog period 600, receipts period 120 running / 900 idle, side pass 600, detail pause 600, give-up 60 (4.7) | `parse_menu`, `parse_receipts`: puts to Money (a refusal in the walk's `seq` range pulls the window again); `sync`: change and category results to Money (a refusal runs the operation's unknown-outcome handler) |
| d1 | as icash | own `d1.started`; own `d1.parse_next` | own `d1.ended`; own `outcall.result` | resv period 60, calendar 600, reconcile 3,600, retry 60 doubling to 900, unauthorized 900, limited 360, call cost hold 6 per call | `parse`: puts to Venue (range, pull again); `sync`: `resv.apply`, `resv.fail` to Venue (refusal: the change goes to `CHECK`) |
| viva | as icash; a failing raise (C) | own `viva.started`; own `viva.parse_next`; own `notify.raise` | own `viva.ended`; own `outcall.result`; `notify.opened` or `notify.rejected` seen, or the own `viva.raise_refused` | spacing 2, running 300, idle 1,800, wallets 900, beneficiaries 21,600, account 1,800, account off 21,600, retry 60 doubling to 900, limited 10, give-up 60, config retry 900, token left (`expires_in` less 120), failing age raised at 86,400 | `parse`: puts to Money (range); `sync`: `notify.raise` to Front, a refusal answered by `viva.raise_refused` (D13) |
| sync | none (the tool answers "asked") | | | none | none: `signin.fetch_now` is folded by Front's pace (D), `sync.run_wanted` is folded by the three sync modules in Outside |
| Front `mcp` | host's (host 3.11) | | | host's | host's: `mcpserve` for envelopes and `caller.ask`, `declare.rows` for `declare.row` |
| Front `notify` | none: `alerts` answers each `notify.raise` in its step | | | none | none; it is the receiver of shape C |

### 4.6 Line estimates

Rules, applied per module and summed:

| Part | Rule | Total |
|---|---|---|
| domain modules (event, connector, wire) | old code lines − its `ev_type_t` table (to the catalog) − half its header lines (payload structs, to the catalog) − one third of the lines of its files that use `textparts` − the fold moved to a shared module (owners of shared state) − request signing (to host templates) + 150 to 250 lines of glue per module (`runtime.md` 5.2: thunks, rows, emit functions, accessors, descriptor) + 150 per parse walk + 60 per forwarding module for its own-record fold and its routed-refusal handler (D40: 4 raisers, 3 sync modules for push results, 4 parse modules for walk ranges, the people re-send at 20) ; without `keysync` and `keywire`, now host code (S2) | 34,080 |
| `ask` and views (with `rules` and `planner`, which come from `booktool`) | old tool code lines − submit, serve and call files (1,221) − tool tables (1,412, to catalogs) − 4% for helper copies moved to `lib/view/args` + 60 per new module | 29,380 |
| shared modules | folds moved out of owners 2,460 + new copies of other systems 2,800 | 5,260 |
| catalogs | 25 lines per entry (struct, rows, lock test) + the tool rows moved; foreign catalogs; no Front `access` catalog; the own records of revision 5 (`<sub>.unsure`, `<sub>.pull_again`, `sync.run_wanted`, `people.seed_next`'s `done`) and of revision 6 (`<sub>.raise_refused` of the five raisers, 125; `people.answered`'s `include_removed` adds no entry) | 10,005 |
| composition | 4 system declarations 1,100, `apps/club/app` 450, `apps/club/clubd` 250 | 1,800 |
| **ported application** | | **about 80,500** |

Against today's 70,386: about 14% more (80,525; revision 4 had 79,400, and the 1,125 lines added are the AE1, AE2 and
AE5 work of section 4.5 and the raise refusals of revision 6: own-record folds, routed-refusal handlers, counts of
seconds in place of due times, and the entries they need; counts replace stamps field for field and add nothing). Gains:
submit plumbing, the registry, duplicated helpers and `root/app`, `clubd`, `route`, `hub`, `kit` (replaced by host
libraries, which are not counted here). Costs: catalogs (10,005) and glue (about 8,500), copies of other systems' state
(2,800, today a direct call). Phase 3's part of the estimate, which 4.9 checks: `people` 1,590 (catalog 400,
`venue_people` 210, `people` 510, `people_ask` 200, `people_view` 270) and `reservations` 3,940 (700, 1,000, 800, 560,
880): 5,530 against 4,413 old lines (`people` 555, `peopletool` 541, `caller.c` 85, `resv` 1,788, `resvtool` 1,444), 25%
more, because the two catalogs (1,100) are a larger share of a small subsystem than of the whole. The estimate is not a
promise: phase 3 measures and the lead compares before phase 4 (K8).

### 4.7 Connectors

**Outcomes and what a sync module does with each** (host 3.8: outcomes 0 to 8, `UNKNOWN` 9, `LOST` 10; `exchanged` 1
when any byte of the request may have left the host). `attempts_max` is 1 for every club operation (host 11.8), so
`outcall` repeats nothing; every retry below is the sync module's, by its own counts (D39). An outcome value above 10
in a stored `outcall.done` is handled as `UNKNOWN` (T3: `an_outcome_this_module_does_not_know_is_handled_as_unknown`).

| Outcome | Read only | Deduplicates by key | Can be asked, does not deduplicate |
|---|---|---|---|
| `OK` (0) | parse the answer | parse | parse |
| `REFUSED`, `UNREACHABLE`, `TIMEOUT` with `exchanged` 0, `LIMITED`, `NOT_CONFIGURED` (nothing left the host) | retry after the operation's retry count (`NOT_CONFIGURED`: config retry 900; `LIMITED`: limited count) | retry | as today: the paths of `add_outcome_unknown` and `groups_before_push` run for `UNREACHABLE` and the others as they do now (today's behaviour is the specification); a listing first costs one read |
| `TIMEOUT`, `BAD_ANSWER`, `TOO_LARGE` with `exchanged` 1 | retry | retry (a repeat converges) | ask first: the listing or `CHECK` before any further push |
| `BAD_ANSWER` from the secret-echo check (D47; status kept where the record has a field) | retry; a page refused every time keeps the connector failing, which its status shows (risk 14) | retry | ask first |
| `UNAUTHORIZED` (6) | re-login (icash, at most `ICASH_RELOGINS_MAX` 3), token again (viva), wait 900 (d1), as today | same | same, then ask first |
| `UNKNOWN` (9: in flight at a restart, or a request delivered again) | retry | retry | ask first |
| `LOST` (10: no result when `lost_left_s` reached 0) | retry | retry | ask first |
| a routed refusal of the sync module's own result record (D40: `pos.change_done`, `pos.change_refused`, `pos.category_done`, `pos.category_refused`, `resv.apply`, `resv.fail`) | | the operation's `UNKNOWN` row: the result is not recorded in Venue or Money, so the change is still waiting there and in Outside's copy; a repeat converges | the `UNKNOWN` row: ask first, so the listing or `CHECK` links what landed and the result is sent again from it |

**Operations, classified (J10, M6).** Verified in the code named in the last column. Budgets are today's
(`ICASH_DEADLINE_LIST_MS` 15,000 for the listings and `ICASH_DEADLINE_MS` 10,000 for the others, as
`icashwire_build.c` assigns them; `D1_DEADLINE_READ_MS` 10,000, `D1_DEADLINE_WRITE_MS` 15,000; `VIVA_DEADLINE_MS`
15,000), so `lost_left_s` is 5 + 10 + 15 = 30 or 5 + 15 + 15 = 35 seconds. "Blob" is `to_blob` 1: every read that
returns a list; single-object answers stay inline. No operation is "neither".

| Connector | Operation (today's `op`) | Class | Blob | Unknown outcome | Verified in |
|---|---|---|---|---|---|
| icash | login (build table entry 0; the session is captured as a secret, D47) | read only (session) | no | retry under the pacing rules | `icashwire_build.c` |
| icash | `ITEMS`, `COMPLETED`, `DELETED`, `OPEN`, `GROUPS` | read only | yes | retry with the doubling count | `icashsync_ended.c` `fail` |
| icash | `RECEIPT` | read only | no | retry; counts a head attempt as today (`ICASH_HEAD_ATTEMPTS_MAX` 3) | `icashsync_ended.c` |
| icash | `ADD` (`add-sale-item`) | can be asked (the item list), does not deduplicate | no | set `pull_before_push`: list items before any further push; the listing links the item if it landed. Today this path runs for `TIMEOUT`, `UNREACHABLE`, `BAD_ANSWER`, `TOO_LARGE`; `UNKNOWN`, `LOST` and a routed refusal of its result join it | `icashsync_ended.c` `add_outcome_unknown` |
| icash | `UPDATE` (`update-sale-item` of a POS id) | deduplicates by key (sets the values of one id; a repeat converges) | no | retry with the doubling count | `icashwire_build.c` line 45 |
| icash | `GROUP_ADD` (`add-sale-item-group`, no id) | can be asked (the group list), does not deduplicate | no | set `groups_before_push` | `icashsync_ended.c` |
| icash | `GROUP_UPDATE` (`add-sale-item-group` with an existing group id) | deduplicates by key | no | retry | `icashwire_groups_build.c` `update_ok` |
| d1 | `RESV_CHANGED`, `RESV_ALL`, `RESV_MISSING`, `EVENTS`, `SERIES` | read only | yes | retry with the delay | `d1wire_sql.c` (all `SELECT`) |
| d1 | `CHECK` | read only | no | retry | `d1wire_sql.c` |
| d1 | `PUSH` | deduplicates by key (`INSERT` keyed by the reservation id; `UNIQUE constraint failed: reservations.id` is `UNSURE`; updates guarded by `WHERE id = ? AND status = …`) and can be asked (`CHECK`) | no | as today's `D1_DONE_UNSURE`: the change goes to the `CHECK` phase before anything else; `UNKNOWN`, `LOST` and a routed refusal of its `resv.apply` or `resv.fail` join it | `d1wire_sql.c`, `d1wire_error.c`, `d1sync_verdict.c` |
| viva | token call (the token is captured as a secret; `expires_in` is a plain number field, 300 to 86,400) | read only | no | retry | `vivawire.h`, `vivawire_survey.c` |
| viva | `SALES`, `WALLETS`, `BENEFICIARIES`, `ACCOUNT_TXNS` | read only | yes | retry | `vivawire.h` |
| every connector | any `outcall.request` delivered again (`again` set) | not performed | | the HTTPS driver never sends it and pushes `outcall.answered` `AGAIN`, which the codec reports as `UNKNOWN`; the operation's row applies | `runtime.md` 9.3; host 7.2 |

The key fetch (`FETCH`, read only) is host code, `signin.fetch` (host 4.13, ruling S2), its pacing counted by ticks
(T534g, AF1). `Retry-After` stays capped at 3,600 s in every sync module (`ICASH_`, `D1_`, `VIVA_RETRY_AFTER_MAX_S`)
and in `outcall.queue`, which holds the service for that many seconds counted by ticks.

**A call's life in a sync module (shape F, D14, D39).** The handler that decides a call emits the want and the
module's own `<sub>.started {call, op}` (today's started record, without its time); the fold of `<sub>.started` opens
the call in the module's state. On `outcall.done` for one of its open calls (T4: a done for a call it does not hold,
or a second done, changes nothing) it emits its own `<sub>.ended {call, op, outcome, status}`, whose fold closes the
call and sets the counts the outcome's row asks for (a retry count, the next period). At `rt.started` the module
resets as today and keeps its open calls (D14); the queue answers them in the same step (`UNKNOWN` for those in
flight) or later (those still queued, W2). It sets no deadline of its own for a call: the queue answers every want
exactly once, within 35 seconds of its go. `last_ok_utc` and `last_failure_utc` become the head times of the own
`<sub>.ended` records, kept as stamps for the status text only.

**Times in the sync states (D39).** Each `*_utc` field of the three old sync states is either a count or a data time;
the sync task (T672a, T673a, T674a) classifies every field in its README, with this table as the expected result,
and stops if a field fits neither:

| Connector | Counts of seconds (set by the fold of an own record, counted by ticks) | Data times (compared with the tick's time, as today) |
|---|---|---|
| icash | `retry_at_utc` → `retry_left_s` (60 doubling to 900; limited 10 doubling), `config_retry_utc` → 900, the catalog, receipts, side-pass and detail-pause periods (`ICASH_CATALOG_S` 600, `ICASH_RECEIPTS_RUNNING_S` 120, `ICASH_RECEIPTS_IDLE_S` 900, `ICASH_SIDE_PASS_S` 600, `ICASH_DETAIL_PAUSE_S` 600), the give-up (`ICASH_GIVE_UP_S` 60); `started_utc`, `pull_started_utc`, `pass_started_utc`, `deleted_started_utc`, `open_started_utc` → ages counted up | `pass_from_utc`, `mark_utc`, `newest_utc`, `deleted_from_utc`, `detail_window_utc`, with `ICASH_OVERLAP_S`, `ICASH_COMPLETE_LAG_S`, `ICASH_ACTIVE_S`, `ICASH_EVENT_LEAD_S`, `ICASH_EVENT_TAIL_S`, `ICASH_DELETED_WINDOW_S`, `ICASH_DETAIL_WINDOW_S`, `ICASH_DEFAULT_HISTORY_S` and the clock-back guard `ICASH_CLOCK_BACK_S`; the nonce (`ICASH_NONCE_BUMP_S`) is data sent |
| d1 | `next_utc`, `due_utc`, `done_utc` → period counts (`D1_RESV_PERIOD_S` 60, `D1_CALENDAR_PERIOD_S` 600, `D1_RECONCILE_PERIOD_S` 3,600), `backoff_utc` → retry (60 doubling to 900; unauthorized 900, limited 360), `tat_utc` → the call-cost hold (6 per call) | `since_utc` (the mark sent with `RESV_CHANGED`) with `D1_OVERLAP_MS` and `D1_STALE_S`, `now_utc` of the argument |
| viva | `retry_at_utc` → retry (60 doubling to 900; limited 10), `config_retry_utc` → 900, `wallets_done_utc`, `beneficiaries_done_utc`, `account_done_utc` → period counts (900, 21,600, 1,800), `account_off_until_utc` → 21,600, the running, idle and spacing periods (300, 1,800, 2), the give-up 60, `failing_since_utc` → `failing_age_s` counted up, raising at `VIVA_FAILING_S` 86,400; the token's `token_expires_utc` → `token_left_s` = `expires_in`, a new token when it is at most `VIVA_TOKEN_MARGIN_S` 120 | `pass_from_utc`, `pass_to_utc`, `pass_cursor_utc`, `account_from_utc`, `window_s` with `VIVA_SETTLE_S`, `VIVA_WINDOW_MAX_S`, `VIVA_WINDOW_MIN_S`, `VIVA_ACCOUNT_OVERLAP_S`, `VIVA_EVENT_LEAD_S`, `VIVA_EVENT_TAIL_S`, `VIVA_START_WINDOW_S`, `VIVA_DEFAULT_HISTORY_S` and `VIVA_CLOCK_BACK_S` |

A pull planned in a tick of unknown time is not planned (D11); its counts still run.

**Arguments (J11, M7).** Every codec argument stays 56 bytes (`d1_arg_change_t` with `notes_hash` at offset 40,
`icash_arg_t`, `viva_arg_t`), carried in `outcall.want` and `outcall.go` (host 3.8, 11.8). The pull's reference
time stays in `icash_arg_t` and `viva_arg_t` as `now_utc`: data that sets the window, taken from the tick step that
plans the pull.

**Bounded parse (G11, C16, D25).** Pages are larger than 64 records of a kind (`ICASH_PAGE_ROWS` 100,
`VIVA_TXN_PAGE_ROWS` 500, `D1_SERIES_PAGE` 200, `D1_MISSING_PAGE` 128) and answers up to 1 MiB
(`OUTCALL_ANSWER_MAX`). So:

- A read operation that returns a page sets `to_blob` (host 11.8, 11.9).
- On `outcall.answered {in_blob 1, blob_hash}` the parse module reads the blob through one `ev_view_blob` window
  (D46; at most two per handler call, AC5), parses whole records from the start, emits at most 64 records of each kind
  and its own `<sub>.parse_next {go_seq, blob hash, offset, rows, phase}`, whose fold opens the walk. No module handles
  `parse_next` (it would be finding 23, `cascade-cycle`). The walk goes on in the subsystem's next
  `clock.tick` steps, one slice per tick, each closing with its own `parse_next`, and ends with the module's own
  `outcall.result`, whose fold closes the walk. A blob that is missing (`ev_view_blob` answers `NULL`) ends the walk
  with `outcall.result {BAD_ANSWER, exchanged 1}`, a failed read.
- **The bound.** The answer comes at most 5 + 15 = 20 seconds after the go, the first slice runs in its step, and a
  count set outside a tick starts at the next one, so a walk of `k` slices emits its result at most 20 + 1 + (k − 1)
  seconds after the go. The queue ends the call `LOST` at 35. So a walk is at most 13 slices: 832 records of the kind
  with most records per page. Today's largest page is 500 card transactions, 8 slices. Each parse task tests
  `the_longest_page_ends_before_the_queue_counts_it_lost` with its largest page and a 15-second answer.
- **Refused steps.** A refused first slice leaves no walk; the call stays in flight and ends `LOST`, and the read is
  retried (shape F). A refused later slice leaves the walk at its offset and the next tick emits the same slice again;
  every put is idempotent (`unchanged_put_emits_nothing`). A walk open at `rt.started` is dropped by the fold of
  `rt.started` (nothing is owed: the queue answers the call `UNKNOWN` in the same step and the read is retried):
  `a_walk_open_at_a_restart_is_dropped`.
- **Refusals routed back (D40).** The fold of each put the module emits (a foreign kind routed out of Outside, which
  T516c lets a fold row name) keeps the smallest and largest `seq` of the walk in progress and of the last walk ended,
  with the operation and the window it pulled. A routed `rt.step_refused` whose `origin_system` is Outside's and whose
  `origin_seq` lies in one of the two ranges makes the handler emit the module's own `<sub>.pull_again {op, window}`,
  which the sync module folds to pull that window again: a read, safe to repeat. A refusal of any other record of
  Outside in that range (an envelope's `call.reply`, a `declare.row`) makes the same read again, a cost of one page and
  never a wrong state. This keeps AE6's rule (the module remembers its forward by folding the forwarded records
  themselves, never by a neighbour's position) at the price of matching a range, since a walk forwards up to 832
  records and a `seq` each would not fit a state (section 12, Q2). Tests: `a_refusal_routed_back_is_answered` (one
  `pull_again` for the walk's window), `the_book_remembers_the_seqs_of_its_own_puts`,
  `a_refusal_outside_both_ranges_answers_nothing`, `a_refusal_from_another_system_number_answers_nothing`.
- Mirror input kinds have small tails (the largest is `resv.put`: name 128, phone 32, email 128, notes 1,024 and
  cancel reason 128 bytes, `resv.h`), so a slice of 64 records stays far below the step budget (section 4.8).
- A record never spans two steps: `offset` is always the start of an array element. Same blob, same records, same
  order as today's one-pass parse; tests compare the emitted inputs with the old parse output of the same answer.

**Secrets (D47).** No secret or derived credential is in any event (J2, J12): icash signs with the HMAC template, its
login session and viva's OAuth token are captured by the HTTPS driver, d1's per-booking manage token is computed by
a template segment (`lib/fmt/cred`, host 4.11). The driver searches everything it would store of an answer for a run
shared with a held secret or a form it sent (8 bytes, 10 hex digits, 12 decimal digits; escapes undone, hex case
ignored); on a hit the outcome is `BAD_ANSWER` and nothing of the body is stored (rulings AB). Stated and not closed
(host 11.8): a secret shorter than its minimum (icash's warehouse and user numbers), a secret returned in pieces each
shorter than the minimum, and a secret the service re-encodes. Every Outside parity case scans the raw file and the
lake for its canaries (risk 3).

### 4.8 Composition

| Part | Path | Content | Grows |
|---|---|---|---|
| system declaration | `systems/<S>/system/` | state objects of every instance and shared module; initial content (`declare.table` = the tool rows, `declare.progress.own` = the subsystem's address); binds (Front: `mcpserve.serve`'s open slot `n − 1` to `mcp`'s `call.request_<n>` for each system that exists, D45); inputs and outlets below; `inbox_inputs`, `inbox_bytes`, `step_bytes` below; the wiring test `declare_rows_own_address_matches_the_plan` for each `declare.rows` | once per port step of the system |
| foreign catalog | `systems/<S>/foreign/` | other systems' external entries the system stores, with lock and lock test; in Venue, Money and Outside also `call.request_<n>` and `endpoints.verdict` (host D36) | same |
| application | `apps/club/app/` | the four systems, the routes of section 2.3 and host 7.1, plan table sizes, the template `evhost_config` and the root bindings (as `apps/demo/app` after T564), `club_wiring_test` (sizes, strict build and bound, a route removed fails, `every_tool_is_declared_once_and_run_by_one_action` (D44), the marks below for the systems present) | after each system's step |
| Front's table | `systems/front/system/` (AI3; not a module, so no glue) | family and action rows of the subsystems that exist, server row, `/mcp` endpoint row (D45), each compared with T600b's golden rows | each port step, on the Front system chain |
| system numbers | `apps/club/app/` | Venue 1, Money 2, Outside 3, Front 4: Venue's envelope is `call.request_1`, received by `call.unwrap_1` | fixed |
| binary | `apps/club/clubd/` | `main`: `root_main` (host 4.12, 7.2) with the club application; command line, refusals, exit codes and lines as `clubd` minus `import` | phase 3 |
| scopes | `tools/evscopes.toml` | the lines below, added once by the lead before phase 3 (AI2); no task edits the file | never again in the port |

Two tasks never edit `apps/club/app` or `systems/front/system` at once; section 11 chains them (the app chain T605f →
T616c → T634c → T650c → T676c; the Front chain T605d → T605e → T619a → T634b → T650d → T676d).

**The scope file (AI2).** The lead makes this one edit to `tools/evscopes.toml` before round 1 of phase 3, outside
every task. First, after the `demo` application block, the club application:

```toml
[[application]]
name = "club"
root = "apps/club"
systems = ["systems/venue", "systems/money", "systems/outside", "systems/front"]
```

Second, the `checked` list of `[limits]` becomes (the `exempt` list is unchanged):

```toml
checked = ["apps", "systems", "lib/rt", "lib/mod", "lib/drv", "lib/edge", "lib/view", "lib/fmt/keyset",
           "lib/fmt/httproute", "lib/fmt/credfile", "lib/fmt/cred", "lib/fmt/mcpwrap", "lib/fmt/euro", "tools/parity",
           "tools/dump", "tools/convert", "tools/bench", "tools/lake", "tools/loggen"]
```

| Line | First needed by | Why |
|---|---|---|
| `[[application]]`, `name`, `root` | round 2, with its first system; the root itself in round 8 (T605f, `apps/club/app`) | `apps` is a declared root only through an application (`evborders.py` `declared`, lines 143-153); until `apps/club` exists the check only notes it (`application_findings`, lines 758-765) |
| `systems/venue` | round 2 (T605a, `systems/venue/foreign`); round 3 (T601a to T601c) | without it every target is `target-without-scope` (`evborders.py` line 747) and every catalog `catalog-outside-system` (`evlock.py` lines 936-941); the catalogs are named `venue.<subsystem>` from it (lines 921-933) |
| `systems/front` | round 4 (T605c, `systems/front/mcp/catalog`; T605d, `systems/front/system`) | as Venue; Front's catalog is `front.mcp` |
| `systems/money` | phase 4, the catalog round (T640a to T640e) | as Venue; declared now because AI2 allows one edit, and a root with no package yet gives no finding (`catalog_directories` skips a missing directory, line 387) |
| `systems/outside` | phase 4, T670a to T670d | as Money |
| `tools/convert` | round 1 (T606a; `tools/convert/check` of T691a falls under it) | a C file added under no `[limits]` path is `file-without-limits-scope` (`evlimits.py` line 925) |
| `tools/bench` | round 12 (T609a) | as above |
| `tools/lake` | phase 5 (T693a) | as above |
| `tools/loggen` | phase 5 (T690a) | as above |
| `lib/fmt/euro` | phase 4 (T641a) | it lies under the exempt `lib/fmt`; the longer checked path decides (`tools/evscopes.toml` comment above `[limits]`), so the new library is held to the limits like `lib/fmt/keyset` |

Checked against the merged tools: the name `club` is a word and the root is `apps/club` (`evborders.py`
`application_of`, lines 64-71); a string `systems/<dir>` names the system `<dir>` (`evlock.py` `system_entry`, lines
879-892), so the names are `venue`, `money`, `outside`, `front`, none of them a root or name of the `demo`
application (`kiosk`, `tally`, `demo_front`; `system_names`, lines 895-907); `systems/club`, the legacy root, is not
one of them (`legacy_roots`, lines 74-79); each `checked` entry matches `PATH_ENTRY` (`evlimits.py` line 33, checked at
lines 830-831) and none is in `exempt`. Tried on a scratch copy of `acbd7ab` with exactly these lines: `evborders.py`
reports 0 findings and the note "application 'club': apps/club not present, not checked", `evlock.py lint` 0
findings, and `evlimits.load_scope` reads 19 checked paths; so the repository's merge check keeps the empty list of
`tools/tests/repository_findings.txt`.

**Inputs and outlets.** Tick bindings as D42; the HTTPS answers and blob notices per calling subsystem as host 7.1.

| System | Inputs | Outlets |
|---|---|---|
| Venue | `clock.tick` of `calendar`, `people`, `reservations`, `staff`, `feedback` (phase 3: `people`, `reservations`) | `rt.step_refused` (not listed) |
| Money | `clock.tick` of its five subsystems | as Venue |
| Outside | `clock.tick` of `icash`, `d1`, `viva`, `sync`; `outcall.answered` and `io.blob_stored` of `icash`, `d1`, `viva` | `outcall.request` of `icash`, `d1`, `viva`; no `io.blob_part` or `io.blob_close` (D46) |
| Front | as host 7.1: `http.received`, `http.refused`, `http.closed`, `clock.tick` (`mcp`), `outcall.answered`, `io.blob_stored`, `signin.issuer` | `http.send`, `http.received`, `io.line`, `outcall.request` |

**Inboxes and budgets (rulings Q6, S1, AA2; `decisions.md` step budgets).** As host 7.3:

| System | `inbox_inputs` | `inbox_bytes` | `step_bytes` | Largest start kind and its bound |
|---|---|---|---|---|
| Front | 4 | 131,072 | 1,048,576 | `clock.tick`: host 7.3's `(5 + N) × R + 265,400` = 855,368 for `N` = 4, plus `notify`'s cascade under a resumed `call.request_4` (two answer paths, so two `call.reply`, about 135,000); room 58,128 |
| Venue | 4 | 4,096 | 4,194,304 | routed `call.request_1`: at least 16 + 34 × 65,552 = 2,228,784 (the envelope, 5 `call.asked`, and 28 `call.reply`: 6 `ask` modules and 22 writing actions, D35), plus typed requests, `answered` records and facts; room 1,965,440 for those. A tick is one subsystem's step (D42): at most 8 `declare.row` (263,680) plus its module's tick work (64 `caller.known`, 2 failures, 2 freezes, a raise) |
| Money | 4 | 4,096 | 8,388,608 | routed `call.request_2`: at least 16 + 48 × 65,552 = 3,146,512 (the envelope, 5 `call.asked`, 42 `call.reply`: 8 `ask` modules and 34 writing actions), plus requests, `answered` and facts (`books` emits up to 64 records of a kind); room 5,242,016 |
| Outside | 4 | 196,608 | 2,097,152 | one subsystem's `clock.tick` or `outcall.answered`: a parse slice (at most 64 records of each mirror kind, each below 1,800 bytes), the sync module, the codec's go and request, the subsystem's `declare.row`s (`sync` only); routed `call.request_3`: 16 + 4 × 65,552 = 262,224 plus `sync`'s small facts |

65,552 is `rec` of an entry with a full tail (`runtime.md` 7.2: `48 + round8(fixed + tail max)`). The static bound
sums every branch a handler may take. The figures with "at least" are counted from inventory §7; the rest depends on
tail caps the catalog tasks fix, so each system declaration task (T605b, T605e, T616b, T634b, T650b, T676b) reports
its system's exact bound from `evplan` and, if the bound plus 80 (a refusal) passes the budget, doubles the budget (at
most 16 MiB, `EV_MAX_STEP_BYTES`) and recomputes the marks below by host 7.3's formula, and the lead updates host 7.3
and `decisions.md`. A routed `rt.step_refused` handled by a forwarding module counts its handler's emits in the bound
(T516c, `evplan_step_bound` of kind 0).

**Marks** (host 7.3, `runtime.md` 3.10 and 8.7, block 4,096, slack 8,192, `group_bytes` the largest `step_bytes`, the
saved cut of ruling AA2):

| Value | Club |
|---|---|
| `cut = 48 + group_bytes + 40 + 8,192` | 8,396,888 |
| `F = cut + (16 + 32,768 + 40 + 8,192) + Σ (step_bytes + 40 + 8,192)` | 8,396,888 + 41,016 + 1,056,808 + 4,202,536 + 8,396,840 + 2,105,384 = 24,199,472 |
| `S = F + group_bytes + 40 + 8,192` | 32,596,312 |
| `D = Σ inbox_inputs × step_bytes` | 62,914,560 |
| `P = S + reserve_bytes`, `reserve_bytes = D` | 95,510,872 (91.1 MiB) |

In phase 3 the application holds Venue and Front only: `cut` 4,202,584, `F` = 4,202,584 + 41,016 + 1,056,808 +
4,202,536 = 9,502,944, `S` 13,705,480, `D` = 4 × (1,048,576 + 4,194,304) = 20,971,520, `P` 34,677,000; T605f's
`club_wiring_test` pins these, and each `apps/club/app` task after it pins the figures of the systems present.

### 4.9 Phase 3 measurement

T609a writes `plan/wave5/phase3-measure.md` with the tables below, filled, and nothing else; its test
`the_report_has_every_row_and_every_figure` checks the file's rows. Every figure of the old code is measured in the
same run, on the same machine, from the merge base of `wave5` (`systems/club` untouched). Release build, the process
pinned to one core, each timing the best of 5 runs, under `/data/simple-cache/T609a`. The old and the new side always
run as two processes (the runners of 6.1 are two programs; the old `people_*` and the new `people` module's symbols
would not link into one), and `tools/bench/phase3` only starts them and reads their output.

**M1. Code lines.** Counted by `tools/bench/phase3/lines.py`, the rule of `inventory.md` §1 (non-blank lines of
`.c` and `.h` files outside `tests/` after comments are removed); its test `reproduces_the_inventory` gets 555, 541,
1,788 and 1,444 for the four old modules. Glue (`src/*_glue.c`, `src/*_glue.h`) is counted apart.

| Set | Packages | Old | Predicted (4.6) | Measured | Of it glue |
|---|---|---|---|---|---|
| people | old `people/people`, `people/peopletool`, `root/app/src/caller.c`; new `systems/venue/people/{catalog,people,people_ask,people_view}`, `systems/venue/shared/venue_people` | 1,181 | 1,590 | | |
| reservations | old `reservations/resv`, `reservations/resvtool`; new `systems/venue/reservations/{catalog,resv,resv_change,reservations_ask,reservations_view}` | 3,232 | 3,940 | | |
| both | | 4,413 | 5,530 | | |
| also reported, not compared | `systems/venue/calendar/catalog`, `systems/venue/shared/venue_calendar`, `systems/venue/foreign`, `systems/venue/system`, `systems/front/**` (Front's table in `systems/front/system` included), `apps/club/**` | | | | |

Test lines of the same packages are reported beside them (old 1,480 + 1,179 + 2,797 + 1,949 + the caller tests).

**M2. Speed.** Two workloads, the same calls on both sides through the twin runners of 6.1 (T600b, T600c), from the
phase 3 seed (calendar, 128 people, 2,000 reservations, no waiting change). Phase 3 has no Outside, so every
`reservations.update` leaves an outbound change waiting, and `RESV_CHANGES_CAP` is 256 (`resv.h` line 14; a full list
is refused `RESV_REJECT_CHANGES_FULL`, `resv_react_request.c` line 95). So W1 is 400 runs from the seed, each of 250
calls: 125 `people.update` (a name and an email alternating) and 125 `reservations.update` (party size alternating)
on 125 distinct reservations, so no call meets the cap and both sides write every time; only the calls are timed,
not the opening of the seed. W2 is 100,000 read calls in one run, half `people.list` and half `reservations.get`.
Each on the simulated file system (processor cost alone) and on a real file under `/data/simple-cache/T609a` (with
syncs: the old log's, and the new file's two per group). For the real file both runners take a directory: the old
runner gives the old app the real-file functions the old `clubd` uses, and the new runner gives `hostsim` the real-file
`ports_kfs_ops_t` of `lib/base/ports` in place of `simfs` (section 12, R5); everything else stays simulated, so the
figure is the cost of the file and its syncs.

| Figure | Old | New | Ratio |
|---|---|---|---|
| W1 calls per second, simulated file system | | | |
| W1 calls per second, real file | | | |
| W2 calls per second, simulated file system | | | |
| stored records per W1 call (EVENT and RECEIVED records; the old log's records) | | | |
| nanoseconds per stored record, W1, simulated | | | |
| replay of the W1 file: records per second (old `hub_replay` of the old log; new `evreplay_run` verifying, and `fold_only`) | | | |
| refold of the W1 file: milliseconds per MiB (`evhost_open`) | | | |

Expected from phase 1 (`decisions.md`, phase 1 exit): about 8,000 instructions per stored record and, with one call
per group on a real disk, about 157 groups a second (two syncs of 2.4 ms each).

**M3. Stored bytes.** For each of people's 4 actions and reservations' 6, the bytes the raw file grows by for one call
(from the request to the last `http.send`, with its share of COMMIT records) against the bytes the old log grows by
(104 per record), the mean over 1,000 calls; and the growth of an idle server in one simulated hour from ticks with
the phase 3 systems (3 tick bindings), extrapolated to the 15 of the whole application (D42) per day. Ticks are not
all an idle server stores: its connectors keep pulling (M3b).

| Figure | Old | New | Predicted | Ratio |
|---|---|---|---|---|
| bytes per `people.update` | | | about 2,200 against 312 | |
| bytes per `reservations.book` | | | about 3,000 against 416 | |
| bytes per read call (`people.list`) | 0 | | about 1,500 | |
| bytes per idle hour, phase 3 (3 bindings) | 0 | | about 640,000 | |
| bytes per idle day from ticks, whole application (15 bindings) | 0 | | about 78,000,000 | |
| bytes per idle day from connector polls (M3b; phase 3 reports the prediction, T677a–c measure it) | 0 | | about 57,000,000 | |
| bytes per idle day, whole application, ticks and polls | 0 | | about 135,000,000 | |

**M3b. Connector polls on an idle server** (review 12). Each pull stores the sync module's `<sub>.started` and
`<sub>.ended`, `outcall.want`, `go`, `request`, `answered`, `result` and `done` (about 1,200 bytes with their share of
COMMIT records, each record 48 bytes of frame and head plus its payload), the answer body (inline, or a blob the host
stores), one `<sub>.parse_next` per slice, and every put twice (Outside's EVENT and the receiver's RECEIVED record),
because a parse emits a put for every record of the page and only the receiver drops an unchanged one. Today none of
this is stored (section 0). The prediction assumes the synthetic venue of T690a: a menu of 300 items in 30 groups,
90 events and 10 series in d1's window, 300 reservations in the reconcile window, 3 wallets, 20 beneficiaries, no
sale, receipt or reservation change while idle.

| Connector | Pulls a day while idle (periods of 4.7) | Bytes a pull, predicted | Bytes a day, predicted | Measured by |
|---|---|---|---|---|
| d1 | `RESV_CHANGED` 1,440 (60 s); `EVENTS` and `SERIES` 144 each (600 s); `RESV_ALL` and `RESV_MISSING` 24 each (3,600 s) | 1,500 (empty change list); 100,000 (36 KB of events and 90 puts); 10,200; about 310,000 (300 reservations and their puts); 1,500 | about 25,500,000 | T677b |
| icash | `ITEMS` and `GROUPS` 144 each (600 s); `COMPLETED`, `DELETED`, `OPEN` 96 each (900 s idle); side pass 144 (600 s); logins | 195,000 (75 KB of items and 300 puts); 17,700; 1,500 each; 1,500 | about 31,000,000 | T677a |
| viva | `SALES` 48 (1,800 s idle); `WALLETS` 96 (900 s); `ACCOUNT_TXNS` 48 (1,800 s); `BENEFICIARIES` 4 (21,600 s); token 24 | 1,500; 3,300; 1,500; 15,200; 1,200 | about 550,000 | T677c |
| all three | | | about 57,000,000 | |

Each of T677a–c measures its row over one simulated idle day with the answers of the synthetic venue and reports
records and bytes a day; the lead adds them to `decisions.md`. The line for the owner (AH3) then reads: "idle growth:
ticks about 78 MB a day; connector polls add about 57 MB a day (predicted, `port.md` 4.9 M3b; measured by T677a–c);
together about 135 MB, above the checkpoint's 100 MB flag". The options the owner weighs with it, none of them in
this plan: ticks only while a conversation is open (AH3); longer idle periods for the catalog and calendar pulls; a
parse module that keeps a digest per record and emits a put only for a changed one.

**M4. Bounds.** Venue's and Front's static step bounds from `evplan` against their budgets; the largest step actually
seen in W1; `F`, `S`, `D`, `P` of the phase 3 application (4.8).

**The checkpoint.** The lead copies, per figure, the old value, the new value and the ratio into `decisions.md`
and marks each figure that passes its flag: code lines of "both" above 6,900 (the prediction plus 25%); stored bytes
per writing call above 4,000; idle growth of the whole application, ticks and polls, above 100,000,000 bytes a day
(the prediction already passes it, M3b); W1 calls per second
on a real file below 100 or below a third of the old; replay below 10,000 records a second. A flagged figure is
written down with its numbers before phase 4 starts (frame §4); whether the design costs more than it saves is the
owner's call on those numbers.

### 4.10 Time

Ruling N1, as `runtime.md` decision 10 and §12.2 R8 state it: a driver input's step (`clock.tick`,
`http.received`, `outcall.answered`, `io.blob_stored`) and `rt.started` read the wall clock; a step started by a
routed record carries its origin's stamp; every record of a step carries the step's stamp. A call is admitted in
Front's `mcpserve.serve` step, so its `call.request_<n>`, `call.asked`, typed request, facts, `answered` and
`call.reply` all carry the admission time, in every system. The envelope holds no time (host 11.1, ruling P Q7).

**Payload time fields** (inventory §4: 120 fields in 67 payload pairs):

| Group | Fields | What happens |
|---|---|---|
| kit kinds the host replaces | 6: `club_tick` `now_utc`, `mono_ms`; `club_net_done` `retry_after_s`, `now_utc`; `club_called` `now_utc`; `club_net_wanted` `deadline_ms` | the kinds go: `clock.tick` (its head time and `missed`), `outcall.result`, the head of the call's chain, `outcall.queue`'s `lost_left_s` |
| removed: "when this happened" | 34: keysync `wanted.now_utc`, `started_utc`, `ended_utc` (now host `signin.fetch`, which keeps them out too, host D32); payreq `requested_utc`, `marked_utc`, `cancelled_utc`; bankbook void `decided_utc`; monthend mark, close, reopen `decided_utc`; recon member, dissolve `decided_utc`; d1 `started.now_utc`, `ended.now_utc`; requests open, edit, status, comment `at`; icash `ended.now_utc`; invoices `seen_utc` and reading, mark, payment `decided_utc`; forecast `made_utc`; ledger `recorded_utc`, `voided_utc`, `counted_utc`; notify `done_utc`, `opened.raised_utc`, `raise.raised_utc`; resv request `at_utc`; contracts approval `decided_utc`; shifts commit `since_utc`; viva `ended.now_utc` | the field leaves the payload; the fold or handler that read it reads `head->time_us` / 1,000,000 (for example `requests` sets `changed_utc` from the head, `d1` its `since_utc`); the converter puts the old value into the head (section 7.2) |
| kept: days, nights, months | 41: every `night`, `*_day`, `month_day` and `day` | data: the night or day a record is about |
| kept: durations | 10: 5 `retry_after_s` (a server's answer), `arrival_min` 2, `reference_months`, `daily_minutes`, `break_minutes`, `minutes` | data |
| kept: event and shift times | 6: calendar `start_utc`, `end_utc`; frozen `start_utc`, `end_utc`; planned rows `start_utc`, `end_utc` | data: when the event or shift is |
| kept: outside records' times | 10: card sale `ins_utc`, wallet txn `created_utc`, receipt `complete_utc`, icash and viva `newest_utc`, invoice file `modified_utc`, `resv_outside.updated_utc`, website `cancelled_utc`, reservation `created_utc`, `updated_utc` | data from outside; where a call sets `created_utc`, `updated_utc` or `cancelled_utc` (`resv_effect.c` copies `at_utc`), the handler copies the head time |
| kept: taken-up-to marks | 2: `cardpay` and `sales` `up_to_utc` | data: a point in the outside system's history |
| kept: pull windows | 10: icash `arg.from_utc`, `mark_utc`, `now_utc`; viva `arg.from_utc`, `to_utc`, `mark_utc`, `pass_to_utc`, `now_utc`; viva `done.from_utc`, `to_utc` | data: the window asked for; `arg.now_utc` is the pull's reference time inside the 56-byte argument (D26), set from the tick step that plans the pull |
| kept: balance time | 1: wallet `changed_utc` | data: the time of the balance reading, the pull's reference time |

So 34 fields go and 80 stay as data; the 6 kit fields go with their kinds.

**Every old comparison with "now", classified (D39).** Checked in the old code (`grep` of every comparison and
difference of a time with "now" under `systems/club`, tests excluded):

| Old comparison | Where | Becomes |
|---|---|---|
| due times, periods, retries, back-offs, give-ups, holds, ages: `now >= t + C`, `now < t` | `icashsync_pick.c`, `vivasync_pick.c`, `d1sync_next.c`, the `GIVE_UP` checks of `icashsync_react.c` and `vivasync_react.c`, viva's failing streak and token expiry, d1's call-cost rate limit | counts of seconds (4.7 "Times in the sync states"), set by the fold of an own record (`<sub>.ended`, `<sub>.started`) and counted by ticks; the `*_CLOCK_BACK_S` guards stay only where a data window uses them |
| the key fetch's pacing and the access log's window (`keysync_pace.c`) | now host code | host's counts (T534g, T559, T566) |
| pull windows and marks: `from = mark − overlap`, `newest + lag`, `since_utc` with `D1_STALE_S` | the three wires and syncs | data times, compared with the tick's time as today; a tick of unknown time plans no pull |
| an event near now (`ICASH_ACTIVE_S`, event lead and tail) | `icashsync`, `vivasync` | data |
| the local day or night of a tick (`eutime_local_day`, `eutime_night`) | `contracts_watch.c`, `payreq_watch.c`, `invoices_tick.c`, `monthcheck_watch.c` | data: the watches compare nights, due dates and month ends with the tick's day as today |
| events that started in the last 31 days (`SHIFTS_FREEZE_LOOKBACK_S`) | `shifts_freeze.c` | data |
| upcoming events (`end_utc >= now`) | `cal_upcoming.c`, `cal_series_select.c` (in tool reads) | data, against the call's admission time |
| an event ended before the request (`end_utc <= at_utc`) | `resv` | data, against the admission time |
| a token's `exp`, `nbf` | host `edgetoken` | stays (AF1) |

Folds that keep a time (`requests` `changed_utc`, ledger and notify times) store the head time of the record as the
old code stored the payload field; lists sorted by such a time sort by value, as today. The lake partitions each row
by its own `time_us` (section 8); the converter carries times forward without ordering them (section 7.2). Each
module with a data-time comparison has `a_step_older_than_the_last_is_handled` and
`a_step_of_unknown_time_decides_nothing_that_needs_it`; each with a count has the four clock tests of 4.2.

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

- `tools/parity/case/`: the case and transcript formats, and the comparing program. A step at a simulated time is an
  MCP call, a number of clock ticks, a scripted outside answer (service, operation, status, body file), a crash and
  restart, or a capture from the last reply with `$NAME` substitution; plus `tools/list` and `initialize`. A call
  names its credential (none: no identity header; a fixture token for an email of `tools/parity/keys`; or raw header
  text, as the conformance script's `raw:`) and its form (family and action, or an old tool name such as
  `list_people`), so the identity cases of the conformance script (lines 1546-1610) are cases. A transcript line is
  the step, `isError` and the exact text. The comparing program takes the two transcripts, the two dumps of 7.3 and the
  accepted differences of 6.4, and passes a case only when every line is equal or is matched by one accepted entry.
- `tools/parity/keys/` (T600e): the key fixture as data, shared by both runners: a JWKS document of an invented test
  key, made once with `openssl` under the task's scratch directory, and tokens pre-signed with it for a list of
  fixture emails (callers 1 to 16, the 254-byte and UTF-8 emails of `tk_tokens_1.c`'s cases, and a reader email of 55
  bytes for 4.3's caller rule 4), with `nbf` and `exp` around the cases' simulated time. The private key is not kept;
  the issuer and audience are invented names under `example.com`.
- `tools/parity/old/`: runs a case on the old app through `app.h` with `simclock`, `simfs` and a scripted
  `app_https_t`, in enforce mode: the old `keysync` fetches the fixture's JWKS from the scripted transport and the
  old token check admits the fixture tokens, so both sides judge every identity case by the same keys. Edits no old
  code. Keeps the old log it wrote (the synthetic logs of section 7.4). A case may start from a seed log. Writes the
  golden `tools/list` and `initialize` once (`tools/parity/golden/`) and the golden rows: a byte dump of the old
  registry under `tools/parity/golden/rows/`, with every `mcp_tool_t` of every toolset (name, title, description,
  schema, flags), every family (name, title, summary, order), every action (family, name, summary, tool) and the
  server row. The golden `tools/list` cannot serve for the tool rows: the old server lists families, each built from
  its actions' tools (`lib/fmt/mcp/src/methods.c` lines 124-127, `famlist.c` lines 46-66), so a tool's own bytes never
  appear in it; and a test under `systems/` may not depend on `systems/club` (`evborders.py` lines 324-332). The
  catalog and Front table tasks compare their rows with these files through a target of `tools/parity/golden`, which
  the border check allows: it limits a catalog's or system's dependencies only under `lib/` and `systems/`
  (`library_rule`, lines 305-315; `system_rule`, lines 335-349).
- `tools/parity/new/`: runs the same case on `apps/club/app` in `lib/sim/hostsim` (host 8, H11), with
  `hostsim_quiesce`. Callers sign in: `signin.fetch` (host T566) fetches the fixture's JWKS from the scripted HTTPS
  answer for the issuer's keys path, and the case's callers carry the fixture tokens; `hostsim`'s own key fixture
  (T561) is not needed for parity. A seed log is converted by `tools/convert` and the new side opens the converted
  file. It keeps the raw file it wrote (`keeps_the_new_file`). The simulated wall clock moves only as the case says;
  ticks carry `missed` as the loop computes it.
- The two runners are separate programs, never linked into one (the old and new `people` symbols would clash); a case
  is run by starting each, then the dumps of 7.3 on the old log and the new file, then the comparing program.
- Between steps both run to quiescence: every queued input, every routed record and every driver request is
  handled before the next step. The comparison therefore relies on no order between systems (D27).
- After every case, the state is compared (AI4): `tools/dump/old` on the old runner's log and `tools/dump/new` on the
  new runner's file, line for line, on every compared and derived selector of 7.3. A wrong stored fact that no reply
  of the case prints (a wrong field, a missing `caller.gone`, a drifting `n_rejected`) fails the case.
- In phase 3 the golden `tools/list` is compared for the tools present only (the entries of `people` and
  `reservations`, byte for byte, in their order); T678a compares the whole list.

### 6.2 Where the cases come from

| Source | Covers |
|---|---|
| conformance script | its club sections translated by hand into case files per family, with captures: the `{}` call of every action and the 185 targeted calls |
| old tool tests | ported into the `ask` and view tests with names and expected strings (D24); a coverage script fails if an old case's name is missing from the new tests, or if an expected string of an old case does not occur in the new test of the same name (so the string is asserted for that case, not only somewhere); all 1,141 cases |
| sweeps (`tools/parity/sweep/`) | per tool from the golden `tools/list`: `{}`; each required argument missing; each wrong JSON type; an unknown key; integer and length bounds ± 1; empty and blank strings; an invalid escape; from empty, typical and full seeds |
| scripted outside answers | from the old `joint` tests' fixtures (invented data); crash-in-flight cases for every class of section 4.7, including a request delivered again after the restart, which is never sent, and a want still queued at the restart, which is sent once after it (W2) |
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
for byte; and after every case the two dumps of 7.3, line for line (AI4). Golden files are written once by the old
runner.

An accepted difference is one entry of `tools/parity/accepted/<family>.txt`: the case id, the step number (or `dump`
and the selector), the exact old line and the exact new line, both as the transcript or dump escapes them. The
comparing program accepts a differing line only when an entry matches all four exactly; there is no pattern, so an
entry never hides a second difference in the same step. Each entry has a line in `plan/wave5/parity.md` (created by
T608b) with the same case and step, the reason, and the lead's initials and date. Expected kinds of difference:

| # | Difference | Why |
|---|---|---|
| 1 | `the change could not be recorded` and every "not recorded" outcome | the host stores before any reply; a failed write stops it |
| 2 | `the list of … is not available` and the other "slice not available" texts | a view always has its declared state |
| 3 | notification numbers when two systems raise in the same second | numbering follows the order Front takes routed records, which `runtime.md` §9.1 does not fix between systems (I port 5, D5) |
| 4 | a watcher or connector reacts at the next second instead of right after a write | no tick after a write (D23); no text changes |
| 5 | a pull of a large page ends up to 7 seconds later (one slice of 64 records per tick) | the bounded parse goes on in `clock.tick` steps (4.7); sync status texts change only in their timing |
| 6 | a books account id that does not fit 32 bits is refused where today it wraps (`4294967297` read as account 1) | the new reader refuses a number it cannot hold (`decisions.md`, open item of T540e, (3)) |
| 7 | a wall clock set back or forward no longer moves a connector's next pull, retry or give-up | counts of seconds (D39); only timing, no text |
| 8 | a call that a refused step in Venue, Money or Outside stopped gets today's internal-failure text at the next tick, not a bare 500 | host D26; today such a call never reaches a refused step |
| 9 | `apply_certain_matches` makes matches of at most 64 member records a call (32 matches of two members) where today one call makes up to 200; the rest comes with today's words "K more certain suggestion(s); call again for the rest." | a step stores at most 64 records of a kind (`EV_MAX_MOST`); ruling BP. Open with the owner |

The client-visible differences of the host (60 KiB bodies, 256-byte ids, the outcome-unknown answer after 100 s,
four requests at once, the key age of AG4) are `host.md`'s, section 1.1, and `decisions.md`'s.

## 7. Data conversion

### 7.1 The converter

`tools/convert/` is an offline C program: `convert <old log> <raw event file>`.

- **Frame** (`tools/convert/frame/`): reads the old log with a vendored reader (header, CRC-32C per record, torn
  tail cut in memory only, corruption stops; the old log is opened read-only and never written); groups records by
  `corr`; hands each record to its system's mapping; assigns `seq` from 1 per system; writes through
  `rawfile_open`, `rawfile_put_event`, `rawfile_seal`, `rawfile_put_body`, `rawfile_commit` (`runtime.md` 12.2 R6)
  to a new file under a temporary name that does not exist before. It creates the file with `import`, so the begun
  IMPORT mark is part of the write that creates it (ruling Q3); then the converted groups, then a group with the
  ended IMPORT mark; then it renames. A converter that dies leaves no file or one a host refuses (`EVHOST_LINKS`,
  decision 43); the temporary file is never opened for writing again (a rerun starts a new one), so the cut of
  ruling AA1 never runs on it. The frame copies no raw file bytes into any event (§12.2 R6, ruling O). It takes the
  application (`ev_application`) as a parameter, for the routes of its deliveries.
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
- **State that is not converted.** Counts of seconds and sync states start empty (D14, D39). `notify.raise` was never
  stored (`EV_EPHEMERAL`, `systems/club/notify/alerts/src/notify_types.c` line 10), so no converted raise exists: a
  raiser's raised set comes from the delivered `notify.opened` and `notify.rejected` alone (D13), whose folds mark a
  pair raised or leave it unraised as today's `notify_raised` would find it in Front's slice. 7.3 compares the two, and
  T636a and T691a run a day of ticks on a converted seed and expect no new notification.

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
| money/sales | 5 | same; plus one `sales.night_figures` per touched night (below) | |
| money/forecast | 3 | same | |
| money/ledger | 5 | `entry_added`, `entry_voided`, `count_recorded` with their texts; `rejected` | `text_set` |
| pos | 17 | same | |
| bank/cardpay, wallet, payreq | 3, 5, 5 | same; `payreq.added` with its reason | `reason_set` |
| invoices | 7 | `reading_set`, `corrected` with texts; others same | `text_set` |
| books/bankbook, recon, fiscal, monthend | 6, 4, 3, 5 | record events with their texts; others same | `text_set` |
| notify | 4 | `opened`, `done` with the note, `rejected`; their deliveries to the raising system by the routes | `note_set` |
| icash, d1, viva, access | none stored | none: sync states start empty (D14); the key store is host state | |

119 old stored kinds. A mapping task depends on the catalogs of its kinds.

**Night figures** (review 21). The frame folds nothing while it converts, so `tools/convert/money` computes the
figures in a second pass: after the last converted group and before the ended IMPORT mark, the frame opens its own
temporary file read-only (a read-only open cuts nothing and writes no side file, ruling AA1) and runs `evreplay_run`
in `fold_only` mode over its committed groups with the club application; `evreplay_selector` then gives the folded
`money.sales_shared` part, and for every night a converted sales fact touched the mapping calls the same pure function
the live `sales` handler uses to publish the figures (`sales_night_figures_of(part, night)`, written by T643a), and the
frame writes one `sales.night_figures` per night in its own group, its head time that of the night's last converted
sales fact, then their deliveries in a later group, then the ended mark. Because a night's figures depend only on that
night's facts, the final state gives the figures as of the night's last fact. T651a depends on T643a for the
function; the frame's second pass is part of T606a (`a_fold_only_pass_reads_the_file_being_written`).

### 7.3 Proving state equivalence

- `tools/dump/old/`: replays an old log into a hub of the old modules and prints one canonical line per record of
  each of the 27 slices fed by stored facts, through the old selector functions, and checks the 4 sync slices are
  initial.
- `tools/dump/new/`: folds a raw event file with `evreplay_run` in `fold_only` mode and reads `evreplay_selector`
  and `evreplay_state` (§12.2 R7); prints the same lines from the new states, the shared modules included (a copy is
  printed with the subset of its owner's lines it holds). It opens the file read-only, so it never cuts a tail or
  writes a side file (T514b `read_only_open_writes_no_side_file`).
- **Every new selector is in one class** (review 13). `tools/dump/new` walks every selector of the application it
  folds and stops on one that is in no class of its table (`every_selector_is_classified`); each dump task lists its
  selectors in its README with their class:

  | Class | Selectors | Compared with |
  |---|---|---|
  | compared | the domain states and shared folds that replace an old slice: `venue.calendar`, `venue.people`, `resv`, `cal`, `shifts`, `contracts`, `requests`, `money.sales_shared`, `money.ledger_shared`, `money.bank`, `money.invoices`, the `pos`, `books` and `notify` states | the old slice's lines through the old selector functions, line for line |
  | derived | a raiser's raised set (`labourwatch`, `payreq`, `watch`, `monthcheck`, `viva_sync`); a copy of another system's facts (`venue.money`, `money.venue`, `outside.venue`, `outside.money`, `front.people`); `sales.night_figures` | the raised set against `notify_raised` of the old notify slice over every (kind, subject) the old slice holds, the pair raised exactly when today's raiser would not raise it again; a copy against the subset of its owner's old lines it holds; the figures against the old `sales_night*` selectors |
  | starting empty | counts of seconds; the sync states apart from the raised set; `people.seed`; parse walks; the books of forwarded `seq`s; `call.unwrap`'s start marks, `declare.progress`, and every host state of Front (`caller.directory`, `endpoints.table`, `signin.*`, `outcall.queue`) | the module's initial state after `rt.started`; the dump prints them and the line must equal the initial line |

  The class of a selector holds for the parity dumps of section 6 as well: after a case, compared and derived
  selectors are compared, and a starting-empty one is not (its content is the module tests' to prove).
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
  printed (C18, `runtime.md` 12.2 R6), and a read-only open writes no side file and cuts nothing (ruling AA1). For
  each EVENT and RECEIVED record whose (system, `seq`) is above the mark of its system it prints one tab-separated
  line: system, kind, `seq`, `cause`, `time_us`, received flag, origin system, origin `seq`, payload as hex. It never
  prints the last group of the file: it prints only groups followed by at least one later byte of the file. The host
  writes a group's records only after the COMMIT of the group before returned from its `append_sync` (`runtime.md`
  8.6 steps 4 and 5), so a group with bytes after it was synced and is never cut later; the last group, which a
  recovery might still cut (12.2 R6, ruling AA2), waits for the next run. Rows once written are therefore never taken
  back, and no (system, `seq`) is printed twice. Then it prints the new marks with the last printed group's COMMIT
  (offset, `group_number`, CRC); at its next run it checks that those bytes are still that COMMIT and stops, printing
  nothing, if not (a file replaced under the lake). It never writes the raw file and links nothing but
  `lib/rt/rawfile` and `lib/io`.
- **`tools/lake/parquet/`**: a shell script and one SQL file that run a pinned DuckDB through `uv` on the printed
  lines and write `<lake>/<system>/<kind>/<yyyy-mm-dd UTC>/part-<first seq>-<last seq>.parquet` under a temporary
  name, with each row in the day of its own `time_us` (a batch may hold rows of several days in any order, and
  rows of unknown time go to the day `unknown`), rename them, and only then replace the marks file. A crash before
  the rename repeats the batch; after it, nothing is lost or repeated.
- **Rigor** is lower by the owner's decision: house style and frame limits for the C printer, no gate grading for
  the script; no server target depends on either (checked by a test that queries reverse dependencies).
- **Tests (printer):** `prints_committed_groups_only`, `a_torn_group_is_never_printed`, `marks_skip_printed_records`,
  `the_raw_file_is_never_written` (simfs write count 0), `no_side_file_is_written`,
  `an_empty_and_a_64_KB_payload_print`, `received_records_name_their_origin`,
  `rows_out_of_time_order_go_to_their_own_day`, `the_last_group_waits_for_a_later_record`,
  `a_replaced_file_stops_the_run`. **Script:** `duckdb_reads_every_column_back`,
  `a_rerun_after_a_crash_gives_each_row_once` on a small fixture.

## 9. Removal (phase 6)

T694a tags the last commit with the old code as `wave5-old-final`, records the old runner's transcripts of every
case file and the old dumps as golden files, and switches every package that runs the old side to them. Every
comparing package reaches the old side through one place, so the switch is three paths in T694a:
`tools/parity/case/` (the comparing program reads golden transcripts and golden old dumps where it ran
`tools/parity/old` and `tools/dump/old`, so every `tools/parity/cases/*` package switches with it),
`tools/convert/check/` (its old dumps from golden) and `tools/parity/readsweep/` (its old answers from golden).
Golden files of the committed fixture logs (under 1,000 records each) live in `tools/parity/golden/` and
`tools/dump/golden/`; the golden dumps and transcripts of the full-size synthetic logs are not committed to the public
repository: they live under `/data/simple-cache/golden/`, and `tools/dump/golden/full.sha256` holds their hashes with
the `tools/loggen` seed and command that make the logs again. Then:

| Step | Task | Deleted | Why this order |
|---|---|---|---|
| 1 | T695a | `tools/parity/old/`, `tools/bench/phase3/` | both link or run old code; the phase 3 report stays in `plan/wave5/phase3-measure.md` |
| 2 | T695b | `tools/dump/old/` | links old code; nothing reads it after T694a |
| 3 | T696a | `systems/club/root/` | nothing depends on it |
| 4 | T696b | the 14 tool modules under `systems/club` | only `root` used them |
| 5 | T697a | `systems/club/{icash,d1,viva,access}`, and with `access` the differential test and fuzz of `lib/fmt/keyset` (`keyset_differential_test`, `keyset_differential_fuzz`, `lib/fmt/keyset/BUCK` lines 44-48 and 56-60, which depend on `//systems/club/access/keywire`) | nothing else depends on them; a differential test goes in the step that deletes the module it compares with |
| 6 | T697b | `books/monthcheck`, `staff/contracts` | the two old modules that read across Venue and Money |
| 7 | T698a | the old Money event modules, with `lib/fmt/euro`'s differential test against `invoices_to_euro` | Venue no longer depends on them |
| 8 | T698b | the old Venue event modules, `notify/alerts`, `base`, then `systems/club` | everything old included `kit.h` |
| 9 | T699a | each `lib/` module with no reverse dependency: expected `lib/rt/{rx,rxwire,rxindex,elog,sel}`, `lib/ds/textparts`, and `lib/rt/{ev,dlog,mbox}` only if `lib/sim/trace` and `lib/sim/simhost` no longer use them | decided by a reverse-dependency query, not by this list |

Before each step's merge the lead runs a reverse-dependency query on the packages it deletes (no target outside them
may depend on them); today the only dependency of `lib/`, `apps/` or `tools/` code on `systems/club` is keyset's,
which step 5 removes (a search of every `BUCK` outside `systems/club` for `//systems/club`); the port adds
`lib/fmt/euro`'s (step 7) and the tools of steps 1 and 2, and T694a's switch leaves no other.

`lib/fmt/mcp`, `lib/fmt/httpsrv` and `lib/fmt/claims` stay: the host uses them (C26). After each step: the tree
builds; every test passes in both modes; the conformance script passes in managed mode against `apps/club/clubd`
(with the idle check changed as decided); parity cases match golden; dumps match golden; `tools/convert` builds
(it vendors its layouts and the old log reader). After step 8 the binary serves all 15 families.

## 10. Risk register

| # | Risk | How it would show | What the plan does |
|---|---|---|---|
| 1 | Argument texts differ: 95 of 99 actions need more than a field table | sweep and case transcripts differ | `ask` modules in the old order (D28); every old case ported; 39 new cases (6.3); sweeps |
| 2 | Size: `tools/list` 61,272 bytes against a 64 KB event; answers up to 1 MiB; bodies up to 64 KiB | list cut; parse sees half a page | the host builds `tools/list` from `endpoints.table` (H3) and sends it in parts; blobs and bounded parse (4.7); longest cases in parity |
| 3 | A secret reaches the raw file or the lake | canary found | J2, J12, J13, AB in the host; every Outside case scans the raw file and the lake for canaries |
| 4 | Everything is stored: 15 tick records a second (about 78 MB a day idle) and the connectors' idle polls (about 57 MB a day predicted, M3b), reads, replies, answers | file too large, replay too slow | ticks measured in phase 3 (M3), polls by T677a–c, both on the full-size log; numbers to the lead before phases 4 and 6; section 12, Q3 |
| 5 | Lag across systems changes outcomes that were synchronous | duplicate raise; first call refused; push a tick later | D13 pending sets; caller answers by email (D21); quiescence in parity; nothing relies on cross-system order (D27) |
| 6 | Converter errors found only on the real log | dump differences | mapping per system during phase 4 on synthetic logs; fill-to-cap log; a wrong locked entry is replaced by a new one |
| 7 | Limits: 20 instances (books 18), 16 reads per module (`monthcheck`, `view_status`), 8 shared modules per system (Money 5) | wiring check fails | counts in 4.5; a module above 16 reads is split by the reads it needs |
| 8 | A catalog locked early is wrong | a field missing | catalog round reviewed by the lead; a correction is a new entry |
| 9 | A bounded parse cannot resume inside the JSON at an element start with `jpull` | parse tasks stall | the walk records the array path; if `jpull` cannot start at an element, the parse re-reads from the array start to the offset each step (at most 1 MiB per step) |
| 10 | Old code changes during the wave | parity passes, production differs | old code frozen; mirror task and parity re-run |
| 11 | 183 tasks for the port | slow rounds | four at a time; catalogs and shared modules first; lettered ids (D30) |
| 12 | Old data outside a range | the converter stops on a value | the range is widened in its lock before converting, never the data (D33, ruling O); the fill-to-cap synthetic log finds most cases in phase 4 |
| 13 | Time is not monotonic within a stream (N1); the wall clock jumps | a watch or connector waits or fires wrongly | deadlines are counts (D39); data-time comparisons signed as today; the tests of 4.2 and 4.10 |
| 14 | The secret-echo check refuses a page that shares a public run with a held secret (a date, a prefix) | a connector fails on every pull of that page | the class retries; the status shows failing; viva raises after a day; the operator line names the host; the parity cases include such an answer for each connector |
| 15 | A walk outlives its call | `LOST` while puts still come, a stray result | at most 13 slices (4.7), tested per parse module |
| 16 | A refused step repeats every second (a defect that refuses each retry) | the host closes at `refusal_limit` 8 | intended: a refused step is a defect; the module tests of 4.2 make it rare; the operator restarts after the fix |
| 17 | Fifteen of the sixteen unwrap descriptors are outside the glue check until T558b | a glue fault in `call_2_module` or `call_3_module` unseen (closed by T558b, AP1) | Money's and Outside's system declarations wait for T558b (section 11) |
| 18 | A mis-declared tool table sends calls to the wrong subsystem | a family answered by another subsystem | `declare_tables_check` in `club_wiring_test` (D44) |
| 19 | Two module packages with one last name give one C prefix | a duplicate symbol at a link, late | D50's names; `module-basename-twice` in the merge check from T600f, before the first module task |

## 11. Tasks

Ranges of ruling H3. One module per task; a task may also hold the one catalog directory it needs (H4); every
task's paths include the whole `tests/` directory of its module (ruling AG1, 4.2). Several tasks share a number, told
apart by a letter (D30, N2). Every row names every task it needs (ruling S5): runtime tasks from `runtime.md` section
13, host tasks from `host.md` section 10 (T530a–T567), port tasks from this section; no id clashes. The merged
tasks every row of a kind needs, named once here and not repeated in the rows: a catalog or foreign catalog T511,
T512, T522 (`evdecl`, `evcat`, `evlock.py`) and the library catalogs it lists (T530a clock, T530b io, T532 call,
T533a declare, T533b–d endpoints, T534a caller, T534d outcall); a module the bench kit T521 to T521d and the runtime
follow-ups T516c (a handler of `rt.step_refused`, a fold of an own routed-out foreign kind) and T517c (blob windows);
every `ask` T540a–f; every view T541, T541b, T541c; a file tool T514 (with T514b), T519b and T520 where it opens or
replays a file. "Waiting" names the host round of `host.md` section 10 whose merge a row waits for. Model: Opus for
a parser, an access decision, a file format or money (H5); Sonnet otherwise. At most four building tasks at once,
phase 2 tasks still building counted; no two running tasks share a path; tasks that edit `apps/club/app` or
`systems/front/system` are chained in their dependencies (4.8). No task edits `tools/evscopes.toml`: the lead adds the
lines of 4.8 once before round 1 (AI2). Every module path below has the last name D50 gives it.

The rules of 4.2 apply to every module row: the tests of the table "Rules every module task proves" for each rule
that applies are part of "Tests" without being repeated; a row names the module-specific ones.

### 11.1 Phase 3 (T600–T609)

| Id | Paths | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T600a | `tools/parity/case/` | — | `reads_every_step_kind` (call, ticks, scripted answer, crash and restart, capture, `tools/list`, `initialize`); `a_call_names_its_credential_and_form` (none, a fixture token for an email, raw text; family and action, or an old tool name); `a_bad_line_is_refused_with_its_number`; `captures_and_substitutes`; `transcript_lines_are_stable`; the comparing program: `equal_transcripts_and_dumps_pass`, `a_differing_dump_line_fails_the_case`, `an_accepted_entry_matches_case_step_and_both_lines_exactly`, `an_entry_for_another_step_accepts_nothing`; fuzz `case_read_fuzz` | Opus (parser) |
| T600b | `tools/parity/old/` | T600a, T600e | `a_case_runs_on_the_old_app_with_simulated_time`; `a_fixture_token_signs_a_caller_in` (enforce mode, the fixture's JWKS from the scripted transport); `a_token_of_another_key_is_refused`; `same_case_twice_same_transcript`; `writes_golden_tools_list_and_initialize` (into `tools/parity/golden/`); `writes_the_golden_rows` (every tool, family, action and the server row, 6.1); `scripted_answers_reach_the_adapter`; `keeps_the_old_log`; `starts_from_a_seed_log`; `writes_the_phase3_seed` (calendar, 128 people, 2,000 reservations, no waiting change, for 4.9); `takes_a_real_directory` (4.9 M2) | Opus |
| T600c | `tools/parity/new/` | T600a, T600e, T605f, T606a, T606b; host T561, T566 (round 17) | `a_case_runs_on_the_new_app`; `runs_to_quiescence_between_steps`; `starts_from_a_converted_seed`; `a_fixture_token_signs_a_caller_in`; `keeps_the_new_file`; `same_case_twice_same_transcript`; `ticks_carry_missed_seconds_as_the_case_moves_the_clock`; `tools_list_of_the_present_tools_equals_golden` (6.1); `takes_a_real_directory` (`hostsim` on the real-file port, R5) | Opus |
| T600d | `tools/parity/sweep/` | T600b | `writes_the_missing_required_cases`; `writes_every_wrong_type`; `writes_bounds`; `same_schema_same_cases` | Sonnet |
| T600e | `tools/parity/keys/` | — | the key fixture of 6.1 as data: `the_jwks_holds_one_rs256_key`; `every_token_verifies_against_the_jwks` (with `lib/io/rs256`); `every_fixture_email_has_a_token`; `no_private_key_is_kept` (no PEM private key under the directory); `the_validity_covers_the_case_clock` | Sonnet |
| T600f | `tools/evborders.py`, `tools/tests/test_evborders.py` | — | the finding `module-basename-twice` (D50): for each application, two module, shared or generic packages of its systems and of `lib/mod` with one last directory name, each named with the other; `two_modules_with_one_name_are_refused`, `a_module_named_like_a_library_is_refused`, `a_catalog_or_system_directory_is_not_a_module` (every `catalog`, `foreign`, `system` passes), `the_demo_passes`; the repository's findings stay those of `tools/tests/repository_findings.txt` | Sonnet |
| T601a | `systems/venue/calendar/catalog/` | T600b (golden rows) | `calendar_lock_matches`; layout and value checks per entry; `tool_rows_equal_golden` (against `tools/parity/golden/rows/`); `lists_clock_call_and_declare`; fuzz of the value check | Sonnet |
| T601b | `systems/venue/people/catalog/` | T600b | as T601a; `call_and_caller_libraries_listed`; `seed_next_is_internal_with_its_done_field`; `answered_carries_include_removed` (0..1) | Sonnet |
| T601c | `systems/venue/reservations/catalog/` | T600b | as T601a; `texts_of_a_booking_fit_one_tail`; `outbound_facts_are_external` | Sonnet |
| T602a | `systems/venue/shared/venue_calendar/` | T601a, T600f | every old `cal_fold` and `cal_select` case; `night_of_an_event_as_before`; `stored_event_index_past_the_array_changes_nothing`; fuzz with stored extremes | Sonnet |
| T602b | `systems/venue/shared/venue_people/` | T601b, T600f | section 4.3 `venue.people` | Sonnet |
| T603a | `systems/venue/people/people/` | T602b | section 4.3 `people` (the caller rules of `caller.c`, the announcement duty of T555) | Sonnet |
| T603b | `systems/venue/people/people_ask/` | T602b | section 4.3 `people_ask`; host 5.1's shape | Opus (parser) |
| T603c | `systems/venue/people/people_view/` | T602b | section 4.3 `people_view`; host 5.3's table | Sonnet |
| T604a | `systems/venue/reservations/resv/` | T601c, T602a | every old `resv` fold and react case for website inputs and tick; `text_missing_shows_incomplete`; `unchanged_put_emits_nothing`; the `resv` tests of 4.4 | Opus (state machine of outbound changes) |
| T604b | `systems/venue/reservations/resv_change/` | T604a | every old react case of book, update, cancel, reinstate; `taken_table_is_refused_with_the_table`; `created_and_updated_take_the_admission_time`; `a_full_change_list_forgets_the_oldest_closed_change`; `a_refused_step_leaves_the_conversation_open` (4.4) | Sonnet |
| T604c | `systems/venue/reservations/reservations_ask/` | T604a, T602a | every argument case of the old `resvtool` tests; host 5.4's order; the texts of 6.3 it emits (reservations 20, 480, 481, 496, 527 where they are argument texts); `event_lookup_runs_before_other_fields` | Opus (parser) |
| T604d | `systems/venue/reservations/reservations_view/` | T604a, T602b | every reply case of the old `resvtool` tests; the texts of 6.3 it emits; `user_texts_are_written_as_resvtool_wrote_them` (tag 7, D43) | Sonnet |
| T605a | `systems/venue/foreign/` | — (its library catalogs merged) | `venue_foreign_lock_matches`; `lists_call_request_1_and_endpoints_verdict` (host D36) | Sonnet |
| T605b | `systems/venue/system/` | T601a, T602a, T602b, T603a–c, T604a–d, T605a; host T557 (round 16), T558 | each instance's `state_bytes`; calendar (slot 1) with no instance, people (2), reservations (3); `call.unwrap_1` (`call_module`) and `declare.rows` of people and reservations with the tool rows and own address as initial content; `declare_rows_own_address_matches_the_plan` for both; inputs `clock.tick` of people and reservations only (D42), budgets of 4.8; the bound reported (`evplan`) and below `step_bytes`; a one-system build passes in bench mode | Sonnet |
| T605c | `systems/front/mcp/catalog/` | host T530c, T534g (round 13) | `front_mcp_lock_matches` (the lock after T530c); the ten libraries in host 7.1's order, kinds 4096 to 4141 as host 3.9 | Sonnet |
| T605d | `systems/front/system/` (Front's table only: the `people` and `reservations` families and actions, the server row, the `/mcp` endpoint row) | T600b (golden rows); host T542 | `rows_equal_golden` (against `tools/parity/golden/rows/`); `the_mcp_endpoint_is_a_row`; `only_families_of_present_subsystems_are_declared` (D45); `declare_table_check` passes | Sonnet |
| T605e | `systems/front/system/` | T605c, T605d (Front chain); host T552, T553, T554, T555, T556, T557, T558, T559, T560b, T562b, T566 (round 17) | as T605b for `mcp`'s 9 instances (host 7.1, the form of T562b), Front's table of T605d as `declare.rows`' `initial`; `endpoints_own_address_matches_the_plan`, `declare_rows_own_address_matches_the_plan`; `mcpserve.serve`'s slot 0 bound to `call.request_1`, no other slot bound (D45); `signin.issuer` an input; Front's bound below 1,048,576 | Sonnet |
| T605f | `apps/club/app/` | T605b, T605e; host T542b (round 14), T564 (round 19) | `club_wiring_test`: sizes, strict build and bound, a removed route fails, `every_tool_is_declared_once_and_run_by_one_action` (`declare_tables_check`, D44), the phase 3 marks of 4.8 (`F` 9,502,944, `S` 13,705,480, `D` 20,971,520, `P` 34,677,000); the template `evhost_config` and root bindings as `apps/demo/app`; `every_outlet_has_a_binding` | Sonnet |
| T605g | `apps/club/clubd/` | T605f; host T551 (round 16), T561 (round 17) | the start-up refusals and exit codes of `clubd` minus `import`; `serves_people_over_mcp_in_simulation` with a fixture token | Sonnet |
| T606a | `tools/convert/frame/` | — (all its runtime tasks merged) | `cuts_a_torn_tail_of_the_old_log_in_memory`; `the_old_log_is_never_written`; `a_corrupt_record_stops`; `seq_starts_at_one_per_system`; `called_becomes_imported_call_per_system`; `deliveries_are_in_a_later_group`; `the_file_is_created_with_the_begun_mark`; `ended_mark_last`; `a_file_cut_before_the_ended_mark_is_refused_by_a_host`; `every_record_is_value_checked`; `a_value_out_of_range_stops_with_kind_field_and_value`; `head_time_is_the_old_stamp`; `no_raw_file_bytes_in_any_event`; `the_result_replays_same`; `an_unmapped_kind_stops_with_its_id`; `a_crash_at_every_write_point_leaves_no_output`; `a_rerun_never_opens_an_earlier_temporary_file`; `a_fold_only_pass_reads_the_file_being_written` (7.2, night figures) (all on a fixture application) | Opus (file format) |
| T606b | `tools/convert/venue/` (calendar, people, reservations) | T606a, T601a–c, T605f | one test per old kind; `sign_in_rejects_map_to_caller`; text joins and cut sequences; `vendored_layouts_equal_old_headers` (the `old_` structs, D16) | Opus (file format) |
| T607a | `tools/dump/old/` (frame; calendar, people, reservations) | — (old code only) | `an_empty_log_dumps_initial_states`; one line per record; `sync_slices_are_initial` | Sonnet |
| T607b | `tools/dump/new/` (frame; same subsystems and the shared modules `venue.calendar`, `venue.people`) | T600b, T602a, T602b, T604a, T605f, T606b, T607a | `an_empty_file_dumps_initial_states`; `every_selector_is_classified` (7.3); `old_and_new_dumps_of_the_phase3_seed_are_equal`; `no_side_file_is_written` | Sonnet |
| T608a | `tools/parity/cases/people/` | T600b, T600c, T600d, T603a–c, T607a, T607b | conformance people (lines 1708–1741) and identity (1546–1610) cases, with their credentials and old tool names (6.1); sweeps; the dumps compared after every case (AI4); coverage of `peopletool` by name and string | Sonnet |
| T608b | `tools/parity/cases/reservations/`, creates `plan/wave5/parity.md` | T600b, T600c, T600d, T604a–d, T606b, T607a, T607b | conformance reservation cases from a converted seed; sweeps; the dumps compared after every case; coverage of `resvtool` by name and string; the accepted differences of 6.4 met in these cases, as exact entries | Sonnet |
| T609a | `tools/bench/phase3/`, writes `plan/wave5/phase3-measure.md` | T608a, T608b, T605g | section 4.9: `reproduces_the_inventory`, `the_report_has_every_row_and_every_figure`, `old_and_new_run_as_two_processes`, M1 to M4 and the prediction of M3b | Opus |

**Start order and rounds.** Ruling AI1: rounds 1 to 6 wait for this revision and a short second review of its
changed sections, except T600a and T607a, which may start before; and every round waits for the lead's edit of
`tools/evscopes.toml` (4.8). Rounds 1 to 6 then need only merged tasks (T605c excepted, which waits for host round 13;
until it merges, round 4 runs three tasks), so they can run while phase 2 builds, as places free under the limit of
four agents; the rest follows the host rounds named. No two tasks of a round share a path.

| Round | Port tasks | Paths | Waits for |
|---|---|---|---|
| 1 | T600a, T600e, T606a, T607a | `tools/parity/case`, `tools/parity/keys`, `tools/convert/frame`, `tools/dump/old` | the scope lines (T606a: `tools/convert`) |
| 2 | T600b, T600f, T605a | `tools/parity/old`, `tools/evborders.py` and its test, `systems/venue/foreign` | T600a, T600e |
| 3 | T600d, T601a, T601b, T601c | `tools/parity/sweep`, three catalogs | T600b (golden rows) |
| 4 | T602a, T602b, T605c, T605d | `systems/venue/shared/{venue_calendar,venue_people}`, `systems/front/mcp/catalog`, `systems/front/system` | round 3; T600f; host round 13 for T605c |
| 5 | T603a, T603b, T603c, T604a | `systems/venue/people/{people,people_ask,people_view}`, `systems/venue/reservations/resv` | T602a, T602b |
| 6 | T604b, T604c, T604d | `systems/venue/reservations/{resv_change,reservations_ask,reservations_view}` | T604a |
| 7 | T605b, T605e | `systems/venue/system`, `systems/front/system` | round 6 and host round 16 (T557) for T605b; T605c, T605d and host round 17 (T562b, T566 and the modules before them) for T605e |
| 8 | T605f | `apps/club/app` | T605b, T605e; host round 19 (T564) |
| 9 | T605g, T606b | `apps/club/clubd`, `tools/convert/venue` | T605f; host rounds 16 and 17 (T551, T561) for T605g |
| 10 | T600c, T607b | `tools/parity/new`, `tools/dump/new` | T606b; host round 17 (T561, T566) |
| 11 | T608a, T608b | `tools/parity/cases/{people,reservations}` | round 10 |
| 12 | T609a | `tools/bench/phase3` | round 11 |

So 22 of phase 3's 32 tasks (rounds 1 to 6) can be done before phase 2 exits; T605b waits for `declare.rows` (T557),
T605e for the whole Front of phase 2, T605f for the demo application's template (T564), and the runners and the
binary for `hostsim` (T561) and the root (T551). T605b and T605e no longer wait for each other: without a scope file
edit they share no path. Phase 3 ends when T609a merges and the lead writes the checkpoint of 4.9.

### 11.2 Venue (T610–T629)

Every row also needs T609a (the lead's go after the checkpoint), not repeated.

| Id | Paths | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T610a | `systems/venue/staff/catalog/` | | lock; `staged_defaults_fit_one_tail`; tool rows equal golden; the own `staff.raise_refused` (D13) | Sonnet |
| T610b | `systems/venue/feedback/catalog/` | | lock; `a_4096_byte_body_fits`; tool rows equal golden | Sonnet |
| T611a | `systems/venue/calendar/cal/` | T602a | every old `cal_react*` case; `gap_drops_remove_between_ids`; `full_refuses`; inputs from Outside answered in their step | Sonnet |
| T611b | `systems/venue/calendar/calendar_ask/` | T602a | every `caltool` argument case; `presence_rules_run_before_formats` | Opus |
| T611c | `systems/venue/calendar/calendar_view/` | T602a | every `caltool` reply case; `user_texts_are_written_as_caltool_wrote_them` (tag 8 rule 1); upcoming events against the admission time (data, D39) | Sonnet |
| T612a | `systems/venue/staff/shifts/` | T610a, T602a, T602b | old `shifts` fold, select and position/default cases; `defaults_set_in_one_request`; the freeze (shape B): `a_refused_step_leaves_the_conversation_open` (the same two events at the next tick), `freezes_at_most_two_events_a_tick`, the data-time tests | Sonnet |
| T612b | `systems/venue/staff/assign/` | T612a | old row, note and freeze cases | Sonnet |
| T612c | `systems/venue/staff/ask_shifts/` | T612a | `shifttool` argument cases; the texts of 6.3 it emits | Opus |
| T612d | `systems/venue/staff/view_shifts/` | T612a | `shifttool` reply cases; the texts of 6.3 it emits, 338 as a module test (unreachable); `user_texts_are_written_as_shifttool_wrote_them` (tag 8 rule 2) | Sonnet |
| T613a | `systems/venue/staff/contracts/` | T610a, T612a | old `contracts` fold and react cases; `approve_emits_planned_rows_then_approved` | Sonnet |
| T613b | `systems/venue/staff/labourwatch/` | T613a, T614a, T616a | old watch cases; `raises_at_most_one_per_tick`; `pending_raise_is_not_repeated`; `a_rejected_raise_is_raised_again_at_a_later_tick_while_the_finding_holds`; shape C: `a_refusal_routed_back_is_answered` (one own `staff.raise_refused`, no `notify.raise` in that step; the next tick raises again), `a_refusal_routed_back_forwards_nothing`, `the_book_remembers_the_seq_of_its_own_notify_raise`, and the other forward and T4 tests of 4.2 on `notify.opened` and `notify.rejected` | Opus |
| T613c | `systems/venue/staff/ask_labour/` | T613a | `labourtool` argument cases | Opus |
| T613d | `systems/venue/staff/view_report/` | T613a, T614a | report and coverage cases | Sonnet |
| T613e | `systems/venue/staff/view_records/` | T613a | contracts, roles, approval, export cases; text 528 | Sonnet |
| T614a | `systems/venue/shared/venue_money/` | T616a | one test per copied entry; `night_figures_replace_the_night`; `a_refused_step_still_copies_the_fact` | Sonnet |
| T615a | `systems/venue/feedback/requests/` | T610b, T602b | old `requests` cases; `title_and_body_in_one_request`; `changed_utc_is_the_head_time` | Sonnet |
| T615b | `systems/venue/feedback/feedback_ask/` | T615a | `reqtool` argument cases | Opus |
| T615c | `systems/venue/feedback/feedback_view/` | T615a | `reqtool` reply cases; text 2 | Sonnet |
| T616a | `systems/venue/foreign/` (Money and Front entries) | T605a, T640a, T640e, T630a | lock; lists `sales.night_figures`, `fiscal.device_set`, `notify.raise`, `notify.opened`, `notify.rejected` | Sonnet |
| T616b | `systems/venue/system/` | T611a–c, T612a–d, T613a–e, T614a, T615a–c, T616a, T605b; host T557, T558 | as T605b for all five subsystems; `labourwatch`'s handler of kind 0 in the bound | Sonnet |
| T616c | `apps/club/app/` (Venue routes) | T616b, T605f (app chain), T619a | `club_wiring_test` with the tables check | Sonnet |
| T617a | `tools/convert/venue/` (feedback, staff) | T610a, T610b, T606b | one test per old kind; staged defaults joined | Sonnet |
| T617b | `tools/dump/old/` (Venue) | T607a | dumps of the Venue seed | Sonnet |
| T617c | `tools/dump/new/` (Venue) | T607b, T616b | `old_and_new_dumps_equal`; `every_selector_is_classified`; `labourwatch`'s raised set derived and equal to `notify_raised` (7.3) | Sonnet |
| T618a–d | `tools/parity/cases/{calendar,shifts,labour,feedback}/` (one each) | T600b–d, T616c and the family's modules (T611a–c; T612a–d; T613a–e; T615a–c) | the family's transcripts and dumps equal after every case (AI4); coverage by name and string; d: the Venue border check | Sonnet |
| T619a | `systems/front/system/` (Front's table: calendar, shifts, labour, feedback rows) | T605e (Front chain), T610a, T610b | `rows_equal_golden` for the four families; `only_families_of_present_subsystems_are_declared` | Sonnet |

Proof per family: calendar T618a, shifts T618b, labour T618c, feedback T618d; each on the whole Venue with Front
(`apps/club/app` after T616c), Money's facts scripted.

### 11.3 Front (T630–T639)

| Id | Paths | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T630a | `systems/front/notify/catalog/` | T609a | lock; `a_raise_from_each_system_validates` | Sonnet |
| T631a | `systems/front/notify/alerts/` | T630a | old `alerts` cases; `same_kind_and_subject_opens_once`; `cap_2048`; `every_raise_is_answered_in_its_step` (opened or rejected) | Sonnet |
| T631b | `systems/front/notify/notify_ask/` | T631a | `alerttool` argument cases; handles `mcp`'s `call.request_4` and checks the address (host D36) | Opus |
| T631c | `systems/front/notify/notify_view/` | T631a, T632a | `alerttool` reply cases; emits `mcp`'s `call.reply` | Sonnet |
| T632a | `systems/front/shared/front_people/` | T634a | one test per people entry; `a_refused_step_still_copies_the_fact` | Sonnet |
| T634a | `systems/front/foreign/` (Venue's people facts) | T601b | lock | Sonnet |
| T634b | `systems/front/system/` (with Front's table: the notifications family, which revision 5's T637a held) | T631a–c, T632a, T634a, T630a, T619a (Front chain) | as T605e with `notify` (3 instances) and `front.people`; slot 3 bound to `call.request_4`; `rows_equal_golden` for the notifications family; `only_families_of_present_subsystems_are_declared` | Sonnet |
| T634c | `apps/club/app/` (Front routes) | T634b, T616c (app chain) | `club_wiring_test` with the tables check | Sonnet |
| T635a | `tools/convert/front/` | T630a, T606a | one test per old kind; `opened_is_delivered_to_the_raiser` | Sonnet |
| T635b | `tools/dump/old/` (notify) | T607a | dumps | Sonnet |
| T635c | `tools/dump/new/` (notify) | T607b, T634b | dumps equal; `every_selector_is_classified` | Sonnet |
| T636a | `tools/parity/cases/notifications/` | T600b–d, T634c, T613b, T617a, T635a–c | transcripts and dumps equal after every case; a labour finding raised in Venue is listed by Front; `a_converted_seed_raises_nothing_new_in_a_day_of_ticks` (open and done notifications converted, a simulated day of ticks, no new notification on either side) | Sonnet |

Proof for the family: notifications T636a.

### 11.4 Money (T640–T669)

Every row also needs T609a, not repeated. Every Money system task waits for T558b (D48, risk 17).

| Id | Paths | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T640a–e | `systems/money/{money,pos,bank,invoices,books}/catalog/` (one each) | | lock; tool rows equal golden; money: `night_figures_layout`; books: `fifty_lines_fit_one_request`; bank, invoices, books: the own `<sub>.raise_refused` (D13) | Sonnet (money, books: Opus) |
| T641a | `lib/fmt/euro/` | — (the scope line `lib/fmt/euro`, 4.8) | the old `invoices_to_euro` cases (a differential test against the old function, deleted with the old Money modules in T698a) | Sonnet |
| T642a–e | `systems/money/shared/{money_sales_shared,money_ledger_shared,money_bank,money_invoices,money_venue}/` (one each) | `money_sales_shared` and `money_ledger_shared` T640a, `money_bank` T640c, `money_invoices` T640d, `money_venue` T650a | old fold and select cases of the folded states; copies: one test per entry and `a_refused_step_still_copies_the_fact` | Sonnet |
| T643a | `systems/money/money/sales/` | T642a | old `sales` cases; `night_figures_follow_each_changed_night`; `sales_night_figures_of` a pure function of the `money.sales_shared` part and a night, used by the handler and by the converter (7.2); sums of stored amounts checked (T1) | Opus |
| T643b | `systems/money/money/forecast/` | T640a | old `forecast` cases | Sonnet |
| T643c | `systems/money/money/ledger/` | T642b, T642a | old `ledger` cases; `book_till_in_one_request`; sums checked (T1) | Opus (money) |
| T643d | `systems/money/money/ask_money/` | T642a, T642e | `moneytool` argument cases; the texts of 6.3 it emits | Opus |
| T643e | `systems/money/money/ask_cash/` | T642b | `ledgertool` argument cases; the texts of 6.3 it emits | Opus |
| T643f–h | `systems/money/money/{view_money,view_cash_books,view_cash_write}/` | T642a, T642b, T642e, T643b | the reply cases of the old tools | Sonnet |
| T644a | `systems/money/pos/items/` | T640b | old pull, item and group cases; inputs from Outside answered in their step | Opus |
| T644b | `systems/money/pos/changes/` | T644a | old change, category and done/refused cases; shape E: `a_refused_step_leaves_the_conversation_open`, T4's tests on `pos.change_done`, `pos.change_refused`, `pos.category_done`, `pos.category_refused` | Sonnet |
| T644c | `systems/money/pos/pos_ask/` | T644a | `postool` argument cases | Opus |
| T644d, e | `systems/money/pos/{view_products,view_categories}/` | T644a | reply cases; the texts of 6.3 they emit; `user_texts_are_written_as_postool_wrote_them` (tag 8 rule 1) | Sonnet |
| T645a | `systems/money/bank/cardpay/` | T642c, T642a | old `cardpay` cases | Opus (money) |
| T645b | `systems/money/bank/wallet/` | T640c | old `wallet` cases | Sonnet |
| T645c | `systems/money/bank/payreq/` | T642c, T642d, T650a | old `payreq` cases; the raise as T613b (shape C, `bank.raise_refused`) | Opus |
| T645d | `systems/money/bank/bank_ask/` | T642c, T642d | `banktool` argument cases; the texts of 6.3 it emits | Opus |
| T645e, f | `systems/money/bank/{view_card,view_requests}/` | T642c, T645b | reply cases | Sonnet |
| T646a | `systems/money/invoices/invoices/` | T642d, T642b, T642c | old `invoices` cases | Opus (money) |
| T646b | `systems/money/invoices/watch/` | T642d, T650a | old tick cases; the raise as T613b (`invoices.raise_refused`) | Opus |
| T646c | `systems/money/invoices/invoices_ask/` | T642d | `invtool` argument cases | Opus |
| T646d, e | `systems/money/invoices/{view_list,view_files}/` | T642d | reply cases | Sonnet |
| T647a–e | `systems/money/books/{bankbook,recon,fiscal,monthend,monthcheck}/` (one each) | T640e, T642a–e; `monthcheck` also T650a | old cases of each module; `monthcheck`: the raise as T613b (`books.raise_refused`) | Opus (money) |
| T648a | `systems/money/books/rules/` | T647a, T647b | old candidate, plan and rule cases | Opus |
| T648b | `systems/money/books/planner/` | T648a | old apply, match, unmatch, void cases; `a_failed_member_stops_with_the_old_words` | Opus |
| T648c–e | `systems/money/books/{ask_lines,ask_match,ask_close}/` (one each) | T647a–e, T648a | `booktool` and `closetool` argument cases; the texts of 6.3 they emit | Opus |
| T649a–f | `systems/money/books/{view_lines,view_match,view_status,view_pnl,view_devices,view_export}/` (one each) | T647a–e, T648a | reply cases; the texts of 6.3 they emit; `view_status`, `view_export`: `aligned_lines_follow_the_column` (`rows_column + 10`) | Sonnet |
| T650a | `systems/money/foreign/` | T601a, T601b, T610a, T630a | lock; lists `call.request_2`, `endpoints.verdict`, Venue's facts, `notify.*` | Sonnet |
| T650b | `systems/money/system/` | T642a–e, T643a–h, T644a–e, T645a–f, T646a–e, T647a–e, T648a–e, T649a–f, T650a; host T557, T558, T558b | as T605b with `call_2_module` (AP2) | Sonnet |
| T650c | `apps/club/app/` (Money routes) | T650b, T650d, T634c (app chain) | `club_wiring_test` with the tables check | Sonnet |
| T650d | `systems/front/system/` (slot 1 bound to `call.request_2`; Front's table: the money, cash, pos, bank, invoices, books and monthend families, which revision 5's T653a held) | T634b (Front chain), T640a–e | `mcpserve_slots_bind_the_present_systems`; `rows_equal_golden` for the seven families; `only_families_of_present_subsystems_are_declared` | Sonnet |
| T651a | `tools/convert/money/` (money, pos, bank) | T640a–c, T606a, T643a, T642a | one test per old kind; `night_figures_after_the_last_fact` (the fold-only pass of 7.2) | Opus |
| T651b | `tools/convert/books/` (invoices, books) | T640d, T640e, T606a | one test per old kind; text joins | Sonnet |
| T651c | `tools/dump/old/` (Money) | T607a | dumps | Sonnet |
| T651d | `tools/dump/new/` (Money) | T607b, T650b | dumps equal; `every_selector_is_classified`; the raised sets of `payreq`, `watch` and `monthcheck` derived and equal to `notify_raised` (7.3) | Sonnet |
| T652a–g | `tools/parity/cases/{money,cash,pos,bank,invoices,books,monthend}/` (one each) | T600b–d, T636a, T650c (after every Money module task) | transcripts and dumps equal after every case; coverage by name and string; g: the Money border check and the labour cases again | Sonnet |

Proof per family: money T652a, cash T652b, pos T652c, bank T652d, invoices T652e, books T652f, monthend T652g.

### 11.5 Outside (T670–T689)

Every row also needs T609a, not repeated. The connector tasks wait for host T560b (the queue's counts), T548b (blob
contract) and T538h (the answer search); the parity tasks also for T550 and T561.

| Id | Paths | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T670a–d | `systems/outside/{icash,d1,viva,sync}/catalog/` (one each) | | lock; the own records `<sub>.started`, `<sub>.ended`, `<sub>.parse_next`, `<sub>.pull_again`, `<sub>.unsure`; viva: `viva.raise_refused` (D13); sync: `sync.run_wanted` external | Sonnet |
| T671a | `systems/outside/shared/outside_venue/` | T676a | `outbound_change_as_resv_outbound`; `ids_and_counts_as_before`; `a_refused_step_still_copies_the_fact` | Opus |
| T671b | `systems/outside/shared/outside_money/` | T676a | `next_waiting_as_pos_next_waiting`; `open_receipts_as_before`; `newest_marks_as_before`; `a_refused_step_still_copies_the_fact` | Opus |
| T671c | `systems/outside/shared/outside_status/` | T670a–d | one test per status entry; `starts_empty_after_rt_started` | Sonnet |
| T672a | `systems/outside/icash/icash_sync/` | T670a, T671a, T671b; host T560b | old `icashsync` cases; `starts_empty`; the unknown-outcome rows of 4.7, `again` included; the field classification of 4.7 in its README; shape F tests; the four clock tests; `a_refusal_routed_back_is_answered` for `pos.change_done` (`pull_before_push`) and for an `UPDATE` result (retry); `the_book_remembers_the_seq_of_its_own_pos_change_done`; `an_outcome_this_module_does_not_know_is_handled_as_unknown` | Opus |
| T672b | `systems/outside/icash/icash_request/` | T670a, T671b; host T538h, T560b | old build cases; `no_secret_in_any_event`; `args_are_56_bytes`; `listings_set_to_blob` | Opus |
| T672c | `systems/outside/icash/icash_parse_menu/` | T670a, T676a; host T548b, T560b | old item and group parse cases; `a_page_of_100_items_takes_two_steps`; `same_records_as_one_pass`; `the_longest_page_ends_before_the_queue_counts_it_lost`; `a_walk_open_at_a_restart_is_dropped`; the walk's refusal tests of 4.7; `the_page_is_read_through_one_window_per_call` | Opus (parser) |
| T672d | `systems/outside/icash/icash_parse_receipts/` | as T672c | old operation, receipt and survey parse cases; walk tests as T672c | Opus (parser) |
| T673a–c | `systems/outside/d1/{d1_sync,d1_request,d1_parse}/` (one each) | T670b, T671a, T676a; host T538h, T548b, T560b | old `d1sync` and `d1wire` cases; `unknown_push_goes_to_check` (`UNKNOWN`, `LOST`, a routed refusal of `resv.apply`); `manage_token_by_template_only`; walk tests; sync as T672a | Opus |
| T674a–c | `systems/outside/viva/{viva_sync,viva_request,viva_parse}/` (one each) | T670c, T671b, T676a; host T538h, T548b, T560b | old `vivasync` and `vivawire` cases; `token_never_in_an_event`; `the_token_is_renewed_when_its_seconds_left_reach_the_margin`; `failing_for_a_day_raises_once` (age counted by ticks) with the raise tests of T613b (`viva.raise_refused`); walk of 500 transactions in 8 steps | Opus |
| T675a | `systems/outside/sync/sync_ask/` | T670d, T671c | `synctool` argument cases | Opus |
| T675b | `systems/outside/sync/sync_view/` | T671c | `synctool` reply cases; last ok and last failure from the heads of own `<sub>.ended` | Sonnet |
| T676a | `systems/outside/foreign/` | T601a, T601c, T640a–c, T630a | lock; lists `call.request_3`, `endpoints.verdict`, the copied facts, the mirror input kinds, `notify.*` | Sonnet |
| T676b | `systems/outside/system/` | T671a–c, T672a–d, T673a–c, T674a–c, T675a, T675b, T676a; host T557, T558, T558b, T560 | as T605b; inputs and outlets of 4.8; `call_3_module` (AP2) | Sonnet |
| T676c | `apps/club/app/` (Outside routes) | T676b, T676d, T650c (app chain) | `club_wiring_test` with the tables check; the whole application's marks of 4.8 | Sonnet |
| T676d | `systems/front/system/` (slot 2 bound to `call.request_3`; Front's table: the sync family, which revision 5's T679a held) | T650d (Front chain), T670d | `mcpserve_slots_bind_the_present_systems`; `rows_equal_golden` for the sync family; with it the table holds all 15 families and 99 actions | Sonnet |
| T677a–d | `tools/parity/cases/{icash,d1,viva,sync}/` (one each) | T600b–d, T676c, T678b; host T550, T561 | transcripts and dumps equal after every case with scripted answers; a–c: `idle_day_records_and_bytes` (one simulated idle day with the synthetic venue's answers, the figure of 4.9 M3b reported); crash-in-flight cases for every class of 4.7, a request delivered again never sent, a want queued at a restart sent once; canaries absent from the raw file and the lake; b: the reservation cases again; d: the Outside border check | Opus |
| T678a | `tools/parity/cases/all/` | T618a–d, T636a, T652a–g, T677a–d | every case file on the whole binary, transcripts and dumps; `tools/list` and `initialize` equal golden; conformance script in managed mode | Opus |
| T678b | `tools/dump/new/` (Outside) | T607b, T676b, T651d | `every_selector_is_classified` for Outside; `viva_sync`'s raised set derived and equal to `notify_raised` (7.3); every other Outside selector equal to its initial state after a conversion | Sonnet |

Proof per family: sync T677d; the connectors' behaviour and their idle growth T677a–c; everything T678a.

### 11.6 Phases 5 and 6 (T690–T699)

| Id | Paths | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| T690a | `tools/loggen/` | T600b (the scope line `tools/loggen`, 4.8) | `writes_n_days_of_cases`; `every_write_tool_appears`; `fill_variant_reaches_every_cap`; `same_seed_same_log` | Sonnet |
| T691a | `tools/convert/check/`, writes `plan/wave5/convert-report.md` | T606a, T606b, T607a, T607b, T617a–c, T635a–c, T651a–d, T678b, T690a | the full-size log converts; every record passes the value check; dumps equal on every compared and derived selector, every starting-empty one initial (7.3); replay of the converted file is `SAME`; head times per kind (exact, from `club.called`, carried, unknown); `a_converted_log_raises_nothing_new_in_a_day_of_ticks` (the converted full-size file opened by the new binary in simulation, a day of ticks, no new notification); the fill chain re-run for the 21 count-pinned caps (CD6), the feedback text size checked against the 256 KiB pools (BF1), and NOTIFY_CAP's count with its ticks | Opus |
| T692a | `tools/parity/readsweep/` | T691a | every read tool over every id and night, old and new equal | Sonnet |
| T693a | `tools/lake/print/` | — (its runtime tasks merged; the scope line `tools/lake`) | section 8 | Opus (file format) |
| T693b | `tools/lake/parquet/` | T693a | section 8 | Sonnet |
| T694a | golden files under `tools/parity/golden/`, `tools/dump/golden/` (fixture logs; `full.sha256` for the full-size ones under `/data/simple-cache/golden/`); the switch in `tools/parity/case/`, `tools/convert/check/`, `tools/parity/readsweep/`; the tag | T678a, T691a, T692a, the owner | `parity_against_golden_passes`; `dumps_against_golden_pass`; `no_package_runs_the_old_side` (a reverse-dependency query: nothing outside `tools/parity/old`, `tools/dump/old`, `tools/bench/phase3` and `systems/club` reaches old code but keyset's and euro's differential tests) | Sonnet |
| T695a, b; T696a, b; T697a, b; T698a, b; T699a | the deletions of section 9 (T695a also `tools/bench/phase3`; T697a also keyset's differential test and fuzz; T698a also euro's differential test) | the step before | the check of section 9 | Sonnet |

Counts: phase 3 32 (T600e, T600f new); Venue 29; Front 12 (T637a into T634b); Money 66 (T653a into T650d); Outside 29
(T679a into T676d, T678b new); phases 5 and 6 15. In all 183.

## 12. Open questions for the lead

Rulings T to AI are applied; revision 5's Q1 and Q2 are settled by AH1 and AH2, its Q3 by AH3 (with the poll figure
below). Open:

| # | Question | Proposed |
|---|---|---|
| Q1 | 4.9 M3b: the connectors' idle polls are predicted at about 57 MB a day on top of the ticks' 78 MB, together above the checkpoint's 100 MB flag before anything is measured. The AH3 line for the owner should carry both figures (the text is in M3b) | the lead writes the line now with the prediction and replaces it by T677a–c's figures |
| Q2 | D50: T600f adds `module-basename-twice` to `tools/evborders.py`, a runtime tool, as a port task in round 2 | confirm, or have the runtime owner take it before round 4 |

Requirements on the other designs (the smallest change that serves):

| # | On | Change |
|---|---|---|
| R1 | `runtime.md` 4.8 item 9 | still says a wait has "a due time ... compared only in `clock.tick` steps" and `LOST` "after `deadline_us` plus 15 s"; say "a count of seconds left, set by the fold of the module's own record and counted down by `1 + missed`" (AE2, host 6.7, D18) |
| R2 | `host.md` 7.1, row "A system that calls out" | outlets `io.blob_part`, `io.blob_close` only where a subsystem writes blobs; Outside writes none (D46) |
| R3 | `host.md` 7.3, Outside row | name the four tick bindings (`icash`, `d1`, `viva`, `sync`) beside the three `outcall.answered` and `io.blob_stored` (D42, AC4) |
| R4 | `host.md` 3.11 last row and 6.7's blob row | "the port's modules" own no blob stream in this wave (D46) |
| R5 | `host.md` 8, T561 | `hostsim` takes its file system as a `ports_kfs_ops_t`, `simfs` by default, so the new runner can run on the real-file port for 4.9 M2 (review 18); if it cannot, T609a leaves the real-file rows empty with the reason |
| R6 | `runtime.md` 6.3 and 7.4 | a module's C prefix is its directory's last name, unique across an application (AI3, D50); the finding `module-basename-twice` (T600f) in 7.4's table |

## Appendix A. What this plan uses from `runtime.md` and `host.md`

### A.1 Runtime facilities used

| Facility | Used for | `runtime.md` |
|---|---|---|
| catalog form, lock, value and layout checks, nested structs, `char` text fields | every catalog; `call_request` nested in requests | §4.1, §3.3, decisions 20, 23; §12.2 R1 |
| range lines in the lock: one per bounded field; ranges only widen; a tighter range is a new entry | every catalog (D33); widening before conversion | §3.3, decision 23; §12.2 "ranges" |
| bounds and arithmetic in code (T1): a value from state or an event checked before use and before arithmetic; fuzz targets fold stored extremes first | every module (4.2, D33, D41) | decision 47; 4.8 items 7, 8 |
| handler and fold shapes; reading through accessors; tails as bytes; what a fold may know (AD1) | every module (D49) | §4.8, §5.2, §12.1 |
| read rule: state as of the event before; breadth first | `answered` last (4.1); the caller answer | decision 1, §5.4; §12.2 R4 |
| emit limits: fixed part ≤ 256, event ≤ 65,536, `most` ≤ 64 per kind per call | the directory re-send (4.3); the bounded parse (4.7) | §12.1; §12.2 R9 |
| scratch | `ask` modules (the JSON arena of `lib/view/args`), parse modules | decision 15 |
| blobs: `ev_view_blob` installed by `evhost_set_blobs`; at most two windows per handler call, a third refuses the step (`EV_REFUSED_BLOB_WINDOWS`) | parse walks, one window per call (D46) | 3.8 "Blob windows", 3.10; 4.8 item 10 |
| library catalogs, generic instances, open slots and binds, fan-in, many-to-one routes | `declare.rows`, `call.unwrap_<n>`, `outcall.queue`; `call.asked`, `call.reply`, `declare.row`, `caller.*`, `clock.tick` | §6.1–§6.4, §4.7, decision 35 |
| system-scope selectors (fold only, external kinds, ≤ 8 per system, not a subsystem) | section 2.1 | §6.5, decision 40; §12.2 R2 |
| constant selectors, initial content | `declare.table` and `declare.progress.own` of every tool subsystem; Front's table | §6.6, decision 41 |
| foreign catalogs | `systems/<S>/foreign`, also holding `call.request_<n>` and `endpoints.verdict` (host D36) | decision 5, 6.3, 4.6 |
| inbox capped by inputs and bytes; free-space marks `F` (with the saved cut), `S`, `P`; drain bound `D` | section 4.8 | decision 31, 3.13, 8.7; 12.1 "inbox"; 12.2 "free space" |
| the static step bound: `rec = 48 + round8(fixed + tail max)`, the cascade sum, routed +16, a handled routed refusal's emits (T516c), findings 22 to 24; no cycles | section 4.8 budgets; the parse walk goes on in ticks (4.7) | 7.1, 7.2 |
| names: system module `<subsystem>.<word>`, system-scope module `<system>.<word>`, own entry `<subsystem>.<word>`; one module object per name in a system; the C prefix from the directory (the border check's glue shape) | D34, D36, D50 | 6.3; 6.7; 7.4; finding 16 |
| routes: one to one, one to many, many to one, into an own kind; ≤ 256; `event-without-subscriber` for an emitted kind no one takes | section 2.3; D45 | §6.4; finding 22 |
| `rt.started` (payload `starts`), stamped from the wall clock | sync resets (D14), the directory re-send, walks dropped, `declare.rows` | decision 42; §12.2 R5 |
| refused steps: the input stored and folded, every output dropped, the system refolded; `rt.step_refused` routed back to the origin system as kind 0; a module may handle it and may fold its own routed-out foreign record (T516c) | D38, D40; the shapes of 4.1 | 9.4; 4.8 items 11, 12; 4.6 (the desk, T525c) |
| outlets delivered at least once; a redelivered effect is never performed and gets its unknown-outcome result; answers to effects can be lost, so every wait has `rt.started` and a deadline as ends | connectors (4.7, shape F) | decision 27, §9.3; 4.8 item 9 |
| input order: round robin over systems; link and inbox alternate inside a system; nothing more | parity quiescence (D27) | decision 38, §9.1 |
| time: one stamp per step; driver inputs and `rt.started` read the wall clock; a routed step keeps its origin's stamp; not monotonic; `INT64_MIN` unknown | D11, section 4.10; converter head times | decision 10; §12.2 R8 |
| `rawfile` offline: read-only visit of committed groups, which cuts nothing and writes no side file; writing a new file; no raw file bytes in an event; a last group seen before its COMMIT was synced is checked again | dumps, lake, converter (7.1, 7.3, 8) | 12.2 R6, 8.4b, decision 33 |
| imported range | converter (7.1, 7.2) | decision 43, §10.3; §12.2 "converted files", R3, R8 |
| `imported_call` in a subsystem catalog | `people.`, `money.`, `notify.imported_call` | §12.2 |
| `evreplay_run` `fold_only`, `evreplay_selector`, `evreplay_state` | `tools/dump/new` | §12.2 R7 |
| the bench kit: `evtest_kit_step` (a whole step, a refused step refolded as a host does), `evtest_kit_start`, `evtest_kit_deliver` and `evtest_kit_fold_delivery` (a routed refusal), `evtest_kit_preset`, `evtest_kit_refold`, `system_number` | every module test (4.2) | §3.12 |
| limits: 16 systems, 5 subsystems, 20 instances, 64 handler rows, 8 selectors, 16 reads, 64 slots per module; state ≤ 64 MiB per instance; step ≤ 16 MiB | section 4.5; risk 7 | §12.1 |
| not given and not used: a read by `cause`, order beyond §9.1, snapshots | | §12.2 |

### A.2 What `host.md` provides

`host.md` section 11 is the list of what a subsystem author gets. Each need of this plan (rows H1 to H14, kept so
that `host.md` 11.10 still points at them), with the section that provides it:

| # | Need | Provided by `host.md` | Port uses it in |
|---|---|---|---|
| H1 | The envelope: one kind per target system, routed only there; ticket, start count, address, argument bytes; the arguments object as `strip_action` leaves it (K2) | 11.1, 3.3: `call.request_<n>` with `call_request`; the admission time is the head's `time_us` (D32) | D8, 4.1, 4.3 |
| H2 | `call.asked`: same fixed part and tail, one kind per subsystem; an envelope of another address or another start dropped | 11.1, 3.3, D5: `call.unwrap_<n>` (one instance per tool subsystem; equality of starts, as T558 built it); symbols `call_module`, `call_<n>_module` (AP2) | D8, D48, 4.1 |
| H3 | Declarations: tool rows byte for byte; families, actions, server row and the `/mcp` endpoint row in Front's table; no row of old names; `tools/list` and `initialize` byte-identical; every tool declared once across the application | 11.5, 3.4, 4.7: `declare_tool`, `declare_table`, `declare.rows` with `declare.table` and `declare.progress.own`, `declare.row`, `endpoints.table`, `endpoints.verdict`; `declare_tables_check` (T542b) | 4.1, 4.5 (Front), D44, D45, T605d |
| H4 | Replies: one per call, routed many-to-one to Front, rendered to today's text; the view keeps its budget | 11.4, 11.2, 4.6: `call.reply` through `rows_prepare` and `rows_fill`, text cap 32,768; tags 7 and 8 | D29, D43, 4.1 |
| H5 | The caller conversation | 11.6, 3.5, 4.8: `caller.ask`, `caller.known`, `caller.gone`, `caller.refused`; the re-send in steps of 64 (N7); 256 directory entries | D21, 4.3 |
| H6 | Clock: one `clock.tick` a second into each (system, kind) that declares it; no timer | 11.7, 3.2, D18: `clock.tick {missed}`, its time in the head; deadlines as counts of seconds left lowered by `1 + missed` | D23, D39, D42, 4.10 |
| H7 | Outgoing calls: 56 argument bytes; old outcomes plus `UNKNOWN` and `LOST`; one call in flight per service; `Retry-After` ≤ 3,600 s; `attempts_max` 1; an "again" delivery never sent; a queued want kept across a restart | 11.8, 3.8 (T560b), 6.6, 6.7, 7.2 | D14, D26, 4.7 |
| H8 | Credentials: icash HMAC and login capture; d1 bearer and manage token; viva Basic and OAuth capture; secrets bound to hosts; nothing of an answer that shares a run with a secret stored | 4.3, 4.11 (`lib/fmt/cred`), `lib/drv/secrets`; `<NAME>_HOSTS` lines | D47, 4.7 |
| H9 | Blobs: a body stored as a blob, named in the answer, read with `ev_view_blob`, at most two windows per handler call | 11.9, 3.8, 4.4: `to_blob`, `outcall.answered {in_blob, blob_hash}` | D25, D46, 4.7 |
| H10 | Key fetch: its status routed Front → Outside, with its times in the heads; a way for `sync.run` to ask for a fetch | 3.7, 4.13, 7.1: `signin.fetch` (T566) in Front's `mcp`; `signin.fetch_status`; `signin.fetch_now` from Outside | D20, 2.1, 4.5 (Front) |
| H11 | Simulation: simulated clock, socket input, scripted HTTPS answers, crash and restart, run to quiescence, exchange count, callers that sign in | 8: `lib/sim/hostsim`, `hostsim_quiesce`, the key fixture (T561) | 6.1, T600c, T608a |
| H12 | Binary: a root that `apps/club/clubd` calls; command line, refusals, exit codes and lines as `clubd` minus `import` | 4.12, 7.2: `root_main` (T551) | 4.8, T605g |
| H13 | Argument readers | 11.3, 4.9: `lib/view/args`, `argday`, `argnum`, `argtext`, `argcode`, `argpick`; validity functions; scratch `{arena[262144]; text[4096]}` | D15, D28, 4.3 |
| H14 | A refused step that handled an envelope answered by Front | 11.2, 6.4, D26 | D8, 6.4 row 8 |

Other host facts this plan relies on: Front is `mcp` and `notify`, every host module in `mcp` (host D9, ruling S2),
Front's own tool subsystem without `unwrap` (host D36); inputs, outlets and routes per system (host 7.1); inboxes,
budgets and marks (host 7.3); what each driver does with an "again" delivery (host 7.2); who opens and closes each
host conversation (host 3.11).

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
| 9 | `monthend.set_device` | `fiscal_memory: give 1 to 16 letters and digits.` but `""` is accepted (§7, 7; `decisions.md` open item of T540e, (1), kept) |
| 10 | `monthend.confirm` | schema `note` has no `minLength`; the code refuses `""` (§7, 8) |
| 11 | `monthend.submit_fiscal_report` | schema `review` lists ten names; the code takes the five of the kind (§7, 9) |
| 12 | `people` update, remove | schema `person` has no `maximum`; the code refuses above 4294967295 (§7, 10) |
| 13 | `monthend.devices`, `monthend.fiscal` | `Not available: fiscal.` with `isError` false (unreachable) (§7, 11) |
| 14 | `reservations` update, book | party size 1 or 7 and hours 24 to 99 pass the argument step and are refused later with other texts (§7, 12) |
| 15 | helpers in several copies | the accepted sets differ (three IBAN rules, two account-id paths, three person references, two day ranges); each stays a separate reader (K3; arguments.md §3.2) |
| 16 | `bank` IBAN | a BG account number of a wrong length with a correct checksum is accepted by `bank`, not by `invoices` (`decisions.md`, T540e (2), kept) |
| 17 | `books` payee | the payee maximum 1,000,000,000 can never be reached (9 digits) (T540f note) |
| 18 | `monthend` device label | `"0"` and `"0007"` go to the label lookup as given; a device with an empty label matches `""` (T540f note) |
| 19 | sign-in keys (host's copy in `lib/fmt/keyset`) | today's key code reports success with a bad answer when its work memory is too small, and accepts an issuer address with an empty label (`decisions.md`, known limits) |
| 20 | books `apply_certain_matches` (`planner`) | today's tool tries a month's certain suggestions in list order, at most 200 attempts a call, and a failed one stays in the list: 200 persistently failing items at a month's head hide the items behind them on every call (ruling BP3; pinned by `apply_makes_at_most_two_hundred_matches`) |
| 21 | books `get_month_pnl` against the figures stored at close (`monthcheck`) | an invoice with no tax day and no issued day falls in the month it was found for the stored figures and in no month for the P&L reply and the supplier class lists, so the two can disagree on it (ruling BT2; pinned by `the_two_month_rules_differ_only_without_tax_and_issued_day`) |
| 22 | Front `mcpserve`, the first calls of a new caller | calls of a caller not yet in Front's directory park until its `caller.known`; when several arrive together the first resumes in the known's step and each further one at Front's next tick (D12's one-per-step bound, ruling CA1). Transcripts are equal; only the latency differs. The old app also served them one after another. Since P762 the ask and its `caller.known` usually run in the group of the first call, so the later calls are answered in that group and none waits for a tick (`four_first_calls_of_a_new_caller_are_answered_in_the_known_group`); a tick wait remains only when the group is full before the known |

## Changes in this revision

Revision 6 (`review-port-5.md`, rulings AH1 to AH4 and AI1 to AI4, the `decisions.md` duty from T555). Every finding
of the review, by its number:

| # | Finding | Answer |
|---|---|---|
| 1 | blocker: no club scope lines, so phase 3 packages fail the merge check | fixed: the exact lines and the round each serves in 4.8 "The scope file (AI2)", checked against `evborders.py`, `evlock.py` and `evlimits.py`; `lib/fmt/euro` added for T641a; D1; T605b, T605e, T616b, T634b, T650b, T676b no longer edit the file and the scope chain is gone (4.8, section 11 introduction) |
| 2 | blocker: `ask`, `view`, `people` directories give two modules one C prefix | fixed: D50 (the naming rule); every path renamed in 2.1, 4.1, 4.3, 4.4, 4.5, 4.9 M1 and section 11 (`people_ask`, `people_view`, `venue_people`, `venue_calendar`, `resv_change`, `reservations_ask`, `reservations_view`, `calendar_ask`, `feedback_view`, `pos_ask`, `bank_ask`, `invoices_ask`, `money_venue`, `outside_venue`, `outside_money`, `outside_status`, `front_people`, `icash_sync`, `d1_parse`, `viva_request`, `sync_view`, `notify_ask` and the rest); T600f adds `module-basename-twice` in round 2, before the first module package (round 4); D16 prefixes the converter's vendored structs `old_`; the runners are two programs (6.1) |
| 3 | blocker: Front's table under `systems/front/mcp/` is a module to the border check | fixed: the table is in `systems/front/system` (D45, 4.5, 4.8); T605d is on that path in round 4, and the Front chain is T605d → T605e → T619a → T634b → T650d → T676d; revision 5's T637a, T653a and T679a are folded into T634b, T650d and T676d, which already held that path |
| 4 | major: parity compares replies only | fixed (AI4): D18; 6.1 (state compared after every case), 6.4, 7.3 (every selector classified as compared, derived or starting empty, `every_selector_is_classified`); T600c `keeps_the_new_file`; T608a, T608b, T618a–d, T636a, T652a–g, T677a–d, T678a compare the dumps after every case |
| 5 | major: tool and family rows have no golden to compare with | fixed: T600b writes `tools/parity/golden/rows/` (every tool, family, action and the server row, 6.1); T601a–c and the Front table tasks (T605d, T619a, T634b, T650d, T676d) compare with it through a target of `tools/parity/golden`, which the border check allows (`evborders.py` lines 305-315 and 335-349 limit only `lib/` and `systems/` dependencies) |
| 6 | major: `people.answered` lacks `include_removed` | fixed: 4.3 catalog row (`include_removed` 0..1; the tail of refused with reason 0 is the internal-failure text); T601b `answered_carries_include_removed`; T603c reads it |
| 7 | major: two caller rules differ from `caller.c` | fixed: 4.3 caller rules 1 to 5 in the order of `caller.c` lines 41-77: no `people.rejected` for reasons 1 and 2; name and email above 68 bytes together (the reader with an email above 54 bytes) refused as reason 1; tests `a_refused_caller_stores_no_rejected_fact`, `a_reader_with_a_long_email_is_refused_as_today`; the parity dumps compare `n_rejected` |
| 8 | major: T600c and T607b need T606b, which merged in their round | fixed: T600c depends on T606b; T607b on T600b, T607a and T606b; both run in round 10, after T606b's round 9. The review's "round 11" became round 10 because T605b and T605e now share round 7 (no scope file between them), which moves T605f to 8 and T606b to 9; T608a and T608b stay in 11 and also depend on T607a and T607b |
| 9 | major: the old runner has no sign-in; cases cannot state identity calls | fixed: T600a's call step names a credential (none, fixture token, raw text) and a form (family and action, or old tool name); T600e writes the key fixture as data (`tools/parity/keys/`), used by both runners; T600b runs enforce mode with `a_fixture_token_signs_a_caller_in`. One difference from the review: T561's own fixture is left as host 8 has it (copies of `tk_tokens_*.c`, a single fixture email); the new runner serves the parity JWKS through `hostsim`'s scripted HTTPS answers, so no host task changes |
| 10 | major: the lake cannot take back rows already written | fixed: section 8, the printer never prints the last group (only groups followed by a later byte, `runtime.md` 8.6 steps 4 and 5); `the_last_group_waits_for_a_later_record` |
| 11 | major: removal breaks the tree at step 5; three tools missing | fixed: section 9 rewritten: keyset's differential test and fuzz go with `access` in T697a (`lib/fmt/keyset/BUCK` lines 44-48, 56-60); `tools/bench/phase3` in T695a; T694a switches `tools/parity/case/` (every cases package through it), `tools/convert/check/` and `tools/parity/readsweep/` (which also runs the old side and was missing from the review's list); euro's differential test goes in T698a |
| 12 | major: the idle figure counts ticks only | fixed: 4.9 M3b, a predicted row per connector (d1 about 25.5 MB, icash about 31 MB, viva about 0.55 MB a day: about 57 MB with ticks' 78 MB, 135 MB in all); T677a–c measure it (`idle_day_records_and_bytes`); the AH3 line's text; risk 4; section 12, Q1 |
| 13 | major: new-only selectors unchecked; raised sets rest on a record never stored | fixed: 7.1 (`notify.raise` is `EV_EPHEMERAL`; the sets come from the delivered `notify.opened` and `notify.rejected`); 7.3 classes; raised sets compared with `notify_raised` in T617c, T651d and the new T678b; T636a and T691a gain the day of ticks with no new notification |
| 14 | minor: raisers re-forward on a refusal and reopen in an input's fold | fixed: D13, D40, 2.2 row 4, 4.1 shape C, 4.5 rows: the own `<sub>.raise_refused`, nothing forwarded, the next tick's watch raises again; `notify.rejected`'s fold only ends the pending mark; T613b `a_refusal_routed_back_forwards_nothing`; the record in T610a, T640a–e, T670a–d |
| 15 | minor: the re-send is opened by the fold of `rt.started` | fixed: 4.3, `{0, 0}` after `rt.started` is the open state |
| 16 | minor: one T604a test misnamed; `resv.change_forgotten` missing | first part fixed: 4.4, T3's test uses a stored `resv.apply` whose `kind` lies past its range, which now ends the waiting change. Second part rejected: `resv.change_forgotten` never ends a waiting change. `systems/club/reservations/resv/src/resv_react_request.c` lines 87-95 forget only an `APPLIED` change (line 93), else a `FAILED` one (line 94), else refuse `RESV_REJECT_CHANGES_FULL` (line 95). 4.4 now says so, with `a_forgotten_change_was_closed_before` and T604b's `a_full_change_list_forgets_the_oldest_closed_change` |
| 17 | minor: D42's rule against phase 3's calendar | fixed: D42 and D23 say "with an instance that handles `clock.tick`" |
| 18 | minor: W1 meets the change cap; no real-file runner | fixed: 4.9 M2, W1 is 400 runs of 250 calls on 125 distinct reservations from a seed with no waiting change; the real-file rows run both runners on a real directory (T600b, T600c `takes_a_real_directory`; section 12, R5) |
| 19 | minor: the runners must be separate binaries | fixed: 6.1, 4.9, D18; T609a `old_and_new_run_as_two_processes` |
| 20 | minor: accepted differences have no matching rule | fixed: 6.4, exact (case, step, old line, new line) entries in `tools/parity/accepted/`; T600a's comparing program and its tests |
| 21 | minor: night figures need folded Money state | fixed: 7.2 "Night figures", a fold-only `evreplay_run` pass over the converter's own file before the ended mark, with `sales_night_figures_of` (T643a); T606a's test, T651a's dependencies |
| 22 | minor: round 4, string coverage, golden dumps' place | fixed: 11.1 (round 4 runs three until T605c can start); 6.2 (coverage by case name and by string within that case); section 9 and T694a (full-size goldens under `/data/simple-cache/golden/`, only their hashes committed) |

| Ruling or note | Where it is handled now |
|---|---|
| AH1, AH2 | revision 5's Q1 and Q2 settled; D39 and 4.7 unchanged |
| AH3 | 4.9 M3 and M3b (ticks and polls), the text of the owner's line; risk 4; section 12, Q1 |
| AH4 | section 12's R1 to R4 stand; R5 (`hostsim` on a real-file port) and R6 (the directory rule and the new finding in `runtime.md`) added |
| AI1 | the table above; 11.1 start order: rounds 1 to 6 wait for this revision's second review, except T600a and T607a |
| AI2 | 4.8 "The scope file"; D1; no task edits the file |
| AI3 | D50, D45; every path; T600f |
| AI4 | D18; 6.1, 6.4, 7.3; every parity task |
| `decisions.md`, notes from T555: `people` never announces an email another active person holds, nor an empty or invalid one | 4.3 "Announcements" and the T603a tests `never_announces_an_email_held_by_another_active_person` and `never_announces_an_empty_or_invalid_email` |
| Phase 3 rounds checked again | 11.1: 32 tasks in 12 rounds; rounds 1 to 6 hold 22 tasks; T605b and T605e in one round; every dependency of each row precedes its round |
| Counts | 183 tasks (phase 3 32, Venue 29, Front 12, Money 66, Outside 29, phases 5 and 6 15); about 80,500 lines (the five `<sub>.raise_refused` entries) |

Revision 5 (rulings T to AG, the notes of `decisions.md` up to T558, `runtime.md` as merged at `8308f8f`, `host.md`
sixteenth pass at `b86b20b`):

| Ruling, note or input | Where it is handled now |
|---|---|
| T1 (values from state checked before use and arithmetic; fuzz folds stored extremes first) | D33, D41; 4.2 rule table (tests and fuzz shape); 4.3 (`add_on_a_stored_count_past_the_limit_is_refused_full`, `stored_seed_next_past_the_list_sends_nothing`); 4.4 (`booking_count_at_the_cap_from_a_stored_state_is_refused_full`); 11 (T643a, T643c) |
| T2 (counts floor and saturate) | D41; 4.2; 4.3 (`rejected_count_saturates`) |
| T3, T4 (a reply is completed whatever it says, and answered once) | D41; 4.2 rule table; 4.4 (`resv.apply`, `resv.fail`, today's rejection kept); 4.7 (an outcome above 10 as `UNKNOWN`; a done for no open call); 11 (T604a, T644b, T613b, T672a) |
| T5 (an answer to a repeat does not close the first conversation) | D38 (decisions rest on own records); 4.1 shapes |
| T6, W5, AA3 (the bench kit, its start step, its system number) | 4.2 (tests on the kit with `system_number`); A.1 |
| U, AF1, AG4 (sign-in; the key age counted by ticks) | host's (T534g, T544b, T559, T566); 4.10 table (the token's `exp`, `nbf` stay); D39 cites AF1 for data times |
| V1, V2, V3 (every wait ends at `rt.started` and at a deadline; blob streams) | D26, D46; 4.1 shape F; 4.2 rule table; 4.7 "A call's life"; 6.2 crash cases |
| W2 (queued wants survive a restart) | D14 (sync modules keep their open calls at `rt.started`), D26; 4.2 (`a_want_queued_at_a_restart_is_matched_to_its_done`); 6.2; T677a–d |
| W6 (ticks first, `missed`) | D42; 6.1 (`ticks_carry_missed_seconds_as_the_case_moves_the_clock`) |
| X, AB, AC1, AC2, AE3 (what of an outside answer may be stored; secrets never stored) | D47; 4.7 outcome table (`BAD_ANSWER` from the echo check), "Secrets"; risks 3, 14; T672b, T677a–d |
| Y1, Z1, Z3 (Front's catalog of ten libraries; header presence bits) | 4.5 (Front `mcp` catalog, kinds 4096 to 4141); T605c after T530c and T534g |
| AA1, AA2 (the runtime never destroys a byte; one saved cut in the floor) | D37 and 4.8 marks (`F` 24,199,472, `P` 95,510,872; phase 3 figures); 7.1 (the converter never reopens a temporary file; the old log read-only); 7.3, 8 (read-only opens write no side file) |
| AC4 (Outside's tick bindings) | D42 (one binding per subsystem listing `clock`: Venue 5, Money 5, Outside 4, Front 1); D23 rewritten; 4.8 inputs; section 12, R3 |
| AC5 (two blob windows per handler call) | D25, D46; 4.2; 4.7 (one window per slice); T672c |
| AD1 (what a fold may depend on) | D49; 4.1 (own address in `initial`); 4.2 (`refold_gives_the_same_state`); T605b, T605e (`own` tests) |
| AE1, AE4 (a conversation follows the module's own records; a refused step's input is folded) | D38; 4.1 (the six shapes); 4.3, 4.4 (conversation tables); 4.5 (per-subsystem table); 4.2 (`a_refused_step_leaves_the_conversation_open`); 2.1 (`a_refused_step_still_copies_the_fact`) |
| AE2 (deadlines are counts of seconds from ticks) | D39; 4.5 counts column; 4.7 "Times in the sync states"; 4.10 table of every old comparison; 4.2 clock tests; accepted difference 7 |
| AE5, AE6 (a forward is remembered by its own record and its routed refusal answered) | D40; 2.2 last column; 4.1 shape C; 4.5 last column; 4.7 (push results, walk ranges); 4.6 (+60 lines per forwarding module); T613b, T645c, T646b, T647e, T672a–d, T673a–c, T674a–c; section 12, Q2 |
| AF2 (a malformed envelope is dropped) | D48 |
| AF3 (`declare.rows` sends again after 60 s) | host's; 4.1 (`declare.progress.own`) |
| AG1 (a ruled change breaks the module's own older tests) | 4.2 Paths; section 11 introduction |
| AG2, AG3 | host's; nothing for the port |
| Step budgets (`decisions.md`) | D37; 4.8 |
| T541b, T541c (tag 7 reproduces `resvtool` only) | D43: tag 7 for `resvtool`, tag 8 rule 1 for `postool` and `caltool`, rule 2 for `shifttool`, plain text otherwise, a task stops on any other byte; T604d, T611c, T612d, T644d; the `closetool` column (`rows_column + 10`) in T649c, T649f |
| T556 note, T542b (a tool name declared once) | D44; 4.8 (`club_wiring_test` with `declare_tables_check`); T605f and every `apps/club/app` task; risk 18 |
| T558, T558b (sixteen unwrap descriptors) | D48; T650b, T676b wait for T558b; risk 17 |
| T540e, T540f notes (argument defects) | accepted difference 6 (account id refused); Appendix B 9, 16, 17, 18 |
| Known limit of `lib/fmt/keyset` | Appendix B 19 |
| Host sixteenth pass, its section 12 paragraph | D37 and 4.8 (7.3's figures); D7, 2.3 (D36 fan-out); 4.5 Front (D9); D20 (T566, `signin.fetch_now`, times from heads); section 11 start order on host section 10's rounds 13 to 20; T605f on T542b and T564 |
| Revision 4's Q1 (budgets and marks in `host.md`) | settled: host 7.3 and `decisions.md` hold them |
| Revision 4's "one tick per system" | withdrawn (D42); per-subsystem tick steps change Venue's tick bound (4.8) |
| Found in this pass: a want queued before a restart would be forgotten by a sync module that resets on `rt.started`, and a write could then be pushed twice | D14 |
| Found in this pass: a walk longer than 13 slices would end after the queue's `LOST` | D25, 4.7 bound, risk 15 |
| Found in this pass: binding `mcpserve.serve`'s slot for a system that does not exist yet is finding 22; an action whose tool is not declared is `DECLARE_E_UNRUN` | D45: Front's table and slots grow per step (T619a, T637a, T653a, T679a; T650d, T676d) |
| Found in this pass: `people.seed_next` handled by its own module would be a cascade cycle | 4.3: the re-send continues on ticks |
| Section 11 | rewritten: shared dependencies named once; every row's tests and paths; phase 3 start order in 12 rounds of at most four, rounds 1 to 6 before phase 2 exits; 183 tasks (Venue 29, Front 13, Money 67, Outside 29) |
| 4.6 | about 80,400 lines (+1,010: own-record folds, routed-refusal handlers and their entries), 14% above today; phase 3's part 5,530 against 4,413 |
| 4.9 | rewritten: M1 to M4 with the old figures, the predictions, the method and the flags of the checkpoint |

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
