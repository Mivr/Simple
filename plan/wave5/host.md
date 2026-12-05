# Wave 5, phase 2: the host, the drivers and the HTTP and MCP framework

*2026-12-03 · revision 2, seventeenth pass · status: design for review · covers phase 2 of [plan/wave5.md](../wave5.md) ·
binds: [runtime.md](runtime.md) revision 5, [rulings.md](rulings.md) sections A, C3, E1, G, H, J, K, L, M, N, O, P, Q,
R, S, T, U, V, X to AN, [arguments.md](arguments.md), [port.md](port.md) Appendix A.2*

This file designs the drivers, the edge libraries, the generic pure modules (HTTP, MCP serving, the caller
directory, the endpoint table, declarations, the call envelope, access, outgoing calls), the argument and view
libraries a subsystem author uses, the root library every application's binary is built on, the simulation, and the
sample application's Front. The core, the contract header and the declaration types are `runtime.md`'s; section 0.2
cites, for every one of them, the section of `runtime.md` that provides it.

Revision 2 applies the rulings of `rulings.md` (M and N included) and answers every finding of `review-host.md` and
of `review-consistency.md` that concerns this file, and every requirement of `port.md` Appendix A.2 (section 11.10).
Where rulings M and N change `runtime.md` text that is not yet revised (the "again" flag of an outlet, ranges that
only widen, the input order, the time of a routed step), this file follows the rulings. The third pass applies
rulings Q, R and S and `review-consistency-2.md` against `runtime.md` version 4. The fourth pass fixes `http.send`
and checks every entry of section 3 with the merged catalog tools, against `runtime.md` revision 5 and the merged
libraries. The fifth pass settles what the implementer of `lib/fmt/cred` (T538) found in 4.11. The sixth pass takes
what the implementers of `httproute`, the `signin` and `outcall` catalogs, `credfile` and `evplan` reported and marks
every module and task merged, running or waiting. The seventh pass designs the rest of the endpoint table's state,
takes `lib/fmt/cred`'s merged rules and decides short secrets. The eighth pass fixes 4.10 from `mcpwrap`'s
implementer, gives `lib/view/rows` the rendered-text calls its implementer asked for, and sweeps every name of one or
two letters out of the file. The ninth pass writes in rulings T, U and V (the rules for module authors, the edge
token check, and the waits for a driver's answer, section 6.7), the corrections the implementers of `rows`,
`declare`, `caller`, `argcode`, `mcpwrap` and `tokencheck` recorded, and the bench kit, and makes every block of a
merged header the merged file. The tenth pass decides the four faults the implementer of the driver loop found
in 4.1 (low space unseen, ticks stalled by load, a turn without end, missed seconds) as task T546b, and takes
`argpick` as merged. The eleventh pass writes in rulings X and Y (shared runs of secret bytes, Front's ten
libraries), decides how an empty MCP header is stored, and takes the edge, the secrets holder and the space figures
as merged. The twelfth pass records MCP header presence in bits (ruling Z1) and states the bound of the driver's
secret check per host (Z2). The thirteenth pass redesigns that check on rulings AB: every byte the driver would
store is searched through an index of windows of the held secrets and of the forms the driver sent, with escapes
undone and hex case ignored, and nothing of an answer is stored on a hit; it also takes the runtime's saved cut
(8.4b) into the free-space figures, writes in the driver loop as merged (T546b) and decides the blob driver's
contract defects its implementer reported (T548). The fourteenth pass makes the endpoint table buildable (one
selector, one fold, its own address in its state) and sweeps every module for folds that need more than their own
part and the record. The fifteenth pass writes in rulings AE: a conversation is opened and closed only by folds
of the module's own records (the outgoing call queue rewritten as T560b, every module swept, 3.11), and every
deadline is a count of seconds left, counted down by ticks (D18, 6.7). The sixteenth pass writes in ruling AF (the
key store's age counted by ticks, T544b; a dropped envelope answered at Front's deadline) and what the implementers
of the socket driver, the endpoint table, the call unwrap modules and the secret index reported: one `http.closed`
per request and a wait that leaves out the sockets the driver will not read (T549b, T567), a check at the start
that the tables of all systems name every tool once and run each from one action (T542b), and the endpoint table
as merged. The seventeenth pass specifies the sample's tool group (`counter` in tally's `counts`, 5.6) so that the
exit tasks of phase 2 can be built, and writes in rulings AG to AN and what T550 to T566 reported. Section 13 lists
where each is handled. Every example value (names, emails, hosts, keys,
amounts) is invented.

## 0. Starting point

### 0.1 What today's code does, and what follows from it

| Fact | Where | Consequence for this design |
|---|---|---|
| One struct holds everything: hub, log, HTTP buffers, MCP server, access check, credentials, outside-call queue, adapter sessions; 37.6 MB, about 90 fields | `systems/club/root/app/app.h`, `app/README.md` "Memory" | Section 7.4 maps every field group to its new home |
| One connection at a time; read 10 s, send 10 s, drain 2 s; every reply says `Connection: close` | `systems/club/root/clubd/src/conn.c` | One request per connection stays; a connection lives across several steps, so it needs an identity the driver makes (D2) |
| Order of answers: framing statuses (400, 411, 413, 431, 501, 505), then 503 for an unreadable clock, then 403 for a forged token, then 403 for the origin, then 404 for the path (`/mcp` only), then 405 for the method (`Allow: POST`), then MCP | `app/src/serve.c` `parse`, `answer`, `route_now`; `systems/club/root/route/src/route.c` | The edge decides framing, clock, token and origin in the same order; path and method are decided by `http.route` from the endpoint table, which holds `/mcp` as a row (D33); Front answers 503 at its step (D10, D21) |
| `mcp_handle` runs steps 1 to 8 of `arguments.md` section 1 and calls an `admit` hook (with toolset and tool index) and then the tool function `(ctx, args, text, is_error)`. An admission refusal and a tool error are both written by `mcpi_write_text_result(c, true)`; a tool that returns false or overflows `text` gets the internal-failure answer | `lib/fmt/mcp/mcp.h`, `lib/fmt/mcp/src/call.c`, `mcp.c` | Front serves MCP through `mcp_handle` unchanged, twice per call: once to route, once to render (D8). `lib/fmt/mcp` is 1,569 code lines (`inventory.md` section 9) and is not edited |
| `json_write` serialises a DOM compactly, members in source order, numbers verbatim | `lib/fmt/jdom/jdom.h` | The arguments object a tool receives today (`strip_action`'s output) can be stored as bytes and re-parsed to the same values (D6) |
| 99 actions, 380 arguments, 62 accepted-value rules, 698 error texts; a plain field table expresses 4 actions; six echo rules for unknown keys | `arguments.md` sections 2 to 5 | Arguments are checked by `ask` modules of each subsystem with `lib/view/args*` readers (ruling K, D6) |
| `admit` resolves the caller before any argument is checked and adds an unknown sign-in email to `people` (local part as name, `Invoice reader` for the reader); emails compare ignoring ASCII case | `app/src/caller.c`, `systems/club/people/people/README.md` | Front keeps a caller directory; an unknown email parks the call (D12) |
| `tokencheck` is pure except that `rs256_verify` installs mbedTLS's global allocator hook, so it must never run between a TLS connect and close | `systems/club/access/tokencheck/README.md`, `lib/io/rs256/README.md` | One thread; the edge check never overlaps an HTTPS exchange (D13) |
| Access log lines print the verdict word, the `kid`, `exp_in` and identity words, never a token, email or claim | `app/src/accesslog.c` | The `kid` is stored with every request, the email never in a refused one (D11) |
| A tool's text is at most `APP_TEXT_CAP` 32,768 bytes; seven tools cut at a 24,000-byte budget with a "more" line | `app/app.h`; `*_TEXT_BUDGET` in seven tool modules | Views keep the budgets; the renderer keeps the 32,768 cap (D26) |
| The executor makes at most one exchange per loop turn; budget 0 is 10 s, above 15 s is 15 s; one call per adapter, a second gets `LIMITED`; every adapter argument is 56 bytes | `app/src/netturn.c`, `netqueue.c`; `kit.h` `CLUB_NET_ARG_BYTES` | Kept in `outcall` (D14, J11) |
| A POS session value `ses` arrives in a login answer; viva and the key fetch only read; d1 writes are keyed by reservation id; icash adds can be listed but are not deduplicated | `icashwire/README.md`, `d1wire_sql.c`, `review-host.md` M6 | Captured secrets (D24) and the operation classes of `outcall` (D14) |

### 0.2 What this file uses from runtime.md

Every row names the section of `runtime.md` revision 5 that provides it (its sections are numbered as version 4's;
revision 5 adds finding 16, `module-name-clash`, so the wiring findings from 16 on are one higher than in version 4). Nothing else is assumed. The contract
header is merged and frozen (T510); nothing here needs anything it lacks.

| Used | Exact form | runtime.md |
|---|---|---|
| Contract header | `lib/rt/evcontract/evcontract.h`: `ev_head` (32 bytes: `len`, `kind`, `seq`, `cause`, `time_us`), `ev_bytes`, `ev_view`, `ev_out`, `ev_reserve`, `ev_commit`, `ev_scratch`, `ev_view_state`, `ev_view_tail`, `ev_view_blob` (through `ev_blob_fn`), `ev_view_kind`, `ev_view_base`, `ev_view_system`, `ev_time_known` | 3.1; 12.1 "contract header", "event head" |
| Declaration types and limits | `ev_entry`, `ev_field` (nested structs as dotted names, `char` text), `ev_catalog` (`EV_SCOPE_LIBRARY`, `libraries`), `ev_emit`, `ev_handler`, `ev_fold`, `ev_read`, `ev_selector`, `ev_module` (`slots`, `state_bytes`, `scratch_bytes`), `ev_bind`, `ev_instance` (`initial`), `ev_subsystem`, `ev_kind_ref`, `ev_system` (`inputs`, `outlets`, `shared`, `step_bytes`, `inbox_bytes`, `inbox_inputs`), `ev_route`, `ev_application`; `EV_MAX_INBOX_INPUTS` 65,536 | 3.2; decisions 4, 20; 12.1 "limits", "inbox" |
| Handler shape | `void <module>_on_<event>(const ev_view *, const ev_head *, const <entry> *, ev_out *)`, `event` a local copy | decision 11; 4.8; 5.2; 12.1 "handler" |
| Fold shape | `void <module>_<selector>_on_<event>(<state> *, const ev_head *, const <entry> *)`, plus `ev_bytes tail` for a tail entry | 5.2; 12.1 "typed fold" |
| Typed emit and read | `bool <module>_emit_<entry>(ev_out *, const <entry> *)`; with a tail `unsigned char *<module>_emit_<entry>(ev_out *, const <entry> *, uint32_t)` then `ev_commit`; `<module>_read_<selector>(view)`; fixed part at most 256 bytes; event at most 65,536; at most `most` (64) records of a kind per call | 4.6; 5.2; 12.1 "emitting", "reading" |
| Table dispatch, one descriptor | `const ev_module <module>_module`, glue in the fixed shape | decisions 17, 19; 5.1, 5.2 |
| Record numbering | numbers in commit order when a handler call returns, contiguous within a step | decision 9; 9.1 "a step's records" |
| Scratch | `ev_scratch(out, &bytes)`, module field `scratch_bytes`, zeroed per call, at most 16 MiB; one union object in `evhost_config.scratch` | decision 15; 3.10 "Memory"; 12.1 "scratch" |
| Blob window | `ev_view_blob(view, hash, &bytes)`; the install call `typedef const unsigned char *(*evhost_blob_fn)(void *context, const unsigned char *hash, uint32_t *bytes);` and `void evhost_set_blobs(evhost *host, evhost_blob_fn window, void *context);` before `evhost_open`; the step engine passes a request on only when the 32 hash bytes appear in the handled payload; `evreplay_config.blobs` takes the same window | decision 16; 3.1; 3.10; 12.1 "blobs" |
| Instance identity | `ev_view_system` (index + 1), `ev_view_base` (`scope × 4096`), `ev_view_kind(view, slot)` | 6.2; 12.1 "instance identity" |
| Kinds and scopes | `scope × 4096 + index`; subsystems 1 to 5, slots 14, foreign 15, runtime 0 | decision 4; 12.1 "kinds" |
| Generic modules and slots | named slots relocate per instance: a bind, else the subsystem's own kind, else the system's foreign kind; open slots (`slots[i] = NULL`) only in emit rows, bound by `ev_bind` to a kind of the instance's own subsystem; a bind to another subsystem's kind only on a slot used by fold rows alone (`slot-unresolved` otherwise); fan-in binds; one instance per subsystem | decision 7; 6.1, 6.2, 4.7; 12.1 "generic modules", "open slots", "fan-in" |
| Library catalogs | `<library>` catalogs, entries `<library>.<word>`, same hash everywhere; external entries only (`EVCAT_BORDER`), no kind numbers; a library name may not equal a subsystem name of a system that lists it; the layout rules and lock of `lib/rt/evcat` and `tools/evlock.py` (`lint`, `check`, `grows`, `catalog-name-path`) | decision 6; 3.3; 6.3; 7.3; 12.1 "library catalogs" |
| System-scope selectors | `ev_system.shared`, `systems/<S>/shared/<module>`, read by every subsystem of S | decision 40; 6.5 |
| Constant selectors | a selector with no folds; content from the instance's `initial` object, copied at build and refold | decision 41; 6.6 |
| Runtime kinds | `rt.started {uint64_t starts}`, one step per system after every open, before any link or pushed input, stamped from the wall clock; modules may handle it and fold `rt.step_refused`, emit neither | decisions 10, 42; 9.1; 12.1 "runtime kinds", "start event" |
| Refusals | `rt.step_refused` (32 bytes: `at_seq`, `origin_seq`, `reason`, `module`, `kind`, `emit_kind`, `origin_system`); head `seq` = input `seq + 1`, `cause` = input `seq`; an outlet of every system; routed back to the origin system for a routed input, where it arrives as a RECEIVED record with `cause` 0, keeps its stamp, is an outlet too, and is keyed by `origin_seq`; the host closes at `refusal_limit` | decision 39; 9.4 |
| Routes | one-to-one, one-to-many, many-to-one; one route per (`from`, `from_kind`, `to`), into one external kind of the target (a subsystem's or its foreign catalog's); a RECEIVED record keeps the origin's `time_us` and has `cause` 0; at most 256 | decisions 5, 34, 35; 6.4; 9.2 |
| Driver input | `evhost_push(evhost *, const evhost_input *)`, `evhost_input {uint16_t system; uint16_t kind; uint32_t len; const void *payload;}`; results `OK`, `NOT_OPEN`, `ARG`, `NOT_INPUT`, `INVALID`, `FULL` (the inbox holds `inbox_inputs` inputs or has no room for the bytes, or free space is below the push mark `P`); no sequence number; allowed inside `deliver`, during an open's redelivery too | 3.10 "`evhost_push`", "Inbox"; 12.1 "driver input" |
| Count of starts | `uint64_t evhost_starts(const evhost *)`, 0 when not open | 3.10; 12.1 "count of starts" |
| Outlets | `typedef bool (*evhost_deliver_fn)(void *context, const evhost_delivery *delivery)` in `evhost_outlet {void *context; evhost_deliver_fn deliver;}`, `evhost_delivery {uint16_t system; bool again; ev_head head; const unsigned char *payload;}` (the head is a copy, the payload valid during the call); declared outlets plus `rt.step_refused`; after the COMMIT sync, file order, at least once: after every open the last step group again with `again` true, carrying its stored stamps; duplicates by (system, `head.seq`); false closes the host. Redelivery runs once the host is open from the OPEN group, so a driver's unknown-outcome push inside `deliver` succeeds and its step follows `rt.started` | decision 27; 3.10; 9.3; 9.5; 12.1 "outlets", "redelivered effects", "restarts"; ruling Q1 |
| Host calls | `evhost_memory_bytes`, `evhost_open` (with `evhost_report`), `evhost_run` (with `evhost_ran`; `EVHOST_IDLE`, `EVHOST_LOW_SPACE`), `evhost_close`, `evhost_is_open`, `evhost_starts`, `evhost_next_seq`, `evhost_synced_end`, `evhost_selector`, `evhost_state`, `evhost_set_blobs`; `EVHOST_DAMAGED` when a record changed after its seal (the host closes) | 3.10; decision 48; 12.1 "host calls" |
| Configuration | `evhost_config`: `application`, `files`, `file_name`, `lock`, `lock_key`, `wall`, `random`, `outlet`, `guard`, `tables`, `memory`, `scratch`, `scratch_bytes`, `group_bytes`, `window_bytes`, `block_bytes`, `group_steps`, `refusal_limit`, `reserve_bytes`, `check_states` | 3.10; 12.1 "configuration" |
| Free space | marks `F = cut + (16 + 32,768 + 40 + slack) + Σ (step_bytes + 40 + slack)` with `cut = 48 + group_bytes + 40 + slack` (one saved cut: the open first saves the bytes it cuts to `<file>.cut`, and is `EVHOST_UNSAVED`, cutting nothing, when it cannot; 8.4b, T514b, rulings AA1, AA2), `S = F + group_bytes + 40 + slack` (the 40-byte COMMIT), `D = Σ inbox_inputs × step_bytes`, `P = S + reserve_bytes` with `reserve_bytes >= D` (refused at open otherwise), `slack = 2 × block_bytes`; below `S` `evhost_run` is `EVHOST_LOW_SPACE` and the host stays open; below `P` pushes are `FULL`; the open is exempt; low space caused by routed records is an alert too | decisions 25, 31; 3.10 "Memory", "Free-space marks"; 8.4b; 8.7; 12.1 "inbox"; rulings Q6, R |
| Inbox | `evinbox` inside the host: a FIFO capped by `inbox_inputs` entries and `inbox_bytes` bytes | 3.13 |
| Wiring and bound checks | `evwire_check` findings 1 to 16 (16 `module-name-clash`, revision 5), `evreach_check` 17 to 22 (22 `event-without-subscriber`), `evplan_build` (T516, merged; `lib/rt/evplan/evplan.h` and its README "The build, its checks and their results, in order") returns `evplan_rc` in this order: `EVPLAN_ARG`, `EVPLAN_MEMORY`, `EVPLAN_WIRING` with `evreach_check`'s report (which ran `evwire_check`), `EVPLAN_STATE_SHARED` (`state-shared`, both modes: two instances whose state ranges overlap), then in strict mode only the three dead-wiring cases `EVPLAN_ROUTED_UNREAD` (`routed-without-reader`), `EVPLAN_ROUTE_UNFED` (`route-without-source`), `EVPLAN_FOREIGN_INPUT` (`foreign-input-without-route`), then findings 23 `cascade-cycle` (both modes), 24 `step-budget-exceeded` and 25 `inbox-too-small` (strict) as `EVPLAN_WIRING`; `evplan_result_name` gives a result's name (`"state-shared"` and so on) for a test's message or an operator line; the bound `C(k) = rec(k) + Σ most × C(j)` with `rec(k) = 48 + round8(fixed + tail max)`, +16 for a routed kind, refusal 80 | 3.5, 3.6, 3.14; 7.1; 7.2 |
| Poison | `<file>.poisoned`; `EVHOST_POISONED` until the binary's operator command calls `rawfile_unpoison` | decision 28; 12.1 "poison" |
| Input order | systems round robin; one system's inputs in push order; a system with both ready alternates link and inbox, starting with the inbox after open | decision 38; 9.1; 12.1 "input order" |
| Time | one stamp per step; a driver input's step and `rt.started` read the wall clock; a routed step carries its origin's stamp; a redelivered outlet its stored stamp; `INT64_MIN` when unknown; not monotonic within a stream | decision 10; 9.1; 12.1 "time" |
| Bounds and ranges | a value used as an index, size or count is checked in code; stored, routed and imported records get the layout check only; ranges only widen | decisions 23, 47; 12.1 "bounds" |
| Module tests | the bench kit of revision 3.12b (`evtest_kit`: `evtest_kit_open`, `evtest_kit_fold`, `evtest_kit_preset`, `evtest_kit_deliver`, `evtest_kit_step`, `evtest_kit_fold_outputs`, `evtest_kit_refold`, `evtest_kit_refusal`, `evtest_kit_spoiled`, `evtest_output_is`, `evtest_only_output`, a blob window) over the unchanged `evtest` bench (`evtest_open`, `evtest_fold`, `evtest_deliver`, `evtest_output`); a test may use modules of its own subsystem; no recording `ev_out` | 3.12; 3.12b (ruling T6, built as T521b); 4.3; 12.1 "module tests" |
| Rules for module authors | T1: values from events and state checked before use as an index, size or count and before arithmetic; the fuzz target folds stored records with extreme values before it delivers; models in standard C. T2: folds floor at 0 and saturate. T3: a branch for a value it does not know on every reply from another system, which still answers. T4: a reply is answered once. Each with the tests 4.8 names. Two more from the thirteenth pass: a step that handles a driver's answer to an outlet never emits that outlet to repeat the same work (a repeat leaves in a `clock.tick` step; 4.1 "Limits"), and a handler holds at most two blob windows (4.4 "Windows"). From the fourteenth pass: **a fold never re-derives a decision that needs anything outside its own selector's part and the record it folds (payload and head)**; what a decision needs, the part holds, the instance's own address included, set from `initial` (3.10). From the fifteenth: **a conversation is opened and closed only by folds of records the module emitted itself; the fold of an input records only that the input was seen** (3.11, ruling AE1), and **every deadline is a count of seconds left, counted down by `1 + missed` at every `clock.tick`** (D18, AE2) | 4.8 item 8; rulings T1 to T5, AD1, AE1, AE2; 4.1; 4.4; 3.10; 3.11 |
| Waits for a driver's answer | an answer a driver pushes is lost if the process dies before its step commits while a later group is durable; every module that waits for one ends each open wait at `rt.started` as "outcome unknown" and each wait when its seconds left, counted down by ticks, reach 0; a late or repeated answer changes nothing; tests `a_wait_open_at_a_restart_is_settled`, `a_wait_with_no_answer_ends_at_its_deadline`, `an_answer_after_the_wait_ended_changes_nothing` | 9.3 "answers to effects"; 4.8 item 9; 12.1 "redelivered effects"; rulings V1, V2 |
| Simulated crash | `SIMFS_FAULT_DIE` and `bool simfs_revive(simfs_t *)` in `lib/sim/simfs` (T513) | 2.1; 8.9; 11; 13 (T513) |
| Paths and borders | `apps/<application>/`, `systems/<S>/<B>/<M>`, `lib/mod/<L>`, `lib/mod/<L>/catalog`, `lib/drv/**`, `lib/edge/**`, `lib/view/**`; `module_may_use` includes `lib/view` and library catalogs; drivers, edge libraries and view libraries use the lists `driver_may_use`, `edge_may_use`, `view_may_use` of `tools/evscopes.toml` (this file's lists, section 12) and their own kind's root | 7.4; 12.1 "paths"; ruling R |
| Lock adapter | "a `ports_lock_t` adapter for `lib/io` is host.md's to write" | 12.1 "configuration" |
| The sample | `systems/demo_kiosk`, `systems/demo_tally`, `apps/demo/app` (kiosk system 1, tally system 2), `lib/mod/roll` as the pattern of a generic module | 2.2; 4.4 to 4.7 |

## 1. Decisions

| # | Point | Choice | Reason |
|---|---|---|---|
| D1 | Where the caller's credential is checked and dropped | At the edge: `lib/edge/access`, a pure library the socket driver calls on every read. It frames, checks the token against the key store, drops the token and every header but the three MCP headers it stores, and decides every answer that needs no state. The edge reads the key store only between steps, through a reader the root gives it (`evhost_state` on Front's `signin.keys`) | The check stays pure, fuzzed code; the token never reaches an event; replay uses the stored verdict and never checks again |
| D2 | Connection identity (ruling G1, J1; B5) | The socket driver makes `conn = starts << 32 | counter`, `starts` from `evhost_starts`, `counter` from 1 per start. It is stored in `http.received` and `http.refused` | No sequence number is needed at push; the value is unique for the life of the file because `starts` grows at every open |
| D3 | Matching a reply to its call | `conn` is also the ticket. It travels in the envelope's `call_ticket`, through `call.asked`, the typed request and the closing `answered`, and back in `call.reply`. `cause` links events inside one stream only | One key across streams; a connection carries one call |
| D4 | Addressing a subsystem (J1; B1) | `call_address {uint16_t system; uint16_t slot;}`: the system number (index + 1, as `ev_view_system`) and the subsystem's slot (1 to 5, `ev_view_base / 4096`). Used in the envelope, declaration rows, verdicts, blob stream names and driver bindings (which use `evhost_input.system`) | A bare scope repeats in every system |
| D5 | The envelope (G3, J1, J16) | Front emits one envelope kind per target system: library entries `call.request_1` to `call.request_16`, entry `n` for system number `n`, each routed only to its system, into that system's foreign catalog kind (D36). `mcpserve` emits them through open slots the application binds to `mcp`'s own kinds. In the target, the generic `call.unwrap_<n>` instance of each tool subsystem, whose named slot resolves to that one foreign kind, drops any envelope whose address is not its own or whose `starts` is not its own start (equality, as T558 built it: an older one is an envelope on a link at a restart, a newer one cannot exist, since a system takes `rt.started` before any routed input), and re-emits the rest as the subsystem's own `call.asked` (an external library entry its subsystem catalog lists, used inside the subsystem). An envelope it drops (another start, a ticket out of range, a caller outside 1 to 3, reserved bytes set) is answered by nobody in the target: Front answers the client at its 100 seconds with the unknown-outcome text (6.4; ruling AF2). Only a faulty Front writes the last three, which `mcpserve`'s tests rule out, so no faster answer is built | The route, not a filter, keeps an envelope out of other systems; a named slot needs a fixed entry, so the receiving module is one of 16 descriptors (ruling P, Q3) |
| D6 | Arguments (ruling K) | Front checks nothing about arguments beyond what `mcp_handle` does today (`arguments.md` section 1, steps 1 to 8) and the admission of step 9. The envelope's tail is the arguments object exactly as today's tool receives it: `strip_action`'s object written by `json_write`. Each tool group has a pure `ask` module in its subsystem that reads it with `lib/view/args*` in today's order with today's texts and emits the typed request or the closing `answered` with the error text | The measured 95 actions need cross-field rules, state lookups, value texts or an order a table cannot give |
| D7 | Declarations (G4, J17; m5) | Each subsystem's tool rows (name, title, description, schema, annotations, byte for byte) are the constant selector of its `declare.rows` instance. Families, actions, endpoints and the one server row come only from Front's table, declared by the `declare.rows` instance in Front's serving subsystem. `endpoints.table` accepts or refuses each row and emits `endpoints.verdict`, routed to every declaring system; a `declare.rows` instance folds the verdicts of its own address, which its folded part holds (3.10). After `rt.started` it sends each row whose hash is not accepted once, at most 8 rows per step (in the `rt.started` step and then one batch per `clock.tick`), so a table of any length stays under the step bound. Tool rows of a subsystem of Front itself are in Front's table (D36) | Presentation in one place; declared state follows Front's acceptance; an unchanged start writes nothing |
| D8 | Serving MCP without changing `lib/fmt/mcp` | `lib/fmt/mcpwrap` calls `mcp_handle` twice. To route: with an admit hook that admits and a tool function that records the tool index and `json_write`s the arguments; a recorded call becomes an envelope, anything else is the answer. To answer: with a minimal request built from the stored id (written back by `json_write`), headers, family and action names, and a tool function that returns the rendered text, or false for an overflow | Byte-identical answers by construction; `lib/fmt/mcp` (old code, 1,569 lines) gains nothing (G9, m10) |
| D9 | Front's serving subsystem | `http.route`, `mcpserve.serve`, `mcpserve.reply`, `caller.directory`, `endpoints.table`, Front's `declare.rows`, `signin.check`, `signin.fetch` and Front's `outcall.queue` are instances in one subsystem, called `mcp` here. A generic module may handle only kinds of its own subsystem (`runtime.md` 6.1: a bind to another subsystem's kind only on a fold-only slot), and `signin.check` handles `http.received`, `signin.fetch` handles `signin.keys_wanted`; so they share `mcp`. Front's `access` subsystem of ruling P holds nothing of this file | They read each other's state; one subsystem keeps each request body stored once (J9). This merges the frame's `http` and `mcp` (ruling P, Q4); Front is `mcp`, `access` and `notify` |
| D10 | What is stored of a request (J9; M5) | Every request leaves one event. A request the edge refuses (unframeable, too large, forged in enforce mode, an origin not allowed, an unreadable wall clock) is `http.refused`: status, reason, verdict, lengths and the `kid`, no request bytes. A request whose path and method match no endpoint row is `http.refused` with reason `ENDPOINT` and its path (at most 256 bytes, no query string) and method code, no body; `http.route` answers it 404 or 405 from the table (D33). Only a request that matches an endpoint row, from an allowed origin with an unforged token, is `http.received`, with its path, the three MCP header values, which of them were present (`headers`, ruling Z1) and the body. No other header is stored. The body is copied once in Front's stream; the answer once, in `http.send` | No stranger's body is kept; nothing is copied between subsystems of Front |
| D11 | The caller check (m4; A14) | `caller_check` (24 bytes, nested in both request kinds) holds `present`, `checked`, `verdict`, `verdict_class`, `mode`, `identity`, `times` (which of `exp` and `nbf` the token carried, `edgetoken_result_t.times`) and the token's `exp` and `nbf`; the time of the check is the step's head time (S4), from which the access log's `exp_in` is computed. Zero means "not checked, no mode", which admits nobody. The `kid`, the verified email (only on `OK`) and the unchecked claim (only in log mode, only when not `OK`) are separate tail parts. The check returns an email only on `OK`; the claim of log mode is taken from the token's payload by the edge itself, as today's `caller.c` takes it (ruling U, T545) | A zeroed block never reads as a pass; a checked and an unchecked email never share a field |
| D12 | The caller directory (G5, J6, N7; M2) | `caller.directory` is a fold of `caller.known` and `caller.gone`, emptied by `rt.started`; it compares emails as `people_by_email` does (ASCII case ignored, no trim). The directory system (`people`) re-sends `caller.known` (conn 0) for every person with an email after every start (ruling N7). An unknown email parks the call and sends `caller.ask` (email and the name `caller.c` computes) once per email; the directory system answers an ask for an email it holds with `caller.known` and the holder; `caller.known` resumes every call parked on that email, one envelope per step: the first in the `caller.known` step, the others in the following `clock.tick` steps (section 7.3) | Same order and texts as `admit`; parallel first calls and existing people work |
| D13 | Threads (J8; M4) | One host thread. The socket driver accepts no connection while an outgoing request is queued; its read, send and drain deadlines count only time in which it could act (the loop reports the time spent in other drivers' turns) | The RSA check never overlaps a TLS connection; a long exchange does not time out a half-read request |
| D14 | Outgoing calls (J3, J10, J11; B3, M6, M7) | `outcall.queue`, one instance per subsystem that calls out: one call in flight per service, budgets as today, arguments of 56 bytes and results of 48 (today's `CLUB_NET_ARG_BYTES` and `CLUB_NET_DONE_ARG_BYTES`). `outcall.go` carries a wall-clock `start_by_us` and `deadline_us`; the driver never starts after `start_by_us`. `outcall` reports `UNKNOWN` for a call in flight at a restart and `LOST` when no result came by `deadline_us` plus 15 s; it never repeats a call whose request may have left the host. Each operation's class and its unknown-outcome handler (ask before repeat, repeat, or report) live in the service's sync module, as `port.md` 4.7 tables them; `outcall` repeats on its own only a failure with nothing sent, up to `attempts_max`. `Retry-After` is capped at 3,600 s | An effect is repeated only where the operation's class says it is safe or after asking |
| D15 | Scratch (A5, L) | Each generic module declares its scratch type (section 2.7); the application's union holds them | Parsers need an arena |
| D16 | Configuration | `ACCESS_ISSUER`, `ACCESS_AUDIENCE`, `ACCESS_READER_CLIENT_ID`, `ACCESS_MODE` stay in the credentials file, read only by the edge through the secrets driver. The `--origin` values go from the command line to the edge. Nothing of either is stored | The edge decides origin and token; replay uses the stored verdict |
| D17 | Operator lines | `io.line` events, written by the console part of `lib/drv/root`; the access log lines and their limiter are `signin.check`'s | Printing is I/O |
| D18 | Deadlines and timers (G10, N1, N5; consistency 15, 27; ruling AE2) | The clock part of `lib/drv/loop` pushes one `clock.tick` per second into each system that declares it; no extra tick follows a writing request (N5). Every deadline in this file (the 100 s reply, the outgoing call's 35 s, `Retry-After` holds, the key fetch's pacing, the access log's window, a blob owner's 60 s) is a count of seconds left in its owner's state, never a time: it is set in the fold of the record that opens the wait, and the fold of every `clock.tick` lowers it by `1 + missed`, saturating at 0; the wait ends in the tick step whose count reaches 0, judged by the handler with the same function the fold applies. A count set in a step that is not a tick step, or in a tick step after that tick's own fold, starts at the next tick: that tick clears its `fresh` mark and lowers nothing, so a deadline ends at most one second late. A tick with a huge `missed` (after a long stall) ends every deadline at once: intended, since that many seconds did pass. A tick of unknown time (G10) counts like any other; only a stamp written into a record needs a known time. No decision compares wall-clock stamps, so a wall clock set back or forward neither delays nor advances a deadline; stamps stay in records for people and for the time of a call (D32). At `rt.started` every wait ends as V1 says. The clock pushes at most one tick per (system, kind) per loop turn, a late tick carrying the seconds beyond one in `missed` (4.1, T546b). No timer module and no wake events are built | One clock path, stored like any input; counts of ticks are monotonic whatever the wall clock does |
| D19 | Who declares what | Tools by the subsystem that answers them; families, actions, the server row by Front's table | As `registry.c` today |
| D20 | Paths (G8) | Drivers `lib/drv/`, edge libraries `lib/edge/`, view and argument libraries `lib/view/`, generic modules and library catalogs `lib/mod/`, the sample's Front `systems/demo_front`, its application `apps/demo` | The border kinds of `runtime.md` 7.4 |
| D21 | Unknown wall clock (J18) | The order is framing statuses (400, 411, 413, 431, 501, 505), then 503 for an unreadable clock, then 403 for a forged token, then 403 for the origin, then 404 for the path, then 405 for the method; the first that applies wins. 503 is answered when the edge could not read the wall clock (reason 2) and also by `http.route` when the Front step's time is unknown, whatever the later reason | Today's order (`serve.c`) |
| D22 | A full inbox (J4; B4) | A driver never drops an input. On `FULL` it holds the input and pushes it again at its next turn, before anything new. While the socket driver holds one it accepts and reads nothing; while the HTTPS driver holds one it starts no exchange; the clock coalesces held ticks. Inboxes are sized for the worst case (section 7.3) | No request, answer or tick is lost |
| D23 | Duplicates of outlets (C3, G13, M2) | A delivery marked "again" (the redelivery after an open) is never performed. The HTTPS driver pushes an unknown-outcome answer for it; the socket driver drops it (the connection is gone); the blob driver ignores it (its staging files are removed at start); the console drops it. Within one run the loop drops a second delivery of one (system, `seq`). Every answer a driver pushes, that unknown-outcome answer included, is best effort: it is lost if the process dies before its step commits while a later group is durable (`runtime.md` 9.3, ruling V1), so no module counts on getting one (D37). Section 7.2 has the table | An effect requested before a crash is never sent again by a driver; `outcall` and the sync modules decide |
| D24 | Secrets (J2, J12, J13; B2, M8, M9) | Each configured secret names its hosts (`<NAME>_HOSTS` in the credentials file); the driver fills a secret only into a request to one of them. Captured secrets live in their own namespace, values up to 4,096 bytes, 8 slots. A request with capture rules gets back only the status, the number of secrets captured and the plain fields the codec named (strings and integers within stated bounds, never equal to or holding a captured secret), never the body; a secret rule not met captures nothing. Credential templates compose base64, base64url, hex-decoding, truncation, JSON-string escaping and HMAC over runs of segments; derived credentials exist only in the driver. After every exchange the driver searches the answer for every value it filled in, raw and encoded, and stores nothing of an answer that echoes one; a fill failure is one outcome in events whatever its cause (4.3)  Amended by ruling BO (T547c): a captured value goes to the host it was taken from and to the hosts a passage line of the credentials file names for that host, nothing else (4.4 "Passages"). | No credential can reach an event or a host the operator did not write |
| D25 | The key store (J5; M1; S2; U2, U3; AF1) | `signin.keys` is emptied by `rt.started` and replaced whole by each `signin.keys_fetched` of the current start; its fold sets the store's age to 0 seconds and marks it known, and the fold of every `clock.tick` adds `1 + missed`, saturating (ruling AF1, T534g, T559); `fetched_utc` keeps the head time of that record for people (U3), and no decision reads it. `signin.fetch` (section 4.13) fetches the issuer's keys once after every start and then as today's `keysync` paces it; each fetch names its issuer. The check (`edgetoken_run`, 4.5) treats a store whose issuer is not the configured issuer's host, or whose `issuer_bytes` is out of range, as empty (`NO_KEYS`, U2), and refuses keys of unknown age or of an age of 86,400 s or more (AF1, T544b) | After a restart nothing is trusted until a fetch succeeds, as today; keys of unknown age are never trusted, and keys no fetch renews expire after a day, as today, whatever the wall clock does: a clock set back keeps no old key trusted |
| D26 | A client always gets an answer (J7, J15; M3, M11; port H14) | A reply is rendered with today's 32,768-byte text cap; a longer text, or a `call.reply` flagged as overflowing its 65,488-byte tail, gets today's internal-failure answer. A call with no reply after 100 s gets a tool result with `isError` and a fixed text saying the outcome is unknown. A refused Front step whose input was a request gets today's bare 500 from the socket driver, which learns the request's `seq` from the `http.received` outlet and sees an `rt.step_refused` whose head's `cause` is that `seq`. A refused step of another system whose input was an envelope is routed back to Front as `rt.step_refused` with the envelope's `seq` as `origin_seq`; `mcpserve.calls` folds it and `mcpserve.reply` answers that call with today's internal-failure answer at the next tick | No silent connection |
| D27 | Calls from before a restart (J16; m9) | `mcpserve.calls` is cleared by `rt.started`; every `call.unwrap_<n>` drops an envelope whose `starts` is not its own (D5); no driver acts on a delivery marked "again" (D23) | A write never runs for a connection that is gone |
| D28 | Old code (G9; consistency 22) | Nothing under `systems/club` and no existing library is edited, but for the additive changes 2.8 lists (T538c's wipes, T567's wait), whose old callers see no change. What is needed is copied: `tokencheck` into `lib/edge/tokencheck`, `keywire` into `lib/fmt/keyset`, `credentials.c` into `lib/fmt/credfile`, the route rules into `lib/fmt/httproute`, `famvalid.c` rules into `endpoints.table`, `clubd`'s argument parser into `lib/drv/root`, with new symbol prefixes so old and new can link into one test | The old code stays the oracle |
| D29 | JSON rendering of rows | Deferred; rows keep a shape per row and a key per cell | No tool needs it in this wave |
| D30 | The edge exception (consistency 9) | Edge libraries and the capture rules of `lib/fmt/cred` are the only parsing in a driver's call path; they are pure, fuzzed, and tasks for the stronger model | The frame says drivers parse nothing; the exception is recorded in `decisions.md` (ruling P, Q9) |
| D31 | Values from events used as indices (M3) | Every fold and handler of this file checks in code each value it uses as an index, size or count (a tool index, a row index, `keys_bytes`, a tail part, a pending slot), whatever the catalog range says; out-of-range is ignored. It is counted in the module's state only where a fold can tell it from its own part and the record (ruling AD1); a module whose decision needs more counts nothing, and its range tests and fuzz target show the value ignored (T558's note). Fuzz targets feed out-of-range fixed parts to folds and handlers | A range may widen after the record was written |
| D32 | Time of a call (N1) | The admission time of a call is the `time_us` of the Front step that took `http.received`; every event of the chain in every system carries it, so the envelope has no time field. No payload of this file holds a "when this happened" time (ruling S4): `checked_utc`, `fetched_utc`, `started_utc`, `ended_utc` and the tick's `wall_us` are gone; who needs them reads the head's `time_us`. Kept, because each is data and not the time of its record: `caller_check.exp_utc` and `nbf_utc` (claims of the token the verdict rests on), `outcall.go` and `outcall.request` `start_by_us` and `deadline_us`, and `mcpserve.pending.due_us`, stamps for people of deadlines that are counted elsewhere (D18, ruling AE2: the driver counts on its monotonic clock, modules count ticks) | The owner's rule: the host stamps the first event and the rest follow |
| D33 | HTTP endpoints are rows (ruling P, Q6 declined) | The application's Front table declares each endpoint as a row: path, allowed methods, what serves it (`/mcp`, `POST`, MCP today). `endpoints.table` checks it like any row (only from Front's table, a path held once, at most 8) and folds it into `endpoints.rows`. `http.route` answers 404 for a path no row holds and 405 with an `Allow` header built from the row for a method the row does not allow; `mcpserve.serve` takes only requests whose row says MCP. The edge reads the same rows between steps (as it reads the key store) only to decide whether a body is stored; both use `httproute_match`, so they cannot disagree | A second path is a row, not code; the owner's decision |
| D34 | Low disk space (rulings O, Q6, R) | Every system declares `inbox_inputs`; `evhost_config.reserve_bytes` is the drain bound `D = Σ inbox_inputs × step_bytes`, computed by the root from the declaration (section 7.3: club 62,914,560 bytes, demo 5,308,416). `EVHOST_LOW_SPACE` from `evhost_run` is an alert: the loop stops running steps for that turn, every driver keeps holding (pushes are `FULL` below `P`), and the root prints one line to standard error at most once a minute until a step runs again (section 7.2) | No input is lost and no step starts without room for a restart |
| D36 | Fan-out inside a target system (`runtime.md` 6.1, 6.4) | An entry Front sends to every subsystem of one system (`call.request_<n>`, `endpoints.verdict`) is routed into the target system's foreign catalog, which lists it; no subsystem catalog of the target lists it. One route then reaches one kind, to which every subsystem's `call.unwrap_<n>` and `declare.rows` resolve their named slot, and each keeps only its own address. A subsystem of Front itself gets no route: its `ask` (a system module, which may name `mcp`'s external kinds) handles `mcp`'s `call.request_<front>` directly and checks the address, its view emits `mcp`'s `call.reply`, and its tool rows are in Front's table; it has no `call.unwrap_<n>` or `declare.rows` instance | One route per (`from`, `from_kind`, `to`) and no handler bind across subsystems: this is the only wiring that passes `route-malformed` and `slot-unresolved` |
| D37 | Waits for a driver's answer (rulings V1, V2; `runtime.md` 9.3 "answers to effects", 4.8 item 9) | Every module that waits for an answer a driver pushes (an `outcall.answered`, an `io.blob_stored`), directly or through `outcall.queue`, ends each wait still open when it handles `rt.started` as "outcome unknown" and each wait whose seconds left reach 0 (D18) as "no answer"; an answer after its wait ended, or a second one, changes nothing; an effect whose outcome is unknown is never repeated by the module on its own, the owning subsystem decides (ask again only where the outside operation is safe to repeat). Section 6.7 lists every wait of this file with its deadline in ticks and its tests | The runtime redelivers outlets, not the answers drivers push for them; only the module that waits can close the wait |
| D35 | Decisions for the owner (Q8, Q10) | The `<NAME>_HOSTS` lines (section 1.2) and the client differences of section 1.1 are listed for the owner in `decisions.md`; the design proceeds with them | Ruling P |

### 1.1 Differences MCP clients can see (J18)

| # | Difference | Why |
|---|---|---|
| 1 | A decoded body above 61,440 bytes is 413 (today 65,536) | One `http.received` event holds it (D10) |
| 2 | The three MCP header values (`MCP-Protocol-Version`, `Mcp-Method`, `Mcp-Name`) above 3,328 bytes together are 431 (today only the 8,192-byte raw head counts, which still applies). The query string counts for nothing: it is not stored and `route` never read it | Same reason, with the path stored for the endpoint table (D33); ruling J18 removes the query string |
| 3 | A `tools/call` whose id, as JSON text, is above 256 bytes is 400, `-32600`, id null | The pending call keeps the id text; other methods answer in their step and keep any id. Integer ids of any length are echoed verbatim, as today |
| 4 | A call without a reply after 100 s gets a tool result, `isError` true, text `The server did not finish this call in time. Whether it took effect is unknown; check before trying again.` Today a call has no such limit | J7; under the tunnel's 125 s |
| 5 | Up to four requests are in progress at once; a connection that arrives while an outgoing request is queued waits in the kernel backlog; a new caller's parallel first calls past the first wait up to two seconds (D12) | Timing only |

Not differences: the order of answers, framing statuses (400, 411, 413, 431, 501, 505), then 503 for an unreadable
clock, then 403 for a forged token, then 403 for the origin, then 404 for the path, then 405 for the method (D21); a
half-closed connection is still answered (an end of file after a whole request is not `PEER_GONE`); parallel first
calls of a new user are all served (D12); an overflowing text gets today's internal-failure answer (D26); a refused
step gets today's bare 500.

### 1.2 Changes an operator can see (consistency 29)

| Change | Detail |
|---|---|
| The event file | `<dir>/events.raw`, lock `<dir>/events.raw.lock`; the conformance idle check reads this file instead of `club.dlog` and allows `clock.tick` records and the hourly key fetch's records (today's `keysync` signals were not logged) (ruling G10) |
| The serving line | `serving http://127.0.0.1:P/mcp, events replayed N, torn bytes cut T`: same words, the path being the first accepted endpoint row's (`/mcp`); `N` now counts every stored record folded at open |
| `import` | Not in the new binary (decisions.md, open for the owner) |
| Credentials | Every secret sent to an outside host needs a `<NAME>_HOSTS=<host>[,<host>]` line; a secret without one is never sent (`HTTPS_NO_SECRET`, outcome `NOT_CONFIGURED`). Today's lines keep their meaning |
| Ticks | Each system that declares `clock.tick` stores one record per second |
| Free space | The club server takes new requests only while about 91 MiB (95,510,872 bytes: the push mark `P` once T514b merges, section 7.3, `port.md` D37) are free beyond the event file; below that it prints a low-disk-space line once a minute, holds new requests in the kernel backlog, and serves again when space returns |
| Poisoned file | After a failed write whose truncate also failed, the binary refuses to open the file until the operator command `unpoison` runs after a reboot or a verifying replay (`runtime.md` 12.1 "poison") |

## 2. Modules

Lines are code lines without tests, estimated from the contracts below and the size of the code each copies or
replaces (`inventory.md` section 9 for libraries). Every module stays under 2,000 lines and every file under 500;
"Files" is the planned split. Every declared function has at most four parameters.

### 2.1 Drivers (`lib/drv/`: I/O, state, no decisions)

| Path | What it does | Lines | Files | Depends on | Status |
|---|---|---|---|---|---|
| `lib/drv/loop` | Driver port types; bindings from (system, kind) to a driver; `drvloop_deliver`, the `evhost_deliver_fn` the root gives the host; the turn: each driver's `turn` with its wait and the time it spent away; `evhost_run` until idle; the periodic clock binding that pushes `clock.tick` | 550 | port, loop, run, ticks | evhost, ports, `lib/mod/clock/catalog` | merged (T546); merged (T546b) |
| `lib/drv/socket` | Drop every delivery marked "again"; accept on 127.0.0.1 (none while the HTTPS driver is busy or an input is held), read into 77,824-byte buffers, call the edge, push `http.received` or `http.refused` (hold on `FULL`), send `http.send` parts, close, push `http.closed`; learn each request's `seq` from the `http.received` outlet and answer 500 to an `rt.step_refused` whose head's `cause` is that `seq` | 750 | accept, read, push, send, close | loop, `lib/io/posix_listen`, `lib/edge/access`, `lib/mod/http/catalog` | merged (T549); running (T549b) |
| `lib/drv/https` | Queue `outcall.request` (8 slots); a request delivered "again" gets an unknown-outcome answer and is never sent; per turn the oldest: refuse when it waited 5 s of the monotonic clock since its `take`, fill the path, authorization and body templates with host-bound secrets each within its own limit, one exchange of at most the budget on the monotonic clock (`exchanged` 0 only when no request byte left the host), zero the work memory, search every byte it would store for a run shared with a secret held for the host or a form it sent (echo check; on a hit nothing of the answer is stored), capture secrets fail-closed with the plain fields returned, or keep the body inline or as a blob (always as a blob when the request asks), push `outcall.answered` (hold on `FULL`); fill and capture codes only on the operator line | 950 | queue, fill, exchange, echo, answer | loop, secrets, blobs, `lib/fmt/cred`, `lib/mod/outcall/catalog`; production transport `lib/io/httpsx` | merged (T550) |
| `lib/drv/blobs` | Remove staging files at start and ignore parts delivered "again"; store blobs from drivers and from `io.blob_part` runs under their SHA-256, staging names qualified by system; push `io.blob_stored`; give the host a read window | 500 | store, parts, window | loop, ports kfs, `lib/mod/io/catalog` | merged (T548); merged (T548b) |
| `lib/drv/secrets` | Load the credentials file through `lib/fmt/credfile`, bind each secret to its hosts, keep captured secrets in a second namespace; no events | 450 | load, hosts, taken | `lib/fmt/credfile` | merged (T547); merged (T547b) |
| `lib/drv/root` | What every application's binary shares: the command line (copied from `clubd_parse_args`), start checks, the open, the start run, the application's start check (`root_config.check`, 7.2 step 2), the endpoint check, the serving line, exit codes; the `ports_lock_t` adapter over a lock file (`flock`); the console driver for `io.line` (a line delivered "again" is dropped: it was printed or lost with the process) | 900 | args, start, lock, console, main loop | loop, socket, https, blobs, secrets, evhost, `lib/io/posix_*` | merged (T551) |

### 2.2 Edge libraries (`lib/edge/`: pure, called only by drivers)

| Path | What it does | Lines | Files | Depends on | Status |
|---|---|---|---|---|---|
| `lib/edge/access` | Frames with `httpsrv_parse`; decides frame, unsynced, forged and origin in today's order; matches path and method against the endpoint rows (`httproute_match`) only to decide whether the body is stored; checks the token (`lib/edge/tokencheck`); writes `http.received` or `http.refused` into the driver's work memory; zeroes the token | 650 | frame, decide, write | `lib/fmt/httpsrv`, `lib/fmt/httproute`, `lib/edge/tokencheck`, `lib/view/caller`, `lib/mod/http/catalog`, `lib/mod/signin/catalog`, `lib/mod/endpoints/catalog` | merged (T545); merged (T545b) |
| `lib/edge/tokencheck` | A copy of `systems/club/access/tokencheck`, prefix `edgetoken_`, reading keys from `signin.keys` records: `edgetoken_run(input, scratch, scratch_cap, out)` (4.5, U1), the issuer match and the key age inside the check (U2; U3 as AF1 revises it: the age the store carries), one accepted difference (U4) | 450 | check, claims, times | `lib/fmt/claims`, `lib/io/rs256`, `lib/fmt/keyset`, `lib/mod/signin/catalog` | merged (T544); merged (T544b) |

### 2.3 Format libraries (`lib/fmt/`: pure)

| Path | What it does | Lines | Files | Depends on | Status |
|---|---|---|---|---|---|
| `lib/fmt/httproute` | Copy of `systems/club/root/route`'s rules over a table instead of constants: origin, `httproute_match` (path and method against endpoint rows), the method codes, the bare answers and their bytes (`Allow` from a row's methods, `Connection: close`), the answer with a JSON body (`httproute_write_json`), the caps of D33 as named constants | 300 | origin, match, write | `lib/fmt/httpsrv` | merged (T535); merged (T535b) |
| `lib/fmt/mcpwrap` | The two passes through `mcp_handle` (D8): `mcpwrap_route`, `mcpwrap_answer`, the server view type | 450 | route, answer, request | `lib/fmt/mcp`, `lib/fmt/jdom`, `lib/fmt/jw` | merged (T539) |
| `lib/fmt/cred` | Credential templates (literal, secret, captured, group, HMAC-SHA256, base64, base64url, hex-decode, upper hex, truncate, JSON string, percent) with per-output limits and the spans of secret material, capture rules (secret fields: exact name, unescaped, once; plain fields: numbers and texts within bounds) | 1,300 (T538 wrote about 980 code lines; plain fields about 200, spans and limits about 100, the writer's `open` about the same as the read-back it replaces) | template, encode, fill, capture, plain, writer, check | `lib/fmt/hmac`, `lib/fmt/pct`, `lib/fmt/jpull`, `lib/fmt/jutf8` | merged (T538); merged (T538b); merged (T538d); merged (T538e); merged (T538g); merged (T538h) |
| `lib/fmt/credfile` | Copy of `app/src/credentials.c`'s parser with today's limits and texts, prefix `credfile_` | 300 | parse, texts | `lib/base/core` | merged (T536) |
| `lib/fmt/keyset` | Copy of `systems/club/access/keywire` (key records, the JWKS parse and build, `find`, `issuer_host`, `kid_ok`), prefix `keyset_`; used by the edge (`find`, `kid_ok`) and by `signin.fetch` (the request host and the document) | 550 | keys, parse, build | `lib/fmt/jpull`, `lib/fmt/claims` | merged (T537) |

### 2.4 View and argument libraries (`lib/view/`: stateless, for module authors)

| Path | What it does | Lines | Files | Status |
|---|---|---|---|---|
| `lib/view/rows` | The row builder a view writes with, the measure-then-fill helpers for `call.reply`, and the renderer `rows_render` (rows to text) | 600 | build, reply, render | merged (T541); merged (T541b); merged (T541c) |
| `lib/view/args` | The reader over a `call.asked` tail: parse, the unknown-key check with its six echo rules, presence, `required`/`optional`/default, booleans, integer literals, exact and ASCII-case words, the error-text builder and value echo; rules 6, 7 and 55 | 750 | open, keys, fields, text | merged (T540a) |
| `lib/view/argday` | Day, month and time formats and their windows (rules 1 to 4, 20, 21; date order and range length helpers) | 500 | day, month, clock | merged (T540b) |
| `lib/view/argnum` | Number texts and amounts (rules 8 to 12, 47, 48) | 700 | whole, euro, signed, rates | merged (T540c) |
| `lib/view/argtext` | Texts (rules 13 to 19, 45, 46) and identifiers given as text or number (rules 5, 36, 37, 39, 40), and `argtext_wallet_id_valid` (rule 39) for other modules (port H13) | 1,000 | printable, people, feedback, ids | merged (T540d) |
| `lib/view/argcode` | Codes (rules 22 to 32, 44), and the plain validity functions `argcode_iban_valid` (rule 22) and `argcode_eik_valid` (rule 27) that modules other than `ask` call (port H13) | 900 | iban, eik, codes, labels | merged (T540e) |
| `lib/view/argpick` | References, choices, maps and arrays (rules 33 to 35, 38, 41 to 43, 49 to 54, 56 to 62) | 900 | refs, words, maps, arrays | merged (T540f) |
| `lib/view/declare` | Row types (tools, families, actions, server), the table check, the check across the tables of an application (T542b), the wire writer and reader, the row hash | 500 | types, wire, hash, tables | merged (T542); merged (T542b) |
| `lib/view/caller` | `caller_admit` (today's `decide` and `admit_by_class` texts), the name of a new caller (`caller.c`: the email's local part, or `Invoice reader`), email equality and the reserved-email check, verdict words, the directory refusal texts | 420 | admit, email, words | merged (T543) |

### 2.5 Library catalogs (`lib/mod/<library>/catalog`)

Each is a catalog directory with its lock file and lock test. A library name equals no subsystem name of a system
that lists it: Front's subsystems are `mcp`, `access` and `notify` (ruling P), and every library here is listed by
`mcp` or by a tool subsystem of another system.

One form for every library `<L>`, the one T531 used for `http`:

| Item | Form |
|---|---|
| Directory | `lib/mod/<L>/catalog`, one catalog in it (`tools/evlock.py`) |
| Header | `<L>_catalog.h`: the enum constants (sizes, maxima, value codes, every array length), the structs, a `_Static_assert` on each size, `extern const ev_entry <L>_<word>_entry;` per entry and `extern const ev_catalog <L>_library;` |
| Source | `<L>_catalog.c`: `static const ev_field <L>_<word>_fields[]` with one designated-initializer row per leaf member in struct order (`.name` the member path, dotted when nested, `.offset = offsetof(<struct>, <path>)`, `.count` 1 or the array's enum constant, `.role`, and `.bounded = true, .low, .high` where section 3 gives a range); entries sharing a fixed part share one array; `const ev_entry <L>_<word>_entry` with `.border = EV_EXTERNAL`, `.use = EV_CONSUMED`, `.fixed_bytes = sizeof(<struct>)`, `.field_count = sizeof <array> / sizeof <array>[0]`, `.tail = EV_TAIL_TEXT` and `.tail_max_bytes` from the header for a tail; `static const ev_entry *const <L>_entries[]` in section 3's index order; `const ev_catalog <L>_library = {.name = "<L>", .scope = EV_SCOPE_LIBRARY, ...}` |
| Counts | every count `tools/evlock.py` reads (`.count`, an array length in a struct, `.tail_max_bytes`, `.low`, `.high`) is a literal or an enum constant of a header the source includes, since the tool evaluates nothing else; section 3 names them (`HTTP_SEND_RESERVED_BYTES` and so on) |
| Lock | `<L>.lock` next to the header, written by `evcat_lock_write` and checked by `tools/evlock.py check`; embedded for the lock test by `c_embed(name = "<L>_lock", src = "<L>.lock", symbol = "<L>_lock", max_bytes = 65536)` |
| Tests | `tests/<L>_lock_test.c` (the embedded lock equals `evcat_lock_write`'s text), `tests/<L>_rows_test.c` (`evcat_entry_check` of every entry, the rows against the structs), `tests/<L>_payload_test.c` (`evcat_layout` and `evcat_values` on a full, an empty and a one-off payload of each entry) |
| Kinds | none: a library catalog defines no kind numbers and no kind constants. A subsystem catalog that lists the library gives each entry a kind of its own scope; a generic module names a library entry through a slot of its descriptor (named, relocated per instance, or open and bound by the application, `runtime.md` 6.1), a driver gets its kind numbers from the root's bindings (section 4.12) |
| Order | entries are appended, never moved or removed (`entry-reordered`, `entry-removed`); a range only widens (`tools/evlock.py grows`) |

| Library | Entries, in index order | Lines | Status |
|---|---|---|---|
| `clock` | `clock.tick` (ruling G10's name, as `port.md` uses it) | 60 | merged (T530a) |
| `io` | `io.line`, `io.blob_part`, `io.blob_close`, `io.blob_stored` | 160 | merged (T530b); merged (T530c) |
| `http` | `http.received`, `http.refused`, `http.closed`, `http.send`; the nested `caller_check` | 220 | merged (T531); merged (T531b) |
| `call` | `call.request_1` to `call.request_16`, `call.asked`, `call.reply`; the nested `call_ticket`, `call_address` | 350 | merged (T532) |
| `declare` | `declare.row` | 80 | merged (T533a) |
| `endpoints` | `endpoints.verdict`; the table's state types (`endpoints_rows`, and `endpoints_menu`, `endpoints_texts` of 3.4; `endpoints_state`, T533d); `endpoints_route_table` | 120 + 150 | merged (T533b, endpoint part); merged (T533c) |
| `caller` | `caller.ask`, `caller.known`, `caller.gone`, `caller.refused`; the directory's state type | 200 | merged (T534a) |
| `mcpserve` | `mcpserve.pending`, `mcpserve.resumed`; the pending table's state type | 150 | merged (T534b); merged (T534f) |
| `signin` | `signin.issuer`, `signin.keys_wanted`, `signin.fetch_now`, `signin.fetch_status`, `signin.keys_fetched`; the state types `signin_store` (`signin.keys`: the issuer, the age counted by ticks (T534g, AF1) and a `keyset_store_t` of `lib/fmt/keyset`, whose records are `keyset_key_t`) and `signin_pace` | 240 | merged (T534c); merged (T534e); merged (T534g) |
| `outcall` | `outcall.want`, `outcall.go`, `outcall.result`, `outcall.done`, `outcall.request`, `outcall.answered` | 250 | merged (T534d) |

State types that modules of another library read (the endpoint table, the directory, the pending table, the key
store) live in the owning library's catalog header, because a generic module may include catalogs and nothing else
under `lib/mod/` (runtime.md 7.4).

### 2.6 Generic modules (`lib/mod/<library>`)

| Path | Module | What it does | Lines | Status |
|---|---|---|---|---|
| `lib/mod/http` | `http.route` | Reads `endpoints.table` (its `rows` part); answers in D21's order: framing statuses, then 503 for an unreadable clock, then 403 for a forged token, then 403 for the origin, then 404 for the path, then 405 for the method. On `http.refused`: a framing status as it is; else 503 when the step's time is unknown; else 403 for reasons 3 and 4; for reason `ENDPOINT` 404 or 405 from the rows. On `http.received`: 503 when the step's time is unknown; 404 or 405 when the rows no longer match; else nothing (`mcpserve.serve` takes it). Every answer through `httproute_write_bare` | 350 | merged (T552) |
| `lib/mod/mcpserve` | `mcpserve.serve` | On `http.received` whose endpoint row serves MCP: build `mcp_in_t` from the header parts and `headers` (3.1, 4.10), then route through `mcpwrap_route`; answer a non-call at once; for a call admit the caller (`lib/view/caller`, the directory), then emit the envelope to the tool's address, or park and ask, or answer the refusal; on `caller.known` resume the first call parked on that email and on each `clock.tick` the next whose email is known; on `caller.refused` answer every call parked on that email. Folds `mcpserve.calls` | 1,150 | merged (T553) |
| `lib/mod/mcpserve/reply` | `mcpserve.reply` | On `call.reply`: render the rows, answer through `mcpwrap_answer` with `mcp_in_t` built from `mcpserve.pending`'s parts and `headers`, emit `http.send` parts. On `clock.tick`: answer every call whose 100 seconds left that tick brings to 0 with the unknown-outcome text | 600 | merged (T554) |
| `lib/mod/caller` | `caller.directory` | Fold only: `caller.emails` from `caller.known` (replaces the entry of that person and of that email) and `caller.gone`, emptied by `rt.started` | 300 | merged (T555) |
| `lib/mod/endpoints` | `endpoints.table` | On `declare.row`: `endpoints_decide(state, input, decision)` (3.4: wire and hash, Front-only kinds against the state's own address, one server, caps, J1 names, names held once, the text and list caps), emit `endpoints.verdict`; one selector, `endpoints.table` (`endpoints_state`), with one fold of the same row that runs the same function on the same state and applies its change (strings packed, a replaced row's run removed, by `endpoints_apply`; 3.4 "As merged") | 1,100 | merged (T556) |
| `lib/mod/declare` | `declare.rows` | Holds the subsystem's table (constant selector `declare.table`) and one folded selector `declare.progress` (3.10): its own address from `initial`, the verdict seen for each row from `endpoints.verdict` records of that address (a fold-only slot, so the foreign verdict kind resolves, D36), and for each row sent in this start its 60 seconds left, from its own `declare.row` records of that address, counted down by ticks (cleared by `rt.started`); in the `rt.started` step and each `clock.tick` step emits `declare.row` for at most 8 rows not accepted and either not yet sent in this start or sent with no verdict seen when their count reached 0 (3.11) | 450 | running (T557) |
| `lib/mod/call` | `call.unwrap_1` to `call.unwrap_16` | On the system's envelope: drop it unless its address is the instance's own and its `starts` is the instance's; else emit `call.asked` with the ticket and the arguments. Sixteen descriptors over one set of thunks (`call_module` and `call_unwrap_2_module` to `call_unwrap_16_module`, `lib/mod/call/call.h`) | 450 | merged (T558) |
| `lib/mod/signin` | `signin.check` | Access log lines with today's limiter (`io.line`); `signin.keys_wanted` on `NO_KEYS` or `KID_UNKNOWN`; folds `signin.keys` (emptied on start; the configured issuer from `signin.issuer` into its own `issuer`; replaced by a fetch whose issuer equals it; its age set to 0 by that fetch and counted up by ticks, AF1) | 650 | merged (T559) |
| `lib/mod/signin/fetch` | `signin.fetch` | The key fetch (S2, section 4.13): today's `keysync` pacing and `keywire` request and parse, over `outcall.queue`; emits `signin.fetch_status` and `signin.keys_fetched` | 750 | merged (T566) |
| `lib/mod/outcall` | `outcall.queue` | Queue, one call in flight per service, budgets, start-by and deadline, `UNKNOWN` at start and `LOST` after the deadline, repeats of failures with nothing sent, back-off with `Retry-After` capped at 3,600 s; `outcall.go` only in steps started by `clock.tick` or `outcall.answered` (D18) | 800 | merged (T560); merged (T560b) |

As merged, the generic modules' choices are their READMEs'; the ones a reader of this file needs:

- A module package inside a generic library is a generic module (ruling AM1): `lib/mod/<L>/<M>` (other than
  `catalog`) is held to every rule of `lib/mod/<L>`, its glue named after its last directory (`src/<M>_glue.c`):
  `mcpserve.reply` is `lib/mod/mcpserve/reply` (`reply_glue.c`), `signin.fetch` is `lib/mod/signin/fetch`
  (`fetch_module`, `fetch_state`; its scratch keeps `signin_fetch_scratch`, T566). A package one level deeper has no
  scope; last directory names stay unique across an application.
- `http.route` (T552, ruling AK1): a refusal reason it does not know, with a known time, answers a bare 500 (only a
  forged stored record carries one); an endpoint refusal whose row now matches answers 404; a framing status the
  writer refuses answers 500; an unreadable table answers 404; the order of D21 equals today's. Compared with today's
  bytes over 8,904 cases per mode, only the two stated caps differ (1.1).
- `mcpserve.serve` (T553): 3.6 "As merged".
- `mcpserve.reply` (T554): a `call.reply` for a call marked refused is ignored and the next tick answers it with
  today's internal-failure answer; a stored empty version header gives a bare 500 (no such call reaches a tool today).
  It copies the documented layout of `mcpserve.calls`, since a module may not include another module's header, so a
  real run of `mcpserve.serve` and `mcpserve.reply` together is proven only by the application tests (T562b, T565).

### 2.7 Scratch types (ruling A5, L)

| Module | Scratch type | Bytes |
|---|---|---|
| `http.route` | `http_route_scratch {char answer[512];}` | 512 |
| `mcpserve.serve` | `mcpserve_scratch {_Alignas(16) unsigned char arena[1048576]; char text[32768]; char body[262144]; char args[65536]; char answer[262400]; mcpwrap_server server;}`: `body` is today's `APP_BODY_CAP`; `answer` is the body and a head of at most 256 bytes, written by `httproute_write_json`; `mcpwrap_server` is 25,600 bytes (T539's header) | 1,697,024 |
| `mcpserve.reply` | the same type as `mcpserve.serve` | 1,697,024 |
| `caller.directory` | none | 0 |
| `endpoints.table` | none (rows are read in place from the tail) | 0 |
| `declare.rows` | `declare_scratch {unsigned char wire[32768];}` | 32,768 |
| `call.unwrap_<n>` | none | 0 |
| `signin.fetch` | `signin_fetch_scratch {_Alignas(16) unsigned char parse[8192];}`: the `keyset_session_t` that `keyset_parse` fills (2,640) and the arena it takes (4,688: a trial store of 2,640 and `keyset`'s scratch of 2,048, `KEYSET_SCRATCH_BYTES`) | 8,192 |
| `signin.check` | `signin_scratch {char line[1024];}` | 1,024 |
| `outcall.queue` | none | 0 |
| an `ask` module (recommended) | `<subsystem>_ask_scratch {_Alignas(16) unsigned char arena[262144]; char text[4096];}` | 266,240 |
| a view | none (`rows_fill` writes into the reserved tail) | 0 |

`mcpwrap_server` is the `mcp_server_t` view of the endpoint table with its toolset and tool arrays (at most 160
tools, 24 families, 192 actions), 25,600 bytes. The sample's union is therefore about 1.7 MB.

### 2.8 Simulation, the sample and existing code

| Path | What | Lines | Status |
|---|---|---|---|
| `lib/sim/hostsim` | Test library: the real core and drivers with `simclock`, `simfs` (event file, blobs), an in-memory `plis_sys_t` driven by scripted MCP clients, a scripted HTTPS transport that counts exchanges per logical request, crash and restart at every write point, fixture applications in its `tests/` | 1,000 | waiting (T561) |
| `systems/demo_front/mcp/catalog` | Front's serving catalog: lists the ten libraries `clock`, `io`, `http`, `call`, `declare`, `endpoints`, `caller`, `mcpserve`, `signin`, `outcall`, in 7.1's order (ruling Y1); kinds 4096 to 4141 (3.9) | 120 | merged (T562a) |
| `systems/demo_front/system` | Front's declaration: the nine instances of D9 in `mcp`, Front's table (5.6: server, endpoint `/mcp`, family `counter`, actions `add` and `show`), binds (`mcpserve.serve`'s open slot 1 to `MCP_CALL_REQUEST_2`), inputs, outlets, budgets | 260 | waiting (T562b) |
| `systems/demo_tally/counts/counts_ask` | `counts.ask` and tally's tool rows `counts_ask_table` (5.6); with the growth of `systems/demo_tally/counts/catalog` by `counts.ask_add`, `counts.ask_show`, `counts.answered` and the library entries `clock.tick`, `call.asked`, `call.reply`, `declare.row`, `caller.ask`, `caller.known`, `caller.refused` (kinds 4100 to 4109), the only phase 2 edit of that catalog | 250 | waiting (T563a) |
| `systems/demo_tally/counts/counts_view` | `counts.view`: `counts.answered` to `call.reply` (5.6) | 200 | waiting (T563b) |
| `systems/demo_tally/counts/counts_members` | `counts.members`, the sample's caller directory: every well-formed email gets the next person number; answers `caller.ask`, re-sends `caller.known` for every member after every start (N7); and `counts.counter` grows a handler of `counts.ask_add` and of `counts.ask_show` and a fold of `counts.answered` (5.6) | 250 + 80 | waiting (T563c) |
| `systems/demo_tally/foreign` | Tally's foreign catalog (new): lists `call.request_2` and `endpoints.verdict` (D36) | 60 | merged (T563e) |
| `systems/demo_tally/system` | Grows `tally_served_system` beside the merged `tally_system`: the instances `counts.counter`, `roll`, `call.unwrap_2`, `declare.rows`, `counts.ask`, `counts.view`, `counts.members`; foreign `tally_foreign`; input `clock.tick`; `inbox_bytes` 4,096, `inbox_inputs` 2, `step_bytes` 524,288 (5.6, 7.3) | 80 | waiting (T563d) |
| `apps/demo/app` | Grows `demo_served_application` beside the merged `demo_application` (kiosk, tally served, Front: systems 1 to 3), the routes of 5.6 and 7.1, plan sizes, group 1 MiB, the table list and start check, the root bindings, the template `evhost_config`; its wiring test in strict mode (`evplan_build` is `EVPLAN_OK`) | 200 | waiting (T564) |
| `apps/demo/root` | The sample binary on `lib/drv/root` and the phase 2 exit tests (section 9) | 900 in 1 binary and 4 test files | waiting (T565) |

| Existing path | Phase 2 |
|---|---|
| `lib/fmt/mcp`, `lib/fmt/httpsrv`, `lib/fmt/jdom`, `lib/fmt/jw`, `lib/fmt/claims`, `lib/fmt/hmac`, `lib/fmt/pct`, `lib/fmt/jpull`, `lib/fmt/eutime` | used, unchanged, but `lib/fmt/hmac` and `lib/fmt/pct` gain the key wipes of T538c (merged), results unchanged |
| `lib/io/posix_listen` | used; gains `plis_wait_some` (4.2 "T549b", task T567), additive: `plis_wait` and every other call keep their contract, and only the new call passes the seam's `wait_readable` an empty list |
| `lib/io/posix_clock`, `posix_fs`, `httpsx`, `tls_stream`, `posix_net`, `cabundle`, `rs256` | used, unchanged |
| `systems/club/**` (`tokencheck`, `keywire`, `route`, `app`, `clubd`, every tool module) | unchanged until phase 6; read and copied only (D28) |
| `lib/sim/simfs`, `simclock`, `simrng`, `simhost` | used, unchanged |

## 3. Event kinds

Every entry follows the layout rules that are now code (`lib/rt/evcat/README.md` "Layout rules", `tools/evlock.py
lint`): fixed-width integer and `char` fields only, each at an offset that is a multiple of its size; padding is
explicit, as reserved fields (unsigned, always zero, never with a range); the fixed part is at most 256 bytes and a
multiple of 8 when the entry has a tail (every fixed part here is a multiple of 8); at most one tail; a text tail is
divided by `part` fields (`u8`, `u16` or `u32` scalars, filled in field order; no entry here has a records tail);
nested fixed structs are flattened with dotted names (`check.verdict`, `ticket.conn`, `address.system`); the 32-byte
head, the fixed part and the tail together are at most 65,536 bytes; no field holds the time of its record (S4).

A library catalog holds external entries only (`EVCAT_BORDER` refuses an internal one), so every entry here is
`EV_EXTERNAL`; whether a kind crosses a subsystem border is a matter of the wiring, given in the "Crosses" column
("yes" when a driver or another subsystem emits or consumes it, "no" when every emitter and consumer is in one
subsystem). Every entry is `EV_CONSUMED`: each has a handler, a fold or an outlet. A library catalog defines no kind
numbers: a subsystem catalog that lists the library gives each entry its kind, and modules name the kinds through
slots (section 2.5).

"Ranges" gives every field's range (`.bounded`, `.low`, `.high`); a field it does not name has none, and reserved
fields never have one. The value check refuses an out-of-range value at push and at emit; stored, routed and
imported records get the layout check only (decision 47). Each catalog below was written as a scratch catalog source
in the form of section 2.5 and passes `tools/evlock.py lint` and `check` (its lock written from the same source) and
the rules of `evcat_entry_check` with no finding; the code blocks are those sources' headers without their include
lines and `extern` declarations.

### 3.1 `http` (`lib/mod/http/catalog/http_catalog.h`)

```c
#ifndef LIB_MOD_HTTP_CATALOG_HTTP_CATALOG_H
#define LIB_MOD_HTTP_CATALOG_HTTP_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    HTTP_CALLER_CHECK_BYTES = 24,
    HTTP_RECEIVED_BYTES = 56,
    HTTP_REFUSED_BYTES = 48,
    HTTP_CLOSED_BYTES = 16,
    HTTP_SEND_BYTES = 24
};

enum {
    HTTP_PATH_MAX = 256,
    HTTP_KID_MAX = 128,
    HTTP_EMAIL_MAX = 254,
    HTTP_CLAIM_MAX = 254,
    HTTP_HEAD_PARTS_MAX = 3328,
    HTTP_BODY_MAX = 61440,
    HTTP_RECEIVED_TAIL_MAX = 65448,
    HTTP_REFUSED_TAIL_MAX = 384,
    HTTP_SEND_TAIL_MAX = 65480,
    HTTP_STATUS_MAX = 599
};

enum { HTTP_CLOSED_RESERVED_BYTES = 3, HTTP_SEND_RESERVED_BYTES = 3 };

enum {
    HTTP_VERDICT_MAX = 15,
    HTTP_VERDICT_CLASS_MAX = 4,
    HTTP_MODE_MAX = 2,
    HTTP_IDENTITY_MAX = 3,
    HTTP_TIMES_MAX = 3,
    HTTP_VERB_MAX = 8
};

enum { HTTP_HEADER_VERSION = 1, HTTP_HEADER_METHOD = 2, HTTP_HEADER_NAME = 4 };

enum {
    HTTP_REFUSED_FRAME = 1,
    HTTP_REFUSED_UNSYNCED = 2,
    HTTP_REFUSED_FORGED = 3,
    HTTP_REFUSED_ORIGIN = 4,
    HTTP_REFUSED_ENDPOINT = 5
};

enum {
    HTTP_CLOSED_SENT = 1,
    HTTP_CLOSED_SEND_FAILED = 2,
    HTTP_CLOSED_PEER_GONE = 3,
    HTTP_CLOSED_TIMEOUT = 4,
    HTTP_CLOSED_UNKNOWN = 5
};

typedef struct {
    uint8_t present;
    uint8_t checked;
    uint8_t verdict;
    uint8_t verdict_class;
    uint8_t mode;
    uint8_t identity;
    uint8_t times;
    uint8_t reserved;
    int64_t exp_utc;
    int64_t nbf_utc;
} caller_check;

typedef struct {
    uint64_t conn;
    caller_check check;
    uint16_t path_bytes;
    uint16_t kid_bytes;
    uint16_t email_bytes;
    uint16_t claim_bytes;
    uint16_t version_bytes;
    uint16_t method_bytes;
    uint16_t name_bytes;
    uint8_t verb;
    uint8_t headers;
    uint32_t body_bytes;
    uint32_t reserved_body;
} http_received;

typedef struct {
    uint64_t conn;
    caller_check check;
    uint16_t path_bytes;
    uint16_t status;
    uint8_t reason;
    uint8_t kid_bytes;
    uint8_t verb;
    uint8_t reserved;
    uint32_t head_bytes;
    uint32_t body_bytes;
} http_refused;

typedef struct {
    uint64_t conn;
    uint32_t sent;
    uint8_t reason;
    uint8_t reserved[HTTP_CLOSED_RESERVED_BYTES];
} http_closed;

typedef struct {
    uint64_t conn;
    uint32_t offset;
    uint32_t total;
    uint32_t bytes;
    uint8_t last;
    uint8_t reserved[HTTP_SEND_RESERVED_BYTES];
} http_send;

_Static_assert(sizeof(caller_check) == HTTP_CALLER_CHECK_BYTES, "caller_check is 24 bytes");
_Static_assert(offsetof(caller_check, present) == 0, "caller_check.present is at 0");
_Static_assert(offsetof(caller_check, checked) == 1, "caller_check.checked is at 1");
_Static_assert(offsetof(caller_check, verdict) == 2, "caller_check.verdict is at 2");
_Static_assert(offsetof(caller_check, verdict_class) == 3, "caller_check.verdict_class is at 3");
_Static_assert(offsetof(caller_check, mode) == 4, "caller_check.mode is at 4");
_Static_assert(offsetof(caller_check, identity) == 5, "caller_check.identity is at 5");
_Static_assert(offsetof(caller_check, times) == 6, "caller_check.times is at 6");
_Static_assert(offsetof(caller_check, reserved) == 7, "caller_check.reserved is at 7");
_Static_assert(offsetof(caller_check, exp_utc) == 8, "caller_check.exp_utc is at 8");
_Static_assert(offsetof(caller_check, nbf_utc) == 16, "caller_check.nbf_utc is at 16");

_Static_assert(sizeof(http_received) == HTTP_RECEIVED_BYTES, "http.received has a 56-byte fixed part");
_Static_assert(offsetof(http_received, conn) == 0, "http_received.conn is at 0");
_Static_assert(offsetof(http_received, check) == 8, "http_received.check is at 8");
_Static_assert(offsetof(http_received, path_bytes) == 32, "http_received.path_bytes is at 32");
_Static_assert(offsetof(http_received, kid_bytes) == 34, "http_received.kid_bytes is at 34");
_Static_assert(offsetof(http_received, email_bytes) == 36, "http_received.email_bytes is at 36");
_Static_assert(offsetof(http_received, claim_bytes) == 38, "http_received.claim_bytes is at 38");
_Static_assert(offsetof(http_received, version_bytes) == 40, "http_received.version_bytes is at 40");
_Static_assert(offsetof(http_received, method_bytes) == 42, "http_received.method_bytes is at 42");
_Static_assert(offsetof(http_received, name_bytes) == 44, "http_received.name_bytes is at 44");
_Static_assert(offsetof(http_received, verb) == 46, "http_received.verb is at 46");
_Static_assert(offsetof(http_received, headers) == 47, "http_received.headers is at 47");
_Static_assert(offsetof(http_received, body_bytes) == 48, "http_received.body_bytes is at 48");
_Static_assert(offsetof(http_received, reserved_body) == 52, "http_received.reserved_body is at 52");

_Static_assert(sizeof(http_refused) == HTTP_REFUSED_BYTES, "http.refused has a 48-byte fixed part");
_Static_assert(offsetof(http_refused, conn) == 0, "http_refused.conn is at 0");
_Static_assert(offsetof(http_refused, check) == 8, "http_refused.check is at 8");
_Static_assert(offsetof(http_refused, path_bytes) == 32, "http_refused.path_bytes is at 32");
_Static_assert(offsetof(http_refused, status) == 34, "http_refused.status is at 34");
_Static_assert(offsetof(http_refused, reason) == 36, "http_refused.reason is at 36");
_Static_assert(offsetof(http_refused, kid_bytes) == 37, "http_refused.kid_bytes is at 37");
_Static_assert(offsetof(http_refused, verb) == 38, "http_refused.verb is at 38");
_Static_assert(offsetof(http_refused, reserved) == 39, "http_refused.reserved is at 39");
_Static_assert(offsetof(http_refused, head_bytes) == 40, "http_refused.head_bytes is at 40");
_Static_assert(offsetof(http_refused, body_bytes) == 44, "http_refused.body_bytes is at 44");

_Static_assert(sizeof(http_closed) == HTTP_CLOSED_BYTES, "http.closed has a 16-byte fixed part");
_Static_assert(offsetof(http_closed, conn) == 0, "http_closed.conn is at 0");
_Static_assert(offsetof(http_closed, sent) == 8, "http_closed.sent is at 8");
_Static_assert(offsetof(http_closed, reason) == 12, "http_closed.reason is at 12");
_Static_assert(offsetof(http_closed, reserved) == 13, "http_closed.reserved is at 13");
_Static_assert(sizeof(((http_closed *)0)->reserved) == HTTP_CLOSED_RESERVED_BYTES, "http_closed.reserved is 3 bytes");
_Static_assert(sizeof(http_send) == HTTP_SEND_BYTES, "http_send is 24 bytes");
_Static_assert(offsetof(http_send, conn) == 0, "http_send.conn is at 0");
_Static_assert(offsetof(http_send, offset) == 8, "http_send.offset is at 8");
_Static_assert(offsetof(http_send, total) == 12, "http_send.total is at 12");
_Static_assert(offsetof(http_send, bytes) == 16, "http_send.bytes is at 16");
_Static_assert(offsetof(http_send, last) == 20, "http_send.last is at 20");
_Static_assert(offsetof(http_send, reserved) == 21, "http_send.reserved is at 21");
_Static_assert(sizeof(((http_send *)0)->reserved) == HTTP_SEND_RESERVED_BYTES, "http_send.reserved is 3 bytes");

extern const ev_entry http_received_entry;
extern const ev_entry http_refused_entry;
extern const ev_entry http_closed_entry;
extern const ev_entry http_send_entry;
extern const ev_catalog http_library;

#endif
```

| Index | Entry | Tail parts (most) | Crosses | From | To |
|---|---|---|---|---|---|
| 0 | `http.received` | `path` (256), `kid` (128), `email` (254, only on `OK`), `claim` (254, only in log mode when not `OK`), `version`, `method`, `name` (each at most 3,328, together at most 3,328), `body` (61,440); at most 65,448 | yes | socket driver (input of Front) | `http.route`, `mcpserve.serve`, `signin.check`; also an outlet of Front for the socket driver |
| 1 | `http.refused` | `path` (256, reason `ENDPOINT` only), `kid` (128); 384 | yes | socket driver (input) | `http.route`, `signin.check` |
| 2 | `http.closed` | none | yes | socket driver (input) | `mcpserve.serve` folds it (drops the pending call) |
| 3 | `http.send` | one part `bytes`: the response bytes `[offset, offset + bytes)`; 65,480 | yes | `http.route`, `mcpserve.serve`, `mcpserve.reply` | socket driver (outlet) |

The order is the lock's: T531 wrote entries 0 to 2 in this order and `http.send` is appended as entry 3, so the
three hashes already written stay (an entry is never moved, `entry-reordered`). `http.send`'s fixed part gives its
tail its part: `bytes` (`u32`, 0 to 65,480), the length of this piece; `offset` is where the piece starts in the
response and `total` the response's length when known (0 when not); `last` is 1 on the final piece. A response
longer than 65,480 bytes is several `http.send` records of one `conn`, each with its own `bytes`.

| Entry | Ranges |
|---|---|
| `http.received` | `check.present` 0..1, `check.checked` 0..1, `check.verdict` 0..15, `check.verdict_class` 0..4, `check.mode` 0..2, `check.identity` 0..3, `check.times` 0..3, `path_bytes` 0..256, `kid_bytes` 0..128, `email_bytes` 0..254, `claim_bytes` 0..254, `version_bytes`, `method_bytes`, `name_bytes` 0..3,328 each, `verb` 1..8, `headers` 0..7, `body_bytes` 0..61,440; none: `conn`, `check.exp_utc`, `check.nbf_utc` |
| `http.refused` | the seven `check.*` ranges above, `path_bytes` 0..256, `status` 0..599, `reason` 1..5, `kid_bytes` 0..128, `verb` 0..8; none: `conn`, `check.exp_utc`, `check.nbf_utc`, `head_bytes`, `body_bytes` |
| `http.closed` | `reason` 1..5; none: `conn`, `sent` |
| `http.send` | `bytes` 0..65,480, `last` 0..1; none: `conn`, `offset`, `total` |

`caller_check`: `present` 1 when the token header was there; `checked` 0 when no check ran (no token, or no time), 1
when `edgetoken_run` ran; `verdict` and `verdict_class` are `edgetoken_verdict_t` (0 `OK` to 15 `E_EMAIL`) and
`edgetoken_class_t` (0 `PASS` to 4 `NO_EMAIL`) of `lib/edge/tokencheck`, today's values, meaningful only when `checked` is 1; `mode` 0 none, 1 enforce, 2
log; `identity` 0 none, 1 email, 2 service reader, 3 other service, set only on `OK`; `times` is
`edgetoken_result_t.times`, the claims the token carried: bit 1 (`EDGETOKEN_HAS_EXP`) `exp` was present and is in
`exp_utc`, bit 2 (`EDGETOKEN_HAS_NBF`) `nbf` was present and is in `nbf_utc`; a time whose bit is 0 is 0 and is not
read (the access log prints no `exp_in` then). `http.refused.reason`: 1 frame (`status` is the framing status), 2
unsynced (503), 3 forged (403), 4 origin (403), 5 `ENDPOINT` (no row matched path and method; `status` 0,
`http.route` decides 404 or 405). `verb` is the request method as a code (`HTTPROUTE_POST` 1, `GET` 2, `HEAD` 3,
`PUT` 4, `DELETE` 5, `OPTIONS` 6, `PATCH` 7, other 8; on `http.refused` 0 for reason 1, the framing refusals, and the
code for every other reason; the edge takes it from the frame, 4.5); `path` is the request target up to `?`, its
first 256 bytes (no row path is longer than 64, so a cut path matches none). `http.closed.reason`: 1 `SENT` (after
the last part), 2 `SEND_FAILED`, 3 `PEER_GONE` (reset before the answer), 4 `TIMEOUT` (110 s of socket time with no
`last`), 5 `UNKNOWN` (kept in the range and never written after T549b: T549 wrote it for a `last` part of a `conn` of this
start with no slot, which is always a second notice for that request, 4.2); `sent` is the bytes
written to the socket.

**Presence of the MCP headers (ruling Z1, task T531b).** A header line that is present with an empty value is not
an absent header: today's server gives a present header a value view with a pointer even when it is empty
(`lib/fmt/httpsrv/src/lex.c:122`) and decides presence by that pointer (`lib/fmt/mcp/src/era.c:13`), so an empty
`MCP-Protocol-Version` is modern and refused as a version not served (`era.c:19`, `:61` to `:65`) where an absent one
is legacy and served, and an empty `Mcp-Method` or `Mcp-Name` is present (`era.c:26` to `:29`) and then differs from
the body where an absent one is missing. The lengths alone cannot tell the two apart, so `http_received`'s spare byte
`reserved` at offset 47 becomes `headers`: one bit per MCP header present in the request. The record stays 56 bytes
and every other offset stays. As merged (T531b), `http_catalog.h` names the bits `HTTP_HEADER_VERSION`, `HTTP_HEADER_METHOD` and
`HTTP_HEADER_NAME`, and the byte at 47 is `headers` (the block of this section). Rule: bit 1
(`HTTP_HEADER_VERSION`) is set exactly when an `MCP-Protocol-Version` line was present, bit 2 (`HTTP_HEADER_METHOD`)
an `Mcp-Method` line, bit 4 (`HTTP_HEADER_NAME`) an `Mcp-Name` line, whatever the value's length; a clear bit means
the line was absent and its part is 0 bytes. Range `headers` 0..7, so the value check refuses any other bit at push.
A part longer than 0 bytes with its bit clear relates two fields, which a range cannot say, so the reader refuses
it: `mcpserve.serve` treats such a record (and `headers` above 7 in a stored one) as damaged, answers the bare 500
`route.c` gives when `mcp_handle` fails, counts it (D31) and emits nothing else. The edge never writes one.

`http.refused` needs no presence: it stores no header value (D10, J9), only `head_bytes`. The one other record
that carries the header lengths is `mcpserve.pending` (3.6), which `mcpserve.reply` reads to build the answer
pass's request; it gets the same byte (T534f, 3.6). No other record carries a header.

The sizes add up: with both `email` and `claim` full the tail would be 256 + 128 + 254 + 254 + 3,328 + 61,440 =
65,660, above the 65,448 the entry allows; the edge never writes both (one is for `OK`, the other for not `OK`), so
the largest tail it writes is 256 + 128 + 254 + 3,328 + 61,440 = 65,406. The layout check sums the parts against
the payload's length, never against a range, so a part range above its share is harmless.

### 3.2 `clock` and `io` (`lib/mod/clock/catalog/clock_catalog.h`, `lib/mod/io/catalog/io_catalog.h`)

```c
#ifndef LIB_MOD_CLOCK_CATALOG_CLOCK_CATALOG_H
#define LIB_MOD_CLOCK_CATALOG_CLOCK_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { CLOCK_TICK_BYTES = 8 };

typedef struct {
    uint32_t missed;
    uint32_t reserved;
} clock_tick;

_Static_assert(sizeof(clock_tick) == CLOCK_TICK_BYTES, "clock_tick is 8 bytes");

extern const ev_entry clock_tick_entry;
extern const ev_catalog clock_library;

#endif
```

```c
#ifndef LIB_MOD_IO_CATALOG_IO_CATALOG_H
#define LIB_MOD_IO_CATALOG_IO_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { IO_LINE_BYTES = 16, IO_BLOB_PART_BYTES = 24, IO_BLOB_CLOSE_BYTES = 32, IO_BLOB_STORED_BYTES = 56 };

enum { IO_LINE_MAX = 1024, IO_BLOB_PART_MAX = 65480, IO_HASH_BYTES = 32, IO_SYSTEM_MAX = 16 };

enum { IO_LINE_RESERVED_BYTES = 5, IO_STORED_RESERVED_BYTES = 4 };

enum { IO_STORED_OK = 0, IO_STORED_DISK, IO_STORED_LIMIT, IO_STORED_REFUSED, IO_STORED_EXPIRED };

enum { IO_STREAM_OUT = 1, IO_STREAM_ERROR = 2, IO_SOURCE_DRIVER = 1, IO_SOURCE_PARTS = 2 };

typedef struct {
    uint64_t starts;
    uint16_t bytes;
    uint8_t stream;
    uint8_t reserved[IO_LINE_RESERVED_BYTES];
} io_line;

typedef struct {
    uint64_t starts;
    uint64_t stream;
    uint32_t index;
    uint32_t bytes;
} io_blob_part;

typedef struct {
    uint64_t starts;
    uint64_t stream;
    uint32_t parts;
    uint32_t reserved;
    uint64_t bytes;
} io_blob_close;

typedef struct {
    uint64_t stream;
    uint64_t bytes;
    uint16_t system;
    uint8_t source;
    uint8_t outcome;
    uint8_t reserved[IO_STORED_RESERVED_BYTES];
    uint8_t hash[IO_HASH_BYTES];
} io_blob_stored;

_Static_assert(sizeof(io_line) == IO_LINE_BYTES, "io_line is 16 bytes");
_Static_assert(offsetof(io_line, starts) == 0, "io_line.starts is at 0");
_Static_assert(offsetof(io_line, bytes) == 8, "io_line.bytes is at 8");
_Static_assert(offsetof(io_line, stream) == 10, "io_line.stream is at 10");
_Static_assert(offsetof(io_line, reserved) == 11, "io_line.reserved is at 11");

_Static_assert(sizeof(io_blob_part) == IO_BLOB_PART_BYTES, "io_blob_part is 24 bytes");
_Static_assert(offsetof(io_blob_part, starts) == 0, "io_blob_part.starts is at 0");
_Static_assert(offsetof(io_blob_part, stream) == 8, "io_blob_part.stream is at 8");
_Static_assert(offsetof(io_blob_part, index) == 16, "io_blob_part.index is at 16");
_Static_assert(offsetof(io_blob_part, bytes) == 20, "io_blob_part.bytes is at 20");

_Static_assert(sizeof(io_blob_close) == IO_BLOB_CLOSE_BYTES, "io_blob_close is 32 bytes");
_Static_assert(offsetof(io_blob_close, starts) == 0, "io_blob_close.starts is at 0");
_Static_assert(offsetof(io_blob_close, stream) == 8, "io_blob_close.stream is at 8");
_Static_assert(offsetof(io_blob_close, parts) == 16, "io_blob_close.parts is at 16");
_Static_assert(offsetof(io_blob_close, reserved) == 20, "io_blob_close.reserved is at 20");
_Static_assert(offsetof(io_blob_close, bytes) == 24, "io_blob_close.bytes is at 24");

_Static_assert(sizeof(io_blob_stored) == IO_BLOB_STORED_BYTES, "io_blob_stored is 56 bytes");
_Static_assert(offsetof(io_blob_stored, stream) == 0, "io_blob_stored.stream is at 0");
_Static_assert(offsetof(io_blob_stored, bytes) == 8, "io_blob_stored.bytes is at 8");
_Static_assert(offsetof(io_blob_stored, system) == 16, "io_blob_stored.system is at 16");
_Static_assert(offsetof(io_blob_stored, source) == 18, "io_blob_stored.source is at 18");
_Static_assert(offsetof(io_blob_stored, outcome) == 19, "io_blob_stored.outcome is at 19");
_Static_assert(offsetof(io_blob_stored, reserved) == 20, "io_blob_stored.reserved is at 20");
_Static_assert(offsetof(io_blob_stored, hash) == 24, "io_blob_stored.hash is at 24");

extern const ev_entry io_line_entry;
extern const ev_entry io_blob_part_entry;
extern const ev_entry io_blob_close_entry;
extern const ev_entry io_blob_stored_entry;
extern const ev_catalog io_library;

#endif
```

| Index | Entry | Tail | Crosses | From | To |
|---|---|---|---|---|---|
| 0 | `clock.tick` | none | yes | clock part of `lib/drv/loop` (input of each system that declares it) | `mcpserve.reply`, `outcall.queue`, `signin.check` (limiter window), `signin.fetch`, `declare.rows`, port.md's watchers |
| 0 | `io.line` | one part `bytes`: the line without newline; 1,024 | yes | `signin.check`, any module that reports | console part of `lib/drv/root` (outlet) |
| 1 | `io.blob_part` | one part `bytes`; 65,480 | yes | a module | blob driver (outlet) |
| 2 | `io.blob_close` | none | yes | the same module | blob driver (outlet) |
| 3 | `io.blob_stored` | none | yes | blob driver (input) | the module that wrote the stream, which owns the wait for it (V2, below), and any fold that tracks blobs |

| Entry | Ranges |
|---|---|
| `clock.tick` | none: `missed` |
| `io.line` | `bytes` 0..1,024, `stream` 1..2 (1 out, 2 error); none: `starts` |
| `io.blob_part` | `bytes` 1..65,480; none: `starts`, `stream`, `index` |
| `io.blob_close` | none: `starts`, `stream`, `parts`, `bytes` |
| `io.blob_stored` | `system` 1..16, `source` 1..2 (1 driver, 2 parts), `outcome` 0..4 (T530c); none: `stream`, `bytes`, `hash` |

`missed` is the number of seconds the tick stands for beyond its own: a turn that finds `k` seconds due pushes one
tick with `missed` `k - 1`, and a held tick gathers the seconds that pass while it waits (D18, D22, 4.1 T546b item
4); it stops at `UINT32_MAX`. After a stall of an hour a system gets one tick with `missed` 3,599. Every deadline
counts seconds down by `1 + missed` at each tick, never ticks and never a time (D18, ruling AE2). The tick's time is its head's `time_us` (S4).
A tick pushed with the wall clock unsynced has a step time `INT64_MIN`: every module still counts its seconds
down (D18, AE2) and writes no stamp from it (G10).

A blob stream's wait (ruling V2, D37): the module that writes a stream with `io.blob_part` and `io.blob_close`
owns the wait for its `io.blob_stored`. That answer is the blob driver's and can be lost like any driver answer, so
the owner ends the wait as "not stored" when it handles `rt.started` and when 60 seconds left, set in the fold of its
own `io.blob_close` and counted down by ticks (D18), reach 0 (a local write of at most a few MiB takes well under a second; 60 s leaves room for a held
push, D22); an `io.blob_stored` for a stream whose wait ended changes nothing for the owner (a fold that tracks
blobs still folds it). A blob is named by its content hash and an existing blob is never rewritten (4.4), so storing
again is safe: the owner may write the stream again under a new `stream` number, and it never treats a blob as
stored without the answer. Its task carries the three tests of 6.7. No module of this file writes a stream; the
port's modules do (11.9).

**A failed store is answered (T530c, merged; decided in the thirteenth pass, 4.4 "T548b" item 4).** `io_blob_stored`'s
`reserved` (5 bytes at 19) became `uint8_t outcome` at 19 and `uint8_t reserved[4]` at 20; size 56 and every other
offset stayed (the block above is the merged header).

`outcome` 0 (`IO_STORED_OK`) is today's answer: the blob is durable under `hash`. Any other value answers a store
the driver knows failed, at once: 1 `DISK` (a write, sync, rename or free-space refusal), 2 `LIMIT` (the size, the
parts or the open streams past their limit), 3 `REFUSED` (a part or close that fails a field check), 4 `EXPIRED`
(no part or close for 120 s); then `bytes` is the bytes received, `hash` is 32 zero bytes and the record is no
blob's name. The owner ends its wait as "not stored" at once, as at its deadline; the deadline and the
`rt.started` rule stay, since an answer can still be lost (V1) and a part delivered "again" gets none.

### 3.3 `call` (`lib/mod/call/catalog/call_catalog.h`)

```c
#ifndef LIB_MOD_CALL_CATALOG_CALL_CATALOG_H
#define LIB_MOD_CALL_CATALOG_CALL_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { CALL_ADDRESS_BYTES = 4, CALL_TICKET_BYTES = 16, CALL_REQUEST_BYTES = 32, CALL_REPLY_BYTES = 16 };

enum {
    CALL_ARGS_MAX = 65472,
    CALL_REPLY_MAX = 65488,
    CALL_SYSTEM_MAX = 16,
    CALL_SLOT_MAX = 5,
    CALL_TOOL_MAX = 159
};

enum { CALL_CALLER_PERSON = 1, CALL_CALLER_READER = 2, CALL_CALLER_LOGGED = 3 };

typedef struct {
    uint16_t system;
    uint16_t slot;
} call_address;

typedef struct {
    uint64_t conn;
    uint32_t person;
    uint16_t tool;
    uint8_t caller;
    uint8_t reserved;
} call_ticket;

typedef struct {
    call_ticket ticket;
    uint64_t starts;
    call_address address;
    uint32_t args_bytes;
} call_request;

typedef struct {
    uint64_t conn;
    uint8_t is_error;
    uint8_t overflow;
    uint16_t rows;
    uint32_t bytes;
} call_reply;

_Static_assert(sizeof(call_address) == CALL_ADDRESS_BYTES, "call_address is 4 bytes");
_Static_assert(offsetof(call_address, system) == 0, "call_address.system is at 0");
_Static_assert(offsetof(call_address, slot) == 2, "call_address.slot is at 2");

_Static_assert(sizeof(call_ticket) == CALL_TICKET_BYTES, "call_ticket is 16 bytes");
_Static_assert(offsetof(call_ticket, conn) == 0, "call_ticket.conn is at 0");
_Static_assert(offsetof(call_ticket, person) == 8, "call_ticket.person is at 8");
_Static_assert(offsetof(call_ticket, tool) == 12, "call_ticket.tool is at 12");
_Static_assert(offsetof(call_ticket, caller) == 14, "call_ticket.caller is at 14");
_Static_assert(offsetof(call_ticket, reserved) == 15, "call_ticket.reserved is at 15");

_Static_assert(sizeof(call_request) == CALL_REQUEST_BYTES, "call_request is 32 bytes");
_Static_assert(offsetof(call_request, ticket) == 0, "call_request.ticket is at 0");
_Static_assert(offsetof(call_request, ticket.conn) == 0, "call_request.ticket.conn is at 0");
_Static_assert(offsetof(call_request, ticket.person) == 8, "call_request.ticket.person is at 8");
_Static_assert(offsetof(call_request, ticket.tool) == 12, "call_request.ticket.tool is at 12");
_Static_assert(offsetof(call_request, ticket.caller) == 14, "call_request.ticket.caller is at 14");
_Static_assert(offsetof(call_request, ticket.reserved) == 15, "call_request.ticket.reserved is at 15");
_Static_assert(offsetof(call_request, starts) == 16, "call_request.starts is at 16");
_Static_assert(offsetof(call_request, address) == 24, "call_request.address is at 24");
_Static_assert(offsetof(call_request, address.system) == 24, "call_request.address.system is at 24");
_Static_assert(offsetof(call_request, address.slot) == 26, "call_request.address.slot is at 26");
_Static_assert(offsetof(call_request, args_bytes) == 28, "call_request.args_bytes is at 28");

_Static_assert(sizeof(call_reply) == CALL_REPLY_BYTES, "call_reply is 16 bytes");
_Static_assert(offsetof(call_reply, conn) == 0, "call_reply.conn is at 0");
_Static_assert(offsetof(call_reply, is_error) == 8, "call_reply.is_error is at 8");
_Static_assert(offsetof(call_reply, overflow) == 9, "call_reply.overflow is at 9");
_Static_assert(offsetof(call_reply, rows) == 10, "call_reply.rows is at 10");
_Static_assert(offsetof(call_reply, bytes) == 12, "call_reply.bytes is at 12");

extern const ev_entry call_request_1_entry;
extern const ev_entry call_request_2_entry;
extern const ev_entry call_request_3_entry;
extern const ev_entry call_request_4_entry;
extern const ev_entry call_request_5_entry;
extern const ev_entry call_request_6_entry;
extern const ev_entry call_request_7_entry;
extern const ev_entry call_request_8_entry;
extern const ev_entry call_request_9_entry;
extern const ev_entry call_request_10_entry;
extern const ev_entry call_request_11_entry;
extern const ev_entry call_request_12_entry;
extern const ev_entry call_request_13_entry;
extern const ev_entry call_request_14_entry;
extern const ev_entry call_request_15_entry;
extern const ev_entry call_request_16_entry;
extern const ev_entry call_asked_entry;
extern const ev_entry call_reply_entry;
extern const ev_catalog call_library;

#endif
```

| Index | Entry | Tail | Crosses | From | To |
|---|---|---|---|---|---|
| 0 to 15 | `call.request_<n>`, n = 1..16 (index `n - 1`) | one part `args_bytes`: the arguments object (`json_write` of `strip_action`'s object); 65,472 | yes | `mcpserve.serve` (open slot `n - 1`) | system `n` by one route; `call.unwrap_<n>` of each subsystem there |
| 16 | `call.asked` | fixed part `call_request`, as the envelope; one part `args_bytes`, the arguments; 65,472 | no | `call.unwrap_<n>`, one entry per subsystem that answers tools (ruling N6) | the subsystem's `ask` modules |
| 17 | `call.reply` | one part `bytes`: rows (section 4.6); 65,488 | yes | a view | Front's `call.reply` kind, many to one; `mcpserve.reply` |

| Entry | Ranges |
|---|---|
| `call.request_<n>`, `call.asked` | `ticket.tool` 0..159, `ticket.caller` 1..3, `address.system` 1..16, `address.slot` 1..5, `args_bytes` 0..65,472; none: `ticket.conn`, `ticket.person`, `starts` |
| `call.reply` | `is_error` 0..1, `overflow` 0..1, `bytes` 0..65,488; none: `conn`, `rows` |

The seventeen entries with the fixed part `call_request` share one field array. `call_ticket.caller`: 1 a person
(the directory's person in `person`), 2 the service reader (`person` is the service person, 0 when the server row
has no directory), 3 a caller admitted in log mode (as 1). `tool` is the tool's index in its subsystem's table (at
most 160 tools, D7). `address` is D4's (`system` the system number, `slot` the subsystem's slot 1 to 5). The ticket
is copied unchanged into the typed request and the closing `answered`. `call.asked` is the envelope re-emitted byte
for byte (port H2). No entry holds the admission time: it is the `time_us` of every event of the call's chain (D32).
`call.unwrap_<n>` checks `args_bytes` against the tail it was given before it copies (D31).

### 3.4 `declare` and `endpoints`

`lib/mod/declare/catalog/declare_catalog.h` (includes the `call` catalog header for `call_address`):

```c
#ifndef LIB_MOD_DECLARE_CATALOG_DECLARE_CATALOG_H
#define LIB_MOD_DECLARE_CATALOG_DECLARE_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum { DECLARE_ROW_BYTES = 48, DECLARE_WIRE_MAX = 32768, DECLARE_HASH_BYTES = 32, DECLARE_ROW_MAX = 191 };

enum { DECLARE_TOOL = 1, DECLARE_FAMILY = 2, DECLARE_ACTION = 3, DECLARE_SERVER = 4, DECLARE_ENDPOINT = 5 };

typedef struct {
    call_address address;
    uint8_t row_kind;
    uint8_t reserved;
    uint16_t row;
    uint32_t wire_bytes;
    uint32_t reserved_wire;
    uint8_t hash[DECLARE_HASH_BYTES];
} declare_row;

_Static_assert(sizeof(declare_row) == DECLARE_ROW_BYTES, "declare_row is 48 bytes");
_Static_assert(offsetof(declare_row, address) == 0, "declare_row.address is at 0");
_Static_assert(offsetof(declare_row, address.system) == 0, "declare_row.address.system is at 0");
_Static_assert(offsetof(declare_row, address.slot) == 2, "declare_row.address.slot is at 2");
_Static_assert(offsetof(declare_row, row_kind) == 4, "declare_row.row_kind is at 4");
_Static_assert(offsetof(declare_row, reserved) == 5, "declare_row.reserved is at 5");
_Static_assert(offsetof(declare_row, row) == 6, "declare_row.row is at 6");
_Static_assert(offsetof(declare_row, wire_bytes) == 8, "declare_row.wire_bytes is at 8");
_Static_assert(offsetof(declare_row, reserved_wire) == 12, "declare_row.reserved_wire is at 12");
_Static_assert(offsetof(declare_row, hash) == 16, "declare_row.hash is at 16");

extern const ev_entry declare_row_entry;
extern const ev_catalog declare_library;

#endif
```

`lib/mod/endpoints/catalog/endpoints_catalog.h` (includes the `call` and `declare` catalog headers and
`lib/fmt/httproute/httproute.h`; the endpoint part merged with T533b, the menu part below with T533c):

```c
#ifndef LIB_MOD_ENDPOINTS_CATALOG_ENDPOINTS_CATALOG_H
#define LIB_MOD_ENDPOINTS_CATALOG_ENDPOINTS_CATALOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/httproute/httproute.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum { ENDPOINTS_VERDICT_BYTES = 48, ENDPOINTS_HASH_BYTES = 32 };

enum {
    ENDPOINTS_ACCEPTED = 1, ENDPOINTS_NOT_FRONT = 2, ENDPOINTS_SECOND_SERVER = 3, ENDPOINTS_NAME_TAKEN = 4,
    ENDPOINTS_FULL = 5, ENDPOINTS_MALFORMED = 6
};

enum { ENDPOINTS_ENDPOINT_BYTES = 72, ENDPOINTS_ROWS_MAX = 8, ENDPOINTS_PATH_MAX = 64, ENDPOINTS_ENDPOINT_RESERVED_BYTES = 4 };

enum { ENDPOINTS_ROWS_BYTES = 584, ENDPOINTS_ROWS_HEAD_BYTES = 8, ENDPOINTS_ROWS_RESERVED_BYTES = 7 };

enum { ENDPOINTS_SERVE_MCP = 1, ENDPOINTS_VERB_CODE_MAX = 7 };

typedef struct {
    call_address address;
    uint8_t row_kind;
    uint8_t verdict;
    uint16_t row;
    uint32_t generation;
    uint32_t reserved;
    uint8_t hash[ENDPOINTS_HASH_BYTES];
} endpoints_verdict;

typedef struct {
    char path[ENDPOINTS_PATH_MAX];
    uint8_t path_bytes;
    uint8_t verbs;
    uint8_t serve;
    uint8_t accepted;
    uint32_t reserved;
} endpoints_endpoint;

typedef struct {
    uint8_t endpoint_count;
    uint8_t reserved[ENDPOINTS_ROWS_RESERVED_BYTES];
    endpoints_endpoint endpoints[ENDPOINTS_ROWS_MAX];
} endpoints_rows;

_Static_assert(sizeof(endpoints_verdict) == ENDPOINTS_VERDICT_BYTES, "endpoints_verdict is 48 bytes");
_Static_assert(offsetof(endpoints_verdict, address) == 0, "endpoints_verdict.address is at 0");
_Static_assert(offsetof(endpoints_verdict, address.system) == 0, "endpoints_verdict.address.system is at 0");
_Static_assert(offsetof(endpoints_verdict, address.slot) == 2, "endpoints_verdict.address.slot is at 2");
_Static_assert(offsetof(endpoints_verdict, row_kind) == 4, "endpoints_verdict.row_kind is at 4");
_Static_assert(offsetof(endpoints_verdict, verdict) == 5, "endpoints_verdict.verdict is at 5");
_Static_assert(offsetof(endpoints_verdict, row) == 6, "endpoints_verdict.row is at 6");
_Static_assert(offsetof(endpoints_verdict, generation) == 8, "endpoints_verdict.generation is at 8");
_Static_assert(offsetof(endpoints_verdict, reserved) == 12, "endpoints_verdict.reserved is at 12");
_Static_assert(offsetof(endpoints_verdict, hash) == 16, "endpoints_verdict.hash is at 16");

_Static_assert(sizeof(endpoints_endpoint) == ENDPOINTS_ENDPOINT_BYTES, "endpoints_endpoint is 72 bytes");
_Static_assert(offsetof(endpoints_endpoint, path) == 0, "endpoints_endpoint.path is at 0");
_Static_assert(offsetof(endpoints_endpoint, path_bytes) == 64, "endpoints_endpoint.path_bytes is at 64");
_Static_assert(offsetof(endpoints_endpoint, verbs) == 65, "endpoints_endpoint.verbs is at 65");
_Static_assert(offsetof(endpoints_endpoint, serve) == 66, "endpoints_endpoint.serve is at 66");
_Static_assert(offsetof(endpoints_endpoint, accepted) == 67, "endpoints_endpoint.accepted is at 67");
_Static_assert(offsetof(endpoints_endpoint, reserved) == 68, "endpoints_endpoint.reserved is at 68");

_Static_assert(sizeof(endpoints_rows) == ENDPOINTS_ROWS_BYTES, "endpoints_rows is 584 bytes");
_Static_assert(offsetof(endpoints_rows, endpoint_count) == 0, "endpoints_rows.endpoint_count is at 0");
_Static_assert(offsetof(endpoints_rows, reserved) == 1, "endpoints_rows.reserved is at 1");
_Static_assert(offsetof(endpoints_rows, endpoints) == ENDPOINTS_ROWS_HEAD_BYTES, "endpoints_rows.endpoints is at 8");

enum {
    ENDPOINTS_TOOLS_MAX = 160, ENDPOINTS_FAMILIES_MAX = 24, ENDPOINTS_ACTIONS_MAX = 192,
    ENDPOINTS_TEXT_MAX = 524288, ENDPOINTS_LIST_MAX = 98304
};

enum {
    ENDPOINTS_NAME_MAX = 64, ENDPOINTS_TITLE_MAX = 128, ENDPOINTS_DESCRIPTION_MAX = 8192,
    ENDPOINTS_SCHEMA_MAX = 16384, ENDPOINTS_SUMMARY_MAX = 1024, ENDPOINTS_VERSION_MAX = 32,
    ENDPOINTS_INSTRUCTIONS_MAX = 8192, ENDPOINTS_EMAIL_MAX = 254, ENDPOINTS_SERVICE_MAX = 128
};

enum {
    ENDPOINTS_TEXT_BYTES = 8, ENDPOINTS_TOOL_BYTES = 72, ENDPOINTS_FAMILY_BYTES = 64, ENDPOINTS_ACTION_BYTES = 72,
    ENDPOINTS_SERVER_BYTES = 80, ENDPOINTS_MENU_BYTES = 26976, ENDPOINTS_TEXTS_BYTES = 524296,
    ENDPOINTS_FAMILY_RESERVED_BYTES = 3, ENDPOINTS_ACTION_RESERVED_BYTES = 5, ENDPOINTS_SERVER_RESERVED_BYTES = 6
};

typedef struct {
    uint32_t start;
    uint32_t bytes;
} endpoints_text;

typedef struct {
    endpoints_text name;
    endpoints_text title;
    endpoints_text description;
    endpoints_text schema;
    uint8_t hash[ENDPOINTS_HASH_BYTES];
    call_address address;
    uint16_t row;
    uint8_t annotations;
    uint8_t accepted;
} endpoints_tool;

typedef struct {
    endpoints_text name;
    endpoints_text title;
    endpoints_text summary;
    uint8_t hash[ENDPOINTS_HASH_BYTES];
    uint16_t row;
    uint16_t order;
    uint8_t accepted;
    uint8_t reserved[ENDPOINTS_FAMILY_RESERVED_BYTES];
} endpoints_family;

typedef struct {
    endpoints_text family;
    endpoints_text name;
    endpoints_text summary;
    endpoints_text tool;
    uint8_t hash[ENDPOINTS_HASH_BYTES];
    uint16_t row;
    uint8_t accepted;
    uint8_t reserved[ENDPOINTS_ACTION_RESERVED_BYTES];
} endpoints_action;

typedef struct {
    endpoints_text name;
    endpoints_text version;
    endpoints_text instructions;
    endpoints_text service_email;
    endpoints_text service_name;
    uint8_t hash[ENDPOINTS_HASH_BYTES];
    uint8_t has_directory;
    uint8_t accepted;
    uint8_t reserved[ENDPOINTS_SERVER_RESERVED_BYTES];
} endpoints_server;

typedef struct {
    uint32_t generation;
    uint32_t list_bytes;
    uint16_t tool_count;
    uint16_t family_count;
    uint16_t action_count;
    uint16_t ignored;
    endpoints_server server;
    endpoints_tool tools[ENDPOINTS_TOOLS_MAX];
    endpoints_family families[ENDPOINTS_FAMILIES_MAX];
    endpoints_action actions[ENDPOINTS_ACTIONS_MAX];
} endpoints_menu;

typedef struct {
    uint32_t used;
    uint32_t reserved;
    char bytes[ENDPOINTS_TEXT_MAX];
} endpoints_texts;

_Static_assert(sizeof(endpoints_text) == ENDPOINTS_TEXT_BYTES, "endpoints_text is 8 bytes");
_Static_assert(offsetof(endpoints_text, start) == 0, "endpoints_text.start is at 0");
_Static_assert(offsetof(endpoints_text, bytes) == 4, "endpoints_text.bytes is at 4");

_Static_assert(sizeof(endpoints_tool) == ENDPOINTS_TOOL_BYTES, "endpoints_tool is 72 bytes");
_Static_assert(offsetof(endpoints_tool, name) == 0, "endpoints_tool.name is at 0");
_Static_assert(offsetof(endpoints_tool, title) == 8, "endpoints_tool.title is at 8");
_Static_assert(offsetof(endpoints_tool, description) == 16, "endpoints_tool.description is at 16");
_Static_assert(offsetof(endpoints_tool, schema) == 24, "endpoints_tool.schema is at 24");
_Static_assert(offsetof(endpoints_tool, hash) == 32, "endpoints_tool.hash is at 32");
_Static_assert(offsetof(endpoints_tool, address) == 64, "endpoints_tool.address is at 64");
_Static_assert(offsetof(endpoints_tool, row) == 68, "endpoints_tool.row is at 68");
_Static_assert(offsetof(endpoints_tool, annotations) == 70, "endpoints_tool.annotations is at 70");
_Static_assert(offsetof(endpoints_tool, accepted) == 71, "endpoints_tool.accepted is at 71");

_Static_assert(sizeof(endpoints_family) == ENDPOINTS_FAMILY_BYTES, "endpoints_family is 64 bytes");
_Static_assert(offsetof(endpoints_family, name) == 0, "endpoints_family.name is at 0");
_Static_assert(offsetof(endpoints_family, title) == 8, "endpoints_family.title is at 8");
_Static_assert(offsetof(endpoints_family, summary) == 16, "endpoints_family.summary is at 16");
_Static_assert(offsetof(endpoints_family, hash) == 24, "endpoints_family.hash is at 24");
_Static_assert(offsetof(endpoints_family, row) == 56, "endpoints_family.row is at 56");
_Static_assert(offsetof(endpoints_family, order) == 58, "endpoints_family.order is at 58");
_Static_assert(offsetof(endpoints_family, accepted) == 60, "endpoints_family.accepted is at 60");
_Static_assert(offsetof(endpoints_family, reserved) == 61, "endpoints_family.reserved is at 61");

_Static_assert(sizeof(endpoints_action) == ENDPOINTS_ACTION_BYTES, "endpoints_action is 72 bytes");
_Static_assert(offsetof(endpoints_action, family) == 0, "endpoints_action.family is at 0");
_Static_assert(offsetof(endpoints_action, name) == 8, "endpoints_action.name is at 8");
_Static_assert(offsetof(endpoints_action, summary) == 16, "endpoints_action.summary is at 16");
_Static_assert(offsetof(endpoints_action, tool) == 24, "endpoints_action.tool is at 24");
_Static_assert(offsetof(endpoints_action, hash) == 32, "endpoints_action.hash is at 32");
_Static_assert(offsetof(endpoints_action, row) == 64, "endpoints_action.row is at 64");
_Static_assert(offsetof(endpoints_action, accepted) == 66, "endpoints_action.accepted is at 66");
_Static_assert(offsetof(endpoints_action, reserved) == 67, "endpoints_action.reserved is at 67");

_Static_assert(sizeof(endpoints_server) == ENDPOINTS_SERVER_BYTES, "endpoints_server is 80 bytes");
_Static_assert(offsetof(endpoints_server, name) == 0, "endpoints_server.name is at 0");
_Static_assert(offsetof(endpoints_server, version) == 8, "endpoints_server.version is at 8");
_Static_assert(offsetof(endpoints_server, instructions) == 16, "endpoints_server.instructions is at 16");
_Static_assert(offsetof(endpoints_server, service_email) == 24, "endpoints_server.service_email is at 24");
_Static_assert(offsetof(endpoints_server, service_name) == 32, "endpoints_server.service_name is at 32");
_Static_assert(offsetof(endpoints_server, hash) == 40, "endpoints_server.hash is at 40");
_Static_assert(offsetof(endpoints_server, has_directory) == 72, "endpoints_server.has_directory is at 72");
_Static_assert(offsetof(endpoints_server, accepted) == 73, "endpoints_server.accepted is at 73");
_Static_assert(offsetof(endpoints_server, reserved) == 74, "endpoints_server.reserved is at 74");

_Static_assert(sizeof(endpoints_menu) == ENDPOINTS_MENU_BYTES, "endpoints_menu is 26976 bytes");
_Static_assert(offsetof(endpoints_menu, generation) == 0, "endpoints_menu.generation is at 0");
_Static_assert(offsetof(endpoints_menu, list_bytes) == 4, "endpoints_menu.list_bytes is at 4");
_Static_assert(offsetof(endpoints_menu, tool_count) == 8, "endpoints_menu.tool_count is at 8");
_Static_assert(offsetof(endpoints_menu, family_count) == 10, "endpoints_menu.family_count is at 10");
_Static_assert(offsetof(endpoints_menu, action_count) == 12, "endpoints_menu.action_count is at 12");
_Static_assert(offsetof(endpoints_menu, ignored) == 14, "endpoints_menu.ignored is at 14");
_Static_assert(offsetof(endpoints_menu, server) == 16, "endpoints_menu.server is at 16");
_Static_assert(offsetof(endpoints_menu, tools) == 96, "endpoints_menu.tools is at 96");
_Static_assert(offsetof(endpoints_menu, families) == 11616, "endpoints_menu.families is at 11616");
_Static_assert(offsetof(endpoints_menu, actions) == 13152, "endpoints_menu.actions is at 13152");

_Static_assert(sizeof(endpoints_texts) == ENDPOINTS_TEXTS_BYTES, "endpoints_texts is 524296 bytes");
_Static_assert(offsetof(endpoints_texts, used) == 0, "endpoints_texts.used is at 0");
_Static_assert(offsetof(endpoints_texts, reserved) == 4, "endpoints_texts.reserved is at 4");
_Static_assert(offsetof(endpoints_texts, bytes) == 8, "endpoints_texts.bytes is at 8");

enum { ENDPOINTS_STATE_BYTES = 552120 };

typedef struct {
    call_address own;
    uint32_t reserved;
    endpoints_rows rows;
    uint8_t endpoint_hash[ENDPOINTS_ROWS_MAX][ENDPOINTS_HASH_BYTES];
    endpoints_menu menu;
    endpoints_texts texts;
} endpoints_state;

_Static_assert(sizeof(endpoints_state) == ENDPOINTS_STATE_BYTES, "endpoints_state is 552120 bytes");
_Static_assert(offsetof(endpoints_state, own) == 0, "endpoints_state.own is at 0");
_Static_assert(offsetof(endpoints_state, reserved) == 4, "endpoints_state.reserved is at 4");
_Static_assert(offsetof(endpoints_state, rows) == 8, "endpoints_state.rows is at 8");
_Static_assert(offsetof(endpoints_state, endpoint_hash) == 592, "endpoints_state.endpoint_hash is at 592");
_Static_assert(offsetof(endpoints_state, menu) == 848, "endpoints_state.menu is at 848");
_Static_assert(offsetof(endpoints_state, texts) == 27824, "endpoints_state.texts is at 27824");

_Static_assert(ENDPOINTS_ROWS_MAX == HTTPROUTE_ROWS_MAX, "the endpoint rows are httproute's");
_Static_assert(ENDPOINTS_PATH_MAX == HTTPROUTE_PATH_MAX, "the endpoint path is httproute's");

extern const ev_entry endpoints_verdict_entry;
extern const ev_catalog endpoints_library;

bool endpoints_route_table(const endpoints_rows *rows, httproute_row *row_space, httproute_table *table);

#endif
```

| Index | Entry | Tail | Crosses | From | To |
|---|---|---|---|---|---|
| 0 | `declare.row` | one part `wire_bytes`: the row's wire form (section 4.7); 32,768 | yes | `declare.rows` | Front's `declare.row` kind, many to one; `endpoints.table` |
| 0 | `endpoints.verdict` | none | yes | `endpoints.table` | every system with a `declare.rows` instance, one route each; `declare.rows` folds those of its own address |

| Entry | Ranges |
|---|---|
| `declare.row` | `address.system` 1..16, `address.slot` 1..5, `row_kind` 1..5, `row` 0..191, `wire_bytes` 0..32,768; none: `hash` |
| `endpoints.verdict` | `address.system` 1..16, `address.slot` 1..5, `row_kind` 1..5, `verdict` 1..6, `row` 0..191; none: `generation`, `hash` |

Row kinds: `TOOL` 1, `FAMILY` 2, `ACTION` 3, `SERVER` 4, `ENDPOINT` 5. A row is (address, kind, index); the index
is below the largest table (192 actions), and tables only grow, and a retired row keeps its index with an empty
name (as `registry.c`). An empty or malformed wire is not refused by a range: `endpoints.table` answers it
`MALFORMED`. Verdicts: `ACCEPTED` 1, `NOT_FRONT` 2 (a family, action, server or endpoint row from any address but
Front's table), `SECOND_SERVER` 3, `NAME_TAKEN` 4 (a name or a path another row holds, rule 6 of the table
below), `FULL` 5, `MALFORMED` 6 (the wire, a `famvalid.c` rule, or an endpoint rule below). `generation` counts
accepted changes.

An endpoint row's wire form (section 4.7) holds the path and three bytes: `verbs` (a bit per method code of 3.1,
`1 << (code - 1)`; `/mcp` has only `POST`), `serve` (1 MCP; no other value is defined) and the row order. Rules
checked by `endpoints.table`: the path is 1 to 64 printable ASCII bytes, starts with `/`, holds no `?`, `#`, `%` or
space; `verbs` is not 0 and has no bit above code 7; `serve` is 1; at most 8 endpoint rows. The row order byte is not
stored: rows match in index order (`endpoints_route_table` keeps index positions), and the byte counts only through
the row's hash.

#### The table's state (T533b merged the endpoint part, T533c the rest, T533d the whole)

`endpoints.table` keeps one state object, `endpoints_state`, which is **one selector**, `endpoints.table`, folded by
**one fold** of `declare.row` (the fourteenth pass; T533d adds the type to the catalog header, before T556). Its
parts:

| Part | Type | Bytes | At | Holds | Read by |
|---|---|---|---|---|---|
| `own` | `call_address` | 4 | 0 | the table's own address (Front's serving subsystem: system number, slot), from the instance's `initial` object; no fold writes it | `endpoints_decide` (rule 2) |
| `rows` (`endpoints.rows` in this file) | `endpoints_rows` (merged, unchanged) | 584 | 8 | the 8 endpoint rows | the edge (the root passes it, 4.5), `http.route`, `mcpserve.serve`, the root's start check |
| `endpoint_hash` | 8 × 32 bytes | 256 | 592 | each endpoint row's `declare_wire_hash` (rule 5) | `endpoints_decide` |
| `menu` (`endpoints.menu`) | `endpoints_menu` | 26,976 | 848 | the server row, 160 tool rows, 24 family rows, 192 action rows: fixed fields, hashes and spans into the texts | `mcpserve.serve`, `mcpserve.reply` |
| `texts` (`endpoints.texts`) | `endpoints_texts` | 524,296 | 27,824 | every string of those rows, packed | `mcpserve.serve`, `mcpserve.reply` |

Why one selector: the decision reads the own address, the rows, the menu and the texts together, and a fold may
write only its own selector's part and sees the parts other folds of the same record already changed (`lib/rt/evstep`
README, "What a fold may write"; folds run in selector order). With three selectors the texts fold would need spans
the menu fold had already overwritten. One part, one fold and one function of (part, record) give the handler and
the fold the same input, so the verdict and the state cannot disagree, and no reader needs a part of its own: each
reads `endpoints.table` (`ENDPOINTS_STATE_BYTES`) and takes `rows`, `menu` or `texts` at their offsets. With the
state check on, the fold's guard digests the whole 552,120 bytes before and after (as it digested the three parts
before), only in the test builds that check states.

Why the own address is state: rule 2 compares a row's address with the table's own, and a fold gets no view
(`ev_fold_fn` has state, head and payload). `initial` is copied over the whole state at build and before every refold
(`runtime.md` 6.6), as `roll.label` is filled, so the fold reads `own` from its own part. The handler decides from
the same `own`, never from `ev_view_system` and `ev_view_base`, so both see one address. Front's system declaration
sets `own` and its wiring test checks it against the plan: `endpoints_own_address_matches_the_plan` (T562b: `own` is
the system number and slot the plan gives the instance's subsystem). The other way, the fold applying the handler's
fact, is not taken: the fact is `endpoints.verdict`, which is routed away to the declaring systems, carries no
strings, and would have to carry the row's 32,768-byte wire to every one of them.

T533d (merged) added `ENDPOINTS_STATE_BYTES`, `endpoints_state` and its assertions to `endpoints_catalog.h`, after
`endpoints_texts` (in the block above; a state type is not an entry, so no lock line changed).

The merged `endpoints_rows` stays byte for byte as T533b pinned it (`endpoint_count` at 0, 7 reserved bytes, 8 rows
of 72 bytes at 8); its lock and tests only grow. `generation`, which counts every accepted change of any kind,
lives in the menu.

The caps, each with room over today's club (`inventory.md` section 7: 15 families, 99 actions, each naming one of 99
tools; `registry.c`; the tool modules' constants):

| Constant | Value | Today | Why this value |
|---|---|---|---|
| `ENDPOINTS_TOOLS_MAX` | 160 | 99 | `MCPWRAP_TOOLS`; `mcpserve.pending.tool` 0..159 |
| `ENDPOINTS_FAMILIES_MAX` | 24 | 15 | `MCPWRAP_FAMILIES`; `mcpserve.pending.family` 0..23 |
| `ENDPOINTS_ACTIONS_MAX` | 192 | 99 | `MCPWRAP_ACTIONS`; row indexes 0..191 (`DECLARE_ROW_MAX`) |
| `ENDPOINTS_ROWS_MAX` | 8 | 1 | D33 |
| `ENDPOINTS_TEXT_MAX` | 524,288 | about 125,000 | every string of every row: today's tool descriptions and schemas (about 112,000 bytes over 99 tools), titles and names (about 5,000), families, actions and server (8,736 in `registry.c` plus 441 of instructions); four times today |
| `ENDPOINTS_LIST_MAX` | 98,304 | about 64,000 | the strings `tools/list` is built from (schemas, family and action strings): today's 61,272-byte list comes from about 64,000 such bytes. The answer is written into the 262,144-byte `body` of `mcpserve_scratch` (2.7, today's `APP_BODY_CAP`), so a list at the cap leaves 163,840 bytes for JSON escapes and the list's own punctuation; a list that still does not fit is `mcp_handle` returning false, the bare 500, as today with the same buffer |
| `ENDPOINTS_NAME_MAX` | 64 | 26 | tool, family and action names and an action's `tool` (J1 names) |
| `ENDPOINTS_TITLE_MAX` | 128 | 46 (a tool; 18 a family, measured by T542) | tool and family titles |
| `ENDPOINTS_DESCRIPTION_MAX` | 8,192 | 1,700 | a tool's description |
| `ENDPOINTS_SCHEMA_MAX` | 16,384 | 2,929 | a tool's input schema |
| `ENDPOINTS_SUMMARY_MAX` | 1,024 | 188 | a family's or an action's summary |
| `ENDPOINTS_VERSION_MAX`, `ENDPOINTS_INSTRUCTIONS_MAX`, `ENDPOINTS_EMAIL_MAX`, `ENDPOINTS_SERVICE_MAX` | 32, 8,192, 254, 128 | 5, 441, invented, invented | the server row |

With every string at its cap a tool row's wire is 24,784 bytes (16 + 64 + 128 + 8,192 + 16,384), below
`DECLARE_WIRE_MAX` (32,768); the texts cap, not the row caps, bounds the sum. `lib/view/declare`'s
`declare_table_check` checks the same caps (it includes this header), so a table that passes it is never refused for
a length.

The types of the menu and the texts are in the header above, after the merged endpoint part (T533c, merged;
checked with `tools/evlock.py lint` on a scratch catalog source with one field array per type: 13 arrays, 0
findings; no type has implicit padding).

Offsets, each asserted in the header as the merged types are: `endpoints_tool` spans at 0, 8, 16, 24, `hash` 32,
`address` 64, `row` 68, `annotations` 70, `accepted` 71; `endpoints_family` spans at 0, 8, 16, `hash` 24, `row` 56,
`order` 58, `accepted` 60, `reserved` 61; `endpoints_action` spans at 0, 8, 16, 24, `hash` 32, `row` 64, `accepted`
66, `reserved` 67; `endpoints_server` spans at 0 to 32, `hash` 40, `has_directory` 72, `accepted` 73, `reserved` 74;
`endpoints_menu` the counts at 0 to 14, `server` 16, `tools` 96, `families` 11,616, `actions` 13,152;
`endpoints_texts` `used` 0, `bytes` 8. The header also asserts `ENDPOINTS_ROWS_MAX == HTTPROUTE_ROWS_MAX` and
`ENDPOINTS_PATH_MAX == HTTPROUTE_PATH_MAX`.

What each field means:

- A span `{start, bytes}` names `bytes` bytes of `endpoints_texts.bytes` from `start`; an absent or empty string is
  `{0, 0}`. All spans of one row lie end to end in the order of the row's struct, so a row's strings are one run.
- `accepted` is 1 for a slot that holds an accepted row, 0 for a free slot. A row declared again with an empty name
  (a retired row, as `registry.c` retires) stays accepted with its strings removed: its index is kept and its name
  holds nothing.
- `hash` is the row's `declare_wire_hash`, so a row sent again unchanged is recognised.
- Tools: a slot per (address, row); `address` is the subsystem that serves the tool and `row` its index in that
  subsystem's table (`call_ticket.tool`). Slots are taken in arrival order; the slot index is what
  `mcpserve.pending.tool` holds. Families and actions: slot = the row index in Front's table (`row` repeats it).
  The server: row 0 only.
- `tool_count`, `family_count`, `action_count`: accepted slots. `list_bytes`: the bytes of every accepted schema
  and of every accepted family's and action's strings. `ignored`: values a fold or a reader found out of range and
  skipped (D31), saturating.

#### Where the long texts live

In the state, in its `texts` part. A blob cannot serve: a step reads a blob only when its hash is in the payload
of the event being handled (`ev_view_blob`), and a `tools/list` request carries none. The declaration events cannot
be read again: a step reads only its input and states. So the fold copies every string of an accepted row from the
`declare.row` tail into `endpoints.texts.bytes` at `used`, and readers take views into it, valid for the step, as
`mcpwrap`'s server views already are (4.10).

The texts never fragment. When a row is replaced (same address, kind and row, a new hash) or retired, the fold first
removes the row's old run: it moves the bytes after the run down by the run's length (`memmove`), subtracts that
length from every span that lay after it, and lowers `used`; then it appends the new strings. A fold therefore moves
at most 524,288 bytes and fixes at most 377 rows, so `used` is always exactly the sum of the accepted strings and a
replay builds the same bytes. The state is folded from the whole history (it is not emptied by `rt.started`); an
unchanged start sends no row (D7), so it changes nothing.

#### Folding a row and the verdicts

`endpoints.table` handles `declare.row` with one decision function: `endpoints_decide(state, input, decision)` gives the
verdict and the change from the state part and the record alone; the handler emits `endpoints.verdict` with it, and
the one fold of the same `declare.row` runs it on the same part (folds run after the handlers, so it sees what the
handler saw) and applies the change, so the verdict and the state never disagree. A step refused after the handler
ran stores its input and refolds it (`runtime.md` decision 39), so the table takes the row while no verdict left;
`declare.rows` sends the row again, at the next tick from the refusal routed back to it or when its 60 seconds pass
with no verdict (3.11), and rule 5 answers `ACCEPTED` with nothing changed. Rules, in
order; the first that applies decides:

| # | Case | Verdict | State |
|---|---|---|---|
| 1 | `address.system` outside 1 to 16, `address.slot` outside 1 to 5, `row_kind` outside 1 to 5 or `row` above 191: a row no verdict can name (the verdict's ranges) | none: nothing is emitted | `ignored` + 1 (point (b) below) |
| 1 | `wire_bytes` above the tail, or the tail's `declare_wire_hash` not the row's `hash` | `MALFORMED` | unchanged; `ignored` + 1 for `wire_bytes` |
| 2 | a family, action, server or endpoint row whose `address` is not the state's `own` (Front's serving subsystem, set from `initial`) | `NOT_FRONT` | unchanged |
| 3 | a server row whose `row` is not 0 | `SECOND_SERVER` | unchanged |
| 4 | `declare_wire_read` refuses the wire for its kind; a string above its cap; a name that is not a J1 name (`famvalid.c`'s `named`, `name.c`); an endpoint rule above | `MALFORMED` | unchanged |
| 5 | the slot holds this row with this `hash` (an endpoint row: `endpoint_hash[row]`) | `ACCEPTED` | unchanged; `generation` unchanged |
| 6 | the name is held by another slot: a tool name by another tool (any address), a family name by another family, an action name by another action of the same family, an action's `tool` by another action (`every_tool_runs_once`), an endpoint path by another endpoint | `NAME_TAKEN` | unchanged |
| 7 | a new tool with all 160 slots taken; a family `row` of 24 or more; an endpoint `row` of 8 or more; the new strings would pass `ENDPOINTS_TEXT_MAX`, or `list_bytes` would pass `ENDPOINTS_LIST_MAX` (both counted after the old run is removed) | `FULL` | unchanged |
| 8 | otherwise | `ACCEPTED` | the slot is set or replaced, its old run removed and the new strings appended; a retired row keeps its slot with empty strings; an endpoint row sets `rows.endpoints[row]` and `endpoint_hash[row]`, and `endpoint_count` becomes the highest accepted endpoint index plus one; counts, `list_bytes` and `generation` (plus 1) updated |

An action row may name a family or a tool that is not yet accepted, and a family may have no action yet: rows of
other systems arrive in any order, so these cross-row rules of `famvalid.c` are not refused at declaration. They
are applied when the server is read (4.10, "The server"): a family is served only with its accepted actions whose
tools are accepted, an action only when its family and tool are, and a tool only when exactly one served action
names it. Once every row is accepted the served server equals today's, row for row. The table cannot check who sent
a row: the runtime gives a handler no origin system, so the address is the one `declare.rows` writes from its own
view (`declare_rows_writes_its_own_address`, T557), and only `declare.rows` emits `declare.row`.

`endpoints.verdict` carries the row's address, kind and index, the verdict, `generation` after the decision and the
row's hash; `declare.rows` folds the verdicts of its own address and stops sending a row whose hash was accepted.

#### `endpoints_route_table`

Adopted as merged: row `index` of the built table is row `index` of the `rows` part, so `endpoint_count` is the
highest accepted endpoint index plus one, not the number of accepted rows; a row that is not accepted
keeps its index as an empty path, which `httproute_match` never matches ("a row whose path is empty holds no
path"), so a row index means the same in the state, the table and `http.route`. The function refuses an
`endpoint_count` above `ENDPOINTS_ROWS_MAX` and a used row with `path_bytes` above `ENDPOINTS_PATH_MAX`. These two
equal `HTTPROUTE_ROWS_MAX` (8) and `HTTPROUTE_PATH_MAX` (64) of `lib/fmt/httproute`, as the header's two static
assertions state (T533c, merged). Every reader checks `endpoint_count` and
`path_bytes` against their arrays (D31), and every span against `used` and every count against its cap.

#### As merged (T556), and the four points its implementer raised

`lib/mod/endpoints` (T556, merged) builds this section on one selector; its fold never reads the view. Its header,
`lib/mod/endpoints/endpoints.h`:

```c
#ifndef LIB_MOD_ENDPOINTS_ENDPOINTS_H
#define LIB_MOD_ENDPOINTS_ENDPOINTS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

typedef struct {
    const declare_row *row;
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t reserved;
} endpoints_input;

typedef struct {
    declare_row row;
    declare_view view;
    uint32_t generation;
    uint32_t old_bytes;
    uint32_t new_bytes;
    uint32_t old_list;
    uint32_t new_list;
    uint16_t slot;
    uint8_t verdict;
    uint8_t answered;
    uint8_t changes;
    uint8_t ignored;
    uint8_t retired;
    uint8_t fresh;
    uint8_t reserved[4];
} endpoints_decision;

bool endpoints_decide(const endpoints_state *state, const endpoints_input *input, endpoints_decision *decision);
void endpoints_apply(endpoints_state *state, const endpoints_decision *decision);

extern const ev_module endpoints_module;

#endif
```

`endpoints_decide` is the one function of (part, record) that the handler and the fold both run: `endpoints_input`
is the row, its tail and the tail's length; `endpoints_decision` is the verdict, whether one is emitted (`answered`,
0 for the first row of rule 1), the slot and the runs to move; the fold then calls `endpoints_apply`, the handler
emits the verdict. The module's README is the contract for the rest (its verdict table is the one above).

Choices T556 made where this section was silent, now the contract:

- a row whose name is empty is retired: it stays accepted with every span `{0, 0}`, its strings dropped and its
  index kept;
- the text bytes a removed run frees are zeroed, so every byte past `used` is 0 and a refold builds the same state;
- `generation` and `ignored` saturate;
- `tool_count` counts every tool slot taken, retired ones included: a slot is never freed;
- rule 5 compares the endpoint hash, which covers the order byte, so a row that changes only its order is a
  replacement: `generation` grows and nothing a reader sees changes;
- a bench or host whose system number differs from `own` decides by `own`; a zero `own` matches no address, so
  every family, action, server and endpoint row is `NOT_FRONT`.

The four points, decided in this pass:

| Point | Decision | Where, task |
|---|---|---|
| (a) A tool name taken by the wrong subsystem: whoever declares a name first owns it, the rightful owner gets `NAME_TAKEN` every time, and an action naming that tool sends calls to the wrong subsystem | Rule 6 stays first come, first served: the table cannot know whose a name is, and rows arrive in any order. The fault is made impossible to ship, since every table is a constant of our own code: the tables of all systems of an application must name every tool once, and every tool must run from exactly one action (`famvalid.c`'s `every_tool_runs_once`, which today's start applies and the table cannot, 4.10). `declare_tables_check` (4.7, T542b) checks both, each with its own problem (`DECLARE_E_SHARED`, `DECLARE_E_UNRUN`) and the two places. The application's wiring test runs it over its tables (`apps/demo/app` now: `every_tool_is_declared_once_and_runs_once`, `the_table_list_is_every_declare_rows_table`, T564), and the root runs the application's check at start, before the open (7.2 step 2, `root_config.check`), so a real application with a clash exits 1 with today's words | 4.7, 4.12, 7.2; T542b, T551, T564 |
| (b) A row no verdict can name (address, kind or row out of range) gets no verdict, and its declarer sends it again every 60 seconds | Kept as merged: no verdict, `ignored` counts it. Such a row is a defect of the declaring system's wiring that its tests rule out: `declare.rows` writes `own` from `initial`, which `declare_rows_own_address_matches_the_plan` checks, `declare_table_check` refuses a table past its caps, and `declare.rows` never sends a row outside the verdict's ranges (`a_row_a_verdict_cannot_name_is_never_sent`, T557). A verdict for it would need values its fields cannot hold, a range widened for a case that cannot occur. If it did occur, its cost is one stored row a minute and the count | T557 |
| (c) An endpoint can be replaced but not removed (an empty path is `MALFORMED`) | Intended in this wave. Tables only grow (4.7): a path changes by replacing its row in place, and the one endpoint, `/mcp`, is never removed. Front's table therefore never drops an endpoint row: a row dropped from the table would stay served from the folded state, as a tool row dropped instead of retired would. When an application must remove a path, retirement as for a named row (an empty path keeps its slot and is never matched, which `endpoints_route_table` and `httproute_match` already give an empty path) is that phase's task, with rule 4 changed for it | none now; 12 |
| (d) A fully checked step costs about 2.5 ms | The state check digests the whole 552,120-byte state before and after the step, in test builds only; stated with the budgets (7.3 "The cost of the state check") | 7.3 |

### 3.5 `caller` (`lib/mod/caller/catalog/caller_catalog.h`)

```c
#ifndef LIB_MOD_CALLER_CATALOG_CALLER_CATALOG_H
#define LIB_MOD_CALLER_CATALOG_CALLER_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { CALLER_ASK_BYTES = 16, CALLER_KNOWN_BYTES = 16, CALLER_GONE_BYTES = 8, CALLER_REFUSED_BYTES = 16 };

enum { CALLER_EMAIL_MAX = 254, CALLER_NAME_MAX = 64, CALLER_ASK_TAIL_MAX = 318 };

enum { CALLER_ASK_RESERVED_BYTES = 3, CALLER_REFUSED_RESERVED_BYTES = 5 };

enum { CALLER_BAD_EMAIL = 1, CALLER_FULL = 2, CALLER_NOT_ADDED = 3 };

typedef struct {
    uint64_t conn;
    uint16_t email_bytes;
    uint16_t name_bytes;
    uint8_t reader;
    uint8_t reserved[CALLER_ASK_RESERVED_BYTES];
} caller_ask;

typedef struct {
    uint64_t conn;
    uint32_t person;
    uint16_t email_bytes;
    uint16_t reserved;
} caller_known;

typedef struct {
    uint32_t person;
    uint32_t reserved;
} caller_gone;

typedef struct {
    uint64_t conn;
    uint16_t email_bytes;
    uint8_t reason;
    uint8_t reserved[CALLER_REFUSED_RESERVED_BYTES];
} caller_refused;

_Static_assert(sizeof(caller_ask) == CALLER_ASK_BYTES, "caller_ask is 16 bytes");
_Static_assert(offsetof(caller_ask, conn) == 0, "caller_ask.conn is at 0");
_Static_assert(offsetof(caller_ask, email_bytes) == 8, "caller_ask.email_bytes is at 8");
_Static_assert(offsetof(caller_ask, name_bytes) == 10, "caller_ask.name_bytes is at 10");
_Static_assert(offsetof(caller_ask, reader) == 12, "caller_ask.reader is at 12");
_Static_assert(offsetof(caller_ask, reserved) == 13, "caller_ask.reserved is at 13");
_Static_assert(sizeof(((caller_ask *)0)->reserved) == CALLER_ASK_RESERVED_BYTES, "caller_ask.reserved is 3 bytes");

_Static_assert(sizeof(caller_known) == CALLER_KNOWN_BYTES, "caller_known is 16 bytes");
_Static_assert(offsetof(caller_known, conn) == 0, "caller_known.conn is at 0");
_Static_assert(offsetof(caller_known, person) == 8, "caller_known.person is at 8");
_Static_assert(offsetof(caller_known, email_bytes) == 12, "caller_known.email_bytes is at 12");
_Static_assert(offsetof(caller_known, reserved) == 14, "caller_known.reserved is at 14");

_Static_assert(sizeof(caller_gone) == CALLER_GONE_BYTES, "caller_gone is 8 bytes");
_Static_assert(offsetof(caller_gone, person) == 0, "caller_gone.person is at 0");
_Static_assert(offsetof(caller_gone, reserved) == 4, "caller_gone.reserved is at 4");

_Static_assert(sizeof(caller_refused) == CALLER_REFUSED_BYTES, "caller_refused is 16 bytes");
_Static_assert(offsetof(caller_refused, conn) == 0, "caller_refused.conn is at 0");
_Static_assert(offsetof(caller_refused, email_bytes) == 8, "caller_refused.email_bytes is at 8");
_Static_assert(offsetof(caller_refused, reason) == 10, "caller_refused.reason is at 10");
_Static_assert(offsetof(caller_refused, reserved) == 11, "caller_refused.reserved is at 11");
_Static_assert(sizeof(((caller_refused *)0)->reserved) == CALLER_REFUSED_RESERVED_BYTES, "caller_refused.reserved is 5 bytes");

extern const ev_entry caller_ask_entry;
extern const ev_entry caller_known_entry;
extern const ev_entry caller_gone_entry;
extern const ev_entry caller_refused_entry;
extern const ev_catalog caller_library;

#endif
```

| Index | Entry | Tail | Crosses | From | To |
|---|---|---|---|---|---|
| 0 | `caller.ask` | parts `email_bytes` (254), then `name_bytes`: the name `caller.c` computes, the email's local part or `Invoice reader` for the reader client (64); 318 | yes | `mcpserve.serve` | the directory system |
| 1 | `caller.known` | one part `email_bytes`; 254 | yes | the directory system: on every add and email change, for every person with an email after every start (N7), and as the answer to an ask (with the holder when the email was already held) | `caller.directory` folds; `mcpserve.serve` resumes |
| 2 | `caller.gone` | none | yes | the directory system, when an email is cleared or its person removed | `caller.directory` |
| 3 | `caller.refused` | one part `email_bytes`; 254 | yes | the directory system | `mcpserve.serve` answers every call parked on that email |

| Entry | Ranges |
|---|---|
| `caller.ask` | `email_bytes` 0..254, `name_bytes` 0..64, `reader` 0..1; none: `conn` |
| `caller.known` | `email_bytes` 0..254; none: `conn` (0 when not an answer), `person` |
| `caller.gone` | none: `person` |
| `caller.refused` | `email_bytes` 0..254, `reason` 1..3 (1 bad email, 2 full, 3 not added); none: `conn` |

`caller.emails` holds at most 256 entries of `{person u32, email_bytes u16, email char[64]}`: the directory's
emails are `people`'s, at most 64 bytes; a longer sign-in email is never known and its ask is refused by `people`
as a bad email. A `caller.known` at the cap replaces nothing and is counted (D31).

### 3.6 `mcpserve` (`lib/mod/mcpserve/catalog/mcpserve_catalog.h`)

```c
#ifndef LIB_MOD_MCPSERVE_CATALOG_MCPSERVE_CATALOG_H
#define LIB_MOD_MCPSERVE_CATALOG_MCPSERVE_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { MCPSERVE_PENDING_BYTES = 40, MCPSERVE_RESUMED_BYTES = 16, MCPSERVE_PENDING_TAIL_MAX = 65464 };

enum {
    MCPSERVE_ID_MAX = 256, MCPSERVE_HEAD_PARTS_MAX = 3328, MCPSERVE_EMAIL_MAX = 254, MCPSERVE_FAMILY_MAX = 23,
    MCPSERVE_ACTION_MAX = 191, MCPSERVE_TOOL_MAX = 159
};

enum { MCPSERVE_SENT = 1, MCPSERVE_PARKED = 2, MCPSERVE_RESUMED_SENT = 1, MCPSERVE_RESUMED_REFUSED = 2 };

enum { MCPSERVE_RESUMED_RESERVED_BYTES = 3 };

typedef struct {
    uint64_t conn;
    int64_t due_us;
    uint16_t family;
    uint16_t action;
    uint16_t tool;
    uint8_t state;
    uint8_t reader;
    uint16_t id_bytes;
    uint16_t version_bytes;
    uint16_t method_bytes;
    uint16_t name_bytes;
    uint16_t email_bytes;
    uint8_t headers;
    uint8_t reserved;
    uint32_t args_bytes;
} mcpserve_pending;

typedef struct {
    uint64_t conn;
    uint32_t person;
    uint8_t outcome;
    uint8_t reserved[MCPSERVE_RESUMED_RESERVED_BYTES];
} mcpserve_resumed;

_Static_assert(sizeof(mcpserve_pending) == MCPSERVE_PENDING_BYTES, "mcpserve_pending is 40 bytes");
_Static_assert(offsetof(mcpserve_pending, conn) == 0, "mcpserve_pending.conn is at 0");
_Static_assert(offsetof(mcpserve_pending, due_us) == 8, "mcpserve_pending.due_us is at 8");
_Static_assert(offsetof(mcpserve_pending, family) == 16, "mcpserve_pending.family is at 16");
_Static_assert(offsetof(mcpserve_pending, action) == 18, "mcpserve_pending.action is at 18");
_Static_assert(offsetof(mcpserve_pending, tool) == 20, "mcpserve_pending.tool is at 20");
_Static_assert(offsetof(mcpserve_pending, state) == 22, "mcpserve_pending.state is at 22");
_Static_assert(offsetof(mcpserve_pending, reader) == 23, "mcpserve_pending.reader is at 23");
_Static_assert(offsetof(mcpserve_pending, id_bytes) == 24, "mcpserve_pending.id_bytes is at 24");
_Static_assert(offsetof(mcpserve_pending, version_bytes) == 26, "mcpserve_pending.version_bytes is at 26");
_Static_assert(offsetof(mcpserve_pending, method_bytes) == 28, "mcpserve_pending.method_bytes is at 28");
_Static_assert(offsetof(mcpserve_pending, name_bytes) == 30, "mcpserve_pending.name_bytes is at 30");
_Static_assert(offsetof(mcpserve_pending, email_bytes) == 32, "mcpserve_pending.email_bytes is at 32");
_Static_assert(offsetof(mcpserve_pending, headers) == 34, "mcpserve_pending.headers is at 34");
_Static_assert(offsetof(mcpserve_pending, reserved) == 35, "mcpserve_pending.reserved is at 35");
_Static_assert(offsetof(mcpserve_pending, args_bytes) == 36, "mcpserve_pending.args_bytes is at 36");

_Static_assert(sizeof(mcpserve_resumed) == MCPSERVE_RESUMED_BYTES, "mcpserve_resumed is 16 bytes");
_Static_assert(offsetof(mcpserve_resumed, conn) == 0, "mcpserve_resumed.conn is at 0");
_Static_assert(offsetof(mcpserve_resumed, person) == 8, "mcpserve_resumed.person is at 8");
_Static_assert(offsetof(mcpserve_resumed, outcome) == 12, "mcpserve_resumed.outcome is at 12");
_Static_assert(offsetof(mcpserve_resumed, reserved) == 13, "mcpserve_resumed.reserved is at 13");
_Static_assert(sizeof(((mcpserve_resumed *)0)->reserved) == MCPSERVE_RESUMED_RESERVED_BYTES, "mcpserve_resumed.reserved is 3 bytes");

extern const ev_entry mcpserve_pending_entry;
extern const ev_entry mcpserve_resumed_entry;
extern const ev_catalog mcpserve_library;

#endif
```

| Index | Entry | Tail | Crosses | From | To |
|---|---|---|---|---|---|
| 0 | `mcpserve.pending` (emitted right after the envelope it describes, so its `seq` minus 1 is the envelope's `seq`) | parts `id` (256), `version`, `method`, `name` (each at most 3,328), `email` (254, parked only), `args` (parked only); 65,464 | no | `mcpserve.serve` when it sends (`state` 1) or parks (`state` 2) a call | folded into `mcpserve.calls` |
| 1 | `mcpserve.resumed` | none | no | `mcpserve.serve` when a parked call is sent (`outcome` 1) or answered with a refusal (2) | folded |

| Entry | Ranges |
|---|---|
| `mcpserve.pending` | `family` 0..23, `action` 0..191, `tool` 0..159, `state` 1..2, `reader` 0..1, `id_bytes` 0..256, `version_bytes`, `method_bytes`, `name_bytes` 0..3,328 each, `email_bytes` 0..254, `headers` 0..7 (T534f), `args_bytes` 0..65,464; none: `conn`, `due_us` |
| `mcpserve.resumed` | `outcome` 1..2; none: `conn`, `person` |

`family`, `action` and `tool` are slot indexes into `endpoints.menu` (24 families, 192 actions, 160 tools, 3.4).
`mcpserve.serve` checks every tail before it emits: a call whose id, headers, email and arguments would not fit
`mcpserve.pending`, or whose arguments would not fit the envelope, gets today's internal-failure answer. This can
happen only when `json_write` writes the arguments longer than the client did inside a body of at most 61,440
bytes; no such client is known.

`mcpserve.pending` carries the header lengths for the answer pass, so it carries presence too (ruling Z1, task
T534f): its `reserved` (`uint16_t` at 34) became `uint8_t headers` at 34 and `uint8_t reserved` at 35, `headers`
copied from the `http.received` it describes, range 0..7, the bits of 3.1; size 40 and every other offset stay
(merged with T534f, in the block above). `mcpserve.reply` builds `mcp_in_t` for
`mcpwrap_answer` from it as `mcpserve.serve` does for `mcpwrap_route` (4.10), and treats a part longer than 0 with
its bit clear as `mcpserve.serve` does (3.1).

`due_us` is a stamp for people, the step time plus 100 s or 0 when that time is unknown; no decision reads it. The
call's deadline is `left_s` in `mcpserve.calls`: 100, set `fresh` by the fold of the `mcpserve.pending` that opens
the call, counted down by the fold of every `clock.tick` (D18, AE2); `mcpserve.reply` answers, in a tick step, each
call whose count that tick brings to 0, and its `http.send` with `last` closes the call (3.11). A pending call leaves the table when the fold sees the `http.send` with `last`
for its `conn`, or `http.closed` for it, or `rt.started` (marks of inputs that owe nothing in answer, 3.11). That
ends every wait of Front's (6.7): the 100 seconds end a sent or a parked call whatever was lost on the way (a
`call.reply`, a `caller.known`, an `http.closed`), and `rt.started` ends every call of the dead process, whose
connection is gone. The fold also keeps each sent call's envelope `seq`
(runtime.md decision 9: records committed by one handler call are numbered in commit order) and, for a parked call, the `seq` of
its `caller.ask`, and marks the call refused when Front stores an `rt.step_refused` whose `origin_seq` is either
(port H14; ruling AE5: a module that forwards a request handles its routed refusal); `mcpserve.reply` answers a
refused call at the next tick with today's internal-failure answer (6.4).

**As merged (T553; rulings AL1 to AL3).** Compared with today's `route_request` over 20,664 cases, 20,124 answers
are byte-identical, 432 envelopes carry today's arguments and the 108 others all come from one tool the bench leaves
unbound on purpose. Now the contract: the call table holds four calls; `http.closed` removes a call; the largest body
is 262,143 bytes, as today. **At most 13 systems have tools (AL1):** a handler declares at most 16 emits and the
request handler needs three of its own (`pending`, `ask`, `send`), so it addresses systems 1 to 13; a tool of a system
numbered 14 to 16 gets today's internal-failure answer, and the application's wiring test asserts that no system above
13 has tools (T564). **A resumed call goes out as caller 1 or 2, never 3 (AL3):** `mcpserve.pending` does not record
log mode, so a call parked for an unknown email and resumed after `caller.known` is sent as a person (1), or the
reader (2), even in log mode. Log mode is for a first deployment only and production runs in enforce mode; the limit
is stated here and no catalog change is made. A refusal routed back is only ever delivered to the system it came
from (AL2), so the fold of `rt.step_refused` need not check its own system number.

### 3.7 `signin` (`lib/mod/signin/catalog/signin_catalog.h`)

```c
#ifndef LIB_MOD_SIGNIN_CATALOG_SIGNIN_CATALOG_H
#define LIB_MOD_SIGNIN_CATALOG_SIGNIN_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/keyset/keyset.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    SIGNIN_ISSUER_BYTES = 8, SIGNIN_KEYS_WANTED_BYTES = 8, SIGNIN_FETCH_NOW_BYTES = 8,
    SIGNIN_FETCH_STATUS_BYTES = 16, SIGNIN_KEYS_FETCHED_BYTES = 8
};

enum {
    SIGNIN_HOST_MAX = 253, SIGNIN_KEYS_MAX = 2624, SIGNIN_KEYS_FETCHED_TAIL_MAX = 2877, SIGNIN_KEY_COUNT_MAX = 4,
    SIGNIN_STATUS_MAX = 599, SIGNIN_RETRY_AFTER_MAX = 3600, SIGNIN_OUTCOME_MAX = 10
};

enum { SIGNIN_ISSUER_RESERVED_BYTES = 6, SIGNIN_REASON_RESERVED_BYTES = 7 };

enum { SIGNIN_SCHEDULE = 1, SIGNIN_START = 2, SIGNIN_UNKNOWN_KEY = 3, SIGNIN_NO_KEYS = 4, SIGNIN_MANUAL = 5 };

enum { SIGNIN_STARTED = 1, SIGNIN_ENDED = 2 };

enum { SIGNIN_STORE_BYTES = 2904, SIGNIN_STORE_RESERVED_BYTES = 1, SIGNIN_STORE_PAD_BYTES = 3 };

enum { SIGNIN_LIMITER_BYTES = 16, SIGNIN_LIMITER_RESERVED_BYTES = 3 };

enum { SIGNIN_PACE_BYTES = 328, SIGNIN_PACE_RESERVED_BYTES = 2, SIGNIN_PACE_PAD_BYTES = 11 };

typedef struct {
    uint16_t host_bytes;
    uint8_t reserved[SIGNIN_ISSUER_RESERVED_BYTES];
} signin_issuer;

typedef struct {
    uint8_t reason;
    uint8_t reserved[SIGNIN_REASON_RESERVED_BYTES];
} signin_keys_wanted;

typedef struct {
    uint8_t reason;
    uint8_t reserved[SIGNIN_REASON_RESERVED_BYTES];
} signin_fetch_now;

typedef struct {
    uint32_t call;
    uint8_t phase;
    uint8_t reason;
    uint8_t outcome;
    uint8_t keys;
    uint8_t skipped;
    uint8_t dropped;
    uint16_t http_status;
    uint32_t retry_after_s;
} signin_fetch_status;

typedef struct {
    uint16_t issuer_bytes;
    uint16_t reserved;
    uint32_t keys_bytes;
} signin_keys_fetched;

typedef struct {
    uint16_t issuer_bytes;
    uint8_t age_known;
    uint8_t reserved[SIGNIN_STORE_RESERVED_BYTES];
    uint32_t age_s;
    char issuer[SIGNIN_HOST_MAX];
    uint8_t issuer_pad[SIGNIN_STORE_PAD_BYTES];
    keyset_store_t store;
} signin_store;

typedef struct {
    uint32_t start_age_s;
    uint32_t ok_age_s;
    uint32_t failure_age_s;
    uint32_t reserved_age;
    uint64_t reserved_time;
    uint32_t last_call;
    uint32_t in_flight;
    uint32_t fetches;
    uint32_t failed_fetches;
    uint32_t retry_after_s;
    uint16_t last_http_status;
    uint16_t issuer_bytes;
    uint8_t last_outcome;
    uint8_t failures;
    uint8_t asked;
    uint8_t reason;
    uint8_t n_keys;
    uint8_t n_skipped;
    uint8_t reserved[SIGNIN_PACE_RESERVED_BYTES];
    char issuer[SIGNIN_HOST_MAX];
    uint8_t issuer_pad[SIGNIN_PACE_PAD_BYTES];
    uint64_t go_seq;
} signin_pace;

typedef struct {
    uint32_t window_left_s;
    uint32_t lines;
    uint32_t suppressed;
    uint8_t fresh;
    uint8_t reserved[SIGNIN_LIMITER_RESERVED_BYTES];
} signin_limiter;

_Static_assert(sizeof(signin_issuer) == SIGNIN_ISSUER_BYTES, "signin_issuer is 8 bytes");
_Static_assert(offsetof(signin_issuer, host_bytes) == 0, "signin_issuer.host_bytes is at 0");
_Static_assert(offsetof(signin_issuer, reserved) == 2, "signin_issuer.reserved is at 2");

_Static_assert(sizeof(signin_keys_wanted) == SIGNIN_KEYS_WANTED_BYTES, "signin_keys_wanted is 8 bytes");
_Static_assert(offsetof(signin_keys_wanted, reason) == 0, "signin_keys_wanted.reason is at 0");
_Static_assert(offsetof(signin_keys_wanted, reserved) == 1, "signin_keys_wanted.reserved is at 1");

_Static_assert(sizeof(signin_fetch_now) == SIGNIN_FETCH_NOW_BYTES, "signin_fetch_now is 8 bytes");
_Static_assert(offsetof(signin_fetch_now, reason) == 0, "signin_fetch_now.reason is at 0");
_Static_assert(offsetof(signin_fetch_now, reserved) == 1, "signin_fetch_now.reserved is at 1");

_Static_assert(sizeof(signin_fetch_status) == SIGNIN_FETCH_STATUS_BYTES, "signin_fetch_status is 16 bytes");
_Static_assert(offsetof(signin_fetch_status, call) == 0, "signin_fetch_status.call is at 0");
_Static_assert(offsetof(signin_fetch_status, phase) == 4, "signin_fetch_status.phase is at 4");
_Static_assert(offsetof(signin_fetch_status, reason) == 5, "signin_fetch_status.reason is at 5");
_Static_assert(offsetof(signin_fetch_status, outcome) == 6, "signin_fetch_status.outcome is at 6");
_Static_assert(offsetof(signin_fetch_status, keys) == 7, "signin_fetch_status.keys is at 7");
_Static_assert(offsetof(signin_fetch_status, skipped) == 8, "signin_fetch_status.skipped is at 8");
_Static_assert(offsetof(signin_fetch_status, dropped) == 9, "signin_fetch_status.dropped is at 9");
_Static_assert(offsetof(signin_fetch_status, http_status) == 10, "signin_fetch_status.http_status is at 10");
_Static_assert(offsetof(signin_fetch_status, retry_after_s) == 12, "signin_fetch_status.retry_after_s is at 12");

_Static_assert(sizeof(signin_keys_fetched) == SIGNIN_KEYS_FETCHED_BYTES, "signin_keys_fetched is 8 bytes");
_Static_assert(offsetof(signin_keys_fetched, issuer_bytes) == 0, "signin_keys_fetched.issuer_bytes is at 0");
_Static_assert(offsetof(signin_keys_fetched, reserved) == 2, "signin_keys_fetched.reserved is at 2");
_Static_assert(offsetof(signin_keys_fetched, keys_bytes) == 4, "signin_keys_fetched.keys_bytes is at 4");

_Static_assert(sizeof(signin_store) == SIGNIN_STORE_BYTES, "signin_store is 2904 bytes");
_Static_assert(offsetof(signin_store, issuer_bytes) == 0, "signin_store.issuer_bytes is at 0");
_Static_assert(offsetof(signin_store, age_known) == 2, "signin_store.age_known is at 2");
_Static_assert(offsetof(signin_store, reserved) == 3, "signin_store.reserved is at 3");
_Static_assert(offsetof(signin_store, age_s) == 4, "signin_store.age_s is at 4");
_Static_assert(offsetof(signin_store, issuer) == 8, "signin_store.issuer is at 8");
_Static_assert(offsetof(signin_store, issuer_pad) == 261, "signin_store.issuer_pad is at 261");
_Static_assert(offsetof(signin_store, store) == 264, "signin_store.store is at 264");

_Static_assert(sizeof(signin_pace) == SIGNIN_PACE_BYTES, "signin_pace is 328 bytes");
_Static_assert(offsetof(signin_pace, start_age_s) == 0, "signin_pace.start_age_s is at 0");
_Static_assert(offsetof(signin_pace, ok_age_s) == 4, "signin_pace.ok_age_s is at 4");
_Static_assert(offsetof(signin_pace, failure_age_s) == 8, "signin_pace.failure_age_s is at 8");
_Static_assert(offsetof(signin_pace, reserved_age) == 12, "signin_pace.reserved_age is at 12");
_Static_assert(offsetof(signin_pace, reserved_time) == 16, "signin_pace.reserved_time is at 16");
_Static_assert(offsetof(signin_pace, last_call) == 24, "signin_pace.last_call is at 24");
_Static_assert(offsetof(signin_pace, in_flight) == 28, "signin_pace.in_flight is at 28");
_Static_assert(offsetof(signin_pace, fetches) == 32, "signin_pace.fetches is at 32");
_Static_assert(offsetof(signin_pace, failed_fetches) == 36, "signin_pace.failed_fetches is at 36");
_Static_assert(offsetof(signin_pace, retry_after_s) == 40, "signin_pace.retry_after_s is at 40");
_Static_assert(offsetof(signin_pace, last_http_status) == 44, "signin_pace.last_http_status is at 44");
_Static_assert(offsetof(signin_pace, issuer_bytes) == 46, "signin_pace.issuer_bytes is at 46");
_Static_assert(offsetof(signin_pace, last_outcome) == 48, "signin_pace.last_outcome is at 48");
_Static_assert(offsetof(signin_pace, failures) == 49, "signin_pace.failures is at 49");
_Static_assert(offsetof(signin_pace, asked) == 50, "signin_pace.asked is at 50");
_Static_assert(offsetof(signin_pace, reason) == 51, "signin_pace.reason is at 51");
_Static_assert(offsetof(signin_pace, n_keys) == 52, "signin_pace.n_keys is at 52");
_Static_assert(offsetof(signin_pace, n_skipped) == 53, "signin_pace.n_skipped is at 53");
_Static_assert(offsetof(signin_pace, reserved) == 54, "signin_pace.reserved is at 54");
_Static_assert(offsetof(signin_pace, issuer) == 56, "signin_pace.issuer is at 56");
_Static_assert(offsetof(signin_pace, issuer_pad) == 309, "signin_pace.issuer_pad is at 309");
_Static_assert(offsetof(signin_pace, go_seq) == 320, "signin_pace.go_seq is at 320");

_Static_assert(sizeof(signin_limiter) == SIGNIN_LIMITER_BYTES, "signin_limiter is 16 bytes");
_Static_assert(offsetof(signin_limiter, window_left_s) == 0, "signin_limiter.window_left_s is at 0");
_Static_assert(offsetof(signin_limiter, lines) == 4, "signin_limiter.lines is at 4");
_Static_assert(offsetof(signin_limiter, suppressed) == 8, "signin_limiter.suppressed is at 8");
_Static_assert(offsetof(signin_limiter, fresh) == 12, "signin_limiter.fresh is at 12");
_Static_assert(offsetof(signin_limiter, reserved) == 13, "signin_limiter.reserved is at 13");

_Static_assert(SIGNIN_HOST_MAX == KEYSET_HOST_MAX, "the issuer host maximum is the keyset library's");
_Static_assert(SIGNIN_KEY_COUNT_MAX == KEYSET_KEYS_CAP, "the key count maximum is the keyset library's");
_Static_assert(SIGNIN_KEYS_MAX == KEYSET_KEYS_CAP * KEYSET_KEY_RECORD_BYTES, "the keys are at most four records");
_Static_assert(SIGNIN_KEYS_FETCHED_TAIL_MAX == SIGNIN_HOST_MAX + SIGNIN_KEYS_MAX, "the tail is the host and the keys");

extern const ev_entry signin_issuer_entry;
extern const ev_entry signin_keys_wanted_entry;
extern const ev_entry signin_fetch_now_entry;
extern const ev_entry signin_fetch_status_entry;
extern const ev_entry signin_keys_fetched_entry;
extern const ev_catalog signin_library;

#endif
```

| Index | Entry | Tail | Crosses | From | To |
|---|---|---|---|---|---|
| 0 | `signin.issuer` | one part `host_bytes`: the issuer's host, as `keyset_issuer_host` takes it from `ACCESS_ISSUER`; 253 | yes | the root, after every open (input of Front) | `signin.fetch` folds it and starts a fetch |
| 1 | `signin.keys_wanted` | none | no | `signin.check` | `signin.fetch` |
| 2 | `signin.fetch_now` | none | yes | `port.md`'s Outside on `sync.run` for the key fetch (it replaces `sync.requested` for this use) | `signin.fetch` folds `asked` |
| 3 | `signin.fetch_status` | none | yes | `signin.fetch` | `signin.fetch` folds `signin.pace`; routed Front to Outside for `port.md`'s status copy (port H10) |
| 4 | `signin.keys_fetched` | parts `issuer_bytes` (the issuer host, 253), then `keys_bytes` (the keys: a multiple of 656 bytes, each a `keyset_key_t` record read with `memcpy`, at most 4, 2,624); 2,877 | no | `signin.fetch` | `signin.check` folds `signin.keys` |

| Entry | Ranges |
|---|---|
| `signin.issuer` | `host_bytes` 0..253 |
| `signin.keys_wanted` | `reason` 3..4 (3 kid unknown, 4 no keys; today's `keysync` numbers) |
| `signin.fetch_now` | `reason` 5..5 (manual) |
| `signin.fetch_status` | `phase` 1..2 (1 started, 2 ended), `reason` 1..5 (`keysync`'s `SCHEDULE` 1, `START` 2, `UNKNOWN_KEY` 3, `NO_KEYS` 4, `MANUAL` 5), `outcome` 0..10 (the `outcall` outcome), `keys` 0..4, `http_status` 0..599, `retry_after_s` 0..3,600; none: `call`, `skipped`, `dropped` (they saturate at 255) |
| `signin.keys_fetched` | `issuer_bytes` 0..253, `keys_bytes` 0..2,624 |

The state types are the merged header's, copied above: `signin_store` (2,904 bytes, selector `signin.keys`):
`issuer_bytes` at 0, `age_known` at 2, `reserved` at 3, `age_s` at 4, `issuer` at 8, `issuer_pad` at 261, `store`
(`keyset_store_t`, 2,640 bytes) at 264; `signin_pace` (328 bytes, selector `signin.pace`): the three ages
`start_age_s`, `ok_age_s`, `failure_age_s` at 0, 4 and 8, `reserved_age` at 12, `reserved_time` at 16, `last_call` to
`retry_after_s` at 24 to 40, `last_http_status` at 44, `issuer_bytes` at 46, the six bytes `last_outcome` to
`n_skipped` at 48 to 53, `reserved` at 54, `issuer` at 56, `issuer_pad` at 309, `go_seq` at 320 (T534e). The header asserts every offset;
the field order of `signin_pace` is the catalog's, its fields and size are 4.13's. `signin_limiter` (16 bytes,
selector `signin.limiter`, T534g) is 4.13's.

No entry holds a time (S4): a fetch started and ended at its `signin.fetch_status` records' head times; the keys were
fetched at the head time of `signin.keys_fetched`; Outside's copy reads the times from the heads, as `port.md` 2.1
does. The fold of `signin.keys` (`signin.check`, T559) copies that head time, in whole seconds, into the store's
`keyset_store_t.fetched_utc` for people, 0 when the head time is unknown or not positive (ruling U3); no decision
reads it. The time is state taken from a head, not a payload field, so S4 holds. T534e appended one field to
`signin_pace`, `uint64_t go_seq` at 320 (the size is 328, in the block above), so that `signin.fetch` acts only on the
answer to its own go (4.13, 6.7). A tail of records and a text part in one entry is not a form `runtime.md` 3.2 allows, so the keys are the
second text part; every reader refuses a part that is not a whole number of 656-byte records, holds more than 4, or
names an issuer other than the one `signin.issuer` set (4.13, `refuses_keys_not_whole_records`), and `keyset_find`
never matches a record whose `kid_len` or `key.n_len` is out of bounds (`lib/fmt/keyset` README). The fuzz target
`signin_keys_fetched_fuzz` covers the fold (m7).

**The key store's age (ruling AF1).** The edge's check reads the store's age, never a wall-clock stamp: the fold of a
taken `signin.keys_fetched` sets `age_s` to 0 and `age_known` to 1; the fold of every `clock.tick` adds `1 + missed`
to `age_s`, saturating at `UINT32_MAX`; `rt.started` empties the whole store, `age_known` included, and a zero
store has `age_known` 0. The check refuses keys of unknown age (`age_known` not 1) or of an age of 86,400 or more
(4.5, T544b). No `fresh` mark holds the count back (D18's marks are for counts down): the age counts from the next
tick, so it is never below the time since the fetch and at most one second above it, and keys expire at most a
second early, never late. A wall clock set back or forward changes no age. T534g (merged) changed `signin_store` (state, not
in a lock; size 2,904 and every other offset stayed): `reserved[6]` at 2 became `age_known` at 2, `reserved` at 3
and `age_s` at 4, as the block above has it. T544b (merged) reads them: keys are trusted only when the store holds 1
to 4 keys, `age_known` is 1 and `age_s` is below 86,400; a fetch time of 0 or below with a known age is trusted
(AF1, AG4).

### 3.8 `outcall` (`lib/mod/outcall/catalog/outcall_catalog.h`)

```c
#ifndef LIB_MOD_OUTCALL_CATALOG_OUTCALL_CATALOG_H
#define LIB_MOD_OUTCALL_CATALOG_OUTCALL_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    OUTCALL_WANT_BYTES = 72, OUTCALL_GO_BYTES = 96, OUTCALL_RESULT_BYTES = 72, OUTCALL_DONE_BYTES = 72,
    OUTCALL_REQUEST_BYTES = 64, OUTCALL_ANSWERED_BYTES = 104
};

enum {
    OUTCALL_ARG_BYTES = 56, OUTCALL_DONE_ARG_BYTES = 48, OUTCALL_HASH_BYTES = 32, OUTCALL_TAIL_MAX = 65440,
    OUTCALL_ANSWERED_TAIL_MAX = 65400, OUTCALL_METHOD_MAX = 16, OUTCALL_HOST_MAX = 253,
    OUTCALL_ANSWER_MAX = 1048576, OUTCALL_BUDGET_MAX_MS = 15000, OUTCALL_ATTEMPTS_MAX = 8, OUTCALL_STATUS_MAX = 599,
    OUTCALL_RETRY_AFTER_MAX = 3600, OUTCALL_CAPTURED_MAX = 4, OUTCALL_PLAIN_MAX = 4, OUTCALL_PLAIN_TEXT_MAX = 256,
    OUTCALL_PLAIN_STATE_MAX = 3
};

enum { OUTCALL_OUTCOME_MAX = 10, OUTCALL_DRIVER_OUTCOME_MAX = 9 };

enum {
    OUTCALL_OUTCOME_OK = 0, OUTCALL_OUTCOME_REFUSED = 1, OUTCALL_OUTCOME_UNREACHABLE = 2, OUTCALL_OUTCOME_TIMEOUT = 3,
    OUTCALL_OUTCOME_BAD_ANSWER = 4, OUTCALL_OUTCOME_TOO_LARGE = 5, OUTCALL_OUTCOME_UNAUTHORIZED = 6,
    OUTCALL_OUTCOME_LIMITED = 7, OUTCALL_OUTCOME_NOT_CONFIGURED = 8, OUTCALL_OUTCOME_UNKNOWN = 9, OUTCALL_OUTCOME_LOST = 10
};

enum {
    OUTCALL_WANT_RESERVED_BYTES = 3, OUTCALL_GO_RESERVED_BYTES = 3, OUTCALL_RESULT_RESERVED_BYTES = 4,
    OUTCALL_REQUEST_RESERVED_BYTES = 7, OUTCALL_ANSWERED_RESERVED_BYTES = 2
};

typedef struct {
    uint32_t call;
    uint16_t service;
    uint16_t operation;
    uint32_t budget_ms;
    uint8_t attempts_max;
    uint8_t reserved[OUTCALL_WANT_RESERVED_BYTES];
    uint8_t arg[OUTCALL_ARG_BYTES];
} outcall_want;

typedef struct {
    uint64_t starts;
    int64_t start_by_us;
    int64_t deadline_us;
    uint32_t call;
    uint16_t service;
    uint16_t operation;
    uint32_t budget_ms;
    uint8_t attempt;
    uint8_t reserved[OUTCALL_GO_RESERVED_BYTES];
    uint8_t arg[OUTCALL_ARG_BYTES];
} outcall_go;

typedef struct {
    uint64_t go_seq;
    uint32_t retry_after_s;
    uint32_t commands;
    uint16_t http_status;
    uint8_t outcome;
    uint8_t exchanged;
    uint8_t reserved[OUTCALL_RESULT_RESERVED_BYTES];
    uint8_t done_arg[OUTCALL_DONE_ARG_BYTES];
} outcall_result;

typedef struct {
    uint32_t call;
    uint16_t service;
    uint16_t operation;
    uint32_t retry_after_s;
    uint32_t commands;
    uint16_t http_status;
    uint8_t outcome;
    uint8_t attempts;
    uint32_t reserved;
    uint8_t done_arg[OUTCALL_DONE_ARG_BYTES];
} outcall_done;

typedef struct {
    uint64_t starts;
    uint64_t go_seq;
    int64_t start_by_us;
    int64_t deadline_us;
    uint32_t budget_ms;
    uint32_t answer_max;
    uint16_t method_bytes;
    uint16_t host_bytes;
    uint16_t path_bytes;
    uint16_t type_bytes;
    uint16_t auth_bytes;
    uint16_t capture_bytes;
    uint32_t body_bytes;
    uint8_t to_blob;
    uint8_t reserved[OUTCALL_REQUEST_RESERVED_BYTES];
} outcall_request;

typedef struct {
    uint64_t go_seq;
    uint32_t retry_after_s;
    uint32_t body_bytes;
    uint32_t captured;
    uint16_t status;
    uint8_t outcome;
    uint8_t in_blob;
    uint8_t exchanged;
    uint8_t plain_count;
    uint8_t plain_state[OUTCALL_PLAIN_MAX];
    uint16_t plain_bytes_1;
    uint16_t plain_bytes_2;
    uint16_t plain_bytes_3;
    uint16_t plain_bytes_4;
    uint8_t reserved[OUTCALL_ANSWERED_RESERVED_BYTES];
    uint64_t plain_number[OUTCALL_PLAIN_MAX];
    uint8_t blob_hash[OUTCALL_HASH_BYTES];
} outcall_answered;

_Static_assert(sizeof(outcall_want) == OUTCALL_WANT_BYTES, "outcall_want is 72 bytes");
_Static_assert(offsetof(outcall_want, call) == 0, "outcall_want.call is at 0");
_Static_assert(offsetof(outcall_want, service) == 4, "outcall_want.service is at 4");
_Static_assert(offsetof(outcall_want, operation) == 6, "outcall_want.operation is at 6");
_Static_assert(offsetof(outcall_want, budget_ms) == 8, "outcall_want.budget_ms is at 8");
_Static_assert(offsetof(outcall_want, attempts_max) == 12, "outcall_want.attempts_max is at 12");
_Static_assert(offsetof(outcall_want, reserved) == 13, "outcall_want.reserved is at 13");
_Static_assert(offsetof(outcall_want, arg) == 16, "outcall_want.arg is at 16");

_Static_assert(sizeof(outcall_go) == OUTCALL_GO_BYTES, "outcall_go is 96 bytes");
_Static_assert(offsetof(outcall_go, starts) == 0, "outcall_go.starts is at 0");
_Static_assert(offsetof(outcall_go, start_by_us) == 8, "outcall_go.start_by_us is at 8");
_Static_assert(offsetof(outcall_go, deadline_us) == 16, "outcall_go.deadline_us is at 16");
_Static_assert(offsetof(outcall_go, call) == 24, "outcall_go.call is at 24");
_Static_assert(offsetof(outcall_go, service) == 28, "outcall_go.service is at 28");
_Static_assert(offsetof(outcall_go, operation) == 30, "outcall_go.operation is at 30");
_Static_assert(offsetof(outcall_go, budget_ms) == 32, "outcall_go.budget_ms is at 32");
_Static_assert(offsetof(outcall_go, attempt) == 36, "outcall_go.attempt is at 36");
_Static_assert(offsetof(outcall_go, reserved) == 37, "outcall_go.reserved is at 37");
_Static_assert(offsetof(outcall_go, arg) == 40, "outcall_go.arg is at 40");

_Static_assert(sizeof(outcall_result) == OUTCALL_RESULT_BYTES, "outcall_result is 72 bytes");
_Static_assert(offsetof(outcall_result, go_seq) == 0, "outcall_result.go_seq is at 0");
_Static_assert(offsetof(outcall_result, retry_after_s) == 8, "outcall_result.retry_after_s is at 8");
_Static_assert(offsetof(outcall_result, commands) == 12, "outcall_result.commands is at 12");
_Static_assert(offsetof(outcall_result, http_status) == 16, "outcall_result.http_status is at 16");
_Static_assert(offsetof(outcall_result, outcome) == 18, "outcall_result.outcome is at 18");
_Static_assert(offsetof(outcall_result, exchanged) == 19, "outcall_result.exchanged is at 19");
_Static_assert(offsetof(outcall_result, reserved) == 20, "outcall_result.reserved is at 20");
_Static_assert(offsetof(outcall_result, done_arg) == 24, "outcall_result.done_arg is at 24");

_Static_assert(sizeof(outcall_done) == OUTCALL_DONE_BYTES, "outcall_done is 72 bytes");
_Static_assert(offsetof(outcall_done, call) == 0, "outcall_done.call is at 0");
_Static_assert(offsetof(outcall_done, service) == 4, "outcall_done.service is at 4");
_Static_assert(offsetof(outcall_done, operation) == 6, "outcall_done.operation is at 6");
_Static_assert(offsetof(outcall_done, retry_after_s) == 8, "outcall_done.retry_after_s is at 8");
_Static_assert(offsetof(outcall_done, commands) == 12, "outcall_done.commands is at 12");
_Static_assert(offsetof(outcall_done, http_status) == 16, "outcall_done.http_status is at 16");
_Static_assert(offsetof(outcall_done, outcome) == 18, "outcall_done.outcome is at 18");
_Static_assert(offsetof(outcall_done, attempts) == 19, "outcall_done.attempts is at 19");
_Static_assert(offsetof(outcall_done, reserved) == 20, "outcall_done.reserved is at 20");
_Static_assert(offsetof(outcall_done, done_arg) == 24, "outcall_done.done_arg is at 24");

_Static_assert(sizeof(outcall_request) == OUTCALL_REQUEST_BYTES, "outcall_request is 64 bytes");
_Static_assert(offsetof(outcall_request, starts) == 0, "outcall_request.starts is at 0");
_Static_assert(offsetof(outcall_request, go_seq) == 8, "outcall_request.go_seq is at 8");
_Static_assert(offsetof(outcall_request, start_by_us) == 16, "outcall_request.start_by_us is at 16");
_Static_assert(offsetof(outcall_request, deadline_us) == 24, "outcall_request.deadline_us is at 24");
_Static_assert(offsetof(outcall_request, budget_ms) == 32, "outcall_request.budget_ms is at 32");
_Static_assert(offsetof(outcall_request, answer_max) == 36, "outcall_request.answer_max is at 36");
_Static_assert(offsetof(outcall_request, method_bytes) == 40, "outcall_request.method_bytes is at 40");
_Static_assert(offsetof(outcall_request, host_bytes) == 42, "outcall_request.host_bytes is at 42");
_Static_assert(offsetof(outcall_request, path_bytes) == 44, "outcall_request.path_bytes is at 44");
_Static_assert(offsetof(outcall_request, type_bytes) == 46, "outcall_request.type_bytes is at 46");
_Static_assert(offsetof(outcall_request, auth_bytes) == 48, "outcall_request.auth_bytes is at 48");
_Static_assert(offsetof(outcall_request, capture_bytes) == 50, "outcall_request.capture_bytes is at 50");
_Static_assert(offsetof(outcall_request, body_bytes) == 52, "outcall_request.body_bytes is at 52");
_Static_assert(offsetof(outcall_request, to_blob) == 56, "outcall_request.to_blob is at 56");
_Static_assert(offsetof(outcall_request, reserved) == 57, "outcall_request.reserved is at 57");

_Static_assert(sizeof(outcall_answered) == OUTCALL_ANSWERED_BYTES, "outcall_answered is 104 bytes");
_Static_assert(offsetof(outcall_answered, go_seq) == 0, "outcall_answered.go_seq is at 0");
_Static_assert(offsetof(outcall_answered, retry_after_s) == 8, "outcall_answered.retry_after_s is at 8");
_Static_assert(offsetof(outcall_answered, body_bytes) == 12, "outcall_answered.body_bytes is at 12");
_Static_assert(offsetof(outcall_answered, captured) == 16, "outcall_answered.captured is at 16");
_Static_assert(offsetof(outcall_answered, status) == 20, "outcall_answered.status is at 20");
_Static_assert(offsetof(outcall_answered, outcome) == 22, "outcall_answered.outcome is at 22");
_Static_assert(offsetof(outcall_answered, in_blob) == 23, "outcall_answered.in_blob is at 23");
_Static_assert(offsetof(outcall_answered, exchanged) == 24, "outcall_answered.exchanged is at 24");
_Static_assert(offsetof(outcall_answered, plain_count) == 25, "outcall_answered.plain_count is at 25");
_Static_assert(offsetof(outcall_answered, plain_state) == 26, "outcall_answered.plain_state is at 26");
_Static_assert(offsetof(outcall_answered, plain_bytes_1) == 30, "outcall_answered.plain_bytes_1 is at 30");
_Static_assert(offsetof(outcall_answered, plain_bytes_2) == 32, "outcall_answered.plain_bytes_2 is at 32");
_Static_assert(offsetof(outcall_answered, plain_bytes_3) == 34, "outcall_answered.plain_bytes_3 is at 34");
_Static_assert(offsetof(outcall_answered, plain_bytes_4) == 36, "outcall_answered.plain_bytes_4 is at 36");
_Static_assert(offsetof(outcall_answered, reserved) == 38, "outcall_answered.reserved is at 38");
_Static_assert(offsetof(outcall_answered, plain_number) == 40, "outcall_answered.plain_number is at 40");
_Static_assert(offsetof(outcall_answered, blob_hash) == 72, "outcall_answered.blob_hash is at 72");

extern const ev_entry outcall_want_entry;
extern const ev_entry outcall_go_entry;
extern const ev_entry outcall_result_entry;
extern const ev_entry outcall_done_entry;
extern const ev_entry outcall_request_entry;
extern const ev_entry outcall_answered_entry;
extern const ev_catalog outcall_library;

#endif
```

| Index | Entry | Tail | Crosses | From | To |
|---|---|---|---|---|---|
| 0 | `outcall.want` | none | no | the service's sync module | `outcall.queue` |
| 1 | `outcall.go` | none | no | `outcall.queue` | the service's codec module |
| 2 | `outcall.result` | none | no | codec module | `outcall.queue` |
| 3 | `outcall.done` | none | no | `outcall.queue` | the sync module |
| 4 | `outcall.request` | parts `method`, `host`, `path` (path template), content `type`, `auth` (authorization template), `capture` (capture rules: secret and plain, 4.11), `body` (body template); 65,440 | yes | codec module | HTTPS driver (outlet) |
| 5 | `outcall.answered` | parts `body_bytes` (the body, inline, only for a request without capture rules), then `plain_bytes_1` to `plain_bytes_4` (the plain text fields, in rule order, only for a request with capture rules); 65,400 | yes | HTTPS driver (input) | codec module |

| Entry | Ranges |
|---|---|
| `outcall.want` | `budget_ms` 0..15,000, `attempts_max` 1..8; none: `call`, `service`, `operation`, `arg` |
| `outcall.go` | `budget_ms` 0..15,000, `attempt` 1..8; none: `starts`, `start_by_us`, `deadline_us`, `call`, `service`, `operation`, `arg` |
| `outcall.result` | `http_status` 0..599, `outcome` 0..10, `exchanged` 0..1; none: `go_seq`, `retry_after_s` (as received), `commands`, `done_arg` |
| `outcall.done` | `retry_after_s` 0..3,600 (capped by the queue), `http_status` 0..599, `outcome` 0..10, `attempts` 0..8; none: `call`, `service`, `operation`, `commands`, `done_arg` |
| `outcall.request` | `budget_ms` 0..15,000, `answer_max` 0..1,048,576, `method_bytes` 1..16, `host_bytes` 1..253, `to_blob` 0..1; none: `starts`, `go_seq`, `start_by_us`, `deadline_us`, `path_bytes`, `type_bytes`, `auth_bytes`, `capture_bytes`, `body_bytes` (bounded by the tail) |
| `outcall.answered` | `body_bytes` 0..65,400, `captured` 0..4, `status` 0..599, `outcome` 0..9 (the driver's `https_outcome`), `in_blob` 0..1, `exchanged` 0..1, `plain_count` 0..4, `plain_state` 0..3 (each element), `plain_bytes_1` to `plain_bytes_4` 0..256; none: `go_seq`, `retry_after_s`, `plain_number`, `blob_hash` |

`arg` is 56 bytes and `done_arg` 48, the sizes of today's `CLUB_NET_ARG_BYTES` and `CLUB_NET_DONE_ARG_BYTES` that
the copied codecs fill (`keyset_fetch_arg_t` and `keyset_done_t` in `lib/fmt/keyset`). A budget of 0 is the
driver's 10,000 ms. `captured` counts the secret values stored (`CRED_RULES`, at most 4): the number of secret
rules when every one was met, else 0 (J2). `plain_count` is the number of plain rules of the request; element `i`
of `plain_state` is `cred_plain_state` of plain rule `i + 1` (0 absent, 1 given, 2 cut to its most, 3 refused); a
number field's value is `plain_number[i]`, a text field's bytes are the tail part `plain_bytes_<i + 1>` (0 for a
number field, an absent or refused one). The tail holds the body or the plain texts, never both (4.11).

Outcomes are the named constants `OUTCALL_OUTCOME_OK` 0 to `OUTCALL_OUTCOME_LOST` 10 of the header above, and modules
write the names, never the numbers. 0 to 8 keep today's values (`club_net_outcome_t`, `kit.h`; `keyset_outcome_t`):
`OK` 0, `REFUSED` 1, `UNREACHABLE` 2, `TIMEOUT` 3, `BAD_ANSWER` 4, `TOO_LARGE` 5, `UNAUTHORIZED` 6, `LIMITED` 7,
`NOT_CONFIGURED` 8; `UNKNOWN` 9 is a call in flight at a restart, or delivered "again", and `LOST` 10 is no result when
the call's seconds left (5 + the budget + 15, at most 35, counted by ticks) reach 0. `OUTCALL_OUTCOME_MAX` (10) bounds `outcall.result` and `outcall.done`,
`OUTCALL_DRIVER_OUTCOME_MAX` (9) bounds `outcall.answered`. An outcome `outcall.queue` does not know (above 10 in
an `outcall.result`, above 9 in an `outcall.answered`) ends the call as `UNKNOWN`, since the effect may have
happened (ruling T3). Every `outcall.want` gets exactly one `outcall.done` (6.7): a call in flight at `rt.started`
is `UNKNOWN`, one with no result when its `lost_left_s` reaches 0 is `LOST`, and a want not yet gone at `rt.started` stays queued and
goes after the start, because nothing of it left the host. Both reach the sync module like any outcome, where
`port.md` 4.7's handlers apply. The driver's own outcomes (`outcall.answered.outcome`, `https_outcome` 0 to 9) map as
`ANSWERED` to the codec's reading, `UNREACHABLE` and `TLS` to `UNREACHABLE`, `TIMEOUT` to `TIMEOUT`, `TOO_LARGE` and
`NO_ROOM` to `TOO_LARGE`, `BAD_ANSWER` (an answer the echo check refused, 4.3: it shared a run with a secret held for the host or a form the
driver sent; the driver has no other cause) to `BAD_ANSWER`, `NO_SECRET` (every `cred_fill` failure, whatever its cause, so no event tells a missing secret from
a malformed or too long one) to `NOT_CONFIGURED`, `BUSY` to `LIMITED` (m8), `AGAIN` to `UNKNOWN`. A request whose
secret rules were not all met is `ANSWERED` with `captured` 0: the codec reads the status and the plain fields as
today's codec reads an error answer. `to_blob` asks that the body be stored as a blob whatever its size (port H9).
`exchanged` is 0 only when no request byte left the host (refused before the exchange, start-by passed, connect or
TLS handshake failed); a write that failed after any byte, and any doubt, is 1. `outcall_request.go_seq` and `outcall_result.go_seq` are the `seq` of the `outcall.go` served, which the
codec reads from `head->seq`.

#### The queue (`lib/mod/outcall`, T560 merged; T560b, rulings AE1 and AE2)

As merged (T560, its README): one instance per subsystem that calls out, one selector `outcall.calls`
(`outcall.h`): 16 call slots (wants held, queued or in flight), services 1 to 8 with their holds, and the counters
`count`, `refused` (wants answered `LIMITED` at once) and `strays` (results for no call in flight). Accepted, checked
against the merged code and README: a want for a service outside 1 to 8, or with 16 calls held, is answered
`outcall.done {LIMITED, attempts 0}` at once and nothing was sent; only a result with outcome 1 to 8 and `exchanged`
exactly 0 is repeated (while attempts remain, `attempts_max` 0 read as 1 and above 8 as 8), and `exchanged` 1 or
above counts as sent; the go carries the effective budget (0 is 10,000 ms, above 15,000 is 15,000); a status above
599 becomes 0 and an outcome above 10 `UNKNOWN`; **`outcall.go` is emitted only in `clock.tick` steps**, so a want
goes at the first tick after it, within a second, and 4.13 relies on that.

Two faults of the merged queue, ruled (AE1, AE2), which T560b fixes:

- It closes a call in the fold of `outcall.result`, an input, and emits `outcall.done` in the handler: a step refused
  after that handler loses the done and keeps the call closed, so the asker never hears. T560b: **the queue changes a
  call only in folds of its own records**. The fold of `outcall.want` queues the call (the asker's record: a step that
  drops the want drops its fold too; it queues exactly when the handler did not answer `LIMITED`, one function of
  part and record); the fold of `outcall.go` opens the flight (`go_seq` = the go's `seq`, `lost_left_s`, `attempts`
  plus 1, `repeat` 0); the fold of `outcall.done` closes the call (and applies its `retry_after_s` as the service's
  hold). The fold of an input records only that it was seen: `outcall.result` for the go in flight sets `repeat` when
  it is a failure to repeat (outcome 1 to 8, `exchanged` 0, attempts left) and keeps its `retry_after_s` in `hold_s`;
  `outcall.answered` is the codec's, not the queue's; `clock.tick` counts seconds down; `rt.started` takes `starts`
  and clears every service's hold (`hold_left_s` and `fresh` 0, AX5: as today, a restart fetches at once).
  Every change of a call follows from a record the queue emitted, so after a refused step the call is exactly as
  before and its deadline ends it.
- Its deadlines are times (`lost_at_us`, `backoff_until_us`) compared with tick times, so a wall clock set back
  delays `LOST` and every hold. T560b: counts of seconds left (D18).

The queue's life after T560b:

| State | Record | Condition | The handler emits | The fold of the queue's own record then |
|---|---|---|---|---|
| none | `outcall.want` | service 1 to 8 and fewer than 16 calls | nothing | (the want's fold) queued |
| none | `outcall.want` | otherwise | `outcall.done {LIMITED, attempts 0}` | none |
| queued, or in flight with `repeat` | `clock.tick` of known time | the oldest such call of its service, no other call of the service in flight, the service's hold 0 | `outcall.go {attempt, start_by_us, deadline_us, the effective budget}` (at most 8 a tick) | go: in flight, `lost_left_s` = 5 + the budget in whole seconds, rounded up, + 15 (at most 35), `fresh` |
| in flight | `outcall.result` with its `go_seq` | a failure to repeat (above) | nothing | (the result's fold) `repeat` 1, `hold_s` |
| in flight | `outcall.result` with its `go_seq` | anything else | `outcall.done` with the result's outcome, status and `retry_after_s` | done: none; the service holds `max(hold, min(retry_after_s, 3600))` seconds, `fresh` |
| in flight, `repeat` 0 | `clock.tick` | this tick brings `lost_left_s` to 0 (`1 + missed` at least the count, and not `fresh`) | `outcall.done {LOST}` | done: none |
| in flight | `rt.started` | | `outcall.done {UNKNOWN}` | done: none |
| queued | `rt.started` | | nothing | queued (ruling W2); every service's hold cleared (AX5) |
| none | `outcall.result` | no call in flight has that `go_seq` | nothing | (`strays` counts it) |

A repeat goes at a tick with the service's hold applied: a result to repeat with `retry_after_s` holds the service from
`hold_s` before the repeat's go. A refused step whose `outcall.done` was dropped leaves the call in flight with
`repeat` 0: its `lost_left_s` ends it `LOST` (exactly one done reaches the asker; never a go after a done, since only
a call still held can go, and a done closes it in its own fold). A refused `rt.started` step leaves the calls in flight:
each ends `LOST` at its count. A refused tick step that emitted a go leaves the call queued: it goes at a later tick.

T560b changes `outcall.h` (module state, not in a lock; size 1,688 becomes 1,624):

```c
enum {
    OUTCALL_QUEUE_START_BY_S = 5,
    OUTCALL_QUEUE_LOST_AFTER_S = 15,
    OUTCALL_QUEUE_WAIT_MAX_S = 35,
    OUTCALL_QUEUE_HOLD_MAX_S = 3600,
    OUTCALL_QUEUE_BUDGET_DEFAULT_MS = 10000,
    OUTCALL_QUEUE_US_PER_MS = 1000,
    OUTCALL_QUEUE_US_PER_S = 1000000
};

typedef struct {
    outcall_want want;
    uint64_t go_seq;
    uint32_t lost_left_s;
    uint32_t hold_s;
    uint8_t phase;
    uint8_t attempts;
    uint8_t repeat;
    uint8_t fresh;
    uint8_t reserved[4];
} outcall_slot;

typedef struct {
    uint32_t hold_left_s;
    uint8_t fresh;
    uint8_t reserved[3];
} outcall_service;
```

`outcall_calls` keeps its fields and order (`starts`, `count`, `refused`, `strays`, `reserved`, `services`, `slots`).
`start_by_us` and `deadline_us` stay in the go and the request as stamps for people; no module and no driver decides
by them after T560b and T550 (the driver's start-by and exchange deadline are its monotonic clock, 4.3).

### 3.9 Front's kinds (`systems/demo_front/mcp/catalog/mcp_catalog.h`, T562a, ruling Y1)

Front's `mcp` subsystem is scope 1 of the sample's system 3 (`demo_front`). Its catalog has no entries of its own and
lists the ten library catalogs in the order of 7.1, so the kind of each library entry is 4096 plus its place in that
list. The merged header (`MCP_LIBRARY_COUNT` 10, `MCP_ENTRY_COUNT` 46) and its README are the truth:

| Kinds | Entries | Library |
|---|---|---|
| 4096 | `clock.tick` | `clock` |
| 4097 to 4100 | `io.line`, `io.blob_part`, `io.blob_close`, `io.blob_stored` | `io` |
| 4101 to 4104 | `http.received`, `http.refused`, `http.closed`, `http.send` | `http` |
| 4105 to 4120 | `call.request_1` to `call.request_16` (`MCP_CALL_REQUEST_<n>` is 4104 + n) | `call` |
| 4121, 4122 | `call.asked`, `call.reply` | `call` |
| 4123 | `declare.row` | `declare` |
| 4124 | `endpoints.verdict` | `endpoints` |
| 4125 to 4128 | `caller.ask`, `caller.known`, `caller.gone`, `caller.refused` | `caller` |
| 4129, 4130 | `mcpserve.pending`, `mcpserve.resumed` | `mcpserve` |
| 4131 to 4135 | `signin.issuer`, `signin.keys_wanted`, `signin.fetch_now`, `signin.fetch_status`, `signin.keys_fetched` | `signin` |
| 4136 to 4141 | `outcall.want`, `outcall.go`, `outcall.result`, `outcall.done`, `outcall.request`, `outcall.answered` | `outcall` |

The club's Front is built the same way by `port.md`; its numbers follow from the same order.

### 3.10 What a fold may know (the fourteenth pass's sweep)

A fold gets its own selector's part, the record's head and its payload (`ev_fold_fn`): no view (no `ev_view_system`,
`ev_view_base`, other selectors, scratch or blob), and the parts that earlier folds of the same record wrote, in
selector order. So **a fold never re-derives a decision that needs anything outside its own part and the record**.
What a decision needs, the part holds: the instance's own address is a field of the folded part set from the
instance's `initial` object (copied over the whole state at build and before every refold, `runtime.md` 6.6), and
the system declaration's wiring test checks it against the plan. A decision a handler and a fold must share is one
function of (part, record), and its state is one selector.

| Module | (1) Does a fold need the view, another selector, scratch or a blob? | (2) A decision over selectors written by different folds of one record? | (3) Relies on fold order? | Change |
|---|---|---|---|---|
| `endpoints.table` | yes: rule 2 needed `ev_view_system` and `ev_view_base` | yes: rows, menu and texts | yes: the texts fold needed spans the menu fold rewrote | one selector, one fold, `own` from `initial` (3.4); T533d, T556, T562b |
| `declare.rows` | yes: "verdicts of its own address" and the sent rows (Front's `declare.row` kind also receives other systems' rows) needed the view | no | no | one folded selector `declare.progress` with `own` from `initial`, beside the constant `declare.table` (2.6, 7.1); T557, T562b, T563d |
| `signin.check` | yes: `signin.keys` compared a fetch's issuer with the issuer `signin.fetch` folded into `signin.pace`, another instance's part | no | no | `signin.keys` folds `signin.issuer` into its own `issuer` (4.13); T559 |
| `mcpserve.serve` | no: `mcpserve.calls` folds `mcpserve.pending`, `mcpserve.resumed`, `http.send` with `last`, `http.closed`, `rt.step_refused` (by `origin_seq`), `rt.started` and `clock.tick` from their payloads and heads | no: one selector | no | the text said `mcpserve.reply` sets `due_us`; the fold of `clock.tick` does (3.6); T553 |
| `mcpserve.reply` | no fold; its handler reads `mcpserve.calls` | no | no | none |
| `call.unwrap_<n>` | no: the handler compares the envelope's address with its view (a handler may); `starts` comes from the payload of `rt.started` | no | no | none |
| `caller.directory` | no: `caller.emails` from `caller.known`, `caller.gone`, `rt.started` payloads | no: one selector | no | none |
| `http.route` | no fold; its handler reads `endpoints.table` | no | no | reads `endpoints.table`, takes `rows` |
| `outcall.queue` (3.8, 6.6, merged as T560) | no: the queue folds `outcall.want`, `outcall.go`, `outcall.result` (by `go_seq`), `outcall.done`, `rt.started` and `clock.tick`, all internal kinds of its own subsystem, so no address filter | no: one selector of the queue | no | none for AD1; AE1 and AE2 change it (3.8, 3.11; T560b) |
| `signin.fetch` | no: `signin.pace` folds `signin.issuer`, `signin.fetch_now`, `signin.fetch_status` (by `call == in_flight`), `outcall.go` (`go_seq`) from payloads and heads | no | no | none |
| `clock`, `io` | no module: entries only; the drivers push and take them | no | no | none |

### 3.11 Who opens and closes a conversation (ruling AE1, the fifteenth pass's sweep)

A refused step stores its input and folds it, and drops every output of the step (`runtime.md` decision 39, 9.4). So
a module opens and closes a conversation only in folds of records it emitted itself; the fold of an input records
only that the input was seen. An input may end a conversation only through such a mark, and only when the module
owes no output in answer to it (nothing can then be lost). Each waiting module carries
`a_refused_step_leaves_the_conversation_open`, in the shape `runtime.md` 4.8 item 11 gives it on the bench kit, and
each that forwards a request to another system handles the refusal routed back to it (ruling AE5,
`a_refusal_routed_back_is_answered`): `mcpserve` for the envelope and `caller.ask`, `declare.rows` for
`declare.row`.

| Module | Conversation | Opened by the fold of | Closed by the fold of | After a refused step | Change |
|---|---|---|---|---|---|
| `outcall.queue` | a call | `outcall.want` (the asker's record, dropped with its step) and, for each attempt, its own `outcall.go` | its own `outcall.done` | the call stays as it was; `lost_left_s` ends it `LOST` | 3.8, T560b |
| `mcpserve.serve`, `mcpserve.reply` | a client's call | its own `mcpserve.pending` (100 seconds left); its own `mcpserve.resumed` moves a parked call on | the subsystem's own `http.send` with `last` (from `mcpserve.reply`, `mcpserve.serve` or `http.route`); `http.closed` and `rt.started` only mark it gone: nothing is owed to a gone peer or a dead process | the call stays; the next tick answers it at its count, or the refusal mark (`rt.step_refused`, an input recorded) has it answered at the next tick | 3.6 (`left_s`), T553, T554 |
| `signin.fetch` | a key fetch | its own `signin.fetch_status {started}` | its own `signin.fetch_status {ended}`, emitted on the queue's `outcall.done`; `rt.started` no longer closes it: the queue's `UNKNOWN` done for the old call ends it like any done | the fetch stays in flight until the queue's done, which the queue owes exactly once | 4.13, T566 |
| `signin.check` | none: the key store is a fact taken from `signin.keys_fetched`; the limiter counts the lines its own decision writes | | | | none for AE1; its window counts ticks (4.13) and the store's age counts ticks (AF1, 3.7), T559 |
| `declare.rows` | a row awaiting its verdict | its own `declare.row` (60 seconds left) | the `endpoints.verdict` for its address, row and hash, recorded as seen (nothing is owed in answer to a verdict) | a row whose step in Front was refused is sent again at the next tick, from the routed refusal its fold marks (AE5); a verdict lost otherwise, when its 60 seconds reach 0 | 2.6, T557 |
| `endpoints.table` | none of its own: the table is a fact derived from the `declare.row` input, and the verdict is the answer owed to `declare.rows`, whose deadline asks again | | | the row is in the table and no verdict left; the row sent again is answered by rule 5, `ACCEPTED`, `generation` unchanged | none: T556 builds it as 3.4 has it |
| `caller.directory` | none: fold-only facts from `caller.known`, `caller.gone` | | | | none |
| `http.route` | none: no state | | | | none |
| `call.unwrap_<n>` | none: it re-emits the envelope in the same step; `starts` is recorded from `rt.started` | | | the envelope's step is refused whole and its refusal is routed back to Front (D26); an envelope it drops is answered by Front's call deadline (D5, AF2) | none: merged as T558 |
| `io` (no module); a blob stream's owner (the port's modules) | a stream awaiting `io.blob_stored` | its own `io.blob_close` (60 seconds left) | the record it emits in answer to `io.blob_stored`, or the answer recorded as seen when it emits none | the stream stays open until its count ends it "not stored" | 3.2; the port's tasks |

## 4. Public headers

Every header uses an include guard and nothing else of the preprocessor. The tables after each give the rules the
implementer copies into the module's `README.md`. The fields of a driver's state struct are private; the struct is
in the header so that it is a real type (as `evhost`), and users declare it `static`.

### 4.1 `lib/drv/loop/drvport.h` and `drvloop.h`

```c
#ifndef LIB_DRV_LOOP_DRVPORT_H
#define LIB_DRV_LOOP_DRVPORT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evhost/evhost.h"

typedef enum { DRV_PUSHED = 0, DRV_HELD, DRV_STOPPED } drv_push_rc;

typedef struct {
    uint32_t wait_ms;
    uint32_t away_ms;
    uint64_t starts;
    bool accept;
    bool low_space;
    uint8_t reserved[6];
} drv_turn;

typedef struct {
    void *self;
    bool (*take)(void *self, const evhost_delivery *delivery);
    uint32_t (*idle_ms)(const void *self);
    void (*turn)(void *self, const drv_turn *turn);
    bool (*busy)(const void *self);
} drv;

typedef struct {
    evhost *host;
    unsigned char *bytes;
    uint32_t capacity;
    uint32_t held_len;
    uint16_t held_system;
    uint16_t held_kind;
    bool holding;
    uint8_t reserved[3];
} drv_inlet;

typedef struct {
    uint16_t system;
    uint16_t kind;
    uint8_t driver;
    uint8_t reserved[3];
} drv_binding;

typedef struct {
    uint16_t system;
    uint16_t kind;
} drv_tick;

drv_push_rc drv_inlet_push(drv_inlet *inlet, const evhost_input *input);
drv_push_rc drv_inlet_retry(drv_inlet *inlet);
bool drv_inlet_holding(const drv_inlet *inlet);

#endif
```

```c
#ifndef LIB_DRV_LOOP_DRVLOOP_H
#define LIB_DRV_LOOP_DRVLOOP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"

enum { DRVLOOP_DRIVERS = 8, DRVLOOP_BINDINGS = 128, DRVLOOP_TICKS = 16, DRVLOOP_WAIT_MAX_MS = 1000 };

enum { DRVLOOP_RUN_STEPS = 64 };

typedef enum { DRVLOOP_OK = 0, DRVLOOP_ARG, DRVLOOP_HOST, DRVLOOP_DRIVER, DRVLOOP_LOW_SPACE } drvloop_rc;

typedef struct {
    evhost *host;
    ports_clock_t mono;
    const drv *drivers;
    const drv_binding *bindings;
    const drv_tick *ticks;
    uint8_t driver_count;
    uint8_t reserved;
    uint16_t binding_count;
    uint16_t tick_count;
    uint16_t reserved_count;
} drvloop_config;

typedef struct {
    drvloop_config config;
    drv drivers[DRVLOOP_DRIVERS];
    drv_binding bindings[DRVLOOP_BINDINGS];
    drv_tick ticks[DRVLOOP_TICKS];
    drv_inlet tick_inlets[DRVLOOP_TICKS];
    unsigned char tick_space[DRVLOOP_TICKS][16];
    uint64_t last_seq[EV_MAX_SYSTEMS];
    uint64_t turn_ended_ms[DRVLOOP_DRIVERS];
    int64_t next_tick_ms;
    uint32_t missed[DRVLOOP_TICKS];
    evhost_rc host_rc;
    bool stopped;
    bool low_space;
    bool work_left;
} drvloop;

bool drvloop_init(drvloop *loop, const drvloop_config *config);
bool drvloop_deliver(void *context, const evhost_delivery *delivery);
drvloop_rc drvloop_turn(drvloop *loop);
uint32_t drvloop_wait_ms(const drvloop *loop);

#endif
```

| Rule | Detail |
|---|---|
| `drv_inlet_push` | Maps `evhost_push`: `OK` is `DRV_PUSHED`; `FULL` copies the input into `bytes` (the driver gives a buffer of its largest input) and is `DRV_HELD`; anything else is `DRV_STOPPED` (a driver built a bad input: a defect; the loop stops). A driver calls `drv_inlet_retry` first in every turn and does nothing new while `drv_inlet_holding` is true (D22) |
| `drvloop_deliver` | The `evhost_deliver_fn` of the root's `evhost_outlet`, exactly as `runtime.md` 3.10 declares it. Within one run it drops a (system, `head.seq`) not above the last it delivered for that system; then it calls `take` of every driver bound to (system, `delivery->head.kind`) with the same `evhost_delivery`, `again` included; `rt.step_refused` is bound with kind 0. A `take` that returns false makes it return false (the host closes) |
| `drvloop_turn` | As merged (T546b; its README "The turn"): (1) ticks first, each binding through its own inlet, a held tick taking the new seconds before it is offered again; (2) every driver turns once in array order, the socket driver last with `wait_ms` = `drvloop_wait_ms` read right before its turn (0 while work is left, else the least `idle_ms`, the time to the next tick, at most 1,000); `away_ms` is the monotonic time since that driver's last turn ended (`turn_ended_ms`); `accept` is false while any driver reports `busy` (J8); `starts` is `evhost_starts`; `low_space` is the loop's as the previous turn left it; (3) `evhost_run` again while it answers `EVHOST_OK` and the turn's steps are below `DRVLOOP_RUN_STEPS` (64), `work_left` set when it stopped at the bound and cleared at `IDLE` or `LOW_SPACE`; any other result stops the loop (`DRVLOOP_HOST`); (4) `evhost_space_read`: `low_space` and `DRVLOOP_LOW_SPACE` when the run said `EVHOST_LOW_SPACE` or the reading is below the push mark |
| Low space | What each driver does while `low_space` is set (D34; set in the turn whose run said `EVHOST_LOW_SPACE` or whose reading is below the push mark, also with nothing ready): socket: accepts nothing, keeps reading requests in progress, and holds their pushes, which are `FULL` below `P`; HTTPS: starts no exchange; clock: a held tick gathers the seconds in `missed`; blobs: `blobs_put` refuses (`HTTPS_NO_ROOM`, outcome `TOO_LARGE`) and parts wait; console: prints what was delivered. Nothing is dropped. The root prints the alert (section 7.2) |
| Ticks | As merged (T546b): each tick binding has its own inlet and 16-byte buffer; a turn that finds `k` seconds due pushes one `clock.tick {missed = k - 1}` for a binding that holds nothing, and adds `k` to the `missed` of a held tick before offering it again; `missed` stops at `UINT32_MAX`. With the wall clock unsynced the tick is still pushed; its step's `time_us` is unknown and modules ignore it (G10) |

#### T546b: the loop's four faults, decided and merged

The implementer of T546 built 4.1 as written and found four ways the design misbehaves. Each was decided here and
T546b built them; the blocks above are the merged headers, and the loop's README is the full contract.

**1. Low space must be seen within one turn.** `evhost_run` answers `EVHOST_IDLE` before it compares free space
with the step mark whenever nothing is ready, and `evhost_push` answers `EVHOST_FULL` below the push mark exactly as
for a full inbox. So once every driver holds its input, nothing is ready, the loop sees `IDLE` and nobody learns of
the full disk (merged test `a_driver_push_below_the_push_mark_is_held_not_lost`). The cause is in the runtime's
contract, and the truth is the host's: an accessor of the figures it already keeps (`evhost_space_read`, merged
with T519d, below). After its
run the loop reads them; `low_space` is true, and the turn returns `DRVLOOP_LOW_SPACE`, when the run said
`EVHOST_LOW_SPACE` or the last reading is below the push mark `P`. That is the state in which every push is refused,
so the alert of 7.2 item 8 shows within the turn in which the disk filled, and clears in the first turn whose
reading is at or above `P`.

**2. Ticks do not wait for load.** Ticks are pushed first in every turn, before the drivers' turns, and each tick
binding holds its own tick in its own inlet, so a held tick of one system never holds another's. Room for a held
tick is made by the run, not reserved: the run of every turn takes at least one inbox input of every system that
has one (item 3), and in the next turn the held tick is offered before any driver retries. Guarantee: **a tick due
at second N is in its system's inbox at the latest at the start of the second loop turn that begins at or after
second N.** Turns begin at least once a second plus one turn's bounded work; an HTTPS exchange in its turn can add
its budget (at most 15 s), and the tick then carries the seconds in `missed`. A reserved inbox entry for the clock
would need a runtime change (the inbox has a count and a byte cap and knows no kinds) and is not needed. Every
input of this file is at least 8 bytes, the size of a tick, so a freed entry always has room for one.

**3. One turn's work is bounded.** A turn calls `evhost_run` with an `evhost_ran` and stops calling it at `IDLE`,
`LOW_SPACE`, a failure, or after the call that brings the steps of the turn to at least `DRVLOOP_RUN_STEPS` (64).
It then sets `work_left`, and `drvloop_wait_ms` is 0 while `work_left` is set, so the next turn starts at once,
with the clock and the drivers first. No system starves: the host takes systems round robin and continues from the
last one across groups, and a system with both a link record and an inbox input alternates them (`runtime.md` 9.1),
so in any 2 × 16 = 32 consecutive steps every ready system takes a step and one with an inbox input takes an input;
64 is twice that. A delivery that keeps pushing inputs whose steps emit the same outlet again now costs at most 64
steps a turn, after which the drivers and the clock run.

**4. Missed seconds (D18).** At most one tick per binding per turn: when a turn finds `k` seconds due for a binding
whose inlet holds nothing, it pushes one tick with `missed = k - 1`; while the binding holds a tick, the seconds
that pass are added to the held tick's `missed`. `missed` stops at `UINT32_MAX`. After a stall of an hour each
system gets one tick with `missed` 3,599, as today's server pushes one tick after a stall, and not an inbox-full of
ticks. Every deadline of this design is a count of seconds left, lowered by `1 + missed` at each tick (D18, ruling
AE2), so a late tick ends at once every deadline its seconds cover.

**5. Smaller points.** An outlet bound to no driver is a start finding, not a silent loss: after the open the root
checks that every outlet kind of every system other than `rt.step_refused` has a binding, and exits 1 with
`<program>: the outlet <system> <kind> has no driver` (7.2 step 4); `drvloop_deliver` still answers true for an
unbound `rt.step_refused` of a system no driver serves. A delivery with `seq` `UINT64_MAX` cannot happen: the host
numbers a system's records from 1, one by one, so no guard is added. The `wall` port is dropped from
`drvloop_config`: the loop never reads it, because a tick's time is the host's step stamp. `drvloop.away_ms[]` held
the moment each driver's last turn ended, which its name misstated; it becomes `turn_ended_ms[]`, and
`drv_turn.away_ms` stays "the time since that driver's last turn ended".

As merged, `drvloop.h` (the second block above) has the enum `DRVLOOP_RUN_STEPS` (64) after the first, no `wall`
port in `drvloop_config`, one inlet and one 16-byte buffer per tick binding (`tick_inlets`, `tick_space`),
`turn_ended_ms` in place of `away_ms`, and `work_left`; `drvport.h` did not change.

**The one deviation, accepted: held ticks go first inside a delivery.** Item 2's argument missed one path: a driver
whose `take` pushes again during the run refills, inside the same run, the inbox room the run just freed, so a held
tick still finds the inbox full at the next turn (the flood test: 598 of 600 ticks late with two flooded systems).
So `drvloop_deliver` offers every held tick again before it calls any driver's `take`, and the room a step makes
goes to the clock first. With that, item 2's guarantee holds as stated (merged tests
`a_tick_reaches_a_flooded_inbox_by_the_second_turn` and its variants for an inbox of one input and for two systems).

**The implementer's other choices, checked against the merged code and README, accepted.**

| Choice | As merged |
|---|---|
| The bound | The run stops after the `evhost_run` call that brings the turn's steps to 64 or more, so a turn runs at most 63 + `group_steps` steps |
| `work_left` | Set when the run stopped at the bound, cleared at `IDLE` or `LOW_SPACE`; it stays set through the next turn's driver turns, so the last driver gets `wait_ms` 0 there |
| `low_space` as a driver sees it | The previous turn's: it is computed after the run, and a push is checked against that same reading, so a driver's view agrees with whether its pushes are refused for space |
| Seconds into a held tick | Added to the held tick before it is offered again, so the tick that goes in carries them |
| Seconds while the process was down | Not ticked: the new loop starts a new schedule at its first turn, whose tick has `missed` 0; a module sees the gap in the step time and settles its waits at `rt.started` (D18, D37) |
| Held driver inputs after low space | The turn whose reading is at or above `P` clears `low_space`; the drivers' pushes held until then go in, in order, at their retries in the next turn |

**Limits, stated, each with its consequence.**

| Limit | Consequence |
|---|---|
| An inbox of one input that takes `clock.tick` | The tick takes it at every turn with a tick due, so a held driver input of that system goes in only at a turn with no tick due; under load whose turns last a second or more it waits. No system of this design has an inbox of one (7.3: the smallest is tally's 2); a driver holding there reports `idle_ms` 0, or the system declares two inputs |
| Many busy systems and several tick bindings in one | Within one turn's 64 steps the host takes systems round robin and a system with a routed backlog alternates routed records and inputs (`runtime.md` 9.1), so with `n` busy systems one gets at least `64 / n` steps and half of them inputs: with 16 busy systems 2 inputs a turn. A system with more than two tick bindings and a routed backlog can then have a tick late beyond the guarantee, by one turn per two bindings; its waits end that much later, never wrongly, since every deadline compares the tick step's time. The club has 4 systems, so a busy one gets at least 8 inputs a turn. Tick bindings are one per subsystem whose catalog lists `clock` (D9); 7.3 gives Outside one per sync subsystem (three) and `port.md` D23 says one per system: the port design settles the count (section 12), which must stay within `DRVLOOP_TICKS` (16) |
| A monotonic clock at `INT64_MAX` ms | A reading above counts as `INT64_MAX`; no second passes after it, so ticks stop (about 292 million years of uptime) |
| `missed` past `UINT32_MAX` | Saturates; the seconds beyond are not counted (a stall of 136 years) |
| An outlet that spins | A delivery whose `take` pushes an input whose step emits the same outlet again costs at most one bounded run a turn (`two_spinning_systems_both_make_progress`), but it keeps `work_left` set and grows the file until low space stops it. What bounds it in an application is the module rule of section 1 ("Rules for module authors"): a step that handles a driver's answer to an outlet never emits that outlet to repeat the same work; a repeat leaves in a `clock.tick` step. In this design `outcall.queue` repeats a failure only at most `attempts_max` (8) times and only in a later `clock.tick` step (3.8, 6.6 step 2); `signin.fetch` retries on its back-off (4.13); no other module emits an outlet from its answer's step. Each module task carries `an_answer_does_not_repeat_its_outlet` |

`evhost_space_read` and `evhost_space` are merged (T519d) in `lib/rt/evhost/evhost.h` as `runtime.md` 3.10 "The
space figures" gives them, and that text is the contract where this section's earlier wording differed (four
clarifications; none changes what T546b builds): a NULL `space` cannot be zeroed and is not, the call is only
false; `evhost_push` answers `EVHOST_FULL` for space only after its argument, kind and payload checks, so a bad
input is still refused as bad below the push mark; during redelivery and inside any `deliver` the call answers the
reading the push path uses, which at open is the one taken at open (9.5 step 7); and the floor `F` of 8.7 is not
reported, so 7.2's line names the free space `<free>`, not `<F>`.

### 4.2 `lib/drv/socket/socket.h`

```c
#ifndef LIB_DRV_SOCKET_SOCKET_H
#define LIB_DRV_SOCKET_SOCKET_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"
#include "lib/edge/access/access.h"
#include "lib/io/posix_listen/posix_listen.h"

enum {
    SOCK_CONNECTIONS = 4,
    SOCK_READ_BYTES = 77824,
    SOCK_EVENT_BYTES = 65504,
    SOCK_REQUEST_MS = 10000,
    SOCK_SEND_MS = 10000,
    SOCK_DRAIN_MS = 2000,
    SOCK_HOLD_MS = 110000
};

typedef enum {
    SOCK_CLOSED_SENT = 1,
    SOCK_CLOSED_PEER_GONE,
    SOCK_CLOSED_TIMEOUT,
    SOCK_CLOSED_UNKNOWN,
    SOCK_CLOSED_SEND_FAILED
} sock_closed_reason;

typedef struct {
    uint16_t system;
    uint16_t received_kind;
    uint16_t refused_kind;
    uint16_t closed_kind;
} sock_kinds;

typedef struct {
    evhost *host;
    plis_t *listener;
    ports_clock_t mono;
    ports_wall_t wall;
    edge_access_config edge;
    sock_kinds kinds;
} sock_config;

typedef struct {
    uint64_t conn;
    uint64_t request_seq;
    uint64_t socket_ms;
    uint64_t deadline_ms;
    uint32_t read_len;
    uint32_t send_len;
    uint32_t sent;
    uint8_t phase;
    uint8_t reserved[7];
    unsigned char read[SOCK_READ_BYTES];
    unsigned char send[SOCK_EVENT_BYTES];
} sock_connection;

typedef struct {
    sock_config config;
    drv_inlet inlet;
    unsigned char held[SOCK_EVENT_BYTES];
    unsigned char event[SOCK_EVENT_BYTES];
    sock_connection connections[SOCK_CONNECTIONS];
    uint64_t starts;
    uint32_t counter;
    uint32_t reserved;
} sock;

bool sock_init(sock *socket_driver, const sock_config *config);
bool sock_listen(sock *socket_driver, uint16_t *port);
drv sock_driver(sock *socket_driver);

#endif
```

| Rule | Detail |
|---|---|
| Accept | Only when a slot is free, `turn->accept` is true and no input is held. `conn = turn->starts << 32 | ++counter` |
| Read | Into the slot's 77,824-byte buffer (m2); after every read `edge_access_frame`. `EDGE_NEED_MORE`: read on until the request deadline. A full buffer before a frame is 413, as today (`APP_INBOX_CAP`). The deadline is 10 s of socket time: wall time minus `away_ms` |
| Push | `EDGE_RECEIVED` and `EDGE_REFUSED` push the event the edge wrote; then the read buffer and the event buffer are zeroed (every close path zeroes them too). `DRV_HELD`: the slot waits; nothing is read or accepted until the retry succeeds |
| Outlets | A delivery marked `again`: dropped, whatever its kind (the connection belonged to the process that died; M2). `http.send` for a `conn` of this start: append to the slot's send buffer, send within 10 s of socket time; after `last` close. For a `conn` of this start with no slot: dropped and counted in `dropped`, no notice (T549b below; as merged, T549 pushes `http.closed {UNKNOWN}` for a `last` part, a second notice for the request). `http.received` of this start: record its `delivery->head.seq` as the slot's `request_seq`. `rt.step_refused` whose head's `cause` is a slot's `request_seq`: send today's bare 500 and close (D26); a routed-back one (`cause` 0) is not the socket's |
| Close | After the last part (`SENT`), a failed send (`SEND_FAILED`), a peer reset before the answer (`PEER_GONE`), or 110 s of socket time after the push with no `last` (`TIMEOUT`, above the 100 s reply deadline); push `http.closed`. After a refused frame, drain up to 2 s before closing (as `clubd`). An end of file after a whole request is not `PEER_GONE` (half-close, m3) |
| Time | `away_ms` is subtracted from every deadline (J8); the edge gets the wall clock read once per frame attempt |

#### T549b: one notice per request, and a wait that leaves out the sockets the driver will not read

The socket driver is merged (T549) as this section gives it; `socket.h` is the block above, byte for byte, until
T549b. Compared with today's server over 31 cases at every split point, the only differences are 1.1's first two
(413 where today answers 400, 431 where today serves). Choices T549 made where the section was silent, now the
contract: close notices wait while an input is held and go in after it (state NOTICE), never dropped; a request
that fails before a whole frame (the read deadline, a read error, an end of stream) is closed silently and pushes
nothing, as today; the header's `sock_closed_reason` maps to the catalog's reasons by a table, since the orders
differ. The README of `lib/drv/socket` is the full contract.

Its implementer found two faults, decided here:

| Fault | Decision | Tests |
|---|---|---|
| A busy loop. `plis_wait` waits on the listener and every open socket; a socket the driver will not read in this turn but that is readable (a client that half-closed while it waits for its answer, a request's unread bytes while an input is held or while the HTTPS driver is busy) makes it return at once, so the loop turns without sleeping for up to the 110 s hold: right answers, a busy processor | `lib/io/posix_listen` gains `plis_wait_some(p, watch, timeout_ms)` (T567): as `plis_wait`, but over the listener only when `watch` has `PLIS_WATCH_LISTENER` and over each open connection whose bit `1u << conn` is set (bits of slots not open are ignored); with nothing to watch it sleeps the whole timeout through one `wait_readable` call with `n` 0 (`poll` with no descriptors waits the timeout; the libc table passes `n` through as it is). The seam's lower bound for `n` becomes 0 for this call only; `plis_wait` and every other call keep their contract, so no old caller changes (D28). The socket driver (T549b) then waits on the listener only when it may accept, and on a socket only in a state it reads in this turn (READING when it may read, WAITING without the peer's end, DRAINING); the writable wait stays as merged | T567: `wait_some_watches_only_the_chosen`, `wait_some_with_nothing_sleeps_the_timeout`, `wait_some_ignores_the_bit_of_a_free_slot`, `wait_some_checks_its_arguments` (no seam call), on the real seam `wait_some_leaves_out_a_half_closed_socket`; every merged test of `plis_wait` unchanged. T549b, on the simulated listener of `socket_kit`, whose network counts each wait that returns before its timeout with nothing for the driver to do: `a_half_closed_client_does_not_spin_the_loop`, `unread_bytes_while_an_input_is_held_do_not_spin_the_loop`, `unread_bytes_while_the_https_driver_is_busy_do_not_spin_the_loop` (at most one such wait per change of state); the fuzz target checks that count and keeps its 100 ms charge only as a guard |
| A second notice. A part sent after `last` finds no slot and pushes `http.closed {UNKNOWN}` for a request that already got its notice | A request gets at most one `http.closed`. Every `conn` a module can name came from a record the driver pushed in this start, and each such connection pushes exactly one notice when it closes; so a part for a `conn` of this start with no slot is always late, and it is dropped and counted: `sock`'s last field `reserved` becomes `uint32_t dropped` (saturating; same size and place), read by tests, no event. `SOCK_CLOSED_UNKNOWN` and the catalog's `UNKNOWN` 5 stay (an enum and a range only grow) and are never written; the rule "Outlets" above is corrected. A module that wants to know whether its answer went out reads the one notice, as before | T549b: `a_part_after_last_pushes_no_second_notice`, `a_part_for_a_closed_conn_is_counted`, `every_pushed_request_gets_exactly_one_notice` (the fuzz target's check, its inputs now with late parts and parts for closed conns); a merged test that pins `UNKNOWN` for such a part changes to the count |

The header changes. T567 is merged (ruling AG2's exception; ruling AN1: the libc table's wait refused `n` 0 with
`EINVAL`, and now sleeps the timeout, one line of `src/sys.c`, test `wait_some_with_nothing_to_watch_sleeps_the_timeout`
on the real seam). In `lib/io/posix_listen/posix_listen.h`, after `plis_wait`, with its rules in the header's
comment beside `plis_wait`'s and the seam's `wait_readable` line saying `0 <= n` (0 only from `plis_wait_some`):

```c
enum { PLIS_WATCH_LISTENER = 1u << PLIS_MAX_CONN };

plis_rc_t plis_wait_some(plis_t *p, uint32_t watch, uint32_t timeout_ms);
```

In `lib/drv/socket/socket.h` (T549b), the last fields of `sock` become `uint32_t counter;` and `uint32_t dropped;`.
Every seam table that a test gives `plis_wait_some` answers `n` 0 as a wait of the timeout: `socket_kit`'s network
(T549b) and the simulated listener of `lib/sim/hostsim` (T561).

### 4.3 `lib/drv/https/https.h`

```c
#ifndef LIB_DRV_HTTPS_HTTPS_H
#define LIB_DRV_HTTPS_HTTPS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/blobs/blobs.h"
#include "lib/drv/loop/drvport.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/fmt/cred/cred.h"

enum {
    HTTPS_QUEUE = 8,
    HTTPS_BUDGET_DEFAULT_MS = 10000,
    HTTPS_BUDGET_MAX_MS = 15000,
    HTTPS_BODY_MAX = 1048576,
    HTTPS_INLINE_MAX = 65400,
    HTTPS_REQUEST_MAX = 65504,
    HTTPS_WORK_BYTES = 53248,
    HTTPS_SYSTEMS = 4
};

typedef enum {
    HTTPS_ANSWERED = 0,
    HTTPS_UNREACHABLE,
    HTTPS_TLS,
    HTTPS_TIMEOUT,
    HTTPS_TOO_LARGE,
    HTTPS_BAD_ANSWER,
    HTTPS_NO_SECRET,
    HTTPS_BUSY,
    HTTPS_NO_ROOM,
    HTTPS_AGAIN
} https_outcome;

typedef struct {
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t content_type;
    core_str_t authorization;
    core_str_t body;
} https_wire;

typedef struct {
    const https_wire *wire;
    uint64_t deadline_ms;
    unsigned char *answer;
    size_t capacity;
} https_exchange;

typedef struct {
    uint16_t status;
    uint8_t exchanged;
    uint8_t reserved;
    uint32_t retry_after_s;
    size_t body_len;
} https_reply;

typedef struct {
    void *context;
    https_outcome (*exchange)(void *context, const https_exchange *exchange, https_reply *reply);
} https_transport;

typedef struct {
    uint16_t system;
    uint16_t answered_kind;
    uint16_t stored_kind;
    uint16_t reserved;
} https_kinds;

typedef struct {
    evhost *host;
    https_transport transport;
    secrets *secrets;
    blobs *blobs;
    ports_clock_t mono;
    ports_wall_t wall;
    const https_kinds *kinds;
    uint16_t kind_count;
    uint16_t reserved[3];
} https_config;

typedef struct {
    uint16_t system;
    uint16_t reserved[3];
    uint32_t len;
    uint32_t used;
    unsigned char bytes[HTTPS_REQUEST_MAX];
} https_slot;

typedef struct {
    https_config config;
    drv_inlet inlet;
    unsigned char held[HTTPS_REQUEST_MAX];
    https_slot queue[HTTPS_QUEUE];
    unsigned char work[HTTPS_WORK_BYTES];
    unsigned char answer[HTTPS_BODY_MAX];
    cred_index index;
    uint64_t starts;
    uint16_t first;
    uint16_t count;
    uint32_t reserved;
} https;

bool https_init(https *https_driver, const https_config *config);
drv https_driver(https *https_driver);

#endif
```

| Rule | Detail |
|---|---|
| `take` | `outcall.request` delivered `again`: never sent; the driver pushes `outcall.answered {AGAIN, exchanged 1}`, which the codec reports as `UNKNOWN` (M2). Queue full: push `outcall.answered {BUSY, exchanged 0}` at once (a push inside `deliver` is allowed; if held, the request is answered on the next turn). Else copy into the queue |
| `busy` | True while the queue is not empty or an input is held; the socket driver then accepts nothing (J8) |
| `turn` | Retry a held input first. Then the oldest request. A request that waited 5 s or more of the driver's monotonic clock since its `take` (the start-by, ruling AE2), or a wall clock unsynced (certificates need it): `TIMEOUT`, `exchanged` 0, no exchange (J3). Fill the path, authorization and body templates with `cred_fill_forms` (4.11) with secrets bound to the request's host, each into its own region of `work` with its own limit: the path `CRED_PATH_MAX` (2,048) in 4,096 bytes, the authorization `CRED_AUTHORIZATION_MAX` (8,192) in 16,384, the body `CRED_BODY_MAX` (16,384) in 32,768 (twice the limit: the output and the fill's work area, 4.11), 53,248 in all. The lookup returns `secrets_for_host` or `secrets_taken` for the request's host, a view into the store. Any fill failure is `NO_SECRET` with no exchange (J13; "Fill failures" below). Then build the echo check's index from the values held for the host and the forms the fills marked ("Echo check"). One exchange with the deadline its start plus the budget on the monotonic clock (budget 0 is 10,000 ms, above 15,000 is 15,000); `start_by_us` and `deadline_us` are stamps for people and decide nothing. `exchanged` is 0 only when no byte of the request left the host; any doubt is 1 (tests `a_failed_connect_is_not_exchanged`, `a_failed_handshake_is_not_exchanged`, `a_write_failing_after_one_byte_is_exchanged`). Zero `work` (the filled request) after the exchange; then the echo check and "Answer". `cred_index_wipe` ends every turn that built the index, whatever its path |
| Echo check (rulings AB1 to AB4) | No byte of a secret the driver holds for the request's host, nor of a form it sent built from one, may reach an event or a blob. It replaces the whole-value search and the per-field shared-run check (X2) of earlier passes. **What is searched**: everything of the answer the driver would store. Without capture rules, the whole body, inline or bound for a blob, before `blobs_put`. With capture rules (the body itself is dropped), after `cred_capture` and before any `secrets_take`: every plain text it would return (`GIVEN` or `CUT`, as `plain_text` holds it, escapes as written) and the decimal literal of every `GIVEN` number (written on the stack and wiped). Nothing else of an answer is stored: `status` and `Retry-After` are numbers of at most 10 decimal digits, below the 12-digit minimum; captured values go to the store; the driver writes no text of its own into the event. **Searched for**: every value `secrets_for_host_at(store, host, p)` gives for `p` from 0 until it is empty (T547b: the configured secrets whose host line names the host, then the values captured from it), raw; and every span of the three filled outputs that `cred_fill_forms` marked as a secret form (4.11, AB2). **The rule**: the stored bytes share with one of them a run at least the minimum of the run's own class (12 decimal digits, 10 hex digits, 8 otherwise; X3), with `A` to `F` folded to `a` to `f` on both sides, in the bytes as stored and in their unescaped text (AB3). At these lengths a run of its alphabet matches by chance in a 1 MiB answer with a probability of about 10^-6 or less (2^20 / 95^8, 16^10, 10^12); a shorter one would (a 4-digit warehouse number inside any list of amounts). **How**: `cred_index` (4.11, T538h), built once per exchange after the fills (`cred_index_add` for each value and form, then `cred_index_seal`), searched with `cred_index_finds` for each stored text, wiped with `cred_index_wipe` before the turn ends |
| Index and bound | The index is the set of the windows of the held values and forms that a qualifying run must hold: an 8-byte window with a byte that is not a hex digit, a 10-byte window of hex digits with one of `a` to `f`, a 12-byte window of decimal digits. A shared run reaches the minimum of its own class exactly when it holds one of them: with a byte that is not a hex digit, the 8-window around that byte (the run has at least 8 bytes); else with a letter, the 10-window around the letter (a run of hex digits counts from 10); else it is all decimal and at least 12 long. So a lookup of every window of the stored text misses nothing and catches nothing shorter, and a value below its own minimum adds no window, as `cred_text_shares` skips it. Each window is its own key (the 8 folded bytes as a `uint64_t`, or the 40 bits of 10 hex digits or the value of 12 decimal digits with a tag bit), so a key found needs no second comparison. **Size**: a byte starts at most one window, so 32 values of 4,096 bytes give at most 131,072 windows, and the marked forms at most 26,624 (they are disjoint inside the three outputs of at most 2,048 + 8,192 + 16,384 bytes): 157,696, under `CRED_INDEX_WINDOWS` (163,840). The index is 1,310,736 bytes in the driver's object (`https.index`), static like `answer`; an index that would overflow fails closed (every search finds). **Work**: the build reads at most 157,696 bytes and heapsorts each region in place, below 6 million key comparisons and no allocation; the search does at each byte of a stored text at most one lookup in each of its two streams, a binary search of at most 18 key comparisons, so at most 36 per byte: for the largest body or blob (`HTTPS_BODY_MAX`, 1,048,576 bytes) at most 37,748,736, for the plain fields of one answer (at most 4 × 256 + 4 × 20 bytes) at most 39,744. The club's hosts hold 2 to 5 values of at most a few thousand bytes, so a few thousand windows and 12 comparisons a lookup. **Why per exchange and not kept per host**: every `secrets_take` and `secrets_forget` changes the store under it, and a stale index would miss a value captured since; a build costs less than the search of one large body; and windows of a secret then live only inside one turn. **What bounds the values of one host** (ruling Z2): the credentials file holds at most 48 keys (`CREDFILE_KEYS`, `SECRETS_KEYS`) and every secret sent to a host needs its own `<NAME>_HOSTS` line, which is a key too, so at most 24 configured secrets name a host; the captured values have 8 slots (`SECRETS_TAKEN`) for all hosts together: at most 32 |
| Unescaped text (AB3) | `cred_index_finds` reads a text in two streams in one call, without a copy: the bytes as stored, and their unescaped text, produced on the fly by a decoder that replaces every JSON escape wherever it stands (`\"`, `\\`, `\/`, `\b`, `\f`, `\n`, `\r`, `\t`, `\uXXXX` as UTF-8, a high and a low surrogate as one 4-byte sequence) and keeps every other byte, a malformed escape included, as it is. Its state is the last 12 bytes of the stream and at most 12 bytes of look-ahead, wiped before it returns. It is lexical, not a parse: it needs no valid JSON, so a body that is not JSON, or JSON broken half-way, is searched whole in both forms. `jpull` is not used: a walk stops at the first syntax error, after which the stored bytes could still hide an escaped echo, and it needs string scratch. A text without a backslash is read once. Cost: the unescaped stream is never longer than the text, so at most twice the work of the stored bytes. Hex case: both streams and every key fold `A` to `F` to `a` to `f` before a window is formed; in a run with a byte that is not a hex digit this also compares those six letters without regard to case, stricter than AB3 asks: a near copy of a secret that differs from it only in their case is refused, which costs the call, never a secret |
| On a hit (AB4) | Nothing of the answer is stored: no `blobs_put` (so no blob file and no `io.blob_stored`), no `secrets_take` (also of values `cred_capture` met in the same answer), and `answer` is zeroed. The driver pushes `outcall.answered` with `outcome` `HTTPS_BAD_ANSWER`, `exchanged` 1, the HTTP `status`, `retry_after_s` 0, `body_bytes` 0, `in_blob` 0, `captured` 0, `plain_count` 0 and no tail: the fact, and lengths of 0. The status is stored, since the record has a field for it; the answer's length is not (ruling AE3, narrowing AC2: `outcall.answered` has no field for a length that is not a part) and is on the operator line only, `https: <host>: answer refused (<n> bytes): it shares a run with a secret held for the host`, which names the service host and never a byte, a secret's name or which value matched (the index does not know). `outcall.queue` maps `BAD_ANSWER` to `OUTCALL_OUTCOME_BAD_ANSWER` (3.8), and the sync module's handler answers the asker as for today's unreadable answer (`port.md` 4.7), with no byte of the outside answer. The driver has no other cause for `HTTPS_BAD_ANSWER` |
| What stays open | Stated (AB, X1, X3). A secret shorter than its class minimum ("Short secrets"). A secret returned in pieces each shorter than the minimum, in one text, over several fields or over several answers. A secret the service itself transformed in a way the driver did not send (its base64, its percent or hex form, any other encoding): only JSON escapes and the case of hex letters are undone. A held secret that shares a public part with other values (a format's fixed header, a common prefix) refuses an answer that carries that part of another value: it costs the call, never a secret. Section 11.8 tells the port design |
| Short secrets | Decided: a configured secret shorter than its echo minimum is accepted, not refused. Today's club has two, `ICASH_WAREHOUSE` and `ICASH_USER`, short numbers that any answer listing amounts or identifiers can contain by chance, so searching for them would refuse ordinary answers, and refusing to load them would stop the club. The risk, stated: an answer that echoes such a value verbatim is stored. What stays searched: a form `cred_fill_forms` marks that holds the short value and reaches the minimum (the base64 of a group holding it); the icash signature built from it is a MAC, not a secret form (AB2), and is not searched; a plain field equal to a secret of the same answer is still refused by `cred_capture` (4.11). `secrets_load` names each such key on the operator line at start (4.4). A real key shorter than 8 bytes is a configuration the operator sees on that line. Tests: `lib/drv/secrets` `short_secret_loads_and_is_named` (merged: the line holds the key's name and none of its bytes); `lib/drv/https` `short_secret_is_not_searched_its_encoded_form_is` (an answer echoing a 4-digit warehouse number is pushed; one echoing 8 symbols of the base64 form of a group holding it stores nothing) |
| Answer | With capture rules (J2): run `cred_capture` on the body, then the echo check on the plain fields it returns; a hit ends the answer as "On a hit" says. Every secret rule met: store each value with `secrets_take` under the request's host and set `captured` to their number; any not met: store nothing, `captured` 0, and print the capture result code on the operator line. In both cases push `ANSWERED` with the status, `Retry-After` and the plain fields (`plain_count`, `plain_state`, `plain_number`, the texts as tail parts) and no body: everything else in the body is dropped. A body that is not one JSON object is `ANSWERED` with `captured` 0 and every plain field absent. Without capture rules: the echo check on the whole body first; then a body up to `HTTPS_INLINE_MAX` (65,400, the tail of `outcall.answered`) inline; larger up to `answer_max` (at most 1 MiB), or any size when `to_blob` is set, through `blobs_put` (which pushes `io.blob_stored` first) with `in_blob`; larger is `TOO_LARGE`. Zero `answer` |
| Fill failures | Every `cred_fill` failure (`CRED_NO_SECRET`, `CRED_MALFORMED` from a hex digit or UTF-8 check of a looked-up value or of the template, `CRED_TOO_LONG` of a value, an intermediate or the output) is the one outcome `NO_SECRET` in the event (`NOT_CONFIGURED` for the codec): a result code written into an event would tell a property of a secret (its length, that it is not hex). The precise code goes only to the operator line with the service host, the output (path, authorization or body) and the secret's name, never a value |
| Retry-After | Passed as received; `outcall.queue` caps it at 3,600 s |
| Transport | Production wraps `httpsx_exchange` as `clubd/src/main.c` does; it follows no redirect and returns no header but `Retry-After` |

**As merged (T550).** An independent model in its fuzz target catches each of eight guard mutations; 200,000 runs
take about 6 minutes. Now the contract: every wipe is `memset` through a volatile function pointer, the echo index
wiped whole with it; a capture value too long for its slot makes `cred` refuse the plain fields too; the header has
no fields for a slot's take time and its kind row, which `used` and `reserved[0]` carry; the production transport
cannot tell a failed connect from a failed write, so any failure after the connect call began reports `exchanged` 1
(the three `exchanged` tests of T550 run on the scripted transport); a plain number of at most 10 digits can never
match the 12-digit run rule, and the check stays.

### 4.4 `lib/drv/blobs/blobs.h` and `lib/drv/secrets/secrets.h`

```c
#ifndef LIB_DRV_BLOBS_BLOBS_H
#define LIB_DRV_BLOBS_BLOBS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"
#include "lib/mod/io/catalog/io_catalog.h"

enum {
    BLOBS_BYTES_MAX = 1048576,
    BLOBS_STREAMS = 8,
    BLOBS_PARTS_MAX = 1024,
    BLOBS_KINDS = 16,
    BLOBS_WINDOWS = 2,
    BLOBS_ANSWERS = 16,
    BLOBS_LISTING = 16,
    BLOBS_CHUNK_BYTES = 4096,
    BLOBS_FILE_MODE = 0600
};

enum { BLOBS_STREAM_IDLE_MS = 120000 };

typedef struct {
    uint16_t system;
    uint16_t part_kind;
    uint16_t close_kind;
    uint16_t stored_kind;
} blobs_kinds;

typedef struct {
    uint32_t next;
    uint32_t reserved;
    _Alignas(16) unsigned char content[BLOBS_WINDOWS][BLOBS_BYTES_MAX];
} blobs_windows;

typedef struct {
    evhost *host;
    ports_kfs_t files;
    const blobs_kinds *kinds;
    blobs_windows *windows;
    uint64_t keep_free_bytes;
    uint16_t kind_count;
    uint16_t reserved[3];
} blobs_config;

typedef struct {
    uint64_t stream;
    uint64_t received;
    uint32_t parts;
    uint32_t idle_ms;
    uint16_t system;
    uint8_t row;
    uint8_t state;
    uint32_t reserved;
} blobs_stream;

typedef struct {
    io_blob_stored record;
    uint16_t system;
    uint16_t kind;
    uint32_t reserved;
} blobs_pending;

typedef struct {
    blobs_config config;
    blobs_kinds kinds[BLOBS_KINDS];
    blobs_stream streams[BLOBS_STREAMS];
    blobs_pending pending[BLOBS_ANSWERS];
    drv_inlet inlet;
    _Alignas(8) unsigned char held[IO_BLOB_STORED_BYTES];
    uint32_t pending_first;
    uint32_t pending_count;
    bool ready;
    bool low_space;
    uint8_t reserved[6];
    ports_kfs_dirent_t listing[BLOBS_LISTING];
    unsigned char chunk[BLOBS_CHUNK_BYTES];
    _Alignas(16) unsigned char work[BLOBS_BYTES_MAX];
} blobs;

typedef struct {
    uint16_t system;
    uint16_t kind;
    uint8_t source;
    uint8_t reserved[3];
    uint64_t stream;
    const unsigned char *bytes;
    uint64_t len;
} blobs_put_request;

bool blobs_init(blobs *store, const blobs_config *config);
drv blobs_driver(blobs *store);
bool blobs_put(blobs *store, const blobs_put_request *put, unsigned char *hash);
const unsigned char *blobs_window(void *context, const unsigned char *hash, uint32_t *bytes);

#endif
```

```c
#ifndef LIB_DRV_SECRETS_SECRETS_H
#define LIB_DRV_SECRETS_SECRETS_H

#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/fmt/credfile/credfile.h"

typedef struct secrets_store secrets;

typedef enum { SECRETS_OK = 0, SECRETS_E_ARG, SECRETS_E_FILE, SECRETS_E_FULL, SECRETS_E_TOO_LONG } secrets_rc;

enum { SECRETS_KEYS = 48, SECRETS_NAME_MAX = 64, SECRETS_VALUE_MAX = 4096, SECRETS_TAKEN = 8, SECRETS_HOSTS = 4 };

secrets_rc secrets_load(secrets *store, ports_kfs_t dir, core_str_t file, core_buf_t *why);
core_str_t secrets_local(const secrets *store, core_str_t name);
core_str_t secrets_for_host(const secrets *store, core_str_t name, core_str_t host);
secrets_rc secrets_take(secrets *store, core_str_t name, core_str_t host, core_str_t value);
core_str_t secrets_taken(const secrets *store, core_str_t name, core_str_t host);
core_str_t secrets_for_host_at(const secrets *store, core_str_t host, uint16_t position);
void secrets_forget(secrets *store);

typedef struct {
    uint16_t name_len;
    uint16_t host_len;
    uint16_t value_len;
    uint16_t used;
    char name[SECRETS_NAME_MAX];
    char host[CREDFILE_HOST_MAX];
    char value[SECRETS_VALUE_MAX];
} secrets_slot;

struct secrets_store {
    char bytes[CREDFILE_BYTES];
    credfile index;
    secrets_slot slots[SECRETS_TAKEN];
};

_Static_assert(SECRETS_KEYS == CREDFILE_KEYS, "the store holds every key of a file");
_Static_assert(SECRETS_NAME_MAX == CREDFILE_KEY_MAX, "a secret's name is a key of the file");
_Static_assert(SECRETS_VALUE_MAX == CREDFILE_VALUE_MAX, "a secret's value is a value of the file");
_Static_assert(SECRETS_HOSTS == CREDFILE_HOSTS, "a secret has the hosts of its host line");
_Static_assert(SECRETS_VALUE_MAX <= UINT16_MAX && CREDFILE_HOST_MAX <= UINT16_MAX, "slot lengths fit 16 bits");

#endif
```

| Rule | Detail |
|---|---|
| Blob files | One file per blob in `<dir>/blobs`, named by the 64 hex digits of its hash, written with `replace` (mode 0600). Parts go to `part-<system as 4 hex>-<stream as 16 hex>` with `append_sync` (m8); `io.blob_close` hashes, replaces into the final name and removes the part file; at start every part file is removed. A blob that exists is never rewritten. `blobs_window` is the `evhost_blob_fn` the root installs with `evhost_set_blobs` before the open, and passes as `evreplay_config.blobs` to a verification replay (T548b, item 1 below). The driver's README is the full contract: the store path, the read rule, limits, start, "again", low space, a failing disk |
| Retention (ruling R) | A blob file is never removed while the event file holds a record that names its hash: replay must see the same window. Phase 2 removes no blob at all; a later removal must first prove no stored record names the hash |
| Parts delivered `again` | Ignored (M2; their staging file was removed at start), and nothing is pushed: no `io.blob_stored`. The owner ended its wait when it handled `rt.started` ("not stored", V2, 3.2) and may write the stream again |
| Windows | A window stays valid until two further `blobs_window` calls (`BLOBS_WINDOWS` 2, used in turn), so a handler may hold two at once and no more (item 6 below) |

#### T548b: the blob driver's contract, decided

The implementer of T548 built 4.4 and reported six defects in its contract. Each is decided here; T548b (section 10)
builds the driver's part, T530c the catalog's (3.2), and the runtime designer the engine's (item 6). All three are
merged; the `blobs.h` block that opens 4.4 is the merged header with T548b's changes (`BLOBS_STREAM_IDLE_MS`,
`blobs_stream.idle_ms`, `blobs_put_request.kind`, `blobs_window` of `evhost_blob_fn`'s type).

| Item | Decision | Tests (T548b unless named) |
|---|---|---|
| 1. `blobs_window` and `evhost_blob_fn` | Made to match: `blobs_window` takes `void *context`, a `blobs *`, so it is the `evhost_blob_fn` itself; the root passes `blobs_window` and the store to `evhost_set_blobs` and as `evreplay_config.blobs` (4.12), with no adapter in the root or in a verification replay. The function only reads; the windows stay in `blobs_config.windows` | `the_window_is_installed_without_an_adapter` (the fixture's `window_thunk` goes) |
| 2. Who asked for a put | The asker is the subsystem whose `io.blob_stored` kind the put names: `kind` is that kind in `system`, and it must be the `stored_kind` of one of the driver's rows for that system, else the put is false. The HTTPS driver passes the `stored_kind` of the `https_kinds` row of the `outcall.request` it answers (4.3), so the answer goes into the subsystem that asked, not into the system's first row | `a_put_answers_the_subsystem_that_asked`, `a_put_with_a_kind_of_no_row_is_refused` |
| 3. No hash in `io.blob_close` | Confirmed: the owner learns the hash only from `io.blob_stored`. A store is content-addressed, so wrong bytes can never sit under a name another stream expects. An owner that knows the hash it expects (it computed it, or it stores again after `rt.started` a blob an earlier answer named, V2) compares it with the answer's `hash`: equal is stored; different means its own bytes differ, and it treats the stream as not stored and counts it | the owner's task: `a_stored_hash_unlike_the_expected_is_not_stored` |
| 4. A failed store | Answered at once: `io.blob_stored` with `outcome` above 0 (T530c, 3.2) for every failure the driver knows (disk, limit, a refused part or close, an expired stream), pushed like any answer; silence stays only for what the driver cannot tie to an open stream (a part or close of a key not open, "again"). It costs no guarantee: the answer stays best effort, and the owner's deadline and `rt.started` rule stay for a lost one; the owner just stops waiting 60 s sooner. A put that fails stays `false` to its caller, which answers its own record (`HTTPS_NO_ROOM`, `TOO_LARGE`) | `each_known_failure_is_answered_at_once` (disk, size, parts, streams, a bad field, expiry), `a_part_of_a_key_not_open_is_answered_by_nothing` |
| 5. A stream never closed | A deadline in the driver: each open stream counts the `away_ms` of the driver's turns since its last part (`idle_ms`); at `BLOBS_STREAM_IDLE_MS` (120,000, twice the owner's 60 s wait, so no stream its owner still waits on is ended) the driver ends it: the staging file is removed, the slot freed, `EXPIRED` answered. A per-owner limit is not taken: it would still let one owner hold its share forever. A stream in writing across a low-space stall of two minutes is ended too; its owner writes it again | `a_stream_left_open_ends_after_120_s_and_its_slot_serves_another`, `a_stream_with_a_part_every_100_s_stays_open` |
| 6. Windows | `runtime.md` 3.8 "Blobs" and 3.10 (`evhost_set_blobs`) set no limit and no lifetime for a window: `window_bytes` and `spare_window` are the event file's link windows, not blob windows. So a handler that asks for a third blob reads, through the first window, the third blob's bytes: a defect, on the runtime's side, since only the step engine knows where a handler call begins and ends. Closed by the runtime (T517c, merged; ruling AC5): a handler call gets at most `EVSTEP_BLOB_WINDOWS` (2) windows, each valid until the call returns; a third request returns nothing and the engine refuses the step with `EV_REFUSED_BLOB_WINDOWS` (10), in the host, in replay and in the bench kit. The module rule of section 1 says the same: a handler holds at most two windows. T548b adds `_Static_assert(BLOBS_WINDOWS >= EVSTEP_BLOB_WINDOWS, ...)` | `a_handler_reads_two_windows_and_both_stay_right`; through the host: `a_third_window_refuses_the_step` |

The secrets holder:

| Rule | Detail |
|---|---|
| `secrets_load` | Today's file format, limits and refusal texts through `lib/fmt/credfile` (T536, merged). Its header (`credfile.h`: `CREDFILE_BYTES` 16,384, `CREDFILE_KEYS` 48, `CREDFILE_KEY_MAX` 64, `CREDFILE_VALUE_MAX` 4,096, `CREDFILE_HOSTS` 4, `CREDFILE_HOST_MAX` 253; `credfile_parse`, `credfile_value`, `credfile_hosts_of`, `credfile_forget`, `credfile_put_unreadable`, `credfile_put_too_large`) and its README's "File format", "Refusal texts" and "Host lines" are the contract: a key ending in `_HOSTS` is always a host line binding the secret named by the rest; 1 to 4 hosts split at `,`, each `keyset_issuer_host`'s rule (lower case, no port, scheme or trailing dot), none twice; the binding is checked after the whole file, so a host line may come before its secret, and one whose secret is missing refuses the file; a secret with no host line has no hosts. `SECRETS_KEYS`, `SECRETS_NAME_MAX`, `SECRETS_VALUE_MAX` and `SECRETS_HOSTS` equal the `CREDFILE_*` values, by `_Static_assert`; the driver reads the file, calls `credfile_parse`, keeps the bytes, and in `secrets_forget` wipes them itself and zeroes the index with `credfile_forget` (the library copies no value and wipes nothing of the caller's). A bound value shorter than the echo check's minimum (4.3: 8 bytes, 10 hex digits, 12 decimal digits) is loaded, not refused: the root prints one operator line per such key at start, `<program>: the secret <NAME> is shorter than the echo check's minimum; answers are not searched for it`, with the name and never the value ("Short secrets" in 4.3) |
| `secrets_local` | Values the host uses itself and never sends (`ACCESS_*`): only names without a `_HOSTS` line |
| `secrets_for_host` | The value only when `host` equals one of its bound hosts (exact, ASCII case ignored), else empty |
| Keys of a file | Host lines are keys of the file and count toward the 48, so a file holds at most 24 secrets that each have hosts, fewer with local and configuration keys. The club's file (today's `*_config.c` and `port.md` 4.7): 4 local `ACCESS_*`; 12 secrets sent to a host, each with a host line (viva `VIVA_MERCHANT_ID`, `VIVA_API_KEY`, `VIVA_ACCOUNT_CLIENT_ID`, `VIVA_ACCOUNT_CLIENT_SECRET`; icash `ICASH_KEY`, `ICASH_SECRET`, `ICASH_WAREHOUSE`, `ICASH_USER`; d1 `D1_TOKEN`, `D1_MANAGE_KEY`, and `D1_ACCOUNT`, `D1_DATABASE`, which the path template fills); 16 configuration values that are never sent (`VIVA_TILL_TERMINALS`, `VIVA_SALES_FROM`, six `ICASH_*` registers, pay types, tip items and start date, `D1_BRAND_1` to `D1_BRAND_8`). That is 32 values and 12 host lines, 44 keys of 48: enough, with 4 to spare. A connector that brings more than 4 keys (2 secrets with hosts and 2 values, say) needs `CREDFILE_KEYS` and `SECRETS_KEYS` raised together to 64 (the index grows from 592 to 784 bytes; the 49th-key text changes, a recorded departure from the old parser), or its configuration values out of the file |
| Taken secrets | A second namespace (J13): `secrets_take` stores a captured value for the host that sent it; `secrets_taken` returns it only for that host; a taken name never shadows a loaded one. A taken name is the capture rule's field path (`access_token`, `data.session_id`). Values up to 4,096 bytes (`CRED_VALUE_MAX`), 8 slots (B2). Memory only: after a restart a codec finds its session missing and logs in again |
| Passages (T547c, ruling BO) | A `<LABEL>_TAKEN_HOSTS` line whose `<LABEL>_TAKEN` is not a secret of the file is a passage: values captured from its first host may also be filled into requests to its further hosts (up to 3). A passage is one way and does not chain; a value taken at the asked host comes first (`secrets_taken_for_host`, which the HTTPS fill calls; `secrets_taken` stays exact). A file is refused when one host heads two passages or receives from two, so each host has at most one giver and no lookup depends on the order of takes. A passage widens nothing for a configured secret; captured and configured values stay apart. The echo search lists passed values. A reload forgets passages with the values. A file without passages behaves exactly as before. |

The secrets block above is the merged header (T547), with its include guard, includes and the store type; the blobs
block is unchanged (T548 builds it). Choices T547 made where this section was silent, now the contract: on success
`secrets_load` appends to `why` one line per short secret that has a host line, in file order (the root prints each
after `<program>: `); captured values are never evicted: a ninth new name and host is `SECRETS_E_FULL`, and the same
name and host replaces the old value after zeroing it; a capture refuses an empty host, a host over 253 bytes and one
with a byte outside 0x21 to 0x7E; every load first wipes the whole store, captured values included, and wipes again
on any failure; `secrets_take` refuses a value that lies inside the store, so a stored secret cannot be bound again
to another host through the library; every wipe is a store loop through a volatile pointer. This closes three
weaknesses of today's handling the owner was told of (`decisions.md`, 2026-12-02): any adapter reading any key,
credentials never wiped before exit, and a lookup with a NULL name reaching a comparison.

What the library cannot enforce is a rule of its two callers, each with the test that proves it:

| Rule | Who | Test |
|---|---|---|
| The HTTPS driver asks with the host it connects to: the lookup's host is the request's `host` part, the same bytes the transport connects to, sends as the TLS server name and writes as `Host`; no template writes a header, and the transport follows no redirect | `lib/drv/https` (T550) | `another_host_cannot_obtain_a_secret`: an answer `302` to another host makes no second exchange and the lookup log names only the request's host; a template naming a secret bound to another host is `NO_SECRET` with no exchange; the `Host` header and the server name are the request's host whatever the templates hold |
| No copy of a secret outside its span: the lookup returns views into the store; the fill writes only into the regions of `work`, zeroed after the exchange; the echo check's index holds windows of the held values and forms from its build to the end of the turn and is wiped on every path (`cred_index_wipe`); no view is kept across a `secrets_take`, `secrets_load` or `secrets_forget` (the index is built from views before the exchange, and "Answer" takes nothing before the check) | `lib/drv/https` (T550) | `no_secret_byte_outside_the_store_after_a_turn`: after a fill failure, an exchange, an echo hit and a capture, a scan of the driver's object (its `index` included), queue, `work` and `answer`, and a stack probe by the rule of section 8, finds no run of 8 bytes of any configured or captured value; `a_view_is_not_used_after_a_take` |
| `secrets_forget` at every exit once the store is loaded | `lib/drv/root` (T551, 7.2 step 2) | `the_store_is_zero_at_every_exit`: after a signal, a host failure (exit 3), each start failure after the load (exit 1) and a low-space wait ended by a signal, every byte of the store is zero at the exit hook |

`secrets_for_host_at` (T547b, merged; in the block above) gives the `position`-th secret held for `host`: first the
configured secrets whose host line names it, in the file order of their own lines, then the values taken from it, in
slot order; `{NULL, 0}` at the count and past it, for a NULL store and for an empty or NULL host. A view, with the
same lifetime as the others. The echo check walks it to build its index (4.3). Tests (merged):
`every_secret_for_a_host_is_listed_once_and_no_other`, `positions_past_the_end_are_empty`,
`a_take_or_a_load_changes_the_list`.

### 4.5 `lib/edge/access/access.h`

```c
#ifndef LIB_EDGE_ACCESS_ACCESS_H
#define LIB_EDGE_ACCESS_ACCESS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"

enum { EDGE_ORIGINS = 8, EDGE_HEADERS_MAX = 3328, EDGE_PATH_MAX = 256, EDGE_BODY_MAX = 61440 };

typedef enum { EDGE_NEED_MORE = 0, EDGE_RECEIVED, EDGE_REFUSED } edge_rc;

typedef const signin_store *(*edge_keys_fn)(void *context);
typedef const endpoints_rows *(*edge_endpoints_fn)(void *context);

typedef struct {
    edge_keys_fn keys;
    void *keys_context;
    edge_endpoints_fn endpoints;
    void *endpoints_context;
    core_str_t issuer;
    core_str_t audience;
    core_str_t reader_client_id;
    core_str_t origins[EDGE_ORIGINS];
    uint8_t origin_count;
    uint8_t mode;
    uint8_t reserved[6];
} edge_access_config;

typedef struct {
    unsigned char *bytes;
    uint32_t len;
    uint32_t capacity;
    int64_t now_utc;
    bool now_known;
    bool peer_done;
    uint8_t reserved[6];
} edge_frame;

typedef struct {
    unsigned char *event;
    uint32_t capacity;
    uint32_t len;
} edge_out;

edge_rc edge_access_frame(const edge_access_config *config, edge_frame *frame, uint64_t conn, edge_out *out);

#endif
```

`edge_access_frame` frames with `httpsrv_parse` in `frame->bytes`. A framing failure, a full buffer or `peer_done`
before a frame is `EDGE_REFUSED` with reason 1 and today's status. Then, in today's order: the wall clock unknown is
reason 2 (503, the token is not checked); the token is checked with `edgetoken_run` (below) on the store `config->keys` returns, with `config->issuer` and
`config->audience` (J5; the issuer match is the check's, U2); in enforce mode a forged token is reason 3; then origin (4) by
`httproute_origin`. Then `httproute_match` with the path and method code against `config->endpoints`' rows: no match
is reason 5, `ENDPOINT`, stored with the path and no body. The answers keep one order, the edge's reasons and
`http.route`'s statuses alike: framing statuses (400, 411, 413, 431, 501, 505), then 503 for an unreadable clock,
then 403 for a forged token, then 403 for the origin, then 404 for the path, then 405 for the method (D21). The first
that applies wins; a request past all six is served by its row. Anything refused is written as `http.refused` with no
other request byte (J9); the rest as `http.received` with the path, the `kid`, the email or claim as D11 says, the
three MCP header values and the decoded body. The endpoints reader returns the state `evhost_state` gives for Front's
`endpoints.rows`, read in the socket driver's turn like the keys. Before it returns, the token bytes in
`frame->bytes` are zeroed. The keys reader returns the state `evhost_state` gives for Front's `signin.keys`; the
socket driver calls the edge only in its turn, never inside a step.

**The edge writes `headers` (ruling Z1, T545b).** For each of the three MCP headers the edge sets its bit of
`http_received.headers` (3.1) exactly when `httpsrv_header` found the line, that is when the value view has a
pointer, whatever its length, and writes the value as the part, 0 bytes for an empty one. As merged (T545) the
edge wrote the lengths only, so a present and empty header read as absent; T545b closes that.

Choices T545 made where this section was silent, compared with today's server over 1,744 requests (only differences
1 and 2 of 1.1 show at the edge), now the contract: a `mode` other than 2 (log) counts as enforce; an internal
failure of the edge writes `http.refused` with status 500 and an all-zero check block; the frame is untouched on
`EDGE_NEED_MORE`; a keys reader that returns no store gives verdict 1 (`E_ARG`) where today gives 9 (`E_INTERNAL`),
both "uncheckable"; an empty log-mode `email` claim is no claim (4.8's first difference for the owner). The edge
decides only whether a request matches an endpoint row, as today's path does, and never reads the row's `serve`;
`mcpserve.serve` takes only rows whose `serve` is 1 (D33).

`lib/edge/tokencheck/tokencheck.h` (T544, merged; ruling U1), whose one caller is the edge:

```c
#ifndef LIB_EDGE_TOKENCHECK_TOKENCHECK_H
#define LIB_EDGE_TOKENCHECK_TOKENCHECK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/claims/claims.h"
#include "lib/fmt/keyset/keyset.h"
#include "lib/io/rs256/rs256.h"
#include "lib/mod/signin/catalog/signin_catalog.h"

enum {
    EDGETOKEN_SKEW_S = 60,
    EDGETOKEN_KEYS_MAX_AGE_S = 86400,
    EDGETOKEN_EMAIL_BYTES = 255,
    EDGETOKEN_CLIENT_ID_BYTES = 129,
    EDGETOKEN_AUDIENCE_MAX = 128,
    EDGETOKEN_ISSUER_MAX = 8 + KEYSET_HOST_MAX,
    EDGETOKEN_SIGNATURE_MAX = RS256_MODULUS_MAX_BYTES,
    EDGETOKEN_SCRATCH_BYTES = CLAIMS_SCRATCH_BYTES + EDGETOKEN_SIGNATURE_MAX + RS256_WORK_BYTES
};

typedef enum {
    EDGETOKEN_OK = 0,
    EDGETOKEN_E_ARG = 1,
    EDGETOKEN_E_CLOCK = 2,
    EDGETOKEN_E_SHAPE = 3,
    EDGETOKEN_E_ALG = 4,
    EDGETOKEN_E_NO_KEYS = 5,
    EDGETOKEN_E_KID_BAD = 6,
    EDGETOKEN_E_KID_UNKNOWN = 7,
    EDGETOKEN_E_SIGNATURE = 8,
    EDGETOKEN_E_INTERNAL = 9,
    EDGETOKEN_E_ISSUER = 10,
    EDGETOKEN_E_AUDIENCE = 11,
    EDGETOKEN_E_TIMES = 12,
    EDGETOKEN_E_NOT_YET = 13,
    EDGETOKEN_E_EXPIRED = 14,
    EDGETOKEN_E_EMAIL = 15
} edgetoken_verdict_t;

typedef enum {
    EDGETOKEN_PASS = 0,
    EDGETOKEN_FORGED = 1,
    EDGETOKEN_UNCHECKABLE = 2,
    EDGETOKEN_STALE = 3,
    EDGETOKEN_NO_EMAIL = 4
} edgetoken_class_t;

enum { EDGETOKEN_HAS_EXP = 1, EDGETOKEN_HAS_NBF = 2 };

typedef enum {
    EDGETOKEN_IDENTITY_NONE = 0,
    EDGETOKEN_IDENTITY_EMAIL = 1,
    EDGETOKEN_IDENTITY_SERVICE = 2
} edgetoken_identity_t;

typedef struct {
    core_str_t issuer;
    core_str_t audience;
} edgetoken_config_t;

typedef struct {
    int64_t exp_utc;
    int64_t nbf_utc;
    uint16_t email_len;
    uint8_t kid_len;
    uint8_t times;
    char email[EDGETOKEN_EMAIL_BYTES];
    char kid[KEYSET_KID_BYTES + 1];
    uint8_t identity;
    uint8_t client_id_len;
    char client_id[EDGETOKEN_CLIENT_ID_BYTES];
} edgetoken_result_t;

typedef struct {
    core_str_t token;
    const signin_store *keys;
    const edgetoken_config_t *config;
    int64_t now_utc;
} edgetoken_input_t;

_Static_assert(offsetof(edgetoken_result_t, email) == 20, "edgetoken_result_t has no implicit padding");
_Static_assert(EDGETOKEN_EMAIL_BYTES <= 65535, "email_len fits 16 bits");
_Static_assert(EDGETOKEN_CLIENT_ID_BYTES <= 256, "client_id_len fits 8 bits");

bool edgetoken_config_ok(const edgetoken_config_t *config);

edgetoken_verdict_t edgetoken_run(const edgetoken_input_t *input, void *scratch, size_t scratch_cap,
                                  edgetoken_result_t *out);

edgetoken_class_t edgetoken_class(edgetoken_verdict_t verdict);

const char *edgetoken_word(edgetoken_verdict_t verdict);
#endif
```

| Rule | Detail |
|---|---|
| `edgetoken_run` | Today's `tokencheck` with the prefix `edgetoken_` and its seven parameters gathered in `edgetoken_input_t` (U1): the token, the `signin.keys` store the keys reader returns, the configuration (`issuer`, `audience`; `edgetoken_config_ok` is today's check of them) and the wall clock in whole seconds. A NULL `input`, `keys`, `config`, `scratch` or `out`, or a scratch below `EDGETOKEN_SCRATCH_BYTES`, is `E_ARG`; every other type, value, limit and the order of the checks are today's. `*out` is zeroed first; on `OK` it holds the identity with the email or the client id, never both, and on every other verdict no email. The scratch is left untouched when the clock is unknown (`E_CLOCK`), as today's code does; today's README says otherwise, and the code is the oracle (T544) |
| The issuer (U2) | A store whose `issuer_bytes` is above 253, or whose issuer is not byte-equal to the host `keyset_issuer_host` takes from `config->issuer` (lower case only, no case folding, as today's `keysync`), counts as empty: `E_NO_KEYS`. The edge has no issuer check of its own |
| The key age (U3 as ruling AF1 revises it; T544b) | `E_NO_KEYS` when the store's `age_known` is not 1 or its `age_s` is `EDGETOKEN_KEYS_MAX_AGE_S` (86,400) or more. The age is counted by Front's ticks from the fetch (3.7), so no wall-clock stamp is compared: a clock set back keeps no old key trusted and a clock set forward ends no trust early; `fetched_utc` is not read. Keys of unknown age are never trusted and keys no fetch renews expire after a day, as today; at exactly 86,400 s they are refused where today's code still trusted them for that second (AF1's "or more"). An age cannot be negative, so the question of keys stamped after `now_utc` (`decisions.md`) no longer arises. As merged (T544) the check compares `now_utc - fetched_utc` with 86,400 and refuses a `fetched_utc` of 0 or below; T544b replaces that. A token's own `exp` and `nbf` are absolute times by their nature and are still compared with `now_utc`; an unknown wall clock is still `E_CLOCK`, as today |
| One accepted difference (U4) | A stored record whose modulus is above 512 bytes is skipped by `keyset_find`, so its token is `E_KID_UNKNOWN` ("uncheckable") where today's code, whose store cannot hold such a record, would say "forged"; both refuse |
| Log mode | The check returns an email only on `OK`. The unchecked claim that log mode admits is taken by the edge (`lib/edge/access`, T545) from the token's payload when the verdict is not `OK`, as today's `caller.c` takes it, and stored as the `claim` part (D11) |
| Identity | `EDGETOKEN_IDENTITY_EMAIL` is `caller_check.identity` 1; `EDGETOKEN_IDENTITY_SERVICE` is 2 when `out->client_id` equals `config->reader_client_id` of the edge, else 3, as today's `take_service` decides |
| Numbers | The verdict (0 to 15), the class (0 to 4) and the `times` bits are stored in `caller_check` (3.1) and frozen; `edgetoken_class` of a value outside 0 to 15 is `FORGED`; `edgetoken_word` gives today's words and `unknown` for any other value |

`lib/fmt/httproute/httproute.h`, used by the edge and by `http.route`:

```c
#ifndef LIB_FMT_HTTPROUTE_HTTPROUTE_H
#define LIB_FMT_HTTPROUTE_HTTPROUTE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

typedef enum {
    HTTPROUTE_POST = 1,
    HTTPROUTE_GET,
    HTTPROUTE_HEAD,
    HTTPROUTE_PUT,
    HTTPROUTE_DELETE,
    HTTPROUTE_OPTIONS,
    HTTPROUTE_PATCH,
    HTTPROUTE_OTHER
} httproute_verb;

typedef enum { HTTPROUTE_SERVE = 0, HTTPROUTE_NO_PATH, HTTPROUTE_NO_VERB } httproute_rc;

enum { HTTPROUTE_ROWS_MAX = 8, HTTPROUTE_ORIGINS_MAX = 8, HTTPROUTE_PATH_MAX = 64 };

typedef struct {
    core_str_t path;
    uint8_t verbs;
    uint8_t serve;
    uint8_t reserved[6];
} httproute_row;

typedef struct {
    const httproute_row *rows;
    uint16_t count;
    uint8_t reserved[6];
} httproute_table;

uint8_t httproute_verb_of(core_str_t method);
bool httproute_origin(const core_str_t *origins, uint8_t count, core_str_t origin);
httproute_rc httproute_match(const httproute_table *table, core_str_t path, uint8_t verb, uint16_t *row);
bool httproute_write_bare(uint16_t status, uint8_t allow_verbs, core_buf_t *answer);
bool httproute_write_json(uint16_t status, core_str_t body, core_buf_t *answer);

#endif
```

The caps are D33's 8 endpoint rows, today's 8 `--origin` values (`CLUBD_ORIGINS_MAX`, `EDGE_ORIGINS`) and the
64-byte row path of 3.4. Above them the library fails closed: a table whose `count` is above `HTTPROUTE_ROWS_MAX`
holds no path (every request is `HTTPROUTE_NO_PATH`, 404); a row whose path is longer than `HTTPROUTE_PATH_MAX`
holds no path; `httproute_origin` with `count` above `HTTPROUTE_ORIGINS_MAX` refuses every origin (403), as it does
for `origins` NULL with a count. `endpoints.table` and `endpoints_route_table` never build such a table, and the
edge's `EDGE_ORIGINS` is the same 8, so only a broken caller reaches these cases.

| Function | What it does |
|---|---|
| `httproute_verb_of` | The code of a method token, case-sensitive: `POST` 1 to `PATCH` 7, anything else, an empty or an unreadable span 8 (`HTTPROUTE_OTHER`) |
| `httproute_origin` | True when the `Origin` value is absent or equals one of the list byte for byte |
| `httproute_match` | The first row whose path equals `path` byte for byte: `HTTPROUTE_SERVE` when its `verbs` has the bit `1 << (verb - 1)` for a code 1 to 7, else `HTTPROUTE_NO_VERB`; no row is `HTTPROUTE_NO_PATH` with `*row` `UINT16_MAX` |
| `httproute_write_bare` | Appends a bare answer: status line, `Allow` when `allow_verbs` names a method, `Content-Length: 0`, `Connection: close`, the empty line. 403, 404, 405, 500, 503, the framing statuses and MCP's bodiless 202 |
| `httproute_write_json` | Appends an answer with a body: `httpsrv_write_response(answer, status, &(httpsrv_hdr_t){Content-Type, application/json}, 1, body, false)`, so the status line, `Content-Type: application/json`, `Content-Length: <body.len>`, `Connection: close`, the empty line and the body, the bytes `route.c`'s `with_header` path writes today for an `mcp_out_t` with `has_body` (an empty body included) |

Both writers append all or nothing: false, with `answer` as it was, when the status cannot be written (outside 200
to 599, 204, 304) or the bytes do not fit. `mcpserve.serve` and `mcpserve.reply` answer with `httproute_write_json`
when `mcp_out_t.has_body`, else `httproute_write_bare(status, 0, ...)`, into the scratch's `answer`, then emit it as
`http.send` parts.

Code 8 is intended: it records in `http.received` and `http.refused` that the method was none of the seven, so a
request with such a method on a known path is refused with reason `ENDPOINT` and answered 405. Its bit names no
method: `endpoints.table` refuses a row with a bit above code 7 (3.4), `httproute_match` never serves code 8 and
`Allow` never lists it.

The edge takes the method token from the frame, because `httpsrv_req_t` keeps only its coarser `httpsrv_method_t`:
`httpsrv_parse` reads the request line from the frame's first byte, a non-empty run of token characters ended by
one space and then the target, so the token is `(core_str_t){(const char *)frame->bytes, (size_t)(req.target.ptr -
(const char *)frame->bytes) - 1}`, and the code is `httproute_verb_of` of it. The token is measured only after
`httpsrv_parse` returned `HTTPSRV_DONE`; a framing refusal (reason 1) carries `verb` 0, and every later reason
carries the code.

`httproute_match` compares the path byte for byte (as today's `route.c` compares `/mcp`); `HTTPROUTE_NO_PATH` is
404, `HTTPROUTE_NO_VERB` is 405 with `Allow:` listing the row's methods in code order (`Allow: POST` for `/mcp`, as
today). The edge, `http.route` and `mcpserve.serve` build the table from `endpoints.rows` with one function
of the `endpoints` catalog, `bool endpoints_route_table(const endpoints_rows *rows, httproute_row *row_space,
httproute_table *table)`, which checks `endpoint_count` and every `path_bytes` (D31); so all three match alike.

### 4.6 `lib/view/rows/rows.h`

The header below is the merged file, T541b's rendered-text calls included. T541b added the
`ROWS_TAG_SPACED` tag, the builder fields `shown`, `column` and `flat` in place of `reserved`, and the eight calls
after `rows_cents`.

```c
#ifndef LIB_VIEW_ROWS_ROWS_H
#define LIB_VIEW_ROWS_ROWS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/call/catalog/call_catalog.h"

enum {
    ROWS_TAIL_MAX = 65488,
    ROWS_TEXT_MAX = 32768,
    ROWS_TAG_ROW = 1,
    ROWS_TAG_LITERAL = 2,
    ROWS_TAG_TEXT = 3,
    ROWS_TAG_UNSIGNED = 4,
    ROWS_TAG_SIGNED = 5,
    ROWS_TAG_CENTS = 6,
    ROWS_TAG_SPACED = 7,
    ROWS_TAG_MASKED = 8,
    ROWS_MASK_SPACE = 1,
    ROWS_MASK_QUESTION = 2
};

typedef enum { ROWS_RENDERED = 0, ROWS_MALFORMED, ROWS_TOO_LONG } rows_render_rc;

typedef struct {
    unsigned char *bytes;
    uint32_t capacity;
    uint32_t used;
    uint32_t shown;
    uint32_t column;
    uint16_t rows;
    bool counting;
    bool overflow;
    bool flat;
    uint8_t reserved[3];
} rows;

typedef void (*rows_fill_fn)(rows *builder, const void *subject);

typedef struct {
    rows_fill_fn fill;
    const void *subject;
    uint8_t is_error;
    uint8_t reserved[7];
} rows_reply;

void rows_begin(rows *builder, uint16_t shape);
void rows_literal(rows *builder, const char *literal);
void rows_text(rows *builder, uint8_t key, core_str_t text);
void rows_unsigned(rows *builder, uint8_t key, uint64_t value);
void rows_signed(rows *builder, uint8_t key, int64_t value);
void rows_cents(rows *builder, uint8_t key, int64_t cents);

void rows_text_spaced(rows *builder, uint8_t key, core_str_t text);
void rows_text_masked(rows *builder, uint8_t key, core_str_t text, uint8_t rule);
void rows_pad_to(rows *builder, uint32_t column);
void rows_unsigned_right(rows *builder, uint8_t key, uint64_t value, uint32_t end);
void rows_signed_right(rows *builder, uint8_t key, int64_t value, uint32_t end);
void rows_cents_right(rows *builder, uint8_t key, int64_t cents, uint32_t end);
uint32_t rows_shown(const rows *builder);
uint32_t rows_column(const rows *builder);
void rows_restore(rows *builder, const rows *mark);

uint32_t rows_prepare(const rows_reply *reply, uint64_t conn, call_reply *fixed);
void rows_fill(const rows_reply *reply, unsigned char *tail, uint32_t bytes);
rows_render_rc rows_render(const unsigned char *tail, uint32_t bytes, core_buf_t *text);

#endif
```

The wire form (T541's README is the contract) does not change for any item it defines: `ROW` then `shape` u16;
`LITERAL` then `len` u16 and bytes; `TEXT` then `key` u8, `len` u16 and bytes; `UNSIGNED`, `SIGNED`, `CENTS` then
`key` u8 and 8 bytes, all little-endian and unaligned; a tail written by T541's builder renders the same bytes after
T541b. One item is added: `SPACED` 7, laid out as `TEXT` (`key` u8, `len` u16, the bytes), which renders each byte
below 0x20 as a space and every other byte as it is (today's `resvtool_put_value` loop). It reproduces `resvtool` only, as T541b measured: `postool` and `caltool` also
show 0x7F as a space, and `shifttool` writes `?` where the others write a space; those three get tag 8 below. It is a cell kind and not a call that splits the text, because splitting costs up to 7
tail bytes for each control byte; the stored bytes are the value as given, so a later JSON renderer can choose. A
renderer built before T541b answers a tail holding tag 7 `ROWS_MALFORMED`; T541b merges before any view task.

Tag 8, decided in this pass for the three other copies: one more cell kind, not texts split into cells by hand,
because a split costs up to 7 tail bytes for each control byte and puts the same loop into three views.
`ROWS_TAG_MASKED` 8 is laid out as `TEXT` with one byte more (`key` u8, `rule` u8, `len` u16, the bytes) and is
written by `void rows_text_masked(rows *builder, uint8_t key, core_str_t text, uint8_t rule)`. Rule 1
(`ROWS_MASK_SPACE`) renders each byte below 0x20 and 0x7F as a space (`postool`, `caltool`); rule 2
(`ROWS_MASK_QUESTION`) renders as `?` exactly the bytes `shifttool` replaces; any other rule is `ROWS_MALFORMED`.
It costs 5 tail bytes over its text, and `shown` and `column` count its length as for `SPACED`. Task T541c added
it (merged, in the block above), with twin tests against the loops of `postool`, `caltool` and `shifttool`.

What the builder tracks (both passes alike, since both run the same `fill`):

| Field or call | Meaning |
|---|---|
| `shown` | rendered bytes so far: a literal, a text and a spaced text add their length, a number its digits and sign, cents their digits, sign and 3 |
| `column` | rendered bytes of the current line: set to the bytes after the last `\n` of a cell that holds one, else increased by the cell's width. Width is counted in bytes, as today's padding code counts it |
| `rows_shown`, `rows_column` | read them |
| `rows_pad_to(builder, column)` | writes spaces (one literal cell) until `column` is reached; nothing when the line is already there or past it |
| `rows_unsigned_right`, `rows_signed_right`, `rows_cents_right` | pad with spaces so that the number ends at column `end`, then write it as its cell (no padding when it is wider) |
| `rows_restore(builder, mark)` | the view copies the builder (`rows mark = *builder;`) before a line and restores `used`, `shown`, `column`, `rows` and `overflow` from it; `bytes`, `capacity`, `counting` and `flat` stay. In the filling pass bytes written past `used` are overwritten by the next cell or lie past the measured end |
| `flat` | set by `rows_fill` for a reply written flat (below) |

Choices T541b made where this section was silent, now the contract: a cell that does not fit still counts in
`shown` and `column`, so both passes measure alike; `rows_restore` in a flat builder sets `used` to 6 plus the
mark's `shown` and keeps `rows` at 1, so a mark from before the flat switch cannot cut into the flat head; a pad of
more than 65,535 spaces (the longest literal) sets `overflow`; the counting pass measures with capacity 2^32-1.

A view therefore writes today's patterns without a helper:

```c
static void close_view_pnl_line(rows *builder, const close_view_line *line) {
    rows_begin(builder, CLOSE_SHAPE_LINE);
    rows_text(builder, CLOSE_KEY_LABEL, line->label);
    rows_pad_to(builder, 35);
    rows_cents_right(builder, CLOSE_KEY_AMOUNT, line->cents, rows_column(builder) + 10);
    rows_literal(builder, "\n");
}

static void resv_view_fill_list(rows *builder, const void *subject) {
    const resv_view_list *list = subject;
    uint32_t index = list->offset;
    for (; index < list->count; index++) {
        rows mark = *builder;
        resv_view_line(builder, &list->items[index]);
        if (rows_shown(builder) > RESV_VIEW_BUDGET - 200) {
            rows_restore(builder, &mark);
            break;
        }
    }
    resv_view_more(builder, list, index);
}
```

Today's `closetool` pads the label to column 35 and right-aligns the figure in 10 columns after wherever the line
is, so a figure wider than its field pushes the next one right; an `end` relative to `rows_column` writes those
bytes, a fixed `end` (45) aligns to an absolute column instead and would not (T541b).

Overhead per cell, and why every text today's tools write fits: a row costs 3 tail bytes and renders nothing; a
literal 3 bytes over its text, a text or a spaced text 4, a number 10 bytes for at least 1 rendered byte. So the
overhead is bounded by the cell count, and the worst rows form of a 32,767-byte text is 32,767 one-digit numbers:
327,670 tail bytes, five times the 65,488-byte tail. Many-small-cell replies near the cap therefore need a rule, and
the builder applies it itself: `rows_prepare` measures both `used` and `shown`. When `used` is above
`ROWS_TAIL_MAX` but `shown` is at most 32,767 (today's effective limit, a text buffer of 32,768 holding 32,767
bytes), the reply is written **flat**: `rows_prepare` returns `6 + shown` with `rows` 1, and `rows_fill`, which
runs the counting pass again to know the form (the fill is deterministic), sets `flat`, writes one row of shape 0 and
one literal of `shown` bytes, and every cell then writes its rendered bytes into that literal; the tail is at most
32,773 bytes and renders the same text. Only a
reply whose text is above 32,767 bytes is flagged `overflow` (today's internal-failure answer, as today's tool
overflows its text). Keys and shapes are lost in a flat reply; the text renderer ignores them anyway. Test
`a_full_text_of_small_cells_is_written_flat`: 32,767 one-digit unsigned cells render the same text as written
cell by cell, the tail is 32,773 bytes; 32,768 cells set `overflow`; a 65,488-byte rows form stays cells.

Rules where T541's text was silent, now the contract (T541's README): a cell written before any `rows_begin` opens
a row of shape 0; a text above 32,767 rendered bytes is `ROWS_TOO_LONG` against a 32,768-byte buffer, as today's
`APP_TEXT_CAP`; a NULL reply makes `rows_prepare` set `overflow`; a fill that writes more or less than the measure
zeroes the whole tail, which then renders `ROWS_MALFORMED`; a tail above 65,488 bytes is `ROWS_MALFORMED`. A view
writes only `fill` functions and one handler per closing event; it keeps its tool's 24,000-byte budget and "more"
line as today (consistency 28) with `rows_shown` and `rows_restore`; the cap of the rows is a last resort.

### 4.7 `lib/view/declare/declare.h`

```c
#ifndef LIB_VIEW_DECLARE_DECLARE_H
#define LIB_VIEW_DECLARE_DECLARE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"

enum { DECLARE_READ_ONLY = 1, DECLARE_DESTRUCTIVE = 2, DECLARE_IDEMPOTENT = 4 };

typedef struct {
    const char *name;
    const char *title;
    const char *description;
    const char *schema;
    uint8_t annotations;
    uint8_t reserved[7];
} declare_tool;

typedef struct {
    const char *name;
    const char *title;
    const char *summary;
    uint16_t order;
    uint16_t reserved[3];
} declare_family;

typedef struct {
    const char *family;
    const char *name;
    const char *summary;
    const char *tool;
} declare_action;

typedef struct {
    const char *name;
    const char *version;
    const char *instructions;
    const char *service_email;
    const char *service_name;
    uint8_t has_directory;
    uint8_t reserved[7];
} declare_server;

typedef struct {
    const char *path;
    uint8_t verbs;
    uint8_t serve;
    uint16_t order;
    uint8_t reserved[4];
} declare_endpoint;

typedef struct {
    const declare_tool *tools;
    const declare_family *families;
    const declare_action *actions;
    const declare_server *server;
    const declare_endpoint *endpoints;
    uint16_t tool_count;
    uint16_t family_count;
    uint16_t action_count;
    uint16_t endpoint_count;
} declare_table;

typedef struct {
    uint8_t row_kind;
    uint8_t reserved;
    uint16_t row;
} declare_ref;

typedef struct {
    core_str_t texts[5];
    uint16_t order;
    uint8_t annotations;
    uint8_t has_directory;
    uint8_t verbs;
    uint8_t serve;
    uint16_t reserved;
} declare_view;

typedef enum {
    DECLARE_FINE = 0,
    DECLARE_E_COUNT,
    DECLARE_E_TEXT,
    DECLARE_E_WIRE,
    DECLARE_E_TWICE,
    DECLARE_E_SHARED,
    DECLARE_E_UNRUN
} declare_problem;

declare_problem declare_table_check(const declare_table *table);
uint32_t declare_wire_bytes(const declare_table *table, declare_ref ref);
uint32_t declare_wire_write(const declare_table *table, declare_ref ref, unsigned char *wire, uint32_t capacity);
bool declare_wire_read(const unsigned char *wire, uint32_t bytes, uint8_t row_kind, declare_view *view);
void declare_wire_hash(const unsigned char *wire, uint32_t bytes, unsigned char *hash);

enum { DECLARE_TABLES_MAX = 80 };

typedef struct {
    uint16_t first_table;
    uint16_t first_row;
    uint16_t second_table;
    uint16_t second_row;
} declare_clash;

declare_problem declare_tables_check(const declare_table *const *tables, uint16_t count, declare_clash *clash);

#endif
```

Annotations: `DECLARE_READ_ONLY` 1, `DESTRUCTIVE` 2, `IDEMPOTENT` 4 (the values of `MCP_TOOL_*`). The wire form of a
row is a 16-byte header followed by the strings without terminators, in the order of the struct. The header is five
little-endian `u16` lengths (a kind with fewer strings writes 0 for the rest: a tool has 4, a family 3, an action 4,
the server 5, an endpoint 1), then `u16 order` (family, endpoint), `u8 annotations` (tool), `u8 has_directory`
(server), `u8 verbs`, `u8 serve` (endpoint), each 0 where the kind has no such field (the fields of `declare_view`).
`declare_table_check` refuses (`DECLARE_E_TEXT`) a string above its `ENDPOINTS_*_MAX` cap (3.4) and a table above
`ENDPOINTS_TOOLS_MAX`, `ENDPOINTS_FAMILIES_MAX`, `ENDPOINTS_ACTIONS_MAX` or `ENDPOINTS_ROWS_MAX` rows
(`DECLARE_E_COUNT`), so it includes the `endpoints` catalog header; `DECLARE_E_WIRE` is a reserved field set,
annotations other than the five values `lib/fmt/mcp` accepts, or `has_directory` above 1, and `DECLARE_E_TWICE` a
name held twice. No row within the caps can pass `DECLARE_WIRE_MAX` (32,768; the largest is a tool at 24,784), so
that limit is a compile-time assertion over the caps in the merged code, not a result code (T542). A tool's name, title, description and schema are
byte for byte today's constants (K4). `declare_wire_hash` is SHA-256 (mbedTLS, as `lib/fmt/hmac` uses it). A tool's
index in `tools` is its `call_ticket.tool`; tables only grow. An endpoint row is the path string with `verbs`,
`serve` and `order` in the header; Front's table for the club and the sample is `{.path = "/mcp", .verbs = 1 <<
(HTTPROUTE_POST - 1), .serve = 1}`.

**Across the tables of an application (T542b; 3.4 point (a)).** `declare_table_check` sees one table. What only all
the tables together show is checked by one more call (T542b, merged; in the block above): `DECLARE_E_SHARED` and
`DECLARE_E_UNRUN` after `DECLARE_E_TWICE`, `DECLARE_TABLES_MAX`, `declare_clash` and `declare_tables_check`.

`tables` are every table of the application: each `declare.rows` instance's and Front's (at most 80: 16 systems of 5
subsystems). In order, the first that applies is returned and `*clash` names where (table index and row; the
`second_*` fields only for a pair, else equal to `first_*`): a NULL argument, `count` 0 or above
`DECLARE_TABLES_MAX`, or more than 160 tools in all, is `DECLARE_E_COUNT`; each table's own `declare_table_check`
problem, with `first_table` set; a tool name held by tools of two tables is `DECLARE_E_SHARED` (both tools);
`DECLARE_E_UNRUN` when an action's `tool` names a tool no table declares (the action), or a tool is named by no
action or by two (the tool, and the second action). Retired rows (an empty name) are skipped. Names compare byte for
byte, as the endpoint table compares them. This is the check today's start makes over one registry
(`famvalid.c`'s `every_tool_runs_once`), which the endpoint table cannot make because rows of other systems arrive
in any order. Tests: `a_tool_in_two_tables_is_shared` (in the first and the last of 80 tables too),
`an_action_naming_no_tool_is_unrun`, `a_tool_no_action_runs_is_unrun`, `a_tool_two_actions_run_is_unrun`,
`a_retired_tool_is_skipped`, `the_problem_of_one_table_comes_first`, `a_club_sized_set_passes` (generated in the
test: 99 tools over 12 tables and Front's 15 families and 99 actions; a `lib/view` test may not read
`systems/club`), `counts_at_and_past_their_limits`.

### 4.8 `lib/view/caller/caller.h`

```c
#ifndef LIB_VIEW_CALLER_CALLER_H
#define LIB_VIEW_CALLER_CALLER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/http/catalog/http_catalog.h"

typedef enum {
    CALLER_ADMIT_NONE = 0,
    CALLER_ADMIT_FORGED,
    CALLER_ADMIT_REFUSED,
    CALLER_ADMIT_EMAIL,
    CALLER_ADMIT_SERVICE
} caller_admit_kind;

typedef struct {
    core_str_t kid;
    core_str_t email;
    core_str_t claim;
} caller_parts;

typedef struct {
    uint8_t kind;
    uint8_t reader;
    uint8_t reserved[6];
    core_str_t refusal;
    core_str_t email;
} caller_admission;

caller_admission caller_admit(const caller_check *check, const caller_parts *parts, core_str_t service_email);
bool caller_name(core_str_t email, bool reader, core_buf_t *name);
bool caller_email_equal(core_str_t left, core_str_t right);
bool caller_email_reserved(core_str_t email, core_str_t service_email);
const char *caller_refusal_text(uint8_t reason);
const char *caller_verdict_word(uint8_t verdict);

#endif
```

`caller_admit` is `app/src/access.c` `decide` and `admit_by_class` with their texts; T543's README decision table
is the contract. `check` NULL, `checked` not 1, `present` not 1, or `mode` not 1 (enforce) or 2 (log) is `NONE`
(`Refused: no signed-in caller. This server answers tool calls only for requests that pass its sign-in proxy.`);
in enforce mode `FORGED` (no text: today answers a bare 403), the refusal texts of `STALE`, `NO_EMAIL`,
`UNCHECKABLE`, another service and a reserved email, or the identity, which must be other than none for a pass
(m4); in log mode the verified email on `OK`, else the unchecked claim. `caller_name` writes the name `caller.c`
gives a new person (the local part of the email, or `Invoice reader` when `reader`), false when it does not fit 64
bytes. `caller_email_equal` is `people_email_equal` copied (ASCII case ignored). `caller_verdict_word` is today's
`tokencheck_word`, `unknown` for 16 to 255.

Choices T543 made where this section was silent, checked against today's code over 88,674 combinations, now the
contract:

- the class is computed from the verdict; a stored `verdict_class` that differs from it is "cannot check" in
  enforce mode and "no caller" in log mode;
- a reader token (identity 2) without a usable service email is `Refused: this service token is not allowed here.`;
  an email identity with an unreadable service email (NULL with a length) is "cannot check";
- `caller_refusal_text`: reason 0 (a server row without a directory) is `Refused: this server has no people list.`,
  reasons 1 to 3 are `caller.c`'s three texts, and every reason 4 to 255 is the "could not be added" text of
  reason 3, so a reason the library does not know still answers (ruling T3);
- `caller_name` appends the name to its buffer, all or nothing;
- two empty emails compare equal, as in `people_email_equal`, so `lib/mod/caller` refuses an empty email itself, as
  today's `people_by_email` does (test `an_empty_email_is_never_admitted`, T555);
- `caller_email_reserved` ignores ASCII case on both sides (today lowercases only the request's side).

Two differences from today, both failing closed and neither reachable with tokens today's checker produces, are
listed for the owner in `decisions.md` ("Open for the owner", 2026-12-02): in log mode a token whose email claim is
the empty string gets "no signed-in caller" (today: "the sign-in email cannot be used here"; the stored event cannot
tell an empty claim from a missing one), and in log mode a verdict value above 15 is refused (today it would be
admitted).

### 4.9 `lib/view/args/args.h` and the format readers (ruling K, port H13)

```c
#ifndef LIB_VIEW_ARGS_ARGS_H
#define LIB_VIEW_ARGS_ARGS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"

enum { ARGS_SHOWN_MAX = 64, ARGS_PREFIXED_MAX = 127 };

typedef enum {
    ARGS_ECHO_NONE = 0,
    ARGS_ECHO_RAW,
    ARGS_ECHO_MARK_CUT,
    ARGS_ECHO_KEEP_CONTROL,
    ARGS_ECHO_QUESTION,
    ARGS_ECHO_SPACE_DASH
} args_echo;

typedef enum { ARGS_GIVEN = 0, ARGS_ABSENT, ARGS_FAILED } args_rc;

typedef struct {
    const char *const *names;
    uint8_t count;
    uint8_t echo;
    uint8_t reserved[6];
    const char *before;
    const char *after;
} args_keys;

typedef struct {
    const char *name;
    const char *missing;
    const char *wrong;
    const char *bad;
    int64_t low;
    int64_t high;
} args_field;

typedef struct {
    const json_value_t *root;
    core_arena_t *arena;
    core_buf_t *text;
    int32_t today;
    bool failed;
    uint8_t reserved[3];
} args_reader;

bool args_open(args_reader *reader, core_arena_t *arena, core_str_t tail, core_buf_t *text);
bool args_known(args_reader *reader, const args_keys *keys);
bool args_known_in(args_reader *reader, const json_value_t *object, const args_keys *keys, core_str_t prefix);
const json_value_t *args_value(const args_reader *reader, const char *name);
args_rc args_presence(args_reader *reader, const args_field *field, const json_value_t **value);
args_rc args_bool(args_reader *reader, const args_field *field, bool *value);
args_rc args_u64(args_reader *reader, const args_field *field, uint64_t *value);
args_rc args_i64(args_reader *reader, const args_field *field, int64_t *value);
args_rc args_string(args_reader *reader, const args_field *field, core_str_t *value);
void args_fail(args_reader *reader, const char *text);
void args_fail_named(args_reader *reader, const char *name, const char *rest);
void args_put_shown(core_buf_t *text, core_str_t value, uint8_t echo);
bool args_failing(const args_reader *reader);

#endif
```

| Rule | Detail |
|---|---|
| `args_open` | Parses the `call.asked` tail with `json_parse` and `json_limits_default` into the ask module's scratch arena. It returns false and leaves the reader failing with no text when the tail is not JSON (a duplicate key, invalid UTF-8 and a too small arena included), when the root is not an object, or when the reader, arena or text is missing; `today` starts at 0. The tail was written by `json_write` from an object `mcp_handle` accepted, so a false return is a defect: the ask answers the internal-failure text of its module (`the change could not be recorded` or the module's equivalent) and counts it (D31) |
| `args_known` | Today's unknown-key check: the whole object in source order before any value; the first unknown key answers `before`, then the key shown by `echo`, then `after`. `ARGS_ECHO_NONE` shows no key (people, calendar, pos: the constant text per action is `before` alone). `args_known_in` does the same inside a nested object with a prefix (books' `lines[<i>].`): the prefix and key are cut to 127 bytes, then shown cut to 64 |
| Echo rules | The six rules of `arguments.md` section 2: `NONE`; `RAW` (sync: raw bytes cut to 64 at a UTF-8 boundary); `MARK_CUT` (feedback: cut to 64, bytes below 0x20 and 0x7F as `?`, `...` when cut); `KEEP_CONTROL` (money, cash: cut to 64, control bytes kept); `QUESTION` (notifications, bank, invoices, books, monthend, labour, shifts: cut to 64, `?` for control, no `...`); `SPACE_DASH` (reservations: cut to 64 and `...`, bytes below 0x20 as a space, 0x7F kept, an empty key as `-`). Every rule first cuts to 64 bytes and back over UTF-8 continuation bytes; `RAW` and `KEEP_CONTROL` write the same bytes; an `echo` outside the six shows nothing. `args_put_shown` is the same rule for values a text echoes |
| Fields | `missing` NULL means optional: an absent field is `ARGS_ABSENT` and the caller keeps its default; else `missing` is written and the result is `ARGS_FAILED`. `wrong` is the text for a wrong JSON type, `bad` for a value outside the format (`wrong` when NULL). `low` and `high` bound the readers that take a range, and the range is always checked (`INT64_MIN..INT64_MAX` takes any integer; `high < 0` takes no `args_u64` value); `args_string` and `args_bool` ignore it. A member whose value is `null` is given: the format reader sees its type (shifts' `pay_cents` reads it as "no pay", every other reader refuses it as a wrong type). A NULL field, field name or value pointer fails the reader with no text. `args_value` returns the member of that exact name or NULL, failing or not |
| Order | A reader does nothing once `failed` is set and returns `ARGS_FAILED`, so an ask is a straight sequence of calls in the old order and one check of `args_failing` at the end. A reader never writes when it passes |
| Texts | Every text is a constant of the ask module or built by `args_fail_named` (`<name>` then `rest`) and `args_put_shown`; a module that ends failures with `\n` adds it in its view, as today's `*_fail` functions do |
| `today` | The day of the step's time (D32), set by the ask before a reader that needs it (rule 4). With the step's time unknown, rule 4 fails as today's tool does when its clock read fails |
| Two JSON types | A reader of a format that accepts a string or a number (rules 12, 36, 37) takes both and its texts say so, as today; rule 51 (`argpick_series`) takes strings only, as today's code does (T540f) |
| Bounds | Every reader checks lengths and counts in code; nothing trusts a schema (D31) |

Each format reader has the shape `args_rc <reader>(args_reader *reader, const args_field *field, <value> *value)`.
A reader that resolves a reference against state returns the parsed reference (`args_ref {uint64_t number; core_str_t
name; uint8_t by_name; uint8_t reserved[7];}`, declared in `argpick.h`, since the merged `args.h` is frozen); the ask
looks it up in its own selector, as K5 says. The plain
validity functions take only the value.

| Rules (`arguments.md` 3.3) | Readers | Value | Library |
|---|---|---|---|
| 1, 2, 3, 4 | `argday_day_1970`, `argday_day_2000`, `argday_month`, `argday_month_started` | `int32_t` day or month index | `argday` |
| 20, 21 | `argday_clock_hm`, `argday_arrival` (accepts hours 00 to 99, as today; the late refusal is the module's) | `uint16_t` minutes | `argday` |
| 6, 7, 55 | `args_u64`, `args_i64`, `args_bool` | | `args` |
| 8, 9, 10, 11, 12 | `argnum_euro_7`, `argnum_euro_9`, `argnum_amount_12`, `argnum_cents_9`, `argnum_pos_price` | `int64_t` cents | `argnum` |
| 47, 48 | `argnum_vat_rate`, `argnum_daily_hours` | `uint16_t` hundredths, quarters | `argnum` |
| 5 | `argtext_uuid` | 16 bytes | `argtext` |
| 13, 14, 15, 16 | `argtext_printable`, `argtext_feedback_line`, `argtext_feedback_lines`, `argtext_bytes` | `core_str_t` | `argtext` |
| 17, 18, 19 | `argtext_person_name`, `argtext_person_email` (both trimmed), `argtext_position_name` | `core_str_t` | `argtext` |
| 36, 37, 39, 40 | `argtext_request_id`, `argtext_product_id`, `argtext_wallet_id`, `argtext_bank_ref`; `argtext_wallet_id_valid(core_str_t)` | `uint64_t` or `core_str_t` | `argtext` |
| 45, 46 | `argtext_language`, `argtext_drive_id` | `core_str_t` | `argtext` |
| 22, 23, 24, 25 | `argcode_iban_checked`, `argcode_iban_shape`, `argcode_compact_account`, `argcode_md5`; `argcode_iban_valid(core_str_t)` | `core_str_t` | `argcode` |
| 26, 27, 28, 29 | `argcode_eik_shape`, `argcode_eik_checked`, `argcode_vat`, `argcode_bic`; `argcode_eik_valid(core_str_t)` | `core_str_t` | `argcode` |
| 30, 31, 32, 44 | `argcode_device_code`, `argcode_account_label`, `argcode_device_label`, `argcode_currency` | `core_str_t` | `argcode` |
| 33, 34, 35, 38 | `argpick_shift_person`, `argpick_labour_person`, `argpick_payee`, `argpick_category` | `args_ref` | `argpick` |
| 41, 42, 43, 49, 50, 51 | `argpick_account`, `argpick_close_account`, `argpick_device`, `argpick_position`, `argpick_brand`, `argpick_series` | `args_ref` | `argpick` |
| 52, 53, 54 | `argpick_folded_word`, `argpick_ascii_word`, `argpick_exact_word` (with a word table) | `uint8_t` choice | `argpick` |
| 56, 57, 58, 59 | `argpick_pieces`, `argpick_amounts`, `argpick_figures`, `argpick_confidence` (with a key table) | pairs in the arena | `argpick` |
| 60, 61, 62 | `argpick_distinct_ids`, `argpick_records` (each record through `args_known_in`), `argpick_names` | arrays in the arena | `argpick` |

That is 62 rules, each with one reader; where today's copies of one idea differ (`arguments.md` 3.2), each copy
is its own reader under its own number. The format readers that take a table or a range pass it in `args_field`
(`low`, `high`) or in a table pointer of the reader's own struct, never a fifth parameter.

`lib/view/argcode/argcode.h` (T540e, merged), the readers of rules 22 to 32 and 44:

```c
#ifndef LIB_VIEW_ARGCODE_ARGCODE_H
#define LIB_VIEW_ARGCODE_ARGCODE_H

#include <stdbool.h>

#include "lib/base/core/str.h"
#include "lib/view/args/args.h"

enum {
    ARGCODE_IBAN_MIN = 15,
    ARGCODE_IBAN_MAX = 34,
    ARGCODE_ACCOUNT_TEXT_MAX = 42,
    ARGCODE_MD5_DIGITS = 32,
    ARGCODE_EIK_SHORT = 9,
    ARGCODE_EIK_LONG = 13,
    ARGCODE_VAT_MIN = 4,
    ARGCODE_VAT_MAX = 14,
    ARGCODE_BIC_SHORT = 8,
    ARGCODE_BIC_LONG = 11,
    ARGCODE_DEVICE_CODE_MAX = 16,
    ARGCODE_ACCOUNT_LABEL_MAX = 20,
    ARGCODE_DEVICE_LABEL_MAX = 16,
    ARGCODE_CURRENCY_BYTES = 3
};

args_rc argcode_iban_checked(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_iban_shape(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_compact_account(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_md5(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_eik_shape(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_eik_checked(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_vat(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_bic(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_device_code(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_account_label(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_device_label(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_currency(args_reader *reader, const args_field *field, core_str_t *value);
bool argcode_iban_valid(core_str_t text);
bool argcode_eik_valid(core_str_t text);

#endif
```

A correction clears a code with an empty value: rules 23, 26, 28 and 29 compact first (spaces removed, letters
upper-cased), and with `low` 0 an empty result (`""`, or only spaces) is given and returned empty, which
`invoices.correct` stores as "no code"; with `low` 1 (`submit_reading`) it is refused with the rule's text.
Rule 30 takes `""` with `low` 0 (`fiscal_memory`) and refuses it with `low` 1 (`serial`), as today. The
`argcode` README's table is the contract for each rule's accepted bytes and texts.

`lib/view/argpick/argpick.h` (T540f, merged), the readers of rules 33 to 35, 38, 41 to 43, 49 to 54 and 56 to 62,
with `args_ref`:

```c
#ifndef LIB_VIEW_ARGPICK_ARGPICK_H
#define LIB_VIEW_ARGPICK_ARGPICK_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/args/args.h"

enum {
    ARGPICK_UUID_BYTES = 16,
    ARGPICK_UUID_TEXT = 36,
    ARGPICK_ACCOUNT_TEXT_MAX = 20,
    ARGPICK_SMALL_ID_DIGITS = 3,
    ARGPICK_CATEGORY_DIGITS = 10,
    ARGPICK_WHOLE_DIGITS = 9,
    ARGPICK_CONFIDENCE_DIGITS = 19,
    ARGPICK_KEY_ID_DIGITS = 9,
    ARGPICK_UNIT_DIGITS = 9,
    ARGPICK_RATE_MOST = 2500
};

static const uint64_t ARGPICK_CATEGORY_KEY = 4294967296u;

typedef struct {
    uint64_t number;
    core_str_t name;
    uint8_t by_name;
    uint8_t reserved[7];
} args_ref;

typedef struct {
    const args_keys *words;
    const char *closing;
    uint8_t choice;
    uint8_t reserved[7];
} argpick_choice;

typedef struct {
    core_str_t key;
    int64_t amount;
    uint32_t number;
    uint8_t index;
    uint8_t reserved[3];
} argpick_pair;

typedef struct {
    const args_keys *keys;
    const char *amount_text;
    const char *rate_text;
    const argpick_pair *pairs;
    uint32_t used;
    uint8_t rates_from;
    uint8_t reserved[3];
} argpick_map;

typedef struct {
    uint32_t least;
    uint32_t most;
    const uint32_t *ids;
    uint32_t used;
    uint8_t reserved[4];
} argpick_ids;

typedef struct {
    const args_keys *keys;
    const char *record_text;
    const json_value_t *record;
    uint32_t least;
    uint32_t most;
    uint32_t next;
    uint32_t count;
} argpick_walk;

typedef struct {
    const args_keys *words;
    const uint8_t *chosen;
    uint32_t most;
    uint32_t used;
    uint8_t distinct;
    uint8_t reserved[7];
} argpick_list;

args_rc argpick_shift_person(args_reader *reader, const args_field *field, args_ref *value);
args_rc argpick_labour_person(args_reader *reader, const args_field *field, args_ref *value);
args_rc argpick_payee(args_reader *reader, const args_field *field, args_ref *value);
args_rc argpick_category(args_reader *reader, const args_field *field, args_ref *value);
args_rc argpick_account(args_reader *reader, const args_field *field, args_ref *value);
args_rc argpick_close_account(args_reader *reader, const args_field *field, args_ref *value);
args_rc argpick_device(args_reader *reader, const args_field *field, args_ref *value);
args_rc argpick_position(args_reader *reader, const args_field *field, args_ref *value);
args_rc argpick_brand(args_reader *reader, const args_field *field, args_ref *value);
args_rc argpick_series(args_reader *reader, const args_field *field, args_ref *value);
args_rc argpick_folded_word(args_reader *reader, const args_field *field, argpick_choice *value);
args_rc argpick_ascii_word(args_reader *reader, const args_field *field, argpick_choice *value);
args_rc argpick_exact_word(args_reader *reader, const args_field *field, argpick_choice *value);
args_rc argpick_pieces(args_reader *reader, const args_field *field, argpick_map *value);
args_rc argpick_amounts(args_reader *reader, const args_field *field, argpick_map *value);
args_rc argpick_figures(args_reader *reader, const args_field *field, argpick_map *value);
args_rc argpick_confidence(args_reader *reader, const args_field *field, argpick_map *value);
args_rc argpick_distinct_ids(args_reader *reader, const args_field *field, argpick_ids *value);
args_rc argpick_records(args_reader *reader, const args_field *field, argpick_walk *value);
args_rc argpick_names(args_reader *reader, const args_field *field, argpick_list *value);

#endif
```

What T540f fixed where this section was silent, now the contract: word and key tables are `const args_keys *`
inside each reader's value, at most 255 words; rule 61 (`argpick_records`) hands out one record per call, to keep
today's order of checks; category ids are `ARGPICK_CATEGORY_KEY` (2^32) plus the key; a full arena fails the
reader with no text, as in `args`. The books payee (rule 35) takes at most nine digits, so its range is
1..999,999,999, not the 1..1,000,000,000 `arguments.md` gives: today's maximum can never be reached, and the
reader keeps that. Kept as today, with the other known defects of today's code: month-end sends `"0"` and `"0007"`
to the label lookup, and a month-end device with an empty label matches `""`. The one deliberate difference is the
books account id, refused instead of wrapped (`decisions.md`, open for the owner).

### 4.10 `lib/fmt/mcpwrap/mcpwrap.h`

```c
#ifndef LIB_FMT_MCPWRAP_MCPWRAP_H
#define LIB_FMT_MCPWRAP_MCPWRAP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/mcp/mcp.h"

enum {
    MCPWRAP_TOOLSETS = 80,
    MCPWRAP_TOOLS = 160,
    MCPWRAP_FAMILIES = 24,
    MCPWRAP_ACTIONS = 192,
    MCPWRAP_ID_MAX = 256
};

typedef enum { MCPWRAP_ANSWERED = 0, MCPWRAP_CALL, MCPWRAP_FAILED } mcpwrap_rc;

typedef struct {
    core_arena_t *arena;
    core_buf_t *text;
    core_buf_t *body;
    core_buf_t *args;
    core_buf_t *id_text;
    mcp_out_t status;
    uint16_t toolset;
    uint16_t tool;
    uint16_t family;
    uint16_t action;
} mcpwrap_out;

typedef struct {
    uint8_t phase;
    uint8_t is_error;
    uint8_t captured;
    uint8_t failed;
    uint32_t reserved;
    core_str_t text;
    mcpwrap_out *out;
} mcpwrap_work;

typedef struct {
    mcp_server_t server;
    mcp_toolset_t toolsets[MCPWRAP_TOOLSETS];
    mcp_tool_t tools[MCPWRAP_TOOLS];
    mcp_family_t families[MCPWRAP_FAMILIES];
    mcp_action_t actions[MCPWRAP_ACTIONS];
    mcpwrap_work work;
} mcpwrap_server;

typedef struct {
    mcp_in_t headers;
    core_str_t id_text;
    uint16_t family;
    uint16_t action;
    uint8_t is_error;
    uint8_t failed;
    uint8_t reserved[2];
    core_str_t text;
} mcpwrap_reply;

void mcpwrap_bind(mcpwrap_server *server);
mcpwrap_rc mcpwrap_route(mcpwrap_server *server, const mcp_in_t *request, mcpwrap_out *out);
bool mcpwrap_answer(mcpwrap_server *server, const mcpwrap_reply *reply, mcpwrap_out *out);
bool mcpwrap_bad_id(mcpwrap_out *out);

#endif
```

| Rule | Detail |
|---|---|
| The server | `mcpserve` fills the arrays from `endpoints.menu`, with every string a view into `endpoints.texts` (3.4): the server row; one toolset per address, in (system, slot) order; in each, the served tools in `row` order; families in (`order`, `row`) order, each with its served actions in `row` order. Served means: an action whose family and tool are accepted, a family with at least one served action, a tool named by exactly one served action, so the view always passes `mcpi_server_valid` while rows still arrive, and equals today's server once every row is accepted. A side array maps each toolset and tool position back to its menu slot, which is what `mcpserve.pending.tool` stores. A span outside `used` or a count above its cap makes the view empty and the request gets today's internal-failure answer. Then `mcpserve` calls `mcpwrap_bind`, which points every tool's `call` and the `admit` hook at the wrapper's own functions with `work` as context. Strings point into the selector's state, valid for the step |
| `mcpwrap_route` | Runs `mcp_handle` on `request` with an admit hook that records toolset and tool and admits, and a tool function that `json_write`s the arguments into `out->args` and returns true. When no tool ran, the answer `mcp_handle` wrote is the answer (`MCPWRAP_ANSWERED`: every method but a resolved `tools/call`, every step 1 to 7 error, old names). When a tool ran, the family and action are found: `out->family` is the family's index in `server.families` and `out->action` the action's index within that family's `actions` (as `out->tool` is the tool's index in its toolset); the body is parsed again and its `id` written by `json_write` into a 258-byte stack buffer. An id above 256 bytes (`MCPWRAP_ID_MAX`) is answered by route itself with `mcpwrap_bad_id`'s bytes, `MCPWRAP_ANSWERED`; otherwise the id is copied into `out->id_text` and the body `mcp_handle` wrote is discarded: `MCPWRAP_CALL` |
| Header presence (ruling Z1) | No change to `mcpwrap`: `mcpwrap_route` takes the request's `mcp_in_t` and `mcpwrap_reply` holds one (`headers`), and both pass it to `mcp_handle`, which decides presence by a value's pointer (`era.c:13`); the answer pass tests the version header the same way (`mcpwrap_answer.c`, `version.ptr == NULL`). The caller builds each value from the record: bit set, `{pointer to the part, length}` (for an empty part a pointer to where the part would start, never NULL); bit clear, `{NULL, 0}`. `mcpserve.serve` builds it from `http.received`, `mcpserve.reply` from `mcpserve.pending` |
| `MCPWRAP_FAILED` | Route returns it, and answer returns false, with `out->status` `{500, false}` and an empty body, when `mcp_handle` returns false, any buffer overflows (the answer, the arguments, the id), an argument or buffer is not fresh, or a resolved call is on a view without families (the reply must name a family and an action; `mcpserve` always builds families, so in the application this case is unreachable). The caller answers it with today's bare 500 (`httproute_write_bare(500, 0, ...)`), as `route.c` does when `mcp_handle` fails |
| `mcpwrap_answer` | Parses `reply->id_text` (one JSON string or number) and builds in `out->args` `{"jsonrpc":"2.0","id":<id>,"method":"tools/call","params":{"name":"<family>","arguments":{"action":"<action>"}}}`, adding to `params` the member `"_meta":{"io.modelcontextprotocol/protocolVersion":"<the version header>","io.modelcontextprotocol/clientCapabilities":{}}` exactly when the stored `MCP-Protocol-Version` header is present and is not a legacy version (`2025-11-25`, `2025-06-18`, `2025-03-26`, `mcpi_version_legacy`). That is `mcp_handle`'s own era rule (`era.c` `mcpi_era_of`: modern when the header is present and not legacy), so the built request has the era of the client's: a legacy or header-less call gets no `_meta` and the legacy answer; a modern call (route admitted only `2026-07-28`, with `_meta` naming the same version, `docs/mcp-clients.md` "`_meta`, modern") gets the `_meta` modern admission requires (`meta_complete`: a version string equal to the header and a capabilities object; the capabilities are not read further, so `{}` answers as the client's object did). Then runs `mcp_handle` with the three stored header values, an admit hook that admits, and a tool function that writes `reply->text` and `is_error`, or returns false when `failed` (today's internal-failure answer). True only when `mcp_handle` answered and the tool ran; every byte of the answer is `mcp_handle`'s |
| Memory | Measured by T539 at the sizes of 2.7: the route of a 61,440-byte body holding one long argument needs 309,568 bytes of arena; a modern answer with a 256-byte id needs 4,240. Each pass rewinds the arena. The two passes use the arena one after the other, each rewinding it, so the answer pass has its own arena: its built request can be a little longer than the client's (an id whose control characters the client wrote shorter, `\n` against `\u000a`), and it is at most 195 bytes plus the id, family, action and version at their caps (256, 64, 64 and 3,328: 3,907 bytes, a dozen values), far below the route of a 61,440-byte body, so at the 1 MiB arena it cannot fail. A body of many small values needs about 180 arena bytes per value over the two parses and the rewrite, so a call of more than about 5,700 array elements gets today's 500 `-32603`, as today's server with the same 1 MiB arena does. The body buffer is today's 262,144 bytes (`APP_BODY_CAP`), so the largest answer (a 32,767-byte text of control bytes, each escaped to 6 bytes: about 196,700 bytes) is a 200 as today, not a bare 500 |
| `mcpwrap_bad_id` | The 400 `-32600` `Invalid Request` answer with id `null` for a `tools/call` whose id text is above 256 bytes (section 1.1 row 3), written with a copy of `mcp.c`'s error writer (about 20 lines) |
| Admission | `mcpserve` admits between the two passes (step 9 of `arguments.md` section 1): a refusal is answered by `mcpwrap_answer` with the refusal text and `is_error`, as `mcpi_write_text_result(c, true)` does today |
| Proof | A test runs every request of `lib/fmt/mcp/tests` and of the club parity corpus through `mcp_handle` with the old club server and through route, admit and answer, and compares the bytes (m10) |

### 4.11 `lib/fmt/cred/cred.h`

```c
#ifndef LIB_FMT_CRED_CRED_H
#define LIB_FMT_CRED_CRED_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    CRED_SEGMENTS = 32,
    CRED_DEPTH = 8,
    CRED_VALUE_MAX = 4096,
    CRED_AUTHORIZATION_MAX = 8192,
    CRED_PATH_MAX = 2048,
    CRED_BODY_MAX = 16384,
    CRED_RULES = 4,
    CRED_PLAIN_MAX = 4,
    CRED_PLAIN_TEXT_MAX = 256,
    CRED_RULE_NAME_MAX = 64,
    CRED_ECHO_MIN = 8,
    CRED_ECHO_HEX_MIN = 10,
    CRED_ECHO_DIGITS_MIN = 12
};

typedef enum {
    CRED_LITERAL = 1,
    CRED_SECRET,
    CRED_TAKEN,
    CRED_GROUP,
    CRED_HMAC_SHA256,
    CRED_BASE64,
    CRED_BASE64URL,
    CRED_HEX_DECODE,
    CRED_HEX_UPPER,
    CRED_TRUNCATE,
    CRED_JSON_STRING,
    CRED_PERCENT,
    CRED_PLAIN_NUMBER,
    CRED_PLAIN_TEXT
} cred_kind;

typedef enum { CRED_OK = 0, CRED_MALFORMED, CRED_NO_SECRET, CRED_TOO_LONG, CRED_NOT_FOUND, CRED_TWICE } cred_rc;

typedef enum { CRED_PLAIN_ABSENT = 0, CRED_PLAIN_GIVEN, CRED_PLAIN_CUT, CRED_PLAIN_REFUSED } cred_plain_state;

typedef struct {
    uint8_t kind;
    uint8_t operands;
    uint16_t bytes;
} cred_segment;

typedef core_str_t (*cred_lookup_fn)(const void *context, core_str_t name, bool taken);

typedef struct {
    cred_lookup_fn lookup;
    const void *context;
} cred_source;

typedef struct {
    core_buf_t *out;
    uint32_t most;
    uint8_t spans;
    uint8_t reserved[3];
    uint32_t span_start[CRED_SEGMENTS];
    uint32_t span_bytes[CRED_SEGMENTS];
} cred_filled;

typedef struct {
    core_str_t names[CRED_RULES];
    core_str_t values[CRED_RULES];
    core_str_t plain_names[CRED_PLAIN_MAX];
    core_str_t plain_text[CRED_PLAIN_MAX];
    uint64_t plain_number[CRED_PLAIN_MAX];
    uint8_t count;
    uint8_t plain_count;
    uint8_t plain_state[CRED_PLAIN_MAX];
    uint8_t reserved[2];
} cred_captured;

typedef struct {
    core_buf_t *out;
    uint32_t open[CRED_DEPTH];
    uint8_t depth;
    uint8_t segments;
    uint8_t reserved[6];
} cred_writer;

cred_rc cred_check(core_str_t template_bytes);
cred_rc cred_fill(core_str_t template_bytes, const cred_source *source, cred_filled *filled);
cred_rc cred_capture(core_str_t rules, core_str_t body, cred_captured *captured);
bool cred_text_shares(core_str_t text, core_str_t secret);

enum { CRED_INDEX_WINDOWS = 163840 };

typedef enum { CRED_INDEX_OPEN = 0, CRED_INDEX_SEALED, CRED_INDEX_FAILED } cred_index_state;

typedef struct {
    uint64_t windows[CRED_INDEX_WINDOWS];
    uint32_t mixed;
    uint32_t digits;
    uint8_t state;
    uint8_t reserved[7];
} cred_index;

cred_rc cred_fill_forms(core_str_t template_bytes, const cred_source *source, cred_filled *filled, uint32_t *forms);
void cred_index_add(cred_index *table, core_str_t value);
void cred_index_seal(cred_index *table);
bool cred_index_finds(const cred_index *table, core_str_t text);
void cred_index_wipe(cred_index *table);

void cred_put_literal(cred_writer *writer, core_str_t literal);
void cred_put_name(cred_writer *writer, uint8_t kind, core_str_t name);
void cred_put_plain(cred_writer *writer, uint8_t kind, uint32_t most, core_str_t name);
void cred_open(cred_writer *writer, uint8_t kind, uint16_t bytes);
void cred_close(cred_writer *writer);

#endif
```

Changes to the header T538 implemented, in order: the enum gains `CRED_VALUE_MAX`, `CRED_AUTHORIZATION_MAX`,
`CRED_PATH_MAX`, `CRED_BODY_MAX`, `CRED_PLAIN_MAX`, `CRED_PLAIN_TEXT_MAX`, `CRED_ECHO_MIN`, `CRED_ECHO_HEX_MIN` and
`CRED_ECHO_DIGITS_MIN`, loses `CRED_OUT_MAX`, and `CRED_DEPTH` is 8; `cred_kind` gains `CRED_PLAIN_NUMBER` (13) and
`CRED_PLAIN_TEXT` (14); `cred_plain_state` is new; `cred_filled` is new and `cred_fill` takes it in place of
`core_buf_t *out`; `cred_captured` gains `plain_names`, `plain_text`, `plain_number`, `plain_count`, `plain_state`
and its `reserved` is 2 bytes; `cred_writer`'s `open` holds `uint32_t` offsets and is used, `segments` is new and
`reserved` is 6 bytes; `cred_put_plain` is new. The header passes `tools/evlimits.py` (checked on a scratch copy).

| Rule | Detail |
|---|---|
| Wire | A template is a run of segments laid end to end, each a 4-byte header (`cred_segment`: `kind`, `operands`, `bytes` little-endian) and its payload. `LITERAL`: `bytes` bytes of text, any byte values. `SECRET`, `TAKEN`: a name of 1 to 64 bytes of `A-Z a-z 0-9 _ - .`. `PLAIN_NUMBER`, `PLAIN_TEXT` (capture rules only): `bytes` is 4 plus the name's length, the payload a little-endian `uint32_t most` and then the name. Every other kind is an operation on the `operands` segments that follow it, in prefix order: `GROUP` (1 or more) concatenates, `HMAC_SHA256` takes two (key, message), the encoders (`BASE64` with `=` padding, `BASE64URL` without, `HEX_DECODE` of an even run of hex digits of either case, `HEX_UPPER`, `JSON_STRING`, `PERCENT`) and `TRUNCATE` (to its first `bytes` bytes, 1 to 16,384; all of it when shorter) take one. The run itself concatenates, and an empty run is a valid template whose value is empty. At most 32 segments |
| Depth | The depth of an operation is the number of operations it lies inside, plus one: an operation in the top-level run has depth 1, its operand operation depth 2. Leaves add nothing. A template with an operation of depth above `CRED_DEPTH` (8) is malformed; equivalently, at most 8 operations are open at once while the template is read or written. The deepest real form, d1's manage token, has depth 5 (`JSON_STRING` 1, `BASE64URL` 2, `TRUNCATE` 3, `HMAC_SHA256` 4, `HEX_DECODE` 5); 8 leaves room for a `GROUP` and two encoders around any real form |
| Limits | Each output has its own limit, which the caller passes as `filled->most`: the path `CRED_PATH_MAX`, the authorization value `CRED_AUTHORIZATION_MAX`, the body `CRED_BODY_MAX` (the table below gives where each number comes from). Within one fill, every literal, every intermediate result and the value are at most `most`; every looked-up value and every captured secret is at most `CRED_VALUE_MAX`. Above any of them is `CRED_TOO_LONG` |
| Where | The path, the authorization value and the body of `outcall.request` are templates; a template of one `LITERAL` is a plain value. The capture rules are a run of `TAKEN` (secret) and `PLAIN_*` (plain) segments |
| `cred_fill` | Runs only in the HTTPS driver (4.3). The caller sets `filled->out` (an output buffer of twice `most`) and `most`; `cred_fill` runs `cred_check`, then asks the lookup for names in template order and stops at the first one missing (`CRED_NO_SECRET`). It appends the value to `out` after its current content; the free capacity of `out` is the work area (operands laid end to end, each operation replacing its operands with its result), and a shortage is `CRED_TOO_LONG`. On every return every byte of `out`'s storage after its content is zero, and on failure the content is the earlier content alone. Looked-up values are read where the lookup points; no copy of a secret or an intermediate stays in the module's stack beyond the one to three bytes an encoder is turning into symbols, which it zeroes before it returns |
| Spans | On success `filled` lists the spans of the value that carry secret material: for each `SECRET` or `TAKEN` leaf and each operation with a `SECRET` or `TAKEN` leaf beneath it, whose every enclosing operation is a `GROUP` or that sits in the top-level run (so its bytes lie unchanged and contiguous in the value; a `GROUP` under an encoder is not a span, its encoder's result is), its offset from the start of the value (`span_start`) and its length (`span_bytes`); `spans` counts them (at most 32). The driver's echo check (4.3) indexes the spans `cred_fill_forms` marks as secret forms (below). On failure `spans` is 0 |
| `cred_capture` | The rules are 0 to 4 `TAKEN` segments (secret fields) and 0 to 4 `PLAIN_NUMBER` or `PLAIN_TEXT` segments (plain fields), at least one rule, every name used once: a field is secret or plain, never both (`CRED_MALFORMED` otherwise). A name is the field's path: a key of the top-level object, or `<key>.<key>`, a key of the object that is the value of a top-level key (icash's `data.session_id`); keys holding `.` cannot be named. The body must be exactly one JSON object (strict UTF-8, nested at most 64 deep, nothing after it), read with `jpull` and no string scratch, so no byte of it is copied; else `CRED_MALFORMED` and nothing is captured. A secret field is met when its path names a key exactly once, written without escapes, whose value is a string of 1 to 4,096 bytes of 0x21 to 0x7E with no backslash; a key that decodes to the name through `\u00XX` escapes fails it. The result is `CRED_OK` only when every secret field is met; then `names[i]` and `values[i]` point into the rules and the body, in rule order, and `count` is their number; else (`CRED_NOT_FOUND`, `CRED_TWICE`, `CRED_MALFORMED`, `CRED_TOO_LONG`) `count` is 0 and every secret pointer is zero (J2) |
| Plain fields | Read whenever the body is one JSON object, whether or not the secret fields were met, in rule order into `plain_names`, `plain_state`, `plain_number` and `plain_text`; `plain_count` is the number of plain rules. `PLAIN_NUMBER` (`most` the largest value): a JSON number or string whose text is 1 to 20 ASCII digits and fits 64 bits (today's `viva_digits_u64` rule), at most `most`: `GIVEN` with `plain_number`. `PLAIN_TEXT` (`most` 1 to 256): a JSON string, as the bytes between its quotes with escapes as written, or a JSON number, as its literal: `GIVEN`, or `CUT` when longer than `most`, cut to `most` bytes and then back so that no UTF-8 sequence and no `\` escape is split; the codec decodes it with today's reader rules. `ABSENT`: no such key. `REFUSED`: a repeated key (or parent), a key written with an escape, another JSON type, a number outside its rule, or a value matching a secret. A plain value matches a secret of the same answer (ruling X1, T538e, one rule in place of the two earlier checks) when, after decoding its escapes, the whole value or the returned (cut) text equals the secret, or the returned text shares with the secret any run of consecutive bytes at least the echo minimum of the run's own class: 12 for a run of decimal digits, 10 for a run of hex digits not all decimal, 8 for any other run (X3). Equality stays a check of its own, since it also covers a secret shorter than its minimum. The value is compared with every string or number seen on a secret path of the rules, also when that secret rule failed (twice, or with a space); every plain field is refused when a secret path appears more than twice, or when a value on a secret path is longer than `CRED_VALUE_MAX` (4,096), so the search stays bounded and nothing is compared against a truncated secret (X3). Cost at the caps: at most 4 × 8 × 256 × 4,096 = 33,554,432 symbol comparisons for one answer. A refused or absent field has no value. Nothing else of the body is returned |
| What the checks leave | Stated and accepted (X1, X3). A secret shorter than the echo minimum: accepted, not searched (4.3 "Short secrets"); a plain value equal to it is still refused. A secret split over several fields in pieces each shorter than the minimum: returned, because no one field shares a run long enough. A text refused for a run that is not secret in itself (a date or a prefix the secret also holds): a lost diagnostic text, never a secret. Tests (merged): `cred_piece_test`, `cred_run_test` (each class at and below its minimum), the fuzz target's quadratic search |
| Secrets held by the driver (X2, AB1; T538g, T538h) | `cred_capture` sees only the secrets of its answer. For configured secrets and values captured from earlier answers the HTTPS driver builds a `cred_index` (below, T538h) and searches every byte it would store (4.3 "Echo check"). `cred_text_shares` (T538g, merged) stays as the one-text form of the same rule and an oracle of T538h's tests; the driver no longer calls it |
| Result codes | Never written into an event: the HTTPS driver maps every fill failure to `NO_SECRET` and every capture failure to `captured` 0, and prints the code on the operator line only (4.3) |

| Writer | A codec builds a template into its emit tail with a zeroed `cred_writer` whose `out` holds nothing but this template (the template starts at the buffer's first byte). `cred_put_literal`, `cred_put_name` (`SECRET` or `TAKEN`) and `cred_put_plain` (`PLAIN_NUMBER` or `PLAIN_TEXT`, with `most`) append a leaf; `cred_open(kind, bytes)` appends an operation header (`bytes` only for `TRUNCATE`) and records its offset in `open[depth]`; `cred_close` ends the innermost open operation and writes a `GROUP`'s operand count, which is 0 while it is open. `depth` is the number of open operations (0 to 8), `segments` the number written (0 to 32); `reserved` is zero. Every misuse (a bad name or kind, a literal above `CRED_BODY_MAX`, an operand too many, a close of an operation that lacks operands or of an empty group, a ninth open operation, a 33rd segment, a buffer that does not hold a template) sets `out`'s overflow flag and `depth` to 255; every later call does nothing. A template is finished when `out` has not overflowed and `depth` is 0; it then passes `cred_check`. Capture rules are written the same way |
| Zeroing outside | `hmac_sha256` of `lib/fmt/hmac` leaves its padded key block on its stack, and `url_pct_encode` of `lib/fmt/pct` its last `%XX` triple; T538c makes both wipe (section 10). `cred_capture` zeroes its `jpull` state (which holds up to 4 decoded bytes of a skipped string) before it returns. `lib/io/rs256` only verifies with public keys and holds no secret; `lib/fmt/jutf8` copies nothing; mbedTLS's SHA-256 contexts are wiped by `mbedtls_sha256_free` |

`cred_text_shares` (T538g, merged; in the block above): `text` is a plain value as `cred_captured.plain_text` holds it (the bytes between the quotes, escapes as written) or
a decimal literal, at most `CRED_PLAIN_TEXT_MAX` (256) bytes; `secret` is a secret's raw bytes. True when the decoded
text equals the secret, or shares with it a run at least the minimum of the run's class: the comparison
`cred_capture` runs for a secret of the same answer (X1, X3), on the same internal search. True also, failing
closed, for a text above 256 bytes, a secret above `CRED_VALUE_MAX`, or a NULL view with a length; false for an
empty secret. It copies no byte and wipes its table of offsets before it returns; at most 1,048,576 symbol
comparisons a call. Tests (merged): `text_shares_a_run_at_each_class_minimum`, `text_one_byte_below_each_class_minimum_shares_nothing`,
`text_equal_to_a_short_secret_is_refused`, `an_escaped_text_is_decoded_before_comparing`, `fails_closed_past_its_caps`,
`agrees_with_cred_capture`, `agrees_with_a_plain_quadratic_search`, the fuzz target `cred_text_shares_fuzz`, and the
stack probes `a_hit_leaves_no_copy_on_the_stack` and `a_miss_leaves_no_copy_on_the_stack` with their control. Since
rulings AB the HTTPS driver does not call it (4.3 "Echo check").

**The index of rulings AB1 to AB3 (task T538h, merged).** T538h added `CRED_INDEX_WINDOWS`, `cred_index_state`,
`cred_index`, `cred_fill_forms` and the four `cred_index_*` functions to `cred.h`, after `cred_text_shares` (the block
that opens 4.11).

It belongs in `lib/fmt/cred`, not in the driver's own code: it is the shared-run rule of X1 and X3 (the classes,
their minimums, the skip of a value below its own minimum) on another structure, and that rule keeps one home,
tested against the same oracle as `cred_text_shares`; it is pure (no I/O, clock or allocation), so it is fuzzed
alone; and `cred_fill_forms` must see the template's operations, which only this library reads. The driver holds
the memory and decides what to search.

| Rule | Detail |
|---|---|
| `cred_fill_forms` | `cred_fill`, which also sets `*forms`: bit `i` is set when span `i` is a secret form, that is a `SECRET` or `TAKEN` leaf, or the result of an encoder (`BASE64`, `BASE64URL`, `HEX_DECODE`, `HEX_UPPER`, `JSON_STRING`, `PERCENT`) or of `TRUNCATE` with a `SECRET` or `TAKEN` leaf beneath it that no `HMAC_SHA256` encloses. Not a form: a `GROUP` span (each of its operands that carries a secret is a span of its own, and its literals would add windows of public text such as `Bearer ` and a token's first byte), and a span whose every secret leaf lies inside an `HMAC_SHA256` (ruling AB2: a MAC is not a secret form). The mask is set during the fill, so it numbers the spans exactly as `filled` does (an empty span is never recorded). `cred_fill` becomes this call with a mask of its own that it drops; its behaviour does not change. On failure `*forms` is 0 and `spans` is 0; a NULL `forms` is `CRED_MALFORMED` |
| `cred_index_add`, `cred_index_seal` | A zeroed `cred_index` is empty and open (`CRED_INDEX_OPEN`). `cred_index_add` adds the windows of one value, with `A` to `F` folded to `a` to `f`: every 8-byte window holding a byte that is not a hex digit, as the 8 folded bytes read as a little-endian `uint64_t`, written from the front (`windows[mixed]`, then `mixed` grows); every 10-byte window of hex digits holding one of `a` to `f`, as bit 63 and the 40 bits of its digits, and every 12-byte window of decimal digits, as bit 62 and its value (below 10^12, so below 2^40), both written from the back (`windows[CRED_INDEX_WINDOWS - 1 - digits]`, then `digits` grows). A value shorter than 8 adds nothing. `cred_index_seal` sorts each region in place (heapsort: no allocation, at most about 2 n log2 n comparisons), drops repeated keys and sets `CRED_INDEX_SEALED`. An add to a sealed or failed index, a NULL view with a length, or a window past `mixed + digits == CRED_INDEX_WINDOWS` sets `CRED_INDEX_FAILED` |
| `cred_index_finds` | True when `text` holds a window of the index in either stream: the bytes as stored, and their unescaped text (4.3 "Unescaped text"), both folded as the keys are. At each byte of a stream it looks up at most one window ending there (an 8-window with a byte that is not a hex digit; else a 10-window of hex digits with one of `a` to `f`; else a 12-window of decimal digits): a binary search of at most 18 comparisons in one region. True also, failing closed, when the index is not sealed or has failed, or `text` is a NULL view with a length; false for an empty text, and without reading it for a sealed index with no key. A text without a backslash is read once. Its stream state (the last 12 bytes and the look-ahead of an escape) is wiped before it returns; it copies nothing else |
| `cred_index_wipe` | Zeroes every byte of the index through `cred_wipe`, so that it is empty and open again. The driver calls it at the end of every turn that built one |
| Equal to the rule | A shared run reaches the minimum of its own class exactly when it holds a window of the three kinds (4.3 "Index and bound"), so `cred_index_finds` is true exactly when the folded, unescaped text shares with an added value a run that `cred_text_shares` would judge by its run rule; a value below its own class minimum adds no window, as that rule skips it. Equality with a whole short value is not judged: for the driver that is the "Short secrets" decision of 4.3, and `cred_capture` still judges it for a secret of the same answer |

Tests (T538h): `index_finds_a_run_at_each_class_minimum` and `index_misses_one_byte_below` (8 bytes, 10 hex digits,
12 decimal digits; then 7, 9 and 11); `index_judges_a_run_by_its_own_class` (a 9-hex-digit run of a mixed value and
an 11-digit run are not found); `index_folds_hex_case` (an upper-case echo of a lower-case hex value, and the
reverse); `index_finds_an_escaped_echo` (`A`, `\/`, `\"` and a surrogate pair inside a run, in JSON and in a body
that is not JSON); `index_holds_at_most_one_window_per_byte`; `index_fails_closed` (unsealed, failed, full, an add
after the seal); `index_wipe_leaves_zero`; `index_agrees_with_cred_text_shares` (texts of at most 256 bytes without
a backslash or `A` to `F`, values at least their minimum); `fill_forms_marks_encoders_not_macs` (every template of the
table below: the viva Basic value marks its `BASE64` span, the icash signature and the d1 manage token mark none,
each icash `PERCENT` and each bearer's leaf is marked, no `GROUP` is); `fill_forms_agrees_with_fill` (output and
spans equal to `cred_fill` on every input of the fill fuzz target); the fuzz target `cred_index_fuzz` against an
independent quadratic search (its own plain unescape and fold, every pair of positions, the class rule on each common
run); a stack probe after a search with a hit, by the rule of section 8. README: the index, its size and bounds.

As merged (T538h): the index equals the merged shared-run rule (the quadratic search as the fuzz target's oracle;
nine mutations of the windows, the streams and the case folding each fail directed tests and the fuzz). Measured at
the caps: 2.9 million key comparisons to build, 33.7 per stored byte to search a 1 MiB text with escapes (0.12 s),
under 1 ms to wipe. Choices T538h made where this section was silent, now the contract: a lone surrogate escape
(`\ud800` with no low half) is kept as written, its six bytes searched as they are; a malformed escape keeps its
backslash as an ordinary byte; an index that is not sealed, has failed, or is NULL answers true even for an empty
text (the false for an empty text above holds for a sealed index only); `cred_fill_forms` with a NULL `forms` is
`CRED_MALFORMED`. What the search does not find, stated and pinned by tests: a secret returned in pieces each below
its class minimum, and a secret echoed in an encoding other than JSON escapes and hex case (HTML entities, for
one). **`lib/fmt/cred` is at 1,968 of its 2,000 code lines**: nothing more fits; the next addition first splits the
package, the index and its window code being the part to move (a task of its own, numbered when one is needed).

The forms the club's templates send (ruling AB2), from the table of templates below:

| Template | Its spans | Added to the index as forms (beside every held value, raw) |
|---|---|---|
| viva Basic (token call and other calls) | the `GROUP` (`Basic ` and the base64), the `BASE64` | the base64 of `<id>:<secret>`, at most 344 symbols for two values of at most 128 bytes: the one club form unlike any raw value |
| viva bearer | the `GROUP`, the `TAKEN access_token` leaf | the token, raw (also a held value) |
| icash signature | the `HEX_UPPER` | none: a MAC |
| icash body | each `PERCENT` (key, warehouse, user, session) and the signature | each `PERCENT` result, equal to the raw value when that holds only unreserved bytes; the warehouse and user numbers are below the minimum and add no window |
| d1 bearer | the `GROUP`, the `SECRET D1_TOKEN` leaf | the token, raw (also a held value) |
| d1 manage token | the `JSON_STRING` | none: a MAC |
| the key fetch and every call without a secret in a template | none | none |


Accepted from T538's README where this section was silent: capture rules written as `TAKEN` segments; "printable" is
0x21 to 0x7E; `JSON_STRING` includes the quotes and escapes exactly as `json_w_string` of `lib/fmt/jw` (`"` and `\`
with a backslash, every byte below 0x20 as `\u00xx` with lower-case digits, the operand valid UTF-8); `BASE64URL`
has no padding; the top-level run concatenates and an empty template is valid; the output buffer's free capacity
is the work area; the writer needs the template at the start of its buffer.

Where each limit comes from (today's code):

| Limit | Value | Today's largest | Why this value |
|---|---|---|---|
| `CRED_VALUE_MAX` | 4,096 | a configured value (`APP_CREDENTIAL_VALUE_MAX`, `SECRETS_VALUE_MAX`) and a viva token (`VIVA_TOKEN_MAX_BYTES`), each 4,096 | equal to them |
| `CRED_AUTHORIZATION_MAX` | 8,192 | `Bearer ` and a 4,096-byte viva token, 4,103 (viva Basic of two values of at most 128 bytes, 350; d1 `Bearer ` and a `D1_TOKEN` of at most 512, 519) | twice today's largest, rounded to a power of two; the 4,096 cap refused tokens of 4,090 to 4,096 bytes |
| `CRED_PATH_MAX` | 2,048 | d1's `/client/v4/accounts/<32 hex>/d1/database/<uuid>/query`, 107; viva's search path with its page, at most 99 | more than 19 times today's largest |
| `CRED_BODY_MAX` | 16,384 | a whole request (line, headers and body) fits `APP_NET_REQUEST_BYTES` (16,384, the scratch every builder writes into, `systems/club/root/app/app.h`) and `HTTPSX_OUT_BYTES` (16,384, the transport's buffer), so no body today is longer; the largest built is d1's reservation insert (`d1_push_params`, with notes of up to 1,024 bytes JSON-escaped) | equal to today's request area; the transport still refuses a request that does not fit its buffer, as today |

Every real credential form has a test with invented values; T538's comparison with today's builders (`icash_sign`,
`viva_basic_auth`, `viva_request_write`, `d1wire_manage_token`) found every form below equal on tens of thousands of
inputs, the d1 manage token in this order:

| Form | Template | Depth |
|---|---|---|
| viva Basic for the token call | `GROUP(LITERAL "Basic ", BASE64(GROUP(SECRET VIVA_ACCOUNT_CLIENT_ID, LITERAL ":", SECRET VIVA_ACCOUNT_CLIENT_SECRET)))`, equal to `viva_basic_auth` | 3 |
| viva Basic for the other calls | the same with `SECRET VIVA_MERCHANT_ID` and `SECRET VIVA_API_KEY` | 3 |
| viva OAuth token | capture rules on the token call: `TAKEN access_token`, `PLAIN_NUMBER expires_in` (most 86,400); then `GROUP(LITERAL "Bearer ", TAKEN access_token)` | 1 |
| icash signature | `HEX_UPPER(HMAC_SHA256(SECRET ICASH_SECRET, GROUP(LITERAL "<nonce digits>", SECRET ICASH_WAREHOUSE, SECRET ICASH_KEY)))`, equal to `icash_sign` byte for byte | 3 |
| icash body | the run `LITERAL "api_key="`, `PERCENT(SECRET ICASH_KEY)`, `LITERAL "&nonce=<nonce digits>&signature="`, the signature; for the login `LITERAL "&WareHouseID="`, `PERCENT(SECRET ICASH_WAREHOUSE)`, `LITERAL "&UserID="`, `PERCENT(SECRET ICASH_USER)`; for another call the fields `icash_body_op` writes, with `ses` as `PERCENT(TAKEN data.session_id)`; equal to today's form writer (`url_pct_encode` of every value) | 3 |
| icash session | capture rules on the login call: `TAKEN data.session_id`, `PLAIN_TEXT status` (most 8), `PLAIN_TEXT error_message` (most 256) | |
| d1 bearer | `GROUP(LITERAL "Bearer ", SECRET D1_TOKEN)` | 1 |
| d1 manage token in the body | `JSON_STRING(BASE64URL(TRUNCATE 18(HMAC_SHA256(HEX_DECODE(SECRET D1_MANAGE_KEY), LITERAL "3f2a6c1e-8d4b-4e7a-9c5d-1a2b3c4d5e6f"))))`: the first 18 bytes of the MAC, encoded as 24 symbols, in quotes, equal to `d1wire_manage_token` | 5 |

Capture per connector, from today's parsers (`vivawire_survey.c` `take_token`, `take_expires`;
`icashwire_survey.c` `take_session_id`, `take_status`, `take_message`):

| Call | Secret fields (stored, never returned) | Plain fields (returned in `outcall.answered`) | The codec then |
|---|---|---|---|
| viva token (`POST /connect/token`) | `access_token` | `expires_in`, number, most 86,400 (`VIVA_TOKEN_LIFE_MAX_S`) | refuses below 300 (`VIVA_TOKEN_LIFE_MIN_S`) and keeps the expiry in its state, as `token_answer` |
| icash login (`/clientapi/v1/login`) | `data.session_id` | `status`, text, most 8; `error_message`, text, most 256 | compares `status` with `0` and `1` and classifies `error_message` as `icash_message_class`, keeping its first 64 bytes (`ICASH_REASON_BYTES`) with control bytes as spaces |
| every other viva, icash and d1 call, and the key fetch | none: no capture rules | none: the body is returned inline or as a blob, as today | reads the body as today |

The secret names are the configuration names of today's `*_config.c` files; each codec task pins its own templates
in a test against the old builder.

### 4.12 `lib/drv/root/root.h`

```c
#ifndef LIB_DRV_ROOT_ROOT_H
#define LIB_DRV_ROOT_ROOT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evhost/evhost.h"

typedef enum {
    ROOT_DRIVER_SOCKET = 1,
    ROOT_DRIVER_HTTPS,
    ROOT_DRIVER_BLOBS,
    ROOT_DRIVER_CONSOLE,
    ROOT_DRIVER_CLOCK
} root_driver;

typedef struct {
    uint16_t system;
    uint16_t kind;
    uint16_t reply;
    uint8_t driver;
    uint8_t reserved;
} root_binding;

typedef bool (*root_check_fn)(void *context, char *problem, uint32_t capacity);

typedef struct {
    const evhost_config *host;
    const char *program;
    const root_binding *bindings;
    root_check_fn check;
    void *check_context;
    uint16_t binding_count;
    uint16_t front;
    uint16_t issuer_kind;
    uint16_t reserved;
    const char *keys_selector;
    const char *endpoints_selector;
} root_config;

int root_main(const root_config *config, int count, char **words);

#endif
```

`root_main` is the whole binary: an application's `main` is one call. The application's composition
(`apps/<A>/app`, which may use `lib/rt`) gives a template `evhost_config` with the application, the plan tables,
the memory, the scratch union and the sizes, and the bindings with their kind
numbers; its wiring test checks every binding against the built plan (the kind's entry, input or outlet). The root
copies the template and fills the files, the file name, the lock and key, the wall clock, the random port, the
guard and the outlet, so it uses only `lib/rt/evhost` among the runtime's modules (`driver_may_use`). A binding
names a system, a driver, the kind the driver takes or pushes and, for an effect outlet, the kind of its answer:
the HTTPS driver pushes the `outcall.answered` (and the blob driver the `io.blob_stored`) of the subsystem whose
`outcall.request` (or `io.blob_close`) it took, because each subsystem that lists the `outcall` or `io` library has
its own kinds. `issuer_kind` is Front's `signin.issuer` input, pushed after every open. `check` is the
application's start check, NULL for none: it writes a problem of at most `capacity` bytes (with its terminator) and
returns false to stop the start (7.2 step 2). The root cannot call `lib/view/declare` itself (a driver may not use
`lib/view`, `tools/evscopes.toml`), so the application gives it: the demo's and the club's run
`declare_tables_check` over every table of the application (3.4 point (a), 4.7). The rest is section 7.2.
`apps/club/clubd` calls it with the club application and `program` `clubd` (port H12).

As merged (T551), now the contract: the root itself sets `reserve_bytes` to the drain bound `D` and `refusal_limit`
to 8 (the template need not); the lock is tried once and its deadline ignored; an application without outcall or blob
rows gets an idle stand-in driver in their place; the start runs at most 256 turns, or until four exchanges; the AL1
limit of 13 tool systems is the application's wiring test's, not the root's. The poisoned-file line names
`<program> unpoison`, which `root_main` does not build (a driver may not reach `lib/rt/rawfile`): the operator
command is the application's own small binary beside its root (`apps/<A>/unpoison`, on `lib/rt`), built for the
club in phase 6 with the other operator tools and not for the sample. Not tested: a failed name lookup with
`exchanged` 0 (faking it needs a function of five parameters). T551 checks the start, `secrets_forget`, the unbound
outlet, the low-space rate, `exchanged`, the option values and the reader id with a guard mutation each.

**T551b: a drop binding (5.6).** `root_driver` gains `ROOT_DRIVER_DROP` (6), appended. A binding with it takes
an outlet that has no driver in this binary: each delivery is counted and dropped, as one marked "again" is, and
nothing is pushed for it. `wire_one` refuses (`the binding ... does not fit the application`) a drop binding of
Front's kinds and of any kind whose entry is `outcall.request`, `io.blob_part`, `io.blob_close`, `io.line`,
`http.send`, `http.received` or `rt.step_refused`. The sample binds the kiosk's `desk.answer` so; the club binds
nothing so. Tests: `a_drop_binding_counts_and_drops`, `a_drop_binding_of_a_driven_kind_does_not_fit`,
`an_unbound_outlet_still_stops_the_start`.

### 4.13 `lib/mod/signin/fetch`: the key fetch (ruling S2)

The module does what `systems/club/access/keysync` (pacing, 555 lines with its fold) and the request and response
half of `systems/club/access/keywire` do today. Their logic is copied, not edited (D28): the pacing functions with
prefix `signin_pace_`; the request and the response are `keyset_build` and `keyset_parse` of `lib/fmt/keyset` (T537,
merged: the copy of `keywire` with its request, response and document rules). It is a generic module, one instance in Front's `mcp` subsystem next to `signin.check` and
Front's `outcall.queue` (D9); the service number of the key fetch in that queue is 1, its only operation `FETCH` 1.

State (`signin_pace`, in `lib/mod/signin/catalog/signin_catalog.h`, 328 bytes), selector `signin.pace`:

| Field | Folded from |
|---|---|
| `issuer[253]`, `issuer_bytes` | `signin.issuer` (replaced) |
| `last_call`, `in_flight`, `reason`, `start_age_s`, `asked` | `signin.fetch_status {started}`: `last_call = in_flight = call`, `reason`, `start_age_s` = 0, `asked = 0` |
| `fetches`, `failed_fetches`, `failures` (saturating at 255), `ok_age_s`, `failure_age_s`, `last_outcome`, `last_http_status`, `n_keys`, `n_skipped`, `retry_after_s` | `signin.fetch_status {ended}` with `call == in_flight`, as `keysync_fold.c` does, an age set to 0 where it set a time |
| `start_age_s`, `ok_age_s`, `failure_age_s` | every `clock.tick`: each plus `1 + missed`, saturating at `UINT32_MAX` (ruling AE2) |
| `asked = 1` | `signin.fetch_now` |
| `go_seq` (T534e) | `outcall.go {service 1}` whose `call` is `in_flight`: the go's head `seq` |
| `in_flight = 0`, `go_seq = 0` | `signin.fetch_status {ended}` with `call == in_flight` |
| `go_seq = 0`, `asked = 0` | `rt.started`; the fetch in flight stays open: `outcall.queue` answers its call `UNKNOWN` in the same start step, and the handler of that done emits `signin.fetch_status {ended}`, whose fold closes it (ruling AE1, 3.11) |

The three ages replace today's times (ruling AE2): pacing compares elapsed seconds with a wait that changes after
the count started (failures, `Retry-After`), so it keeps seconds elapsed, counted up by ticks, where every other
deadline keeps seconds left; no stamp is compared, so a wall clock set back or forward neither blocks nor hurries a
fetch. Outside's status copy reads the times from the heads of `signin.fetch_status` records (S4).

Pacing, copied from `keysync_pace.c`: `backoff(failures)` is 0 for 0, else `min(60 × 2^(failures - 1), 900)` s; `wait
= max(backoff, min(retry_after_s, 3600))`; due when asked, or without failures when never fetched or `ok_age_s` is at least
3,600, or with failures when `start_age_s` is at least `wait`; a token-triggered fetch may start when `start_age_s`
is at least `max(60, wait)`.

Handlers (they read ages, not times; a step with unknown time decides as any other):

| Input | Condition | Emits |
|---|---|---|
| `signin.issuer` (every start) | the host is accepted by `keyset_issuer_host`, nothing in flight | Start(`START` 2) |
| `clock.tick` | issuer known, nothing in flight, due | Start(`MANUAL` 5 if asked, else `SCHEDULE` 1) |
| `signin.keys_wanted {UNKNOWN_KEY 3 or NO_KEYS 4}` | issuer known, nothing in flight, may trigger | Start(reason) |
| `outcall.go {service 1}` | | `outcall.request` from `keyset_build` (wanted `{KEYSET_OP_FETCH, the go's arg}`; the configuration getter answers `ACCESS_ISSUER` with `https://` and the folded host, written in the scratch): `GET`, the issuer's host, path `/cdn-cgi/access/certs`, no authorization, no body, no capture, `answer_max` 65,536, the go's `start_by_us` and `deadline_us` |
| `outcall.answered` | `in_flight` is not 0 and its `go_seq` is the pace's `go_seq`; any other answer (a second one, one after the wait ended, one for a go of another start) emits nothing (6.7) | `keyset_parse` (below), `outcall.result` with its `done_arg`; on success also `signin.keys_fetched` |
| `outcall.done {service 1}` | `call == in_flight` | `signin.fetch_status {ended, outcome, keys, skipped, dropped, http_status, retry_after_s}` from the result's `done_arg`; `UNKNOWN`, `LOST` and an outcome above 10 end the fetch as a failure (an outcome above 10, which `outcall.queue` never emits, is stored as `UNKNOWN`) |

Start(reason) emits `signin.fetch_status {started, call = last_call + 1, reason}` and `outcall.want {call, service 1,
operation 1, budget_ms 10000, attempts_max 1, arg = 56 zero bytes}`. `outcall.queue` turns it into `outcall.go` at
its next `clock.tick` step (D18), so a fetch starts within a second.

T534g (merged) changed `signin_pace` (state, not in a lock; size 328 and every other offset stayed): the three
`int64_t` times at 0, 8 and 16 became `start_age_s`, `ok_age_s`, `failure_age_s`, `reserved_age` and
`reserved_time` (3.7's block); and `signin.check`'s access log limiter (today's `may_log`: 10 lines per 60 s window, `suppressed` counted) is its
own selector `signin.limiter` (`signin_limiter {uint32_t window_left_s; uint32_t lines; uint32_t suppressed; uint8_t
fresh; uint8_t reserved[3];}`, 16 bytes, in `signin_catalog.h`, merged with T534g): the handler of the access record and the fold
of the same record run one function (a window whose count is 0 starts again with 60 seconds left and `lines` 0, then
a line is written or `suppressed` counts), and the fold of every `clock.tick` counts the window down.

The response is `keyset_parse`'s (`lib/fmt/keyset` README, "One key fetch"), over a `keyset_session_t` in the
scratch: 401 and 403 `UNAUTHORIZED`; 429 `LIMITED`; any other status but 200 `REFUSED`; 200 with a document
`keyset_parse_doc` refuses, or an arena below 4,688 bytes, `BAD_ANSWER`; 200 with a document read `OK`, the
session's store replaced whole, and `signin.keys_fetched` carries the issuer and the store's `n_keys` records (at
most 4). `keyset_parse` writes the 48-byte `keyset_done_t` (`n_keys`, `n_skipped`, `n_dropped`, `doc_rc`) that
`outcall.result.done_arg` carries; the session store's `fetched_utc` stays 0 and is never sent (S4): the store
`signin.check` folds takes its `fetched_utc` from the head time of the `signin.keys_fetched` record, for people
(3.7, U3), and its age, which the edge reads, from its own count of ticks (3.7, AF1). A body the driver stored as a blob (above the inline limit) is
read through `ev_view_blob` with the hash `outcall.answered` names. The outcome travels in `outcall.result` and its
`done_arg`, and `Retry-After` is capped at 3,600 s by `outcall` and again
here. A failed fetch emits no `signin.keys_fetched`, so good keys stay until a fetch replaces them; `rt.started`
empties them (J5).

The layout check compares only the parts with the tail, so a reader checks the records itself. Every reader of a
`signin.keys_fetched` keys part, `signin.check` when it folds `signin.keys` and `signin.fetch` and its tests when
they read one back, refuses a part whose `keys_bytes` is not a whole number of 656-byte `keyset_key_t` records
(`keys_bytes % 656 != 0`), holds more than `SIGNIN_KEY_COUNT_MAX` (4) records, or names an issuer other than the
one folded into the reader's own part (`signin_store.issuer` for `signin.check`, whose `signin.keys` folds
`signin.issuer` for this; `signin_pace.issuer` for `signin.fetch`); a refused part changes no state and the step
goes on. `rt.started` empties all of `signin.keys`; the root pushes `signin.issuer` after every open, so the issuer
is back before any fetch can answer. `signin.fetch` emits only `n_keys × 656` bytes
from the session's store. The test is `refuses_keys_not_whole_records` (parts of 1, 655, 657 and 2,623 bytes, and
5 whole records, each leave `signin.keys` as it was), in `lib/mod/signin/fetch/tests` and again in
`signin.check`'s tests.

Ruling J5 holds: after every start `signin.keys` is empty, every token is `NO_KEYS` until the fetch the
`signin.issuer` input starts has succeeded, as today, where the zeroed `keysync` slice starts a fetch at the first
tick.

Tests (`lib/mod/signin/fetch/tests`, on the bench kit of `runtime.md` 3.12b: `evtest_kit_step` on `clock.tick` and
`outcall.answered` with `outcall.queue` of the same subsystem, `evtest_kit_preset` for paces no fold reaches in a
test's time): the waits of 6.7, `a_wait_open_at_a_restart_is_settled`, `a_wait_with_no_answer_ends_at_its_deadline`
(the `LOST` done ends the fetch and starts the back-off) and `an_answer_after_the_wait_ended_changes_nothing` (an
`outcall.answered` after `LOST` emits no `signin.keys_fetched`); the rule T4,
`a_repeated_reply_is_not_answered_again` and `a_reply_to_a_request_never_asked_is_not_answered` (an answer whose
`go_seq` is not the go in flight); the rule T3, `an_outcome_it_does_not_know_ends_the_fetch`; every case of
`keysync_pace_test.c` and `keysync_react_test.c` against the new events; `starts_a_fetch_after_every_start`;
`a_call_in_flight_at_a_restart_ends_on_its_unknown_done`; `keys_wanted_spaced_one_a_minute`; `retry_after_capped_at_3600`;
`backoff_doubles_to_900`; `fetch_now_starts_at_the_next_tick`; every response row of `keywire`'s `parse_test.c` with
its outcome; `a_failed_fetch_keeps_the_keys`; `a_withdrawn_key_is_dropped`; `body_from_a_blob`;
`no_time_in_any_payload`; `a_tick_of_unknown_time_still_counts`; `refuses_keys_not_whole_records`; the fuzz target
`signin_fetch_answer_fuzz` (bodies through the handler, out-of-range fixed parts into every fold and handler, M3;
stored `signin.fetch_status` and `signin.issuer` records with extreme values folded before it delivers, T1).
Hours of simulated ticks with scripted answers (`keysync_storm_test.c`'s cases) run in `lib/sim/hostsim/tests`.

**As merged (T566), now the contract:** "never fetched" is `fetches == 0`; a token-triggered fetch may start when
`last_call == 0`; the fold of a started status also clears `go_seq`; `signin.fetch_now` always sets `asked`; an ended
status whose reason is out of range reads as `SCHEDULE`, and a key count above 4 as 0; a blob that cannot be read is
an empty body (`BAD_ANSWER`); an issuer is known only when `keyset_issuer_host` accepts it. Its tests compose the
real `outcall.queue` with the fetch (ruling AM2).

## 5. Worked example: a tool group on ruling K

`port.md` 4.3 owns `people`'s catalog and handler rules; this section shows how its `ask` and `view` use the
libraries of section 4, and pins the bytes a client gets. Glue names follow `runtime.md` 5.2 (module `people_ask`
emits entry `people.remove` through `people_ask_emit_people_remove`). Every typed request and `people.answered`
starts with the envelope's fixed part `call_request` (port H1's "call prefix").

### 5.1 The `ask` module

```c
typedef void (*people_ask_fn)(const call_request *call, args_reader *reader, ev_out *out);

static const people_ask_fn people_ask_tools[] = {people_ask_list, people_ask_add, people_ask_update,
                                                 people_ask_remove};

void people_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    uint32_t tail_bytes = 0;
    people_ask_scratch *scratch = ev_scratch(out, &scratch_bytes);
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
    (void)head;
    if (scratch == NULL || event->ticket.tool >= PEOPLE_ASK_TOOL_COUNT || tail_bytes != event->args_bytes) {
        people_ask_broken(event, out);
        return;
    }
    (void)core_arena_init(&arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&text, scratch->text, sizeof scratch->text);
    if (!args_open(&reader, &arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes}, &text)) {
        people_ask_broken(event, out);
        return;
    }
    people_ask_tools[event->ticket.tool](event, &reader, out);
}

static const char *const people_remove_names[] = {"person"};

static const args_keys people_remove_keys = {.names = people_remove_names, .count = 1,
                                             .echo = ARGS_ECHO_NONE,
                                             .before = "unknown argument; the argument is person", .after = ""};

static const args_field people_person_field = {.name = "person", .missing = "person is required",
                                               .wrong = "person must be an integer from 1 to 4294967295",
                                               .low = 1, .high = 4294967295};

static void people_ask_remove(const call_request *call, args_reader *reader, ev_out *out) {
    uint64_t person = 0;
    people_remove request = {.call = *call};
    (void)args_known(reader, &people_remove_keys);
    (void)args_u64(reader, &people_person_field, &person);
    if (args_failing(reader)) {
        people_ask_refuse(call, reader, out);
        return;
    }
    request.person = (uint32_t)person;
    (void)people_ask_emit_people_remove(out, &request);
}

static void people_ask_list(const call_request *call, args_reader *reader, ev_out *out) {
    bool include_removed = false;
    people_answered answered = {.call = *call, .outcome = PEOPLE_OUTCOME_READ};
    (void)args_known(reader, &people_list_keys);
    (void)args_bool(reader, &people_include_removed_field, &include_removed);
    if (args_failing(reader)) {
        people_ask_refuse(call, reader, out);
        return;
    }
    answered.include_removed = include_removed ? 1 : 0;
    if (people_ask_emit_people_answered(out, &answered, 0) != NULL) ev_commit(out);
}
```

In the file the four functions come before the table. `people_ask_refuse` emits `people.answered {outcome
BAD_ARGUMENTS}` with the reader's text as its tail;
`people_ask_broken` emits it with outcome `REFUSED` and the module's internal-failure text. The tool index check,
the tail length check and the static array bound are D31's checks. The module is about 200 lines for the 4 actions
(`port.md` 4.3); `add` and `update` read `name` with `argtext_person_name` and `email` with
`argtext_person_email`, then for update the cross-field `give name, email or both` by `args_fail`.

### 5.2 The view

The view handles `people.answered` and reads `venue.people` (a system-scope selector, `port.md` 2.1). It builds
the reply with `lib/view/rows` and emits `call.reply` once, for every outcome:

```c
static void people_view_fill_removed(rows *builder, const void *subject) {
    const people_view_subject *view_subject = subject;
    rows_begin(builder, PEOPLE_SHAPE_HEAD);
    rows_literal(builder, view_subject->changed ? "Removed.\n" : "Already removed.\n");
    people_view_person_line(builder, view_subject->people, view_subject->person);
}

void people_view_on_people_answered(const ev_view *view, const ev_head *head, const people_answered *event,
                                    ev_out *out) {
    people_view_subject subject = {.people = people_view_read_people(view), .person = event->person,
                                   .changed = event->outcome == PEOPLE_OUTCOME_CHANGED};
    rows_reply reply = {.fill = people_view_fill_for(event), .subject = &subject,
                        .is_error = people_view_is_error(event)};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
    unsigned char *tail = people_view_emit_call_reply(out, &fixed, bytes);
    (void)head;
    if (tail == NULL) return;
    if (bytes > 0) rows_fill(&reply, tail, bytes);
    ev_commit(out);
}
```

This view needs none of the rendered-text calls of 4.6: its lines have no aligned column and no budget. A view that
pads a column or stops at a budget uses `rows_pad_to`, `rows_cents_right`, `rows_shown` and `rows_restore` as the two
examples of 4.6 show, with no helper of its own.

### 5.3 Bytes a client gets (the test table of `systems/venue/people/view/tests`)

State: person 1 `Ana Example`, `ana@example.com`, active; person 2 `Old Example`, `old@example.com`, removed.
"Text" is the `text` of the tool result; `isError` as marked.

| Arguments of `{"name":"people","arguments":{"action":...}}` | Text | `isError` |
|---|---|---|
| `remove`, `{"person":2}` (person 2 active before) | `Removed.\nperson 2: Old Example; email old@example.com; removed\n` | false |
| `remove`, `{"person":2}` again | `Already removed.\nperson 2: Old Example; email old@example.com; removed\n` | false |
| `remove`, `{"person":3}` | `Refused: there is no person 3.\n` | true |
| `remove`, `{}` | `person is required` | true |
| `remove`, `{"person":"2"}` | `person must be an integer from 1 to 4294967295` | true |
| `remove`, `{"person":2,"x":1}` | `unknown argument; the argument is person` | true |
| `list`, `{}` | `Active people: 1.\nperson 1: Ana Example; email ana@example.com; active\n` | false |
| `list`, `{"include_removed":true}` | `People: 2 (1 active, 1 removed).\n` and both person lines | false |
| `list`, `{"include_removed":"yes"}` | `include_removed must be true or false` | true |
| `list`, `{"all":true}` | `unknown argument; the argument is include_removed` | true |

Each row is also run through the old tool with the same state (the parity runner of `port.md` 6.1); the bytes
are equal.

### 5.4 A harder group: `reservations.book`

Its ask, in today's order (`arguments.md`, reservations):

1. `args_known` with the ten names and `ARGS_ECHO_SPACE_DASH`, `before` `unknown argument `, `after` empty.
2. `event_id` by `argtext_uuid` (optional; `wrong` `event_id: expected a UUID such as
   6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f`); `date` by `argday_day_1970` (optional; `date: expected YYYY-MM-DD`).
3. Both given: `give event_id or date, not both`; neither: `give event_id or date`.
4. The event lookup in Venue's calendar selector (a read the old tool made, K5): `event_id: no event with this
   id`; `date: no event on <date>`; `date: <date> has <n> events; give event_id`.
5. `table` by `argtext_bytes` 1 to 16 (`table: 1 to 16 bytes`); `party_size` by `args_i64` (`party_size: an
   integer from 2 to 6`); `arrival` by `argday_arrival` (`arrival: expected HH:MM from 00:00 to 23:59`);
   `guest_name` 1 to 128, `phone` 0 to 32, `email` 0 to 128, `notes` 0 to 1024 by `argtext_bytes`; `language`
   by `argtext_language` with default `en`.
6. Late checks: party size outside 2 to 6 is `Refused: party size must be 2 to 6.`; arrival hours 24 or more is
   `Refused: arrival must be between 00:00 and 23:59.`
7. Success emits the typed `resv.book` request with the event's id; every failure emits `resv.answered` with the
   text; the view adds the trailing `\n` as `resvtool_fail` does.

The lookup in step 4 reads the step's state; since time follows the call (N1), "the event has ended" is decided by
the handler against the step's time, which is the admission time, as today's tool decides it against the time of
its call.

### 5.5 An endpoint row

Front's table (`systems/demo_front/system`, and the club's Front declaration in `port.md`) declares:

```c
static const declare_endpoint front_endpoints[] = {
    {.path = "/mcp", .verbs = 1 << (HTTPROUTE_POST - 1), .serve = 1, .order = 0},
};
```

At start Front's `declare.rows` sends it as `declare.row {address Front's mcp subsystem, row_kind ENDPOINT, row 0}`;
`endpoints.table` checks it (Front's address, path rules, path not held, at most 8), emits `endpoints.verdict
{ACCEPTED}` and folds it into `endpoints.rows`. From then on the edge, `http.route` and `mcpserve.serve` read it.
Bytes a client gets (origin allowed, token valid):

| Request | Stored | Answer |
|---|---|---|
| `POST /mcp` with a `tools/list` body | `http.received`, path `/mcp` | today's `tools/list` answer |
| `GET /mcp` | `http.refused {ENDPOINT}`, path `/mcp`, verb `GET`, no body | today's 405 with `Allow: POST` |
| `POST /other` | `http.refused {ENDPOINT}`, path `/other`, no body | today's 404 |
| `POST /mcp?debug=1` | `http.received`, path `/mcp` | as `POST /mcp` (the query string is not stored, as today it was not read) |

A row with path `mcp` (no slash), `verbs` 0, `serve` 2, a second `/mcp`, a ninth endpoint, or any endpoint row from
a tool subsystem's table is refused with `MALFORMED`, `NAME_TAKEN`, `FULL` or `NOT_FRONT`, and the start check of
section 7.2 exits when no endpoint is accepted.

### 5.6 The sample's tool group: `counter` in `systems/demo_tally/counts` (seventeenth pass)

The sample serves one family, `counter`, with two actions, answered by tally's `counts` subsystem (system 2). It is
the smallest group that shows every part of 5.1 to 5.5 on the merged runtime: an `ask`, a typed request handled by
the subsystem's own domain module, the one closing `counts.answered`, a view, a caller directory, and Front's rows.
Everything here is the contract of tasks T563a to T563d, T562b, T564 and T565.

**Why new kinds.** 11.1 and 11.2 require every typed request and the closing record to start with the 32-byte
`call_request`. The merged `counts.add` (24 bytes, `uint64_t ticket` first) is the kiosk's request, consumed by
`counts.counter` and routed from the kiosk's desk; catalogs only grow, so it stays as it is and the kiosk's path does
not change. The tool gets two typed requests of its own, `counts.ask_add` and `counts.ask_show`, and one closing
`counts.answered`; `counts.counter` gains a handler for each request and a fold of `counts.answered`, so it remains
the one module that owns and changes the totals. The ask reads no state (a module may not include another module's
header, and `counter_totals` is `counter.h`'s), which is why `show` is a typed request too.

**The chain, all in the one step of the routed envelope** (port D8):

```
Front: mcpserve.serve ─▶ call.request_2 ──route──▶ tally: call.request_2 (foreign 61440)
tally/counts: call.unwrap_2 ─▶ call.asked ─▶ counts.ask ─┬▶ counts.ask_add  ─▶ counts.counter ─▶ counts.answered
                                                         ├▶ counts.ask_show ─▶ counts.counter ─▶ counts.answered
                                                         └▶ counts.answered (an argument error, or a broken call)
counts.answered ─▶ counts.view ─▶ call.reply ──route──▶ Front: mcpserve.reply ─▶ http.send
```

No module of tally holds a conversation for a call (AE1): every output of the chain is in one step, so a refused
step drops all of it and Front answers the client from the refusal routed back (D26, 6.4); an envelope that never
gets a reply is answered at Front's 100 seconds. The ask forwards nothing to another system, so AE5 and AE6 do not
apply to it; `counts.view` emits `call.reply` once per `counts.answered` (11.2). `counts.members` (below) answers each
`caller.ask` in the same step and adds a member only by folding its own `caller.known` (AE1, AE6).

#### The catalog edit (T563a)

`systems/demo_tally/counts/catalog` grows; no kind number moves. Appended to the kind enum after
`COUNTS_ROLL_PRESENT` (4099), and to `counts_entries[]` in this order, with the library catalogs appended to
`counts_libraries[]` after `roll_library` in the order `clock_library`, `call_library`, `declare_library`,
`caller_library`:

| Index | Kind | Constant | Entry | Fixed | Tail |
|---|---|---|---|---|---|
| 4 | 4100 | `COUNTS_ASK_ADD` | `counts.ask_add` (own) | 40 | none |
| 5 | 4101 | `COUNTS_ASK_SHOW` | `counts.ask_show` (own) | 40 | none |
| 6 | 4102 | `COUNTS_ANSWERED` | `counts.answered` (own) | 56 | one part `text_bytes`, 4,096 |
| 7 | 4103 | `COUNTS_CLOCK_TICK` | `clock.tick` | 8 | none |
| 8 | 4104 | `COUNTS_CALL_ASKED` | `call.asked` | 32 | arguments, 65,472 |
| 9 | 4105 | `COUNTS_CALL_REPLY` | `call.reply` | 16 | rows, 65,488 |
| 10 | 4106 | `COUNTS_DECLARE_ROW` | `declare.row` | 48 | wire, 32,768 |
| 11 | 4107 | `COUNTS_CALLER_ASK` | `caller.ask` | 16 | email and name, 318 |
| 12 | 4108 | `COUNTS_CALLER_KNOWN` | `caller.known` | 16 | email, 254 |
| 13 | 4109 | `COUNTS_CALLER_REFUSED` | `caller.refused` | 16 | email, 254 |

`caller.gone` is not listed (the sample never removes a member) and nor are `call.request_2` and `endpoints.verdict`,
which tally's foreign catalog lists (D36, T563e). The header gains, after the merged types (it includes
`lib/mod/call/catalog/call_catalog.h`; the source also includes the clock, declare and caller catalog headers):

```c
enum {
    COUNTS_ASK_ADD = COUNTS_SCOPE * EV_SCOPE_KINDS + 4,
    COUNTS_ASK_SHOW = COUNTS_SCOPE * EV_SCOPE_KINDS + 5,
    COUNTS_ANSWERED = COUNTS_SCOPE * EV_SCOPE_KINDS + 6,
    COUNTS_CLOCK_TICK = COUNTS_SCOPE * EV_SCOPE_KINDS + 7,
    COUNTS_CALL_ASKED = COUNTS_SCOPE * EV_SCOPE_KINDS + 8,
    COUNTS_CALL_REPLY = COUNTS_SCOPE * EV_SCOPE_KINDS + 9,
    COUNTS_DECLARE_ROW = COUNTS_SCOPE * EV_SCOPE_KINDS + 10,
    COUNTS_CALLER_ASK = COUNTS_SCOPE * EV_SCOPE_KINDS + 11,
    COUNTS_CALLER_KNOWN = COUNTS_SCOPE * EV_SCOPE_KINDS + 12,
    COUNTS_CALLER_REFUSED = COUNTS_SCOPE * EV_SCOPE_KINDS + 13
};

enum {
    COUNTS_ASK_ADD_BYTES = 40,
    COUNTS_ASK_SHOW_BYTES = 40,
    COUNTS_ANSWERED_BYTES = 56,
    COUNTS_ANSWERED_TEXT_MAX = 4096,
    COUNTS_ANSWERED_RESERVED_BYTES = 5
};

enum {
    COUNTS_OUTCOME_ADDED = 1,
    COUNTS_OUTCOME_SHOWN = 2,
    COUNTS_OUTCOME_FULL = 3,
    COUNTS_OUTCOME_BAD_ARGUMENTS = 4,
    COUNTS_OUTCOME_BROKEN = 5
};

typedef struct {
    call_request call;
    uint32_t counter;
    int32_t amount;
} counts_ask_add;

typedef struct {
    call_request call;
    uint32_t counter;
    uint32_t reserved;
} counts_ask_show;

typedef struct {
    call_request call;
    int64_t total;
    uint32_t counter;
    int32_t amount;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t reserved[COUNTS_ANSWERED_RESERVED_BYTES];
} counts_answered;

_Static_assert(sizeof(counts_ask_add) == COUNTS_ASK_ADD_BYTES, "counts.ask_add is 40 bytes");
_Static_assert(offsetof(counts_ask_add, counter) == 32, "counts_ask_add.counter is at 32");
_Static_assert(offsetof(counts_ask_add, amount) == 36, "counts_ask_add.amount is at 36");
_Static_assert(sizeof(counts_ask_show) == COUNTS_ASK_SHOW_BYTES, "counts.ask_show is 40 bytes");
_Static_assert(offsetof(counts_ask_show, counter) == 32, "counts_ask_show.counter is at 32");
_Static_assert(offsetof(counts_ask_show, reserved) == 36, "counts_ask_show.reserved is at 36");
_Static_assert(sizeof(counts_answered) == COUNTS_ANSWERED_BYTES, "counts.answered is 56 bytes");
_Static_assert(offsetof(counts_answered, total) == 32, "counts_answered.total is at 32");
_Static_assert(offsetof(counts_answered, counter) == 40, "counts_answered.counter is at 40");
_Static_assert(offsetof(counts_answered, amount) == 44, "counts_answered.amount is at 44");
_Static_assert(offsetof(counts_answered, text_bytes) == 48, "counts_answered.text_bytes is at 48");
_Static_assert(offsetof(counts_answered, outcome) == 50, "counts_answered.outcome is at 50");
_Static_assert(offsetof(counts_answered, reserved) == 51, "counts_answered.reserved is at 51");

extern const ev_entry counts_ask_add_entry;
extern const ev_entry counts_ask_show_entry;
extern const ev_entry counts_answered_entry;
```

The `call_request` prefix of the three own entries is described by field rows named `call.ticket.conn`,
`call.ticket.person`, `call.ticket.tool`, `call.ticket.caller`, `call.ticket.reserved` (reserved), `call.starts`,
`call.address.system`, `call.address.slot` and `call.args_bytes`; `call.args_bytes` is a plain field here (the
typed records carry no arguments: it is the envelope's count, copied), never a tail part. Ranges:

| Entry | Ranges |
|---|---|
| `counts.ask_add` | `call.ticket.tool` 0..159, `call.ticket.caller` 1..3, `call.address.system` 1..16, `call.address.slot` 1..5, `call.args_bytes` 0..65,472, `counter` 1..64, `amount` -1,000..1,000; none: `call.ticket.conn`, `call.ticket.person`, `call.starts` |
| `counts.ask_show` | the five `call.*` ranges as above, `counter` 1..64 |
| `counts.answered` | the five `call.*` ranges, `total` -5,000..5,000, `counter` 0..64, `amount` -1,000..1,000, `text_bytes` 0..4,096, `outcome` 1..5 |

The lock, produced again with `python3 -I -B tools/evlock.py write systems/demo_tally/counts/catalog`, keeps its
first 13 lines (`lock`, entries 0 to 3 and their ranges) and gains, before a new `head 14 <hash>`:

```
4 counts.ask_add <hash>
range field call.ticket.tool 0 159
range field call.ticket.caller 1 3
range field call.address.system 1 16
range field call.address.slot 1 5
range field call.args_bytes 0 65472
range field counter 1 64
range field amount -1000 1000
5 counts.ask_show <hash>
range field call.ticket.tool 0 159
range field call.ticket.caller 1 3
range field call.address.system 1 16
range field call.address.slot 1 5
range field call.args_bytes 0 65472
range field counter 1 64
6 counts.answered <hash>
range field call.ticket.tool 0 159
range field call.ticket.caller 1 3
range field call.address.system 1 16
range field call.address.slot 1 5
range field call.args_bytes 0 65472
range field total -5000 5000
range field counter 0 64
range field amount -1000 1000
range field text_bytes 0 4096
range field outcome 1 5
7 clock.tick c1274a25de317e69062c653930d39cd4409f4af7c4c38dc01dee60eec076097f
8 call.asked 9850136c1a5c4ea36bef23c3c071fef7293e6e1adedd85c57cb163f0c0b31018
range field ticket.tool 0 159
range field ticket.caller 1 3
range field address.system 1 16
range field address.slot 1 5
range field args_bytes 0 65472
9 call.reply 0347b3077ce31be7c80bf2b4209acb4d74ecf5f0d90389bfbc716cf622de170f
range field is_error 0 1
range field overflow 0 1
range field bytes 0 65488
10 declare.row 69c55a27836dbf97f4493c3b8f5c5803dd426261e398ac399169279a738b832b
range field address.system 1 16
range field address.slot 1 5
range field row_kind 1 5
range field row 0 191
range field wire_bytes 0 32768
11 caller.ask bb41264b79d2b72cd922b8fce910aea5b9b2ca2e3acf3f775a5540632e53597f
range field email_bytes 0 254
range field name_bytes 0 64
range field reader 0 1
12 caller.known 3ab1f0610c6d7ab2351acddec412d2b2205af684ac11463148621bb580551ff4
range field email_bytes 0 254
13 caller.refused c69397a3078459bdc56670eafc352a717ba1d4bba083d9e445672627245caee2
range field email_bytes 0 254
range field reason 1 3
```

The library lines are those of Front's `mcp.lock`, hash for hash. The `<hash>` of the three own entries and of
`head` are what the tool writes; the lock test pins them. Front's `mcp.lock` and tally's foreign lock gain nothing
(Front lists no `counts` kind). Growing the catalog changes merged tests that pin its size, which join T563a's paths
by ruling AG1's rule (each change listed with old value, new value and reason): `lib/rt/evcat/tests/evcat_catalog_test.c`
(`evcat_entry(&counts_catalog, 4100) == NULL` becomes 4110), `apps/demo/app/demo_app.h` (`DEMO_PLAN_KINDS` 15
becomes 25), `apps/demo/app/tests/demo_wiring_test.c` (its literal 15), the catalog's own tests, and any other the
whole-tree run shows; `systems/demo_tally/system/tests/tally_plan_test.c` counts entries by formula and needs no change.

#### The tool and its rows

Two tool rows in tally's table (`counts_ask_table`, the `initial` table of tally's `declare.rows`), row 0 and row 1,
so `call_ticket.tool` is 0 for `counter_add` and 1 for `counter_show`. Their strings, byte for byte (no trailing
newline):

| Field | `counter_add` (row 0) | `counter_show` (row 1) |
|---|---|---|
| `name` | `counter_add` | `counter_show` |
| `title` | `Add to a counter` | `Show a counter` |
| `description` | `Adds an amount to one of the sample's 64 counters and answers the new total. A counter stays from -5000 to 5000; an addition that would leave that range is refused and changes nothing.` | `Answers the total of one of the sample's 64 counters.` |
| `schema` | `{"type":"object","properties":{"counter":{"type":"integer","minimum":1,"maximum":64,"description":"Which counter, 1 to 64."},"amount":{"type":"integer","minimum":-1000,"maximum":1000,"description":"What to add, -1000 to 1000."}},"required":["counter","amount"],"additionalProperties":false}` | `{"type":"object","properties":{"counter":{"type":"integer","minimum":1,"maximum":64,"description":"Which counter, 1 to 64."}},"required":["counter"],"additionalProperties":false}` |
| `annotations` | 0 | `DECLARE_READ_ONLY \| DECLARE_IDEMPOTENT` (5) |

Front's table (`systems/demo_front/system`, T562b) holds the rest:

| Row | Values |
|---|---|
| server (row 0) | `name` `demo`, `version` `0.1.0`, `instructions` `A sample server with 64 counters. Call the counter family with action add or show.`, `service_email` NULL, `service_name` NULL, `has_directory` 1 |
| endpoint (row 0) | `{.path = "/mcp", .verbs = 1 << (HTTPROUTE_POST - 1), .serve = 1, .order = 0}` (5.5) |
| family (row 0) | `name` `counter`, `title` `Counters`, `summary` `Add to and show the sample's 64 counters.`, `order` 0 |
| action (row 0) | `family` `counter`, `name` `add`, `summary` `Add an amount to a counter and answer its new total.`, `tool` `counter_add` |
| action (row 1) | `family` `counter`, `name` `show`, `summary` `Answer a counter's total.`, `tool` `counter_show` |

Front has no tool rows of its own (D36). Both tables pass `declare_table_check` and, together, `declare_tables_check`
(each tool once, each run by exactly one action). A client calls `tools/call` with name `counter` and arguments
`{"action":"add",...}` or `{"action":"show",...}`; `strip_action` leaves the rest for the ask.

#### `counts.ask` (`systems/demo_tally/counts/counts_ask`, T563a)

Package `counts_ask` (ruling AI3: a package directory name is unique across the application; glue
`src/counts_ask_glue.c`), descriptor `counts_ask_module`, module name `counts.ask`. Header `counts_ask.h`: the
descriptor, `extern const declare_table counts_ask_table;`, `enum { COUNTS_TOOL_ADD = 0, COUNTS_TOOL_SHOW = 1,
COUNTS_TOOL_COUNT = 2 };` and the scratch type `counts_ask_scratch {_Alignas(16) unsigned char arena[262144]; char
text[4096];}` (2.7's recommended size). One handler, `call.asked` (`COUNTS_CALL_ASKED`, with its tail); emits
`counts.ask_add` (at most 1), `counts.ask_show` (at most 1), `counts.answered` (at most 1, tail at most 4,096); no
selector, no read.

Order of checks, as 5.1: no scratch, `ticket.tool` not below 2, the view's tail length not `args_bytes`, or
`args_open` false: `counts.answered {BROKEN}` with no text. Then, for `counter_add`: `args_known` (names `counter`,
`amount`; `ARGS_ECHO_NONE`; `before` `unknown argument; the arguments are counter and amount`, `after` empty);
`counter` by `args_u64` (`missing` `counter is required`, `wrong` `counter must be an integer from 1 to 64`, `bad`
NULL, 1..64); `amount` by `args_i64` (`missing` `amount is required`, `wrong` `amount must be an integer from -1000 to
1000`, `bad` NULL, -1,000..1,000). For `counter_show`: `args_known` (name `counter`; `before` `unknown argument; the
argument is counter`) and `counter` as above. If `args_failing`: `counts.answered {BAD_ARGUMENTS, counter 0, total
0, amount 0}` with the reader's text as its tail. Else `counts.ask_add {call, counter, amount}` or `counts.ask_show
{call, counter}`, `call` the `call.asked` fixed part copied whole.

#### `counts.counter` grows (T563c)

`systems/demo_tally/counts/counter` keeps its handler of `counts.add` and its fold of `counts.added` byte for byte,
and gains:

| Row | Rule |
|---|---|
| handler `counts.ask_add` (emits `counts.answered`, at most 1) | `counter` outside 1..64, or the held total outside -5,000..5,000: `{BROKEN}` (counter, total, amount 0); held plus `amount` outside the range: `{FULL, counter, total held, amount}`; else `{ADDED, counter, total held + amount, amount}`. Arithmetic in the order of `counter_on_add` (T1: the held total is checked before the sum) |
| handler `counts.ask_show` (emits `counts.answered`, at most 1) | `counter` outside 1..64 or the held total outside the range: `{BROKEN}`; else `{SHOWN, counter, total held, amount 0}` |
| fold of `counts.answered` in `counts.totals` | only `outcome` `ADDED` with `counter` 1..64 and `total` within -5,000..5,000 sets `total[counter - 1]` and counts a change as the fold of `counts.added` does; every other record changes nothing |

The fold is of the module's own record (AE1): a refused step leaves the total as it was. `call` is copied into every
answer; `text_bytes` 0. The counter's state, size and selector do not change. Merged tests the new rows break (an
"unhandled kinds" case naming 4100 to 4102, the fuzz target's kind mix) join T563c's paths by ruling AG1.

#### `counts.view` (`systems/demo_tally/counts/counts_view`, T563b)

Package `counts_view`, descriptor `counts_view_module`, name `counts.view`. One handler, `counts.answered`; emits
`call.reply` (at most 1); no selector, no read, no scratch. It builds the reply with `lib/view/rows` as 5.2 does
(`rows_prepare` with `event->call.ticket.conn`, the glue emit, `rows_fill`), one row of shape 1 per answer, numbers as
`rows_unsigned` (counter) and `rows_signed` (total, amount; a minus sign for negatives, no plus sign). The texts,
byte for byte:

| `outcome` | Text | `is_error` |
|---|---|---|
| `ADDED` | `Counter <counter> is now <total> (changed by <amount>).\n` | 0 |
| `SHOWN` | `Counter <counter> is <total>.\n` | 0 |
| `FULL` | `Refused: counter <counter> is <total>; adding <amount> would leave -5000 to 5000.\n` | 1 |
| `BAD_ARGUMENTS` | the tail's text as it is, no newline added | 1 |
| `BROKEN`, an outcome above 5 or 0 (T3), or `text_bytes` not the tail's length | `Refused: the counter could not be read or changed.\n` | 1 |

Bytes a client gets (state before: counter 3 at 7, counter 5 at 4,500, every other counter 0). The view's tests
(`systems/demo_tally/counts/counts_view/tests`) deliver the `counts.answered` each row yields; T563a's tests pin the
argument rows through the ask, T563c's the counter's rows, and T565 runs the whole table end to end:

| Arguments of `{"name":"counter","arguments":{"action":...}}` | Text | `isError` |
|---|---|---|
| `add`, `{"counter":3,"amount":5}` | `Counter 3 is now 12 (changed by 5).\n` | false |
| `add`, `{"counter":3,"amount":-20}` (after the row above) | `Counter 3 is now -8 (changed by -20).\n` | false |
| `show`, `{"counter":3}` (after the rows above) | `Counter 3 is -8.\n` | false |
| `show`, `{"counter":64}` | `Counter 64 is 0.\n` | false |
| `add`, `{"counter":5,"amount":1000}` | `Refused: counter 5 is 4500; adding 1000 would leave -5000 to 5000.\n` | true |
| `add`, `{}` | `counter is required` | true |
| `add`, `{"counter":3}` | `amount is required` | true |
| `add`, `{"counter":0,"amount":1}` | `counter must be an integer from 1 to 64` | true |
| `add`, `{"counter":"3","amount":1}` | `counter must be an integer from 1 to 64` | true |
| `add`, `{"counter":3,"amount":1001}` | `amount must be an integer from -1000 to 1000` | true |
| `add`, `{"counter":3,"amount":1,"x":1}` | `unknown argument; the arguments are counter and amount` | true |
| `show`, `{}` | `counter is required` | true |
| `show`, `{"counter":65}` | `counter must be an integer from 1 to 64` | true |
| `show`, `{"amount":1}` | `unknown argument; the argument is counter` | true |

#### `counts.members` (`systems/demo_tally/counts/counts_members`, T563c)

The sample's caller directory (D12, N7): every well-formed email gets the next person number. Package
`counts_members`, descriptor `counts_members_module`, name `counts.members`. Header `counts_members.h`:

```c
enum { COUNTS_MEMBERS_MAX = 64, COUNTS_MEMBER_EMAIL_MAX = 64 };

typedef struct {
    uint32_t person;
    uint16_t email_bytes;
    uint16_t reserved;
    char email[COUNTS_MEMBER_EMAIL_MAX];
} counts_member;

typedef struct {
    uint32_t count;
    uint32_t ignored;
    counts_member members[COUNTS_MEMBERS_MAX];
} counts_members_book;

typedef struct {
    counts_members_book book;
} counts_members_state;

_Static_assert(sizeof(counts_member) == 72, "a member is 72 bytes");
_Static_assert(sizeof(counts_members_book) == 4616, "the book is 4,616 bytes");

extern const ev_module counts_members_module;
```

A well-formed email is 1 to 64 bytes, every byte 0x21 to 0x7E, with exactly one `@` that is neither its first nor
its last byte. Two emails are the same by `caller_email_equal` (`lib/view/caller`, ASCII case ignored).

| Row | Rule |
|---|---|
| handler `caller.ask` (routed from Front; emits `caller.known` at most 1, `caller.refused` at most 1) | the tail not `email_bytes + name_bytes`: nothing (D31; Front's deadline answers the parked call). Else, the email being the first `email_bytes` bytes: not well-formed: `caller.refused {conn, email_bytes, reason CALLER_BAD_EMAIL}` with the email; held by member `p`: `caller.known {conn, person p}` with the held email; `count` 64: `caller.refused {CALLER_FULL}` with the email; else `caller.known {conn, person count + 1}` with the email. The name part is not kept |
| handler `rt.started` (emits `caller.known` at most 64) | `caller.known {conn 0, person, email}` for every member in book order (N7) |
| selector `counts.members` (`counts_members_book`), fold of `caller.known` (its own records, routed out to Front; AE6) | `person` equal to `count + 1`, `count` below 64, the email well-formed and not held: appended, `count` grows; `person` of a member already held with the same email: nothing; anything else: `ignored` + 1, saturating |

The book is never emptied: members survive a start and are sent again after it. A refused step adds no member (the
fold is of the module's own record, AE1) and Front's parked call is answered from the routed refusal (AE5, T553).

#### Tally's system (`systems/demo_tally/system`, T563d) and the served application (`apps/demo/app`, T564)

The phase 1 application stays as merged: `demo_application` (kiosk and tally) and `tally_system` are what the
runtime's exit check (`apps/demo/exit`) runs, and no line of them changes beyond the plan size T563a moves. The served
sample is a second declaration beside each:

- `systems/demo_tally/system` gains `tally_served_system` (`tally_served.c`, declared in `tally_system.h`), name
  `tally`, with its own static state objects: subsystem `counts` with the instances, in this order, `counts.counter`,
  `roll` (initial label `tally`), `call.unwrap_2` (`call_unwrap_2_module`, state `call_state`), `declare.rows` (the
  `initial` object of T557's README: `own` {2, 1} and the table `counts_ask_table`), `counts.ask`, `counts.view`,
  `counts.members`; foreign catalog `tally_foreign`; input `clock.tick` (`COUNTS_CLOCK_TICK`); no outlet; `step_bytes`
  524,288, `inbox_bytes` 4,096, `inbox_inputs` 2 (7.3). No line of `tools/evscopes.toml` changes: the scope file
  already names the sample's three system roots.
- `apps/demo/app` gains `demo_served_application` (`demo_served.c`, declared in `demo_app.h` with `enum {
  DEMO_SERVED_KIOSK = 0, DEMO_SERVED_TALLY = 1, DEMO_SERVED_FRONT = 2 }`): systems `kiosk_system`,
  `tally_served_system`, Front's system (T562b), so tally is system 2 and Front system 3 (7.1). Routes: the four
  kiosk–tally routes of `demo_application`, then `MCP_CALL_REQUEST_2` → `TALLY_FOREIGN_CALL_REQUEST_2`,
  `MCP_ENDPOINTS_VERDICT` → `TALLY_FOREIGN_ENDPOINTS_VERDICT`, `MCP_CALLER_ASK` → `COUNTS_CALLER_ASK`, and from tally
  `COUNTS_CALL_REPLY` → `MCP_CALL_REPLY`, `COUNTS_DECLARE_ROW` → `MCP_DECLARE_ROW`, `COUNTS_CALLER_KNOWN` →
  `MCP_CALLER_KNOWN`, `COUNTS_CALLER_REFUSED` → `MCP_CALLER_REFUSED`. Also: the table list `demo_served_tables[]`
  (`counts_ask_table`, Front's table) and the start check `demo_served_check` (`declare_tables_check` over it, 3.4
  point (a)); the root bindings `demo_served_bindings[]` (socket: Front's `http.send`, `http.received`,
  `rt.step_refused`; console: Front's `io.line`; HTTPS: Front's `outcall.request` with `outcall.answered` (the HTTPS
  driver stores a large answer as a blob answered by Front's `io.blob_stored`, 4.4); clock: Front's and tally's
  `clock.tick`; drop:
  the kiosk's `desk.answer`, below); and the template `evhost_config` (group 1 MiB, the scratch union of 2.7 for
  Front and tally, `counts_ask_scratch` and `declare_scratch` included).
- The kiosk's outlet `desk.answer` has no driver in the served binary (nothing pushes `desk.ask` there), and the root
  stops on an unbound outlet (7.2 step 4). T551b adds `ROOT_DRIVER_DROP` (6) to `root_driver`, additive: the loop
  takes each delivery for such a binding and drops it, counted, as it drops one marked "again"; the root refuses a
  drop binding whose entry is `outcall.request`, `io.blob_part`, `io.blob_close`, `io.line` or one of the socket's
  kinds (those have drivers). The served bindings use it for `desk.answer` only.

## 6. Paths

### 6.1 A tool call

1. The socket driver reads `POST /mcp`; the edge frames, checks the token and the origin, matches `/mcp` and
   `POST` against the endpoint rows, and writes `http.received` with `conn`, the path, the caller check, the `kid`,
   the verified email, the three header values and the body. The driver pushes it into Front (hold on `FULL`).
2. Front's step (time T, stamped by the host): `http.route` finds the `/mcp` row and passes (time known);
   `mcpserve.serve` finds the same row, which serves MCP, and runs
   `mcpwrap_route`; `MCPWRAP_CALL` with toolset and tool. It admits the caller with `caller_admit` and the
   directory: a known email gives the person.
3. It emits `call.request_<n>` through open slot `n - 1` (`n` the tool's system) with the ticket and the arguments,
   then `mcpserve.pending` (state 1, due T + 100 s).
4. The route carries the envelope into system `n`; its step has time T (N1). `call.unwrap_<n>` of the addressed
   subsystem re-emits `call.asked`; the `ask` emits the typed request or the closing `answered`; the handler
   decides and closes with `answered`; the view emits `call.reply`.
5. The route carries `call.reply` into Front (time T). `mcpserve.reply` finds the pending call by `conn`, renders
   the rows, runs `mcpwrap_answer` and emits `http.send` parts, the last with `last`.
6. The socket driver sends and closes, then pushes `http.closed`; the fold drops the pending call.

### 6.2 An unknown caller

At step 2 the email is not in the directory: `mcpserve.serve` emits `mcpserve.pending` (state 2, with the email and
arguments) and, for the first call parked on that email, `caller.ask` with the name `caller_name` gives. The
directory system answers `caller.known` (added, or the holder) or `caller.refused`. On `caller.known` Front
resumes the calls parked on that email, one per step (the first at once, the others at the next ticks, so a
third parallel first call waits at most two seconds): envelope, then `mcpserve.resumed {1}`; on `caller.refused` it answers
each with `caller_refusal_text` and `mcpserve.resumed {2}`. Today's texts and order hold: admission runs before any
argument is read.

### 6.3 `tools/list` and `initialize`

Answered in one Front step by `mcpwrap_route` over the server view of 4.10, built from `endpoints.menu` and
`endpoints.texts`; nothing is read from a blob or an earlier event. `mcp_handle` parses each family's schemas into
the scratch arena (1 MiB, reset after each family, as `famlist.c` does) and writes the body (61,272 bytes for the
club today) into the scratch's 262,144-byte `body` (today's `APP_BODY_CAP`); `ENDPOINTS_LIST_MAX` keeps the strings
it is built from at 98,304 bytes, so the body fits with room to spare, and a body that still does not fit gets
today's internal-failure answer, as today's server gives at the same size. `httproute_write_json` writes the head and
the body into the 262,400-byte `answer`. `mcpserve.serve` then emits the answer as a run of `http.send` records of
one `conn`: record `i` has `offset` = `i × 65,480`, `bytes` = `min(65,480, total - offset)`, `total` the answer's
length and `last` 1 on the final record; each is a full record of at most 65,552 bytes, under the 64 KiB event cap.
Today's list is one record (61,365 bytes with its 93-byte head). The largest answer, a full 262,144-byte body and a
head of at most 103 bytes (`HTTP/1.1 400 Bad Request`), is 262,247 bytes, more than the 261,920 of four parts, so it
is five records. `mcpserve.serve` declares `most` 5 for its `http.send` emit. `mcpserve.reply` declares `most` 4: the
largest answer to a call is a 32,767-byte text of control bytes, each escaped to 6 bytes, with a 256-byte id: at most
`6 × 32,767 + 6 × 256 + 120` = 198,258 body bytes and its head, 198,361 bytes, which is four parts (three hold
196,440); a tick's timeout answers are one part each. Section 7.3 counts these. The socket driver appends the parts
in `offset` order and sends them as one answer. So a larger list later still goes out. Byte equality with today is
the test of section 8.

### 6.4 Refusals and timeouts

| Case | Who answers | What |
|---|---|---|
| Unframeable, too large, forged, origin | `http.route` on `http.refused` | today's bare answer |
| Path or method matching no endpoint row | `http.route` on `http.refused {ENDPOINT}`, from `endpoints.rows` | 404, or 405 with `Allow` from the row |
| Wall clock unknown | `http.route` | 503 after the framing statuses and before 403, 404 and 405 (D21) |
| No reply 100 s after admission | `mcpserve.reply` in the `clock.tick` step that brings the call's 100 seconds left to 0 | tool result, `isError`, the unknown-outcome text |
| Front step refused | socket driver on `rt.step_refused` | bare 500 |
| Step of system `n` refused while handling the envelope, or the directory's step refused while handling `caller.ask` | `mcpserve.reply` at the next tick, from the folded routed refusal (ruling AE5) | today's internal-failure answer |
| Text above 32,768 bytes or an overflowing reply | `mcpserve.reply` | today's internal-failure answer |
| Envelope dropped by `call.unwrap_<n>` (of another start, or with a ticket, caller or reserved byte out of range) | `mcpserve.reply` in the `clock.tick` step that brings the call's 100 seconds left to 0 (D5, ruling AF2) | the unknown-outcome text: a malformed envelope is a defect of Front, not a client error |

The 100 seconds are counted only by `clock.tick` steps of Front (D18, ruling AE2); a `call.reply` step carries the
admission time T and never decides a timeout (N1).

### 6.5 A restart

1. `evhost_open` refolds and commits the OPEN group; from then on the host is open and takes pushes. It redelivers
   the last step group with the "again" flag (each driver as D23; the HTTPS driver's unknown-outcome pushes run
   after `rt.started`), then `rt.started` reaches every system (`runtime.md` 9.5, ruling Q1).
2. Front: `mcpserve.calls`, `caller.emails`, `signin.keys` and the fetch's in-flight call are emptied; every
   `declare.rows` starts sending its rows not accepted, 8 per step; the directory system re-sends `caller.known`
   for its people (N7). The root pushes `signin.issuer`; its step starts a key fetch, and tokens are `NO_KEYS`
   until it succeeds (J5).
3. Every `call.unwrap_<n>` takes the new `starts`; an envelope still on a link from the old start is dropped.
4. `outcall.queue` turns every call in flight into `outcall.done {UNKNOWN}` for its sync module; a want not yet
   gone stays queued and goes after the start (6.7).
5. The socket driver listens again with a new `starts`; nothing of the old connections is used.

### 6.6 An outgoing call

1. A sync module emits `outcall.want {call, service, operation, budget_ms, attempts_max, arg}` in any step.
2. `outcall.queue` queues it in the want's fold. In the next `clock.tick` step of known time with no call in flight
   for the service and its hold at 0, it emits `outcall.go` with the effective budget (0 is 10 s, above 15 s is
   15 s) and the stamps `start_by_us = now + 5 s` and `deadline_us = start_by_us + budget`; the go's fold opens the
   flight with `lost_left_s = 5 + budget + 15` seconds (at most 35).
3. The codec module turns `outcall.go` into `outcall.request` (templates, capture rules, `to_blob` for a paged
   read); it is an outlet.
4. The HTTPS driver, at its turn: a request that waited 5 s of its monotonic clock since its `take` is `TIMEOUT`
   with `exchanged 0`; else one exchange of at most the budget, then `outcall.answered`.
5. The codec reads the answer (or walks the blob with its `parse_next` continuation, `port.md` 4.7) and emits
   `outcall.result`. `outcall.queue` emits `outcall.done` with the outcome, whose fold closes the call; a failure
   with `exchanged 0` and attempts left is marked to repeat and goes again at a later tick; `Retry-After` holds the
   service for at most 3,600 seconds, counted down by ticks from the next one.
6. In the `clock.tick` step that brings `lost_left_s` to 0 with no result, `outcall.done {LOST}`. A result that comes
   after `LOST` or `UNKNOWN` finds no call and changes nothing. The sync module handles `UNKNOWN` and `LOST` with its
   class's handler (`port.md` 4.7): set `pull_before_push`, go to `CHECK`, or retry a read.

Every deadline is a count of seconds left, counted down in `clock.tick` steps by `1 + missed` (D18, ruling AE2); no
decision compares two wall-clock stamps, so a wall clock set back or forward neither delays nor hurries a call.

### 6.7 Waits for a driver's answer (rulings V1, V2; D37)

A driver's answer can be lost: it waits in memory until its step commits, and a crash after a later group committed
loses it, while its request is never delivered again (`runtime.md` 9.3 "answers to effects"). Every wait of this
file therefore has two ends besides the answer: `rt.started` ("outcome unknown") and a count of seconds left, counted
down by `1 + missed` at every `clock.tick` (D18, ruling AE2, "no answer"); a count set outside a tick step starts
at the next tick, so a deadline ends at most one second late, and a long stall ends every count at the first tick
after it. Each waiting task also carries `a_wall_clock_set_back_does_not_delay_a_deadline`,
`a_wall_clock_set_forward_does_not_end_one_early`, `a_long_stall_ends_every_deadline_at_the_first_tick` and
`a_refused_step_leaves_the_conversation_open` (3.11).

The state fields AE2 changes, per header (each a module's state, in no lock):

| Header | Before | After | Task |
|---|---|---|---|
| `lib/mod/outcall/outcall.h` | `outcall_slot.lost_at_us`, `anchored`; `outcall_service.backoff_until_us`, `backoff_pending_s`, `backing`; `OUTCALL_QUEUE_*_US` | `outcall_slot.lost_left_s`, `hold_s`, `repeat`, `fresh`; `outcall_service.hold_left_s`, `fresh`; `OUTCALL_QUEUE_*_S` (3.8 block) | T560b |
| `lib/mod/signin/catalog/signin_catalog.h` | `signin_pace.started_utc`, `last_ok_utc`, `last_failure_utc`; `signin_store.reserved[6]`; the key age as `now_utc - fetched_utc` | `start_age_s`, `ok_age_s`, `failure_age_s`, `reserved_age`, `reserved_time`; new `signin_limiter` (4.13 block); `signin_store.age_known`, `age_s`, counted up (3.7, ruling AF1) | T534g; T559 folds, T544b reads |
| `lib/mod/mcpserve` (its module header, not yet written) | the planned `due_us` per call | `left_s`, `fresh` per call; `due_us` stays in `mcpserve.pending` as a stamp | T553 |
| `lib/mod/declare` (its module header, not yet written) | none | `wait_left_s`, `fresh`, `seq` sent, refusal seen, per row of `declare.progress` | T557 |
| a blob stream's owner (the port's modules) | a due time | `left_s`, `fresh` per stream | the port's tasks |

An answer after its wait ended, or a second answer, changes nothing. The three tests of `runtime.md` 4.8 item 9 are
named in each task that owns a wait (section 10).

| Who waits (task) | For what | Deadline | At `rt.started` | What "unknown" means to the asker | Tests |
|---|---|---|---|---|---|
| `outcall.queue` (T560, T560b) | the codec's `outcall.result` for the go in flight, emitted in the step of the driver's `outcall.answered` | `lost_left_s`, 5 + the budget + 15 seconds (at most 35), set by the go's fold and counted from the next tick | every call in flight ends `outcall.done {UNKNOWN}`; a want not yet gone stays queued and goes after the start, since nothing of it left the host | `UNKNOWN` (in flight at a restart, or a request delivered again) or `LOST` (no result when `lost_left_s` reaches 0): the request may have left the host. `outcall` never repeats it; the sync module's class handler decides (`port.md` 4.7) | T560: the three of 4.8 item 9 |
| `signin.fetch` (T566) | `outcall.done {service 1}` of its call (from `outcall.queue`, in the step of the answer it ends), and an `outcall.answered` only for its own go (`go_seq`, T534e) | `outcall`'s: at most 32 ticks after the fetch started (one tick until the go, 5 s, the 10 s budget, 15 s more, one tick late at most) | `go_seq` and `asked` fold to 0; the fetch in flight ends on the queue's `UNKNOWN` done for its call (3.11) | a failed fetch: the keys stay as they are (none after a start, so tokens are `NO_KEYS`), `failures` grows and the next fetch waits for the back-off, as today's `keysync` after a failure; a key fetch is a `GET` of a public document, safe to repeat | T566: the three, and T4's two |
| `mcpserve.serve`, `mcpserve.reply` (T553, T554) | a sent call's `call.reply` (routed from the tool's system, whose chain may wait on a driver), a parked call's `caller.known` or `caller.refused` (routed from the directory system) | `left_s`, 100 seconds set by the fold of `mcpserve.pending` and counted from the next tick, for sent and parked calls alike (3.6) | `mcpserve.calls` is cleared: the client's connection belonged to the dead process, so nothing is owed; a `call.reply` or `caller.known` of an old call changes nothing | the tool result with `isError` and the unknown-outcome text of 1.1 row 4 | T553 (parked calls), T554 (sent calls): the three |
| the `http.send` reply path (T554, the socket driver) | nothing: `mcpserve.reply` emits every part of an answer in one step, and the call leaves `mcpserve.calls` at the part with `last`. `http.closed` is a notice nobody waits for: a lost one leaves a call only until its 100 seconds, counted by ticks, end, whose answer the socket driver drops (no slot holds that `conn`) | the socket driver closes a connection 110 s of socket time after the push when no `last` came (4.2) | the socket driver drops every `http.send` delivered again | | T554: `a_wait_with_no_answer_ends_at_its_deadline` also with the call's peer gone and its `http.closed` left out |
| `call.unwrap_<n>` (T558) | nothing: it re-emits the envelope as `call.asked` in the same step; the call's wait is Front's (row 3) | | it takes the new `starts`; an envelope of the old start is dropped (D27) | | none |
| the owner of a blob stream (the port's modules) | `io.blob_stored` for its stream | 60 seconds left, set by the fold of its own `io.blob_close`, counted by ticks (3.2) | the stream is "not stored" | not stored; storing again is safe because a blob is named by its content hash, so the owner may write the stream again; it never assumes a blob is stored without the answer | each owner's task (`port.md`): the three |
| a connector's sync module (`port.md` 4.7) | `outcall.done` of each want it emitted | none of its own: `outcall` answers every want exactly once (row 1) | its calls in flight come back `UNKNOWN` from `outcall.queue` in the `rt.started` step | its operation class's handler: ask before repeating, repeat a safe read, or report | each connector task: the three, with `outcall.done {UNKNOWN}`, `{LOST}` and a second `outcall.done` as the answers |
| `signin.check`, `declare.rows`, `endpoints.table`, `caller.directory`, `http.route` | no driver's answer: `signin.keys_wanted` asks nothing back; `declare.rows` takes `endpoints.verdict` by a route, which is durable, sends a row again when 60 seconds pass with no verdict seen (a refused step in Front, 3.11), and sends its rows not accepted again after every start | | as D7, D12, D25 say | | none |

Where a wait had no deadline before the ninth pass, one was added: the blob stream's 60 seconds (none was stated; "the
owner starts its stream again" said neither when nor by what) and `signin.fetch`'s answer check (`go_seq`), so a late
answer of an ended fetch cannot install keys. Every other wait already had both ends: `outcall` (`UNKNOWN`, `LOST`),
Front's calls (`rt.started`, 100 s).

Drivers wait for nothing. What each does with an effect request delivered "again" is 7.2's table: it is never
performed, and only the HTTPS driver pushes an answer for it (`outcall.answered {AGAIN, exchanged 1}`, read as
`UNKNOWN`). Every answer a driver pushes is best effort (D23). The host core's known limit (T519b,
`crash_after_the_start_group_loses_a_pushed_unknown_outcome`: the `AGAIN` answer pushed during redelivery is lost if
the process dies after the start group commits) changes nothing here: the call was in flight when `outcall.queue`
handled `rt.started`, so it is already `UNKNOWN`, and the `AGAIN` answer, when it does arrive, is a late answer.

## 7. Composition

### 7.1 What each system declares

| Generic module | Catalogs the subsystem lists | Instances, binds and slots |
|---|---|---|
| `http.route`, `mcpserve.serve`, `mcpserve.reply`, `caller.directory`, `endpoints.table`, Front's `declare.rows`, `signin.check`, `signin.fetch`, Front's `outcall.queue` | Front's `mcp` subsystem: `clock`, `io`, `http`, `call` (`call.request_<n>` of every system that exists, `call.reply`), `declare`, `endpoints`, `caller`, `mcpserve`, `signin`, `outcall` | `mcpserve.serve`'s open slots `n - 1` bound to `mcp`'s `call.request_<n>`, one per system that exists, Front's own included when a subsystem of Front answers tools (D36); 9 instances; `endpoints.table` and Front's `declare.rows` have `own` = Front's `mcp` address in their `initial` objects, checked by `endpoints_own_address_matches_the_plan` and `declare_rows_own_address_matches_the_plan` (3.10) |
| `declare.rows`, `call.unwrap_<n>` | every tool subsystem of a system other than Front: `clock`, `declare` (`declare.row`), `call` (`call.asked`, `call.reply`); not `call.request_<n>` or `endpoints.verdict`, which the system's foreign catalog lists (D36) | `call.unwrap_<n>` for its own system `n`; `declare.rows` initial content = the subsystem's tool rows (`declare.table`) and its own address (`declare.progress.own`), checked by `declare_rows_own_address_matches_the_plan` (3.10) |
| `outcall.queue` | each subsystem that calls out: `clock`, `outcall`, `io` (blobs) | one instance; the subsystem's `outcall.request` and `outcall.answered` are a root binding pair |

| Route | From | To |
|---|---|---|
| `call.request_<n>` | Front (`mcp`'s kind) | system `n`'s foreign kind, one-to-one; none for Front's own subsystems |
| `call.reply` | every tool subsystem of another system | Front's `mcp` kind, many-to-one |
| `declare.row` | every system with `declare.rows` | Front's `mcp` kind, many-to-one |
| `endpoints.verdict` | Front | the foreign kind of every system with `declare.rows`, one route each |
| `caller.ask` | Front | the directory subsystem's kind (Venue's `people` for the club, `demo_tally`'s `counts` for the sample) |
| `caller.known`, `caller.gone`, `caller.refused` | the directory system | Front's `mcp` kinds |
| `signin.fetch_status` | Front | Outside (port H10) |
| `signin.fetch_now` | Outside | Front's `mcp` kind |

| System | Inputs | Outlets |
|---|---|---|
| Front | `http.received`, `http.refused`, `http.closed`, `clock.tick`, `outcall.answered`, `io.blob_stored`, `signin.issuer` | `http.send`, `http.received` (for the 500 rule), `io.line`, `outcall.request` |
| A system that calls out | `clock.tick`, `outcall.answered`, `io.blob_stored` (one each per subsystem that lists the library) | `outcall.request`, `io.blob_part`, `io.blob_close` |
| Every system with tool subsystems | `clock.tick` (rows are sent 8 per tick, D7); `rt.started` without listing | `rt.step_refused` without listing |

`apps/demo`'s `demo_served_application` (kiosk system 1, tally 2, Front 3; 5.6): routes `call.request_2` Front →
tally's foreign kind, `endpoints.verdict` Front → tally's foreign kind, `call.reply` and `declare.row` tally `counts` →
Front `mcp`, `caller.ask` Front → tally `counts`, `caller.known`, `caller.refused` tally `counts` → Front `mcp`, plus the
runtime demo's kiosk–tally routes; no route carries `caller.gone`, which the sample never emits. `demo_front` has no
tool subsystem, so no open slot of Front's own is bound. The phase 1 `demo_application` (kiosk and tally) is unchanged
and stays what the runtime's exit check runs. At most 13 systems have tools (ruling AL1): `mcpserve.serve`'s request
handler declares three emits of its own beside one envelope slot per system, of 16; a tool of a system numbered 14 to
16 gets today's internal-failure answer, and the application's wiring test asserts no system above 13 declares
tools (T564).

### 7.2 The root and the start

`root_main` in this order:

1. Parse the command line (`clubd_parse_args` copied, with its usage text and exit code 2), minus `import`.
2. Load the credentials through `secrets_load`; check the access configuration (`ACCESS_*`, mode, the
   `--origin` values) at once, before any file is opened or any call made (m6); exit 1 with today's texts. From
   here on every exit calls `secrets_forget` first (4.4, `the_store_is_zero_at_every_exit`). Then the
   application's `check` (4.12), still before any file is opened: false exits 1 with `<program>: the tool table is
   invalid: <problem>`, today's words for a registry that fails its check (`<problem>` `tool <name> is declared twice`,
   `tool <name> runs from no action` and so on, one text per problem of 4.7).
3. Initialise the drivers and the loop; take the event file lock through the `ports_lock_t` adapter (`flock` on
   `<dir>/events.raw.lock`, today's "already running" text and exit code).
4. `evhost_open` with the application's template `evhost_config` (`runtime.md` 3.10; plan tables, memory, scratch
   union, sizes) completed by the root: `drvloop_deliver` as the outlet's `deliver`, the wall clock, the
   `ports_random_t` for a new file's value, a fresh `rawfile_guard`, `refusal_limit` 8 (E3) and
   `reserve_bytes` = the drain bound `D` of section 7.3 (rulings O, Q6), and the blob window through `evhost_set_blobs`
   before the open (`blobs_window` and the store, with no adapter, after T548b). The open delivers the last group "again" and
   then `rt.started`. `EVHOST_POISONED` exits 1 with `<program>: the event file is poisoned; reboot or verify it,
   then run <program> unpoison`; the other open failures exit 1 with the result's name. Then every outlet kind of
   every system of the application, `rt.step_refused` excepted, must have a binding; one that has none exits 1
   with `<program>: the outlet <system> <kind> has no driver` (T546b item 5), and the application's wiring test
   (T564) checks the same.
5. Push `signin.issuer` (the host of `ACCESS_ISSUER`) into Front, then run to idle, letting the HTTPS driver make
   at most four exchanges (the key fetch it starts).
6. Read `endpoints.table` through `evhost_state` and take its `rows` part; an invalid table, or one with no accepted endpoint row, exits 1
   with `clubd: the tool table is invalid: <problem>` as today (`<problem>` `no endpoint` for the second).
7. Listen, print the serving line, then `drvloop_turn` until a signal or a host failure; an append failure exits 3
   as today.
8. `DRVLOOP_LOW_SPACE` is an alert, not a failure (rulings O and R, also when routed records caused it): the root prints `<program>: low disk space: <free>
   bytes free, <P> needed to take new requests; waiting` to standard error, at most once a minute, with `<free>` and `<P>`
   from `evhost_space_read` (`free_bytes`, `push_mark`; 4.1 T546b item 1), and `<program>: disk space recovered`
   at the first turn that returns `DRVLOOP_OK` again. The first line comes in the turn in which the reading fell
   below `P`, whether or not anything was ready. Each driver holds as section 4.1 "Low space" says.

What each driver does with a delivery marked "again" (M2):

| Driver | Outlet kinds | On "again" | Pushes |
|---|---|---|---|
| HTTPS | `outcall.request` | never sent | `outcall.answered {AGAIN, exchanged 1}`, which the codec reports as `UNKNOWN` |
| socket | `http.send`, `http.received`, `rt.step_refused` | dropped: the connection belonged to the dead process | nothing (no `http.closed`: `rt.started` cleared `mcpserve.calls`) |
| blobs | `io.blob_part`, `io.blob_close` | ignored: staging was removed at start | nothing: no `io.blob_stored`; the owner ended its wait at `rt.started` (V2) and may write the stream again |
| console | `io.line` | dropped: printed or lost with the process; an operator line is never repeated | nothing |
| clock | none | nothing to do | nothing |

Every answer a driver pushes, after an exchange or for a request delivered again, is best effort: it is lost if the
process dies before its step commits while a later group is durable (ruling V1). No driver pushes an answer again
after a restart; the module that waits settles the wait (6.7).

The exit test of section 9 uses a counting fake of every driver: across a crash after delivery no effect is seen
twice.

### 7.3 Budgets, inboxes and free space (rulings Q6, S1)

Each system declares `inbox_inputs`, the most driver inputs queued at once; a driver whose push finds the inbox at
that count holds the input (D22). The numbers `port.md` cites for the club, and the demo's:

| System | Inputs | `inbox_inputs` | `inbox_bytes` | `step_bytes` | Why |
|---|---|---|---|---|---|
| club Front | `http.*`, `clock.tick`, `outcall.answered`, `io.blob_stored`, `signin.issuer` | 4 | 131,072 | 1,048,576 | two requests (65,512 bytes each in the inbox) or four small inputs; more wait in their drivers |
| club Outside | `clock.tick`, `outcall.answered` and `io.blob_stored` of each sync subsystem | 4 | 196,608 | 2,097,152 | one exchange per turn: an answer, its blob notice, ticks; the envelope cascade and bounded parse steps are `port.md`'s |
| club Venue | `clock.tick` of each subsystem that lists `clock` | 4 | 4,096 | 4,194,304 | ticks; a routed `call.request_1` reaches up to 5 tool subsystems' `call.unwrap`, and its static bound (at least 2,228,784, `port.md` 4.8) passes 2 MiB, so `port.md` raises the budget to 4 MiB (D37) |
| club Money | as Venue | 4 | 4,096 | 8,388,608 | as Venue; the routed `call.request_2`'s bound is at least 3,146,512, so 8 MiB (`port.md` 4.8, D37) |
| demo kiosk (system 1) | `desk.ask` | 64 | 8,192 | 1,024 | `runtime.md` 8.7, unchanged |
| demo tally (system 2) | `clock.tick` | 2 | 4,096 | 524,288 | ticks; a routed envelope's cascade is 4 records of at most 65,552 |
| demo Front (system 3) | as club Front | 4 | 131,072 | 1,048,576 | as club Front |

After T514b (ruling AA2) the floor holds one saved cut, `cut = 48 + group_bytes + 40 + slack` (`runtime.md` 8.7),
so `F = cut + (16 + 32,768 + 40 + 8,192) + Σ (step_bytes + 40 + 8,192)`: for the club `cut` is 8,396,888 and `F`
24,199,472, `S` 32,596,312, `P` 95,510,872 (91.1 MiB); for the demo `cut` is 1,056,856 and `F` 2,696,456, `S`
3,753,264, `P` 9,061,680 (8.6 MiB); `D` is unchanged. The merged code holds the figures without `cut` until T514b
merges.

The marks, by `runtime.md` 3.10 and 8.7 with block 4,096 (slack 8,192) and `group_bytes` the largest
`step_bytes`:

| Value | club | demo |
|---|---|---|
| `cut = 48 + group_bytes + 40 + 8,192` | 48 + 8,388,608 + 40 + 8,192 = 8,396,888 | 48 + 1,048,576 + 40 + 8,192 = 1,056,856 |
| `F = cut + (16 + 32,768 + 40 + 8,192) + Σ (step_bytes + 40 + 8,192)` | 8,396,888 + 41,016 + 1,056,808 + 4,202,536 + 8,396,840 + 2,105,384 = 24,199,472 | 1,056,856 + 41,016 + 9,256 + 532,520 + 1,056,808 = 2,696,456 |
| `S = F + group_bytes + 40 + 8,192` | 24,199,472 + 8,396,840 = 32,596,312 | 2,696,456 + 1,056,808 = 3,753,264 |
| `D = Σ inbox_inputs × step_bytes` | 4 × (1,048,576 + 4,194,304 + 8,388,608 + 2,097,152) = 62,914,560 | 64 × 1,024 + 2 × 524,288 + 4 × 1,048,576 = 5,308,416 |
| `P = S + reserve_bytes`, `reserve_bytes = D` | 95,510,872 (91.1 MiB) | 9,061,680 (8.6 MiB) |

The root sets `reserve_bytes = D`, computed from the declaration. The club server takes new requests while about
91 MiB are free beyond its file; that is the figure of section 1.2 (`plan/wave5/decisions.md` of 2026-12-02 says
83 MiB, the figure before the saved cut). A demo file written by phase 1 (group 131,072)
is refused by the phase 2 demo (`EVHOST_GROUP`, a step above the file's group); tests start from new files.

Front's step bound (`runtime.md` 7.2: `rec = 48 + round8(fixed + tail max)`, `R` = 65,552 for every entry with a
full tail, `N` the bound envelope slots: 4 for the club, 1 for the demo):

| Start kind | Cascade | Bound |
|---|---|---|
| `clock.tick` | 4 timeout answers, one resumed envelope per bound slot and `mcpserve.resumed`, a fetch start and its `outcall.go` → `outcall.request`, a `LOST` done and its status, 8 `declare.row` with their verdicts (8 × 32,960), one limiter line | `(5 + N) × R + 265,400`: club 855,368, demo 658,712 |
| `http.received` | the input, a bare answer, `N` envelope rows, `mcpserve.pending`, five `http.send` (the largest answer of a 262,144-byte body, 6.3), `caller.ask`, an access line, `keys_wanted` → status and want | `(8 + N) × R + 1,712`: club 788,336, demo 591,680 |
| `outcall.answered` | result → done → status, go → request, `signin.keys_fetched` | `2 × R + 3,384` = 134,488 |
| routed `caller.refused` | four answers | `4 × R + 336` = 262,544 |
| routed `call.reply` | four `http.send` (the largest rendered answer, 6.3) | `5 × R + 16` = 327,776 |
| `rt.started` | 8 rows and verdicts, an `UNKNOWN` done and its status | 263,920 |

The largest plus the 80 bytes of a refusal is below 1,048,576 for up to 6 bound slots; an application with more
target systems gives Front `step_bytes` 2,097,152. Tally's largest is a routed envelope (`4 × R + 16` = 262,224)
or a tick with 8 rows (262,968), below 524,288; every system passes `step-budget-exceeded` and `inbox-too-small`
with these figures (`inbox_bytes` at least the largest input: Front 65,512, tally 64). The bounds of Venue, Money
and Outside past the generic part are `port.md`'s (4.8), which raised Venue to 4 MiB and Money to 8 MiB and keeps
Outside at 2 MiB; a system declaration task that measures a larger bound doubles the budget and recomputes `D` and
`P` with this formula.

Envelopes per step are one per bound slot because `mcpserve.serve` resumes one parked call per step (section 6.2).

**The cost of the state check (test builds only).** With every state check on (`check_states`: the bench kit, the
fuzz targets and the tests that ask for it), a step digests each state it may write before and after. For
`endpoints.table` that is the whole 552,120-byte `endpoints_state`, about 2.5 ms a step (T556, in the fuzz build).
A production host checks no state, so none of the budgets above pays it. A test or fuzz target that steps a large
state through the kit budgets that cost against the 5 s a test target may take in the sanitizer build (T556's fuzz
target steps one input in eight through the kit).

### 7.4 Where `app_t` goes (consistency 14, m8)

| Field group of `systems/club/root/app/app.h` | New home |
|---|---|
| hub, log, replay | `lib/rt` (`evhost`) |
| HTTP buffers, connection state | `lib/drv/socket` |
| MCP server, registry, families | `endpoints.table`, Front's table, `mcpserve` scratch |
| access check, key store, access log limiter, key fetch (`keysync`, `keywire` session) | `lib/edge/access`, `signin.check`, `signin.fetch` |
| credentials | `lib/drv/secrets` |
| outside-call queue, budgets | `outcall.queue` |
| adapter sessions | captured secrets in `lib/drv/secrets` |
| text scratch (`APP_TEXT_CAP`) | `mcpserve` scratch, `rows_render` |
| slices of every tool group | the subsystems' states (`port.md`) |

## 8. Tests and simulation

| Area | Tests |
|---|---|
| Edge | every framing status and its order; `headers` set exactly for the lines present, an empty value included (T545b); origin, path and method; a forged token in both modes; the token never in any pushed payload; the work memory zero after each request, and a stack probe after a token check by the probe rule below; fuzz `edge_access_frame` |
| Stack probes (every probe test of this design: the edge's token zeroing, the HTTPS driver's fill and echo, `cred_text_shares`, `cred_index_finds`, the hmac and pct wipes) | Under the sanitizer build a probe is blind unless its test binary turns the sanitizer's fake stack off (`__asan_default_options` returning `detect_stack_use_after_return=0`), so frames lie on the real stack; and every probe test has a control: a function that plants the same bytes and returns without wiping, called through a volatile pointer, which the probe must find, so that a probe finding nothing proves a wipe and not a blind probe. The merged models are `lib/fmt/hmac/tests/wipe_test.c` and `lib/fmt/pct/tests/wipe_test.c` (T538c) |
| Loop (T546b) | `low_space_is_seen_in_one_turn_with_nothing_ready` (every driver holding below `P`: the turn returns `DRVLOOP_LOW_SPACE` and the next turn's drivers see `low_space`), `space_returning_clears_low_space_and_the_held_inputs_go_in_order`; `a_tick_reaches_a_flooded_inbox_by_the_second_turn` (a fake driver pushes into Front as fast as the inbox takes, and its outlet's take pushes again inside every delivery: over 600 simulated seconds every tick is in Front's inbox by the start of the second turn after it is due, with `missed` 0 while turns are under a second apart), `one_held_tick_does_not_hold_another_systems_tick`; `a_turn_stops_after_64_steps_and_the_next_starts_at_once` (the spinning outlet: other drivers get their turns, ticks are pushed, a second system's inputs are taken every turn); `a_stall_of_an_hour_pushes_one_tick_with_missed_3599`, `one_tick_per_binding_per_turn`, `a_held_tick_takes_the_seconds_that_pass_while_it_waits`, `missed_stops_at_the_top_of_its_type`; `away_is_the_time_since_the_turn_ended`; `the_loop_needs_no_wall_clock`; in `lib/drv/root`, `an_unbound_outlet_is_a_start_finding` |
| Socket | read and send deadlines minus away time; four slots; a held push stops accepting; buffers zero on every close; "again" dropped; 500 on a refused Front step |
| HTTPS | start-by passed gives `TIMEOUT` with no exchange; host-bound secrets; each output at its limit and one byte over (path 2,048, authorization 8,192 with a 4,096-byte token, body 16,384); capture: too long, twice, escaped, error body, each fails closed, with the plain fields still returned; "again" never sent; exchanges per logical request counted by the scripted transport. Echo (rulings AB1 to AB4): an answer sharing a run at its class minimum (8 bytes, 10 hex digits, 12 decimal digits) with a configured secret, a captured one, the base64 form of a Basic value or a percent form, in an inline body, in a body bound for a blob and in a plain field, written as is, with JSON escapes (`\u0041`, `\/`, `\"`) and with hex in the other case: `BAD_ANSWER`, no tail, no blob file, no `io.blob_stored`, no captured value, one operator line naming the host and the length only; the same runs one byte shorter are stored; an echo of the icash signature or of the d1 manage token (MACs, not forms) is stored; a 7-byte value, a 9-hex-digit value and an 11-digit value add no window, and the same values one byte longer do; an answer from a host with no secret is not read (`an_answer_from_a_host_without_secrets_is_not_searched`); `the_index_is_zero_after_every_turn`. Fill failures: a missing secret, a `D1_MANAGE_KEY` that is not hex and a value over its limit give byte-identical `outcall.answered` records; the operator line names the code and the secret, never the value |
| Secrets | a scan of every pushed payload and every blob file for the invented secret values (J2) |
| `lib/fmt/cred` | every form of section 4.11 against the old builders, the d1 manage token in its corrected order (24 symbols); depth 8 passes and 9 is malformed, the d1 form at depth 5 inside a `GROUP` and two encoders; each output limit at and one over; spans of every form (the Basic value, its base64 part, the signature, a percent-encoded session); plain fields: viva's `expires_in` as number and as string, above its most, icash's `status` as `1` and `"1"`, a 300-byte `error_message` cut at 256 without splitting a UTF-8 sequence or an escape, a plain field equal to or holding the captured secret refused, a name used as secret and plain malformed, a failed secret rule with the plain fields still read; `jpull` state and encoder bytes zero after every call; fuzz `cred_fill`, `cred_capture` and writer-then-fill |
| `lib/fmt/hmac`, `lib/fmt/pct` | the existing tests and the RFC 4231 vectors unchanged; a stack probe (a function called right after `hmac_sha256` at the same depth, with a 480-byte volatile local array, below the 512-byte frame limit) finds no 16-byte run of the key block, the inner pad or the outer pad, in the release mode (`-O2`) and the san mode; the same for the last `%XX` of `url_pct_encode` |
| `lib/fmt/mcpwrap` | the byte comparison of section 4.10; fuzz route |
| `lib/view/args*` | every argument case of `arguments.md` per reader; fuzz each reader |
| `lib/view/rows` | measure equals fill; render of every cell; fuzz `rows_render` |
| Generic modules | written on the bench kit of `runtime.md` 3.12b (`evtest_kit`, T521b): `evtest_kit_step` for a driver input with its cascade, `evtest_kit_deliver` and `evtest_kit_fold_outputs` for one handler, `evtest_kit_preset` for a state no fold reaches in a test's time, `evtest_kit_refold` to show the folds are a function of the records, `evtest_kit_refusal` for a refusal, `evtest_output_is` and `evtest_only_output` for outputs, the blob window for a handler that reads a blob. No module writes bench helpers of its own (open, deliver, fold, "the only output is"), and none a recording `ev_out` (consistency 11). Out-of-range fixed parts into every fold and handler (M3); the rules T1, T3 and T4 of `runtime.md` 4.8 item 8 with their tests, each fuzz target folding stored records with extreme values before it delivers; `signin_keys_fetched_fuzz`; `refuses_keys_not_whole_records` (4.13) |
| Waits | each wait of 6.7 with `a_wait_open_at_a_restart_is_settled`, `a_wait_with_no_answer_ends_at_its_deadline` and `an_answer_after_the_wait_ended_changes_nothing` in the task that owns it |
| Two systems, one slot | the J1 test in `lib/sim/hostsim/tests`: two systems both with a tool subsystem in slot 1; each call reaches only its own |
| Directory | parallel first calls of a new email; an existing person after a restart (N7); case-different emails |
| Time | a routed step with an old time never fires a timeout; a tick with a smaller time than the last does nothing |
| Full inbox | every driver holds and repeats at `inbox_inputs` and at the byte cap; no input lost |
| Key fetch | section 4.13's tests; in `hostsim`: a fetch after every start, `NO_KEYS` until it succeeds, hours of ticks with scripted failures and `Retry-After` (today's `keysync_storm_test.c` cases), the fetch answered from a blob |
| Signed-in callers | the fixture `lib/sim/hostsim/tests/fixtures/keys`: a JWKS document of the public moduli in `systems/club/access/tokencheck/tests/tk_moduli.c` and copies of its pre-signed tokens (`tk_tokens_*.c`), with the simulated wall clock set inside their validity; the scripted HTTPS transport serves the document for the issuer's `/cdn-cgi/access/certs`. No private key is needed and nothing outside phase 2 code is used |

`lib/sim/hostsim` gives port H11: a simulated clock, scripted MCP clients on an in-memory socket, scripted HTTPS
answers by service and operation, a crash at every write point and a restart, `hostsim_quiesce` (run every
system and driver until nothing moves), a count of exchanges per logical request, and the key fixture above, so
that the phase 3 parity runs sign callers in through the real key fetch.

A module's tests may use the generic modules of `lib/mod` (ruling AM2: `test_may_use` gains `lib/mod`): a test that
composes real modules (the key fetch with `outcall.queue`, Front's serve with its reply) proves more than a stand-in;
product code is unchanged, and a module still may not depend on another module.

## 9. Exit check of phase 2 (`apps/demo/root/tests`)

1. The sample binary (`demo_served_application`, 5.6) serves `tools/list`, `initialize` and a `counter` call through
   real drivers and a real socket, for a caller signed in with a fixture token whose key `signin.fetch` fetched from
   the scripted HTTPS transport after the start; the answers equal fixtures the test builds by calling today's
   `mcp_handle` over an `mcp_server_t` written by hand in the test from 5.6's rows (for `tools/list` and
   `initialize`) and 5.6's texts (for the call). Before the fetch succeeds the same call is refused as `NO_KEYS`, as
   today.
2. A new caller's first two parallel calls are both served; the directory system holds one member.
3. Crash at every write point of a call and restart: every call gets exactly one answer or none, the client sees
   no answer twice, no effect is seen twice by the counting fakes (M2), and the file replays `SAME`.
4. An idle server appends nothing but `clock.tick` records and, once an hour, the key fetch's records.
5. The sample has no tool code in Front: `systems/demo_front` holds only declarations, its `/mcp` endpoint row
   included; the requests of section 5.5 give today's 404 and 405, decided from that row, and a test build whose
   Front table declares the endpoint at `/other` serves MCP there and answers 404 at `/mcp`.
6. With the simulated file system's free space set below the push mark, the binary prints the low-space line,
   takes no new request and loses none; when space returns it serves them in order.
7. The phase's stored bytes per kind of request are measured and recorded (J9).
8. `tokens_are_refused_when_the_keys_are_a_day_old` (rulings U3, AF1): after one successful fetch the scripted
   HTTPS transport fails every later fetch; a call signed with a fixture token is served while the keys are below
   86,400 s old, counted by Front's ticks, and refused with the "cannot check" text from the tick that brings them
   to 86,400 on; `a_wall_clock_set_back_keeps_no_old_key_trusted`: the same with the simulated wall clock set back
   a day after the fetch (the fixture token's own `exp` and `nbf` still met) refuses at the same tick.
9. No secret is ever in an event (rulings AB1 to AB4): with a credentials file of invented values and the scripted
   HTTPS transport, `an_answer_echoing_part_of_a_configured_secret_stores_nothing`,
   `an_answer_echoing_part_of_a_captured_secret_stores_nothing`, `an_answer_echoing_part_of_the_basic_form_stores_nothing`,
   `an_escaped_echo_stores_nothing` and `an_upper_case_hex_echo_stores_nothing`: each answer, inline and bound for
   a blob, ends the call as `BAD_ANSWER` with no tail, no blob file and no `io.blob_stored`; a scan of the event file
   and the blob directory finds no run of 8 bytes of any secret or form, raw or folded; the operator line names the
   host only.
10. A call end to end in simulation (`lib/sim/hostsim`: the real host and drivers, the scripted client on the
   simulated listener; serve, reply and the tool subsystem in one run, which T554's own tests cannot show), each
   test replaying `SAME` after it: `a_counter_add_is_served_end_to_end` (the file holds, in order, Front's
   `http.received`, `mcpserve.pending` and `call.request_2`, tally's routed `call.request_2`, `call.asked`,
   `counts.ask_add`, `counts.answered` and `call.reply`, then Front's routed `call.reply` and `http.send`; the client
   gets 5.6's text; the total is folded), `a_counter_show_reads_the_total`, `an_argument_error_is_answered_with_its_text`
   (`amount` 1001), `a_full_counter_is_refused`, `every_row_of_5_6s_table_is_served` (the table of 5.6 in its order), `a_new_caller_is_added_once_for_two_parallel_calls` (item 2: one
   `caller.ask`, one `caller.known`, both calls served, `counts.members` holds one member, and after a restart the
   member is sent again and no ask is needed), `a_refused_tally_step_is_answered_with_the_internal_failure_text` and
   `a_call_tally_never_answers_ends_at_100_seconds`. The last two run a test application
   (`apps/demo/root/tests/variant_*.c`, as the runtime's exit check has its variants) whose `counts.ask` variant,
   for counter 62, emits a kind its descriptor does not declare (the step is refused, its refusal routed back, and
   `mcpserve.reply` answers at the next tick with today's internal-failure answer, exactly once), and for counter 63
   emits nothing (the call is answered by the tick that brings its 100 seconds to 0 with 1.1 row 4's text, and
   nothing else reaches the client); every other counter behaves as `counts.ask`.

## 10. Tasks

One task, one module; a task may also hold the one catalog directory it needs (H4, L). Lettered tasks share a
number (N2); each is one module, one worktree, one branch. "Opus" for a parser, an access decision or a file format
(H5); `lib/mod/http` is Opus as asked. "Runtime" names the exact tasks of `runtime.md` section 13 (S5; revision 5 adds only T522b, the check script changes, merged as T522c);
T510 is merged. A module task never edits a catalog directory: every entry and state type it uses is fixed in
section 3 and written by the catalog task, so two tasks never edit one catalog directory (S6). `tools/evscopes.toml`
is edited only by T562b and T563d, which never run at once.

| Task | Path | Model | Runtime | Host | Status |
|---|---|---|---|---|---|
| T530a | `lib/mod/clock/catalog` | Sonnet | T511, T512, T522 | | merged |
| T530b | `lib/mod/io/catalog` | Sonnet | T511, T512, T522 | | merged |
| T530c | `lib/mod/io/catalog`: `io_blob_stored.reserved` (5 bytes at 19) becomes `uint8_t outcome` and `uint8_t reserved[4]`, `IO_STORED_RESERVED_BYTES` 4, `IO_STORED_OK` 0 to `IO_STORED_EXPIRED` 4 (3.2), range `outcome` 0..4; `io.lock` produced again (lines `3 io.blob_stored <hash>`, a new `range field outcome 0 4` after `range field source 1 2`, `head 4 <hash>`), then Front's `mcp.lock` (`4 io.blob_stored <hash>`, the same new range line, `head 46 <hash>`); no kind number moves. Merged tests that pin the old bytes change: `io_rows_test.c` (the `reserved` row), `io_payload_test.c` (the stored record's reserved bytes), `io_lock_test.c`, and `mcp_catalog_test.c`'s `head 46` line | Sonnet | T511, T512, T522 | T530b, T534f (both produce Front's lock: one after the other) | merged |
| T531 | `lib/mod/http/catalog` (written but for `http.send`; it appends `http.send` as entry 3 and adds the ranges of 3.1, the three hashes it wrote stay) | Sonnet | T511, T512, T522 | | merged |
| T531b | `lib/mod/http/catalog`, ruling Z1: `http_received.reserved` at 47 becomes `uint8_t headers` with `HTTP_HEADER_VERSION` 1, `HTTP_HEADER_METHOD` 2, `HTTP_HEADER_NAME` 4 (3.1), range `headers` 0..7; the lock produced again with `python3 -I -B tools/evlock.py write lib/mod/http/catalog`; then `systems/demo_front/mcp/catalog/mcp.lock` produced again the same way, since it carries the entry's hash. Lock lines that change, in `http.lock`: `0 http.received <hash>`, a new line `range field headers 0 7` between `range field verb 1 8` and `range field body_bytes 0 61440`, and `head 4 <hash>`; in `mcp.lock`: `5 http.received <hash>`, the same new range line after its `range field verb 1 8`, and `head 46 <hash>`; every other line, every index and every kind number (4101 for `http.received`) stays. Merged tests that pin the old byte and change: `lib/mod/http/catalog/tests/http_rows_test.c` (the row `reserved`, `EV_RESERVED`, at 47 becomes `headers`, plain, with its range), `http_payload_test.c` `received_reserved_bytes_must_be_zero` (becomes `received_headers_above_seven_are_out_of_range` and `received_headers_zero_to_seven_pass`), the header's offset assertion, and `systems/demo_front/mcp/catalog/tests/mcp_catalog_test.c`, which pins the `head 46` line. The merge check's lock comparison reports the changed entry; ruling Z1 accepts it | Sonnet | T511, T512, T522 | T531, T562a | merged |
| T532 | `lib/mod/call/catalog` | Sonnet | T511, T512, T522 | | merged |
| T533a | `lib/mod/declare/catalog` | Sonnet | T511, T512, T522 | T532 (`call_address`) | merged |
| T533b | `lib/mod/endpoints/catalog` (with `endpoints_route_table`) | Sonnet | T511, T512, T522 | T532, T533a, T535 | merged |
| T533c | `lib/mod/endpoints/catalog`, the follow-up of T533b to 3.4 as the seventh pass completes it: the enums, `endpoints_text`, `endpoints_tool`, `endpoints_family`, `endpoints_action`, `endpoints_server`, `endpoints_menu`, `endpoints_texts` after the merged types, which stay byte for byte; size and offset assertions; `ENDPOINTS_ROWS_MAX == HTTPROUTE_ROWS_MAX` and `ENDPOINTS_PATH_MAX == HTTPROUTE_PATH_MAX`; the README's state section. Tests: `endpoints_state_test` grows (every new size and offset, the menu's parts at 0, 16, 96, 11,616 and 13,152, the module state's parts at 0, 584 and 27,560 each 8-aligned, no implicit padding); `endpoints_route_test` keeps its cases (a row not accepted keeps its index as an empty path); the lock test and lock unchanged (no entry changes) | Sonnet | T511, T512, T522 | T533b, T535b | merged |
| T533d | `lib/mod/endpoints/catalog`, the fourteenth pass (3.4): `endpoints_state` (`own`, `reserved`, `rows`, `endpoint_hash`, `menu`, `texts`), `ENDPOINTS_STATE_BYTES` 552,120 and its size and offset assertions, additive; the README's state section (one selector, `own` from `initial`). Tests: `endpoints_state_test`'s module-state case becomes the header's (parts at 0, 8, 592, 848 and 27,824, each 8-aligned, no implicit padding); lock and lock test unchanged | Sonnet | T511, T512, T522 | T533c | merged |
| T534a | `lib/mod/caller/catalog` | Sonnet | T511, T512, T522 | | merged |
| T534b | `lib/mod/mcpserve/catalog` | Sonnet | T511, T512, T522 | | merged |
| T534c | `lib/mod/signin/catalog` (entries of 3.7, key store, `signin_pace`) | Sonnet | T511, T512, T522 | T537 | merged |
| T534d | `lib/mod/outcall/catalog` (`outcall.answered` with the plain fields of 3.8, 104 bytes) | Sonnet | T511, T512, T522 | | merged |
| T534e | `lib/mod/signin/catalog`, the follow-up of T534c: `signin_pace` gains `uint64_t go_seq` after `issuer_pad`, at 320, and `SIGNIN_PACE_BYTES` becomes 328 (4.13, 6.7); the offset and size assertions, the state test and the README's state section follow; no entry changes, so the lock and its test stay | Sonnet | T511, T512, T522 | T534c | merged |
| T534f | `lib/mod/mcpserve/catalog`, ruling Z1: `mcpserve_pending.reserved` (`uint16_t` at 34) becomes `uint8_t headers` at 34 and `uint8_t reserved` at 35 (3.6), range `headers` 0..7; the lock produced again, then Front's `mcp.lock` again. Lock lines that change, in `mcpserve.lock`: `0 mcpserve.pending <hash>`, a new line `range field headers 0 7` after `range field email_bytes 0 254`, and `head 2 <hash>`; in `mcp.lock`: `33 mcpserve.pending <hash>`, the same new range line, and `head 46 <hash>`; no kind number moves (4129). Merged tests that change: `mcpserve_rows_test.c` (the `reserved` row at 34 becomes two rows), `mcpserve_payload_test.c` `pending_reserved_bytes_must_be_zero` (now the byte at 35; plus `pending_headers_above_seven_are_out_of_range`), the offset assertions, and `mcp_catalog_test.c`'s `head 46` line again | Sonnet | T511, T512, T522 | T534b, T531b (both produce Front's lock: one after the other) | merged |
| T534g | `lib/mod/signin/catalog`: `signin_pace`'s three times become `start_age_s`, `ok_age_s`, `failure_age_s`, `reserved_age`, `reserved_time` (size and every other offset stay); `signin_limiter` (16 bytes) added (4.13, ruling AE2); assertions; README; tests `signin_state_test`'s offsets; lock unchanged (state is not in it). Also (ruling AF1, sixteenth pass): `signin_store.reserved[6]` at 2 becomes `uint8_t age_known` at 2, `uint8_t reserved[SIGNIN_STORE_RESERVED_BYTES]` at 3 and `uint32_t age_s` at 4, `SIGNIN_STORE_RESERVED_BYTES` 1, size 2,904 and every other offset unchanged (3.7); their assertions and `signin_state_test`'s store case; README | Sonnet | T511, T512, T522 | T534e | merged |
| T535 | `lib/fmt/httproute` | Opus | none | | merged |
| T535b | `lib/fmt/httproute`, the follow-up of T535 to 4.5 as the sixth pass revises it: the enum `HTTPROUTE_ROWS_MAX` 8, `HTTPROUTE_ORIGINS_MAX` 8, `HTTPROUTE_PATH_MAX` 64 and the fail-closed rules above them; `httproute_write_json` with its twin of `route.c`'s body answers (status 200 and 400 bodies, an empty body with `has_body`, a short buffer); the README's interface, limits and departures updated (no "no writer for a body" departure) | Opus | none | T535 | merged |
| T536 | `lib/fmt/credfile` | Opus | none | | merged |
| T537 | `lib/fmt/keyset` | Opus | none | | merged |
| T538 | `lib/fmt/cred` (written against 4.11 before the fifth pass) | Opus | none | | merged |
| T538b | `lib/fmt/cred`, the follow-up of T538 to 4.11 as the fifth pass revises it: the header changes listed there; depth 8 counted in operations, `open` and `segments` used; per-output limits through `cred_filled.most` and `CRED_VALUE_MAX` in place of `CRED_OUT_MAX`; spans; plain fields and `cred_put_plain`; field paths `<key>.<key>`; the d1 manage token test in its corrected order; `jpull` state and encoder bytes zeroed; the tests of section 8 | Opus | none | T538 | merged |
| T538c | `lib/fmt/hmac` and `lib/fmt/pct`: every buffer that held key material is wiped before every return, results unchanged (their tests and the RFC 4231 vectors pass as they are); in `hmac_sha256` `k0`, `pad` and `inner`, in `hmac_sha256_verify` `mac`, in `hmac_hex_decode` `bytes`, with `mbedtls_platform_zeroize` (`mbedtls/platform_util.h` of the gate's mbedTLS, which `lib/fmt/hmac` already links); in `url_pct_encode` the triple `t`, through a `volatile char *` store loop (`lib/fmt/pct` does not link mbedTLS). Neither wipe can be dropped under the sealed flags: `mbedtls_platform_zeroize` is compiled in mbedTLS's own translation unit and calls `memset` through a volatile function pointer, and the sealed flags have no link-time optimisation, so the caller's compiler can neither see nor remove it; every store through a volatile lvalue is an observable side effect (C17 5.1.2.3) that no optimisation level may remove. The stack probe test of section 8 | Sonnet | none | | merged |
| T538d | `lib/fmt/cred`: a returned plain text at least the echo minimum long that occurs inside a secret seen on a secret path is `REFUSED` (4.11 "What the checks leave"); test `piece_of_a_secret_is_refused` | Opus | none | T538b | merged |
| T538e | `lib/fmt/cred`: ruling X1, one shared-run rule in place of the whole and piece checks (4.11) | Opus | none | T538d | merged |
| T538g | `lib/fmt/cred`: `cred_text_shares` (4.11, ruling X2), additive, with the tests listed there | Opus | none | T538e | merged |
| T538h | `lib/fmt/cred`: `cred_index`, `cred_index_add`, `cred_index_seal`, `cred_index_finds`, `cred_index_wipe` and `cred_fill_forms` (4.11, rulings AB1 to AB3), additive, with the tests and the fuzz target listed there; README | Opus | none | T538g | merged |
| T539 | `lib/fmt/mcpwrap` (its branch renames `mcpwrap_out.id` and `mcpwrap_reply.id` to `id_text` and the parameter `in` of `mcpwrap_route` to `request`, as 4.10 now fixes, and states the contract rows of 4.10) | Opus | none | | merged |
| T540a | `lib/view/args` | Opus | none | | merged |
| T540b | `lib/view/argday` | Opus | none | T540a | merged |
| T540c | `lib/view/argnum` | Opus | none | T540a | merged |
| T540d | `lib/view/argtext` | Opus | none | T540a | merged |
| T540e | `lib/view/argcode` | Opus | none | T540a | merged |
| T540f | `lib/view/argpick` (`args_ref` with the field `number`, 4.9) | Opus | none | T540a | merged |
| T541 | `lib/view/rows` | Opus | none | T532 | merged |
| T541b | `lib/view/rows`, the follow-up of T541 to 4.6 as the eighth pass revises it: the fields `shown`, `column`, `flat`; `ROWS_TAG_SPACED` and `rows_text_spaced`; `rows_pad_to`, `rows_unsigned_right`, `rows_signed_right`, `rows_cents_right`, `rows_shown`, `rows_column`, `rows_restore`; the flat form; README. Tests: every tail T541's tests pin renders the same bytes; the four layouts of T541 again without `tests/pen.c` (deleted), each test stating the lines of view code it takes (the `people` replies of 5.3, the `resvtool` booking reply, the `closetool` profit and loss table, the `list_reservations` page cut at its budget with its "more" line, against today's tools on 192,452 bytes of text, 256,076 tail bytes; the 268,816 bytes this row first gave could not be reproduced); `a_full_text_of_small_cells_is_written_flat`; `spaced_text_matches_resvtool_put_value`; `pad_and_right_align_at_and_past_the_column`; `restore_undoes_a_line_in_both_passes` | Opus | none | T541 | merged |
| T541c | `lib/view/rows`, the follow-up of T541b (4.6, tag 8): `ROWS_TAG_MASKED` 8, `ROWS_MASK_SPACE` 1, `ROWS_MASK_QUESTION` 2 and `rows_text_masked`; the renderer refuses any other rule; README. Tests: `masked_text_matches_postool_and_caltool` and `masked_text_matches_shifttool`, twins of those tools' loops over every byte value; `shown` and `column` of a masked cell; a masked cell inside a flat reply; a tail with rule 0 or 3 is `ROWS_MALFORMED`. Needed before phase 4 ports those tools | Opus | none | T541b | merged |
| T542 | `lib/view/declare` (the 16-byte wire header and the caps of 4.7) | Opus | none | T533c | merged |
| T542b | `lib/view/declare`, 4.7 "Across the tables of an application" (3.4 point (a)): `DECLARE_E_SHARED` 5 and `DECLARE_E_UNRUN` 6 appended to `declare_problem`, `DECLARE_TABLES_MAX` 80, `declare_clash` and `declare_tables_check`, additive; README. Tests: the eight of 4.7 (`a_tool_in_two_tables_is_shared` to `counts_at_and_past_their_limits`), every merged test unchanged | Sonnet | none | T542 | merged |
| T543 | `lib/view/caller` | Opus | none | T531 | merged |
| T544 | `lib/edge/tokencheck` (ruling U, 4.5) | Opus | none | T534c, T537 | merged |
| T544b | `lib/edge/tokencheck`, ruling AF1 (4.5 "The key age", 3.7): `E_NO_KEYS` when `keys->age_known` is not 1 or `keys->age_s` is 86,400 or more; `fetched_utc` no longer read; `exp`, `nbf` and `E_CLOCK` unchanged; header unchanged (the store type is the catalog's, T534g); README. Tests: `a_wall_clock_set_back_does_not_keep_old_keys_trusted` (a store of age 86,400 whose `fetched_utc` equals `now_utc` is `E_NO_KEYS`), `a_wall_clock_set_forward_does_not_end_trust_early` (age 10, `fetched_utc` two days before `now_utc`: `OK`), `keys_of_age_86399_are_trusted`, `keys_of_age_86400_are_not_trusted`, `keys_of_unknown_age_are_never_trusted` (`age_known` 0 with age 0 and a fresh `fetched_utc`), `exp_and_nbf_still_follow_the_wall_clock`; the merged tests of the age rule (`edgetoken_time_test.c`, `edgetoken_order_test.c`, the fixture `edgefx.c`, `edgetoken_records_fuzz.c`) rewritten on the age; the comparison with today's `tokencheck` feeds `age_s = now_utc - fetched_utc` where that is not negative and leaves the rest as it is. Its paths grow, as ruling AG1 allows, by the merged tests of `lib/edge/access` that build a store (`tests/edgekit.c`, `access_store_test.c`, `access_store_fuzz.c`): each sets the age where it set `fetched_utc`, expectations unchanged; so it starts after T545b merges | Opus | none | T544, T534g, T545b | merged |
| T545 | `lib/edge/access` (`edgetoken_run` on the store the keys reader returns, 4.5; the unchecked email claim of log mode taken from the token by the edge itself when the verdict is not `OK`, as today's `caller.c` takes it, ruling U; the service identity mapped to 2 or 3 by `ACCESS_READER_CLIENT_ID`) | Opus | none | T531, T533b, T535, T535b, T543, T544 | merged |
| T545b | `lib/edge/access`, ruling Z1: `http_received.headers` set exactly for the MCP header lines present, an empty value included (4.5); README. Tests: `headers_match_the_lines_present` (the eight combinations, each with an empty and a non-empty value); the comparison with today's server extended to a present and empty `MCP-Protocol-Version`, `Mcp-Method` and `Mcp-Name`, alone and together, each refused or served exactly as today (`lib/fmt/httpsrv/src/lex.c:122` gives a present header a pointer even when empty; `lib/fmt/mcp/src/era.c:13` decides presence by it; `era.c:19` and `:61` to `:65` refuse an empty version as not served; `era.c:26` to `:29` take an empty method or name as present) | Opus | none | T545, T531b | merged |
| T546 | `lib/drv/loop` | Sonnet | T519b | T530a | merged |
| T546b | `lib/drv/loop`, the follow-up of T546 to 4.1 "T546b": ticks first in every turn, one inlet and buffer per tick binding, one tick per binding per turn with `missed`; the run bounded by `DRVLOOP_RUN_STEPS` (64) with `work_left`; `low_space` from `evhost_space_read` below the push mark; `wall` dropped from `drvloop_config`; `away_ms[]` renamed `turn_ended_ms[]`; README; the merged tests that read `tick_inlet` rewritten; the loop tests of section 8 and the fuzz target extended with a flooding driver and a spinning outlet | Opus | the runtime task that adds `evhost_space_read` (4.1 T546b, for the runtime designer to number) | T546 | merged |
| T547 | `lib/drv/secrets` | Opus | none | T536 | merged |
| T547b | `lib/drv/secrets`: `secrets_for_host_at` (4.4), additive, with the tests listed there | Sonnet | none | T547 | merged |
| T548 | `lib/drv/blobs` | Opus | T519b | T546 | merged |
| T548b | `lib/drv/blobs`, 4.4 "T548b": `blobs_window` of `evhost_blob_fn`'s type; `blobs_put_request.kind` and the answer to the subsystem that asked; every known failure answered at once with `io.blob_stored.outcome`; a stream idle `BLOBS_STREAM_IDLE_MS` (120,000) ended and answered `EXPIRED`; `BLOBS_WINDOWS` asserted against the engine's window count; README; the tests named in 4.4 | Opus | T519b, T517c (the engine's window count, 4.4 item 6) | T548, T530c | merged |
| T549 | `lib/drv/socket` | Opus | T519b | T545, T546 | merged |
| T549b | `lib/drv/socket`, 4.2 "T549b": the wait through `plis_wait_some`, on the listener only when the driver may accept and on a socket only in a state it reads in this turn; at most one `http.closed` per request, a late part dropped and counted in `sock.dropped` (the last `reserved` field renamed, same size); the "Outlets" rule as corrected; `socket_kit`'s network answers `wait_readable` with `n` 0 as a wait and counts the waits that return early with nothing to do; README ("Known limit: waits that return at once" removed). Tests: the five of 4.2 "T549b" for this task; the fuzz target's count of early waits and its exactly-one-notice check with late parts; every other merged test unchanged | Opus | T519b | T549, T567 | running |
| T550 | `lib/drv/https` (with the per-output fill regions of `work`, `cred_fill_forms` for every fill, the echo check of rulings AB1 to AB4 with its `cred_index` in the driver's object (4.3), the start-by and the exchange deadline on the monotonic clock (AE2), `exchanged` 0 only when no request byte left the host with `a_failed_connect_is_not_exchanged`, `a_failed_handshake_is_not_exchanged` and `a_write_failing_after_one_byte_is_exchanged`, the status of a refused answer stored and its length on the operator line (AE3), the three duties of 4.4, the plain fields of `outcall.answered`, every fill failure as `NO_SECRET`, `blobs_put` with the asker's kind (4.4 T548b item 2), the operator lines, and the HTTPS tests of section 8); `lib/drv/secrets/README.md`'s paragraph on its one caller (the driver indexes every value it holds for a host) | Opus | T519b | T534d, T538b, T538d, T538h, T547, T547b, T548, T548b | merged |
| T551 | `lib/drv/root` (the low-space line from `evhost_space_read`, the unbound-outlet start finding, 7.2; `root_config.check` run at step 2, tests `a_failed_start_check_exits_1_before_the_open` (no file, no lock taken, the store zero at exit) and `a_null_check_is_none`) | Opus | T519b | T546 to T550, T546b | merged |
| T551b | `lib/drv/root`, 4.12 "T551b": `ROOT_DRIVER_DROP` (6) appended to `root_driver`; `wire_one` takes it for any outlet but Front's kinds and the driven entries listed there, the loop drops and counts its deliveries; README. Tests: `a_drop_binding_counts_and_drops`, `a_drop_binding_of_a_driven_kind_does_not_fit`, `an_unbound_outlet_still_stops_the_start`; every merged test unchanged | Sonnet | T519b | T551 | waiting |
| T552 | `lib/mod/http` (bench kit (`runtime.md` 3.12b); T1: the fuzz target presets `endpoints.rows` with counts and lengths past their caps before it delivers; it handles no reply from another system and waits for no driver, so T3, T4 and 6.7 do not apply) | Opus | T521b, T521c | T531, T533b, T535, T535b | merged |
| T553 | `lib/mod/mcpserve` (`mcpserve.calls` keeps each call's `left_s` (100, `fresh`) from the fold of `mcpserve.pending`, counted down by ticks; a call is closed only by the fold of the subsystem's `http.send` with `last` and marked gone by `http.closed` and `rt.started` (3.11); a refusal routed back for an envelope or a `caller.ask` marks the call refused (AE5); tests `a_refused_step_leaves_the_conversation_open`, `a_refusal_routed_back_is_answered` (envelope and `caller.ask`), `a_wall_clock_set_back_does_not_delay_a_deadline`, `a_wall_clock_set_forward_does_not_end_one_early`, `a_long_stall_ends_every_deadline_at_the_first_tick`; the server view of 4.10, `mcpwrap`'s renamed fields `id_text` and parameter `request`, the 262,144-byte body, the answer as up to five `http.send` of 6.3; `mcp_in_t` built from the parts and `headers` (3.1, 4.10), a part with its bit clear answered as damaged, tests `an_empty_version_header_answers_as_today`, `an_empty_method_header_answers_as_today`, `a_part_without_its_bit_is_refused`; bench kit (`runtime.md` 3.12b); T1: the fuzz target folds stored `mcpserve.pending`, `mcpserve.resumed` and `caller.known` records with extreme values before it delivers; T3: a `caller.refused` reason it does not know answers the "could not be added" text; T4 on `caller.known` and `caller.refused`: `a_repeated_reply_is_not_answered_again`, `a_reply_to_a_request_never_asked_is_not_answered`; the waits of its parked calls (6.7): `a_wait_open_at_a_restart_is_settled` and `an_answer_after_the_wait_ended_changes_nothing` (a `caller.known` after the call was answered at its due time sends no envelope); the deadline test is T554's, whose module answers at the due time) | Opus | T521b, T521c | T533c, T534a, T534b, T534f, T535b, T539, T543, T545b | merged |
| T554 | `lib/mod/mcpserve/reply` (answers each call whose `left_s` the tick brings to 0, test `a_reply_at_100_seconds_counted_by_ticks`; `http.send` `most` 4, 6.3; `mcp_in_t` built from `mcpserve.pending`'s parts and `headers`, test `an_empty_version_header_is_answered_as_today`; bench kit (`runtime.md` 3.12b); T1: the fuzz target folds stored `mcpserve.pending` records and routed refusals with extreme values first; T3: a `call.reply` flag or a refusal reason it does not know gets today's internal-failure answer; T4 on `call.reply`: `a_repeated_reply_is_not_answered_again`, `a_reply_to_a_request_never_asked_is_not_answered`, `a_reply_after_a_stored_answer_is_not_answered`, `a_first_reply_for_a_seen_unanswered_request_is_answered`; the waits of 6.7 for sent and parked calls: `a_wait_open_at_a_restart_is_settled`, `a_wait_with_no_answer_ends_at_its_deadline`, `an_answer_after_the_wait_ended_changes_nothing`, the deadline test also with the peer gone and its `http.closed` left out) | Sonnet | T521b, T521c | T533c, T535b, T541b, T553 | merged |
| T555 | `lib/mod/caller` (bench kit (`runtime.md` 3.12b); T1: the fuzz target folds stored `caller.known` and `caller.gone` records with extreme values first; `an_empty_email_is_never_admitted`: a `caller.known` with an empty email adds no entry and an empty email finds none, 4.8; fold only, so T3, T4 and 6.7 do not apply) | Sonnet | T521b, T521c | T534a | merged |
| T556 | `lib/mod/endpoints` (one selector `endpoints.table` of `endpoints_state` with one fold of `declare.row`; `endpoints_decide(state, row, wire)` shared by the handler and the fold; rule 2 against `own`; rule 5 for endpoint rows against `endpoint_hash`; `endpoint_count` the highest accepted index plus one; the packed texts; tests: every verdict row of 3.4, `the_fold_and_the_verdict_agree_on_every_row` (for each fuzz input, the state after the fold equals the change the verdict announced), `a_row_of_a_refused_step_is_accepted_again_unchanged`, `a_family_row_from_another_address_changes_nothing`, a replaced and a retired row moving the texts, replay giving the same bytes, the club's full table at 125,000 text bytes, `FULL` at each cap; bench kit (`runtime.md` 3.12b); T1: the fuzz target folds stored `declare.row` records with extreme lengths and indexes first; it answers requests, not replies, and waits for no driver) | Opus | T521b, T521c | T533d, T542 | merged |
| T557 | `lib/mod/declare` (a row sent with no verdict seen is sent again when its 60 seconds, counted by ticks, reach 0, tests `a_row_whose_verdict_was_lost_is_sent_again`, `a_refusal_routed_back_is_answered` (the row sent again at the next tick), `a_refused_step_leaves_the_conversation_open` and the three clock tests of 6.7; the folded selector `declare.progress` with `own` from `initial`: the fold takes only `endpoints.verdict` and `declare.row` records whose address equals `own`; with `declare_rows_writes_its_own_address` and `a_routed_row_of_another_system_is_not_marked_sent`; `a_row_a_verdict_cannot_name_is_never_sent` (an `own` outside 1..16 or 1..5, or a row index above 191, sends nothing, 3.4 point (b)); bench kit (`runtime.md` 3.12b); T1: the fuzz target folds stored verdicts with extreme values first; T3: a verdict value it does not know folds as not accepted, so the row is sent again after the next start, `a_verdict_it_does_not_know_leaves_the_row_unaccepted`; verdicts are folded, never handled, so T4 holds by the fold: a verdict for another address or a row never sent changes nothing, `a_reply_to_a_request_never_asked_is_not_answered`; no driver wait, 6.7) | Sonnet | T521b, T521c | T533a, T533b, T542 | running |
| T558 | (merged as built; D5 and D27 now say its start rule, equality, and D31 where a count lives) `lib/mod/call` (bench kit (`runtime.md` 3.12b); T1: the fuzz target folds stored `starts` and envelopes with extreme values first; it handles requests only and waits for nothing, 6.7) | Sonnet | T521b, T521c | T532 | merged |
| T559 | `lib/mod/signin` (the limiter `signin.limiter` as 4.13 gives it, its window counted by ticks, tests `the_limiter_window_counts_ticks` and the three clock tests of 6.7; `signin.keys` folds `signin.issuer` into its own `issuer` and takes a fetch only when the record's issuer equals it, test `keys_of_another_issuer_change_nothing`; the fold of `signin.keys` sets `fetched_utc` to the head time of `signin.keys_fetched` in whole seconds, 0 when unknown or not positive, for people (U3), and the store's age (ruling AF1, 3.7): a taken fetch sets `age_s` 0 and `age_known` 1, each `clock.tick` adds `1 + missed` saturating, `rt.started` empties the store: tests `keys_take_the_fetch_records_time`, `the_key_age_counts_ticks`, `the_key_age_ignores_the_wall_clock` (set back and forward), `keys_after_a_start_are_of_unknown_age`, `a_refused_part_leaves_the_age`, `a_long_stall_ages_the_keys_at_the_first_tick`; bench kit (`runtime.md` 3.12b); T1: `signin_keys_fetched_fuzz` folds stored records with extreme values first; it handles no reply and waits for no driver) | Opus | T521b, T521c | T534c, T537, T534g | merged |
| T560 | `lib/mod/outcall` (every want gets exactly one `outcall.done`, a want not yet gone kept across a start, 3.8 and 6.7; bench kit (`runtime.md` 3.12b); T1: the fuzz target folds stored wants, gos and results with extreme values first, `deadline_us` near `INT64_MAX` included; T3: an outcome it does not know ends the call `UNKNOWN`, `an_outcome_it_does_not_know_is_unknown`; T4 on `outcall.result`: `a_repeated_reply_is_not_answered_again`, `a_reply_to_a_request_never_asked_is_not_answered`, `a_reply_after_a_stored_answer_is_not_answered`, `a_first_reply_for_a_seen_unanswered_request_is_answered`; the waits: `a_wait_open_at_a_restart_is_settled`, `a_wait_with_no_answer_ends_at_its_deadline`, `an_answer_after_the_wait_ended_changes_nothing`) | Opus | T521b, T521c | T534d | merged |
| T560b | `lib/mod/outcall`, 3.8 "The queue" (rulings AE1, AE2): the fold of `outcall.done` closes a call and applies its hold, the fold of `outcall.go` opens a flight, the fold of `outcall.result` only marks a repeat and keeps its `retry_after_s`; `lost_left_s` and the holds counted down by ticks (`outcall.h` as 3.8 gives it); a repeat goes at a tick; README. Tests: `a_refused_step_leaves_the_conversation_open` (in the shape `runtime.md` 4.8 gives it: a step refused after the result's handler emitted its done leaves the call in flight, and it ends `LOST` with exactly one done), `a_refused_tick_step_leaves_the_call_queued`, `a_refused_start_step_ends_the_call_lost`, `a_wall_clock_set_back_does_not_delay_a_deadline`, `a_wall_clock_set_forward_does_not_end_one_early`, `a_long_stall_ends_every_deadline_at_the_first_tick`, `a_deadline_set_outside_a_tick_starts_at_the_next`, `a_hold_counts_from_the_next_tick`; every merged test kept (one done per want, no go after `UNKNOWN` or `LOST`, gos only in tick steps), its time cases rewritten in seconds; the fuzz model counts seconds | Opus | T521b, T521c | T560 | merged |
| T561 | `lib/sim/hostsim` (with the key fixture; its simulated listener answers `wait_readable` with `n` 0 as a wait of the timeout, 4.2 "T549b"; it runs any application the root runs, so the exit tests of section 9 run `demo_served_application` and its variants on it; tests in `lib/sim/hostsim/tests` on a fixture application of their own, not the sample) | Sonnet | T513, T519b, T520 | T551, T549b | waiting |
| T562a | `systems/demo_front/mcp/catalog` | Sonnet | T511, T512, T522 | T530a to T534d | merged |
| T562b | `systems/demo_front/system`: `front_system` (name `demo_front`), one subsystem `mcp` (catalog `mcp_catalog`; the nine instances of D9 in the order `http.route`, `mcpserve.serve`, `mcpserve.reply`, `caller.directory`, `endpoints.table`, `declare.rows`, `signin.check`, `signin.fetch`, `outcall.queue`; the sample's Front has no `access` or `notify` subsystem); `mcpserve.serve`'s open slot 1 bound to `MCP_CALL_REQUEST_2`; inputs `http.received`, `http.refused`, `http.closed`, `clock.tick`, `outcall.answered`, `io.blob_stored`, `signin.issuer`; outlets `http.send`, `http.received`, `io.line`, `outcall.request` (7.1); budgets of 7.3 (`inbox_inputs` 4, `inbox_bytes` 131,072, `step_bytes` 1,048,576); Front's table exactly as 5.6 gives it; `initial` objects with `own` {3, 1} for `endpoints.table` and `declare.rows`. No line of `tools/evscopes.toml` changes. Tests: `endpoints_own_address_matches_the_plan`, `declare_rows_own_address_matches_the_plan` (on a fixture application with Front as system 3), `front_table_passes_declare_table_check`, `front_table_bytes_are_5_6s`, and `serve_and_reply_answer_a_call` (T554's note, ruling AM2): Front and a stand-in system 2 built in the test from `call.unwrap_2` and a test module that answers `call.asked` with one `call.reply`, run on `evhost` over `simfs`: a `tools/call` pushed as `http.received` comes back as `http.send` parts holding the stand-in's text, `mcpserve.calls` empty after; also `a_refusal_routed_back_is_answered_once` (the stand-in's step refused) | Sonnet | T516 | T562a, T552 to T560b, T566, T557 | waiting |
| T563a | `systems/demo_tally/counts/catalog` grown as 5.6 "The catalog edit" (kinds 4100 to 4109, the three own entries with their field rows and ranges, the four libraries, the lock produced again; its README and tests: rows, payloads of the three own entries full, empty and one off, the lock test) and the new package `systems/demo_tally/counts/counts_ask` (5.6 "`counts.ask`": `counts_ask.h`, `counts_ask_table` with the two tool rows byte for byte, the glue, README). Paths grow by ruling AG1 by the merged tests and constants that pin the catalog's size: `lib/rt/evcat/tests/evcat_catalog_test.c`, `apps/demo/app/demo_app.h` (`DEMO_PLAN_KINDS` 25), `apps/demo/app/tests/demo_wiring_test.c`, and any other the whole-tree run shows, each change listed. Tests (bench kit, `runtime.md` 3.12b, a stand-in subsystem listing the catalog): `every_argument_row_of_5_6_answers_its_text` (the BAD_ARGUMENTS rows of 5.6's table, the reader's text in the tail), `a_good_add_emits_ask_add`, `a_good_show_emits_ask_show`, `the_call_prefix_is_copied_whole`, `a_tool_index_of_2_or_more_is_broken`, `a_tail_unlike_args_bytes_is_broken`, `arguments_that_are_not_an_object_are_broken`, `the_tool_rows_pass_declare_table_check`, `the_tool_rows_are_5_6s_bytes`; the fuzz target delivers arbitrary `call.asked` fixed parts and tails (no state to fold, so T1 is the arguments' extremes) | Sonnet | T521b, T521c, T524 | T530a, T532, T533a, T534a, T540a, T542, T558 | waiting |
| T563b | `systems/demo_tally/counts/counts_view` (5.6 "`counts.view`"; README). Tests (bench kit): `every_row_of_5_6s_table_renders_its_text` (each row's `counts.answered` built in the test) (the whole table of 5.6 in its order, `isError` included), `an_unknown_outcome_is_broken` (T3: outcomes 0 and 6 to 255 from a stored record), `a_text_length_unlike_the_tail_is_broken`, `one_reply_per_answer`, `the_reply_names_the_calls_conn`; the fuzz target folds nothing (the view has no state) and delivers `counts.answered` with every field at its extremes | Sonnet | T521b, T521c | T541b, T563a | waiting |
| T563c | `systems/demo_tally/counts/counts_members` (5.6 "`counts.members`"; README) and the growth of `systems/demo_tally/counts/counter` (5.6 "`counts.counter` grows": `src/counter_ask.c` with the two handlers, the fold of `counts.answered` in `src/counter_fold.c`, the glue rows, README); paths grow by ruling AG1 by the merged counter tests the new rows break. Tests, members (bench kit): `a_new_email_gets_the_next_person`, `a_held_email_gets_its_holder` (ASCII case ignored), `an_email_not_well_formed_is_refused` (empty, 65 bytes, no `@`, two `@`, `@` first or last, a byte 0x20 or 0x7F), `the_65th_member_is_refused_full`, `a_tail_unlike_its_parts_is_ignored`, `every_member_is_sent_again_after_a_start`, `a_refused_step_adds_no_member` (AE1, `a_refused_step_leaves_the_conversation_open`'s shape), `a_known_of_another_person_number_is_ignored`; counter: `an_add_answers_added_and_folds_the_total`, `an_add_past_the_limit_is_full_and_changes_nothing`, `a_held_total_past_the_limit_is_broken`, `a_show_answers_the_total`, `a_counter_out_of_range_is_broken`, `the_kiosks_add_is_unchanged` (every merged `counts.add` case still passes), `only_an_added_answer_changes_a_total`; T1: both fuzz targets fold stored `caller.known` and `counts.answered` records with extreme values first | Sonnet | T521b, T521c | T534a, T543, T563a | waiting |
| T563e | `systems/demo_tally/foreign` | Sonnet | T512, T526 | T532, T533b | merged |
| T563d | `systems/demo_tally/system`: `tally_served_system` (5.6 "Tally's system") beside the merged `tally_system`, which does not change; README. Tests: `tally_served_builds_in_bench_mode`, `the_instances_are_in_5_6s_order`, `declare_rows_own_address_matches_the_plan` (on a fixture application with tally as system 2), `call_unwrap_2_resolves_the_foreign_request`, `the_step_bound_of_a_routed_envelope_is_within_step_bytes` (`evplan_step_bound` below 524,288), `the_merged_tally_system_is_unchanged` | Sonnet | T516, T526 | T557, T558, T563a to T563c, T563e | waiting |
| T564 | `apps/demo/app`: `demo_served_application` and its parts as 5.6 gives them (`demo_served.c`; `demo_app.h` gains the `DEMO_SERVED_*` indices and plan sizes, the table list, `demo_served_check` for `root_config.check`, `demo_served_bindings[]` with the kiosk's `desk.answer` on `ROOT_DRIVER_DROP`, the template `evhost_config`); the merged `demo_application` unchanged. Tests: `the_served_plan_builds_in_strict_mode` (`EVPLAN_OK`, sizes pinned: kinds 75 by this file's count, 9 + 18 + 48), `the_served_routes_are_5_6s`, `every_outlet_has_a_binding`, `every_binding_fits_the_root` (each binding through the root's wiring rules), `no_tool_system_is_numbered_above_13` (AL1), `every_tool_is_declared_once_and_runs_once`, `the_table_list_is_every_declare_rows_table` (the list equals, table for table, the `initial` table of each `declare.rows` instance the test finds by walking the application's systems, Front's included), `a_tool_in_two_tables_stops_the_check`, `the_phase_1_application_is_unchanged` | Sonnet | T516, T528 | T562b, T563d, T542b, T551b | waiting |
| T565 | `apps/demo/root` (the sample binary: `main` is one `root_main` call with `demo_served_application`'s template, bindings and check, `program` `demo`; the exit tests of section 9, items 1 to 10, on `lib/sim/hostsim`, with the variant application of item 10 in `tests/variant_*.c`) | Opus | T529 | T551, T551b, T561, T564, T544b, T549b | waiting |
| T566 | (ruling AE1: `rt.started` keeps the fetch in flight, the queue's `UNKNOWN` done ends it; AE2: the pacing reads `start_age_s`, `ok_age_s`, `failure_age_s` counted by ticks; tests `a_refused_step_leaves_the_conversation_open` and the three clock tests of 6.7) `lib/mod/signin/fetch` (section 4.13 with `go_seq`; bench kit (`runtime.md` 3.12b); the tests of 4.13: `a_wait_open_at_a_restart_is_settled`, `a_wait_with_no_answer_ends_at_its_deadline`, `an_answer_after_the_wait_ended_changes_nothing`; T4's `a_repeated_reply_is_not_answered_again`, `a_reply_to_a_request_never_asked_is_not_answered`; T3's `an_outcome_it_does_not_know_ends_the_fetch`; the fuzz target folding stored extremes first) | Opus: access decision, parses the key document | T521b, T521c | T534c, T534d, T534e, T537, T560, T560b, T534g | merged |
| T567 | `lib/io/posix_listen`, 4.2 "T549b": `PLIS_WATCH_LISTENER` and `plis_wait_some`, additive (D28's exception, as T538c); the header's comment states the call and the seam's `wait_readable` with `n` 0 (only from this call); the libc table unchanged (`poll` with no descriptors waits). Tests: the five of 4.2 "T549b" for this task, on the scripted seam of `tests/kit.c` and, for the half-closed socket, on the real seam; every merged test unchanged | Sonnet | none | none | merged |

The endpoint rows of D33 are in T533b (state type and table helper), T535 (`httproute_match`), T535b (the caps), T542
(the row and its wire form), T545 (the edge's read), T552 (404 and 405 from the rows), T553 (only rows that serve
MCP), T556 (the row rules) and T562b (Front's `/mcp` row); each task's tests include the section 5.5 table for its
part.

Status is `git log wave5` at 5292762 (task ids from the merge messages): merged, running (a task branch or worktree
not yet merged), or waiting. Every host task of phase 2 is merged but these: running T557 (`lib/mod/declare`) and
T549b (`lib/drv/socket`); waiting T551b, T561, T562b, T563a to T563d, T564 and T565. Of the runtime, T516c and
T525c merged since the sixteenth pass.

Tasks to start, in the recommended order, each when every dependency has merged and a place is free; at most four
building agents at a time, and T557 and T549b hold two now:

| Order | Task | Model | Why here |
|---|---|---|---|
| 1 | T563a `systems/demo_tally/counts/catalog` and `counts_ask` | Sonnet | can start now; T563b, T563c and T563d wait for it |
| 2 | T551b `lib/drv/root` | Sonnet | can start now, small; T564 and T565 wait for it |
| 3 | T563b `systems/demo_tally/counts/counts_view` | Sonnet | after T563a |
| 4 | T563c `counts_members` and `counts.counter` | Sonnet | after T563a |
| 5 | T562b `systems/demo_front/system` | Sonnet | after T557 |
| 6 | T561 `lib/sim/hostsim` | Sonnet | after T549b |
| 7 | T563d `systems/demo_tally/system` | Sonnet | after T557 and T563a to T563c |
| 8 | T564 `apps/demo/app` | Sonnet | after T562b, T563d, T551b |
| 9 | T565 `apps/demo/root` | Opus | after T561 and T564 |

No two of these touch one path. T563a edits `apps/demo/app/demo_app.h` and one test there (AG1), long before T564
edits that package; T563c edits `systems/demo_tally/counts/counter`, which no other waiting task touches.

Rounds, at most four building tasks at once (a running task counted), no two running tasks on one path. Rounds 1 to
20 are done.

| Round | Host tasks |
|---|---|
| 1 to 20 | everything of phase 2 but the tasks below (merged) |
| 21 | T557, T549b (running); T563a, T551b |
| 22 | T563b, T563c, T562b, T561 |
| 23 | T563d |
| 24 | T564 |
| 25 | T565 |

Each task's dependencies merge in an earlier round: T563a needs only merged tasks; T551b T551 (merged); T563b and
T563c T563a (21); T562b T557 (21); T561 T551 (merged) and T549b (21); T563d T557 (21), T563a (21), T563b and T563c
(22); T564 T562b (22), T563d (23), T551b (21) and T542b (merged); T565 T561 (22), T564 (24), T551b (21), T544b
(merged) and T549b (21).

T568 and T569 are free. T558b (the fifteen unwrap descriptors into checked glue) is the runtime designer's, after
the border check learns a family of descriptors (`decisions.md`, notes from T558).

## 11. What the port design can rely on

### 11.1 The envelope and `call.asked`

`call_request {call_ticket ticket; uint64_t starts; call_address address; uint32_t args_bytes;}` (32 bytes),
`call_ticket {uint64_t conn; uint32_t person; uint16_t tool; uint8_t caller; uint8_t reserved;}`, `call_address
{uint16_t system; uint16_t slot;}`; tail: the arguments object as `strip_action` leaves it, written by
`json_write`. `call.asked` has the same fixed part and tail. A subsystem lists the `call` library and declares one
`call.unwrap_<n>` instance (n its system); its `ask` modules handle `call.asked`. The admission time is the head's
`time_us` (D32).

### 11.2 The `answered` contract

Every typed request starts with `call_request`. Every chain ends with exactly one closing `<sub>.answered` that
starts with `call_request` and carries what the view needs of the request (G6). The view handles it and emits
`call.reply` once, through `rows_prepare`, the glue emit and `rows_fill`. A call without a reply is answered by
Front after 100 s with the unknown-outcome text; a refused step that handled the envelope is answered by Front
from the routed refusal.

### 11.3 Reading arguments

`lib/view/args`, `argday`, `argnum`, `argtext`, `argcode`, `argpick` as section 4.9: `args_open`, `args_known`,
`args_known_in`, `args_value`, `args_presence`, `args_bool`, `args_u64`, `args_i64`, `args_string`, `args_fail`,
`args_fail_named`, `args_put_shown`, `args_failing`, the 62 readers named in the table, and the validity
functions `bool argcode_iban_valid(core_str_t)`, `bool argcode_eik_valid(core_str_t)`, `bool
argtext_wallet_id_valid(core_str_t)`. Recommended scratch `{arena[262144]; text[4096]}`.

### 11.4 Writing replies

`lib/view/rows` as section 4.6: `rows_begin`, `rows_literal`, `rows_text`, `rows_unsigned`, `rows_signed`,
`rows_cents`, `rows_text_spaced` (control bytes shown as spaces), `rows_pad_to` and `rows_unsigned_right`,
`rows_signed_right`, `rows_cents_right` (aligned columns), `rows_shown`, `rows_column` and `rows_restore` (budgets),
`rows_prepare`, `rows_fill`. Text cap 32,768 (32,767 rendered bytes, as today); a reply of many small cells is written
flat, so every text today's tool writes fits. The view keeps its budget and "more" line with these calls, without a
helper of its own.

### 11.5 Declarations

`lib/view/declare` as section 4.7: `declare_tool {name, title, description, schema, annotations}` rows and a
`declare_table`, given as the `initial` content of the subsystem's `declare.rows` instance (constant selector
`declare.table`). Families, actions, endpoint rows and the server row are only in the application's Front
table. There is no row of old names: an old tool name reaches clients through an action's `tool` field, which names
the tool row (T542). The club's Front table declares the endpoint `{.path = "/mcp", .verbs = 1 << (HTTPROUTE_POST - 1), .serve =
1}` (D33, section 5.5). A `declare.rows` instance's `initial` object also holds its own address, which the
system's wiring test checks against the plan (3.10). The tables of all systems of an application name every tool
once and run each tool from exactly one action: the application's wiring test and its start check prove it with
`declare_tables_check` (4.7, 3.4 point (a)); the table's first-come rule is not what keeps names apart. A table only
grows: a row is retired (an empty name), never dropped, and an endpoint row is replaced, never removed (3.4 point
(c)).

**What a fold may know** (3.10): a fold gets its own selector's part, the record's head and its payload, nothing
else. A fold never re-derives a decision that needs anything outside its own part and the record; an address, a
configured value or anything else a decision needs is a field of the folded part (from `initial` or folded from a
record), and a decision a handler and a fold share is one function of (part, record) over one selector.

### 11.6 The caller conversation

`caller.ask {conn, email_bytes, name_bytes, reader}` + email + name; `caller.known {conn, person, email_bytes}` +
email (conn 0 when not an answer); `caller.gone {person}`; `caller.refused {conn, reason 1 bad email, 2 full, 3 not
added, email_bytes}` + email. The directory system re-sends `caller.known` for every person with an email after
every start, in steps of at most 64 (N7). Front's directory holds 256 entries.

### 11.7 Clock and deadlines

`clock.tick {uint32_t missed; uint32_t reserved;}` once a second into each (system, kind) that declares it; its
time is the head's `time_us`. No timer module: a deadline is a count of seconds left, set by the fold of the module's own record and counted
down by `1 + missed` in `clock.tick` steps (D18, ruling AE2). No extra tick after a writing request (N5). A module that waits for a driver's answer,
directly or through `outcall`, ends the wait at `rt.started` and when its count reaches 0 and ignores a late or
second answer, with the three tests of `runtime.md` 4.8 item 9 (D37, 6.7); every reply handler follows rules T1, T3 and
T4 of 4.8 item 8, and every module test is written on the bench kit of `runtime.md` 3.12b. An age that must not
pass a limit (the sign-in keys' 86,400 s, ruling AF1) is a count of seconds up, set to 0 by the fold of the record
that renews it and raised by `1 + missed` in `clock.tick` steps; no module compares a stamp with the wall clock,
only a token's own `exp` and `nbf` are absolute times.

### 11.8 Outgoing calls

`outcall.want`, `outcall.go`, `outcall.result`, `outcall.done`, `outcall.request`, `outcall.answered` as section
3.8: 56 argument bytes, outcomes 0 to 8 plus `UNKNOWN` 9 and `LOST` 10, one call in flight per service,
`attempts_max` per want (1 for every club operation), `Retry-After` capped at 3,600 s. The request's path,
authorization and body are `lib/fmt/cred` templates with their own limits (4.11); capture rules name secret fields,
which are stored and never returned, and plain fields, which come back in `outcall.answered` (4.11 lists them per
connector); `to_blob` stores the body as a blob. Every `outcall.want` gets exactly one `outcall.done`: `UNKNOWN`
for a call in flight at a restart or a request delivered again, `LOST` 15 s past its deadline (at most 35 ticks
after its go), and a want not yet gone at a restart goes after it; a result after the `done` changes nothing
(6.7). A sync module needs no deadline of its own for its calls, applies its class handler to `UNKNOWN` and
`LOST`, and carries the three wait tests with those `done`s as the answers. Every byte the HTTPS driver would
store of an answer, body, blob or plain field, is first searched for a run shared with a secret held for that host
or a form the driver sent (8 bytes, 10 hex digits or 12 decimal digits, escapes undone, hex case ignored); on a hit
the outcome is `BAD_ANSWER` and nothing of the answer is stored (4.3, rulings AB). What stays open: a secret
shorter than its minimum (icash's warehouse and user numbers), a secret returned in pieces each shorter than the
minimum, and a secret the service itself re-encodes; and a value that shares a public part with a held secret is
refused, which a connector sees as `BAD_ANSWER`.

### 11.9 Blobs

`outcall.answered {in_blob 1, blob_hash}` names the blob, after `io.blob_stored` for it; a module that handles
that event reads it with `ev_view_blob(view, hash, &bytes)` installed by the root with `evhost_set_blobs`
(`runtime.md` 3.10). Modules write blobs with `io.blob_part` and `io.blob_close` runs and learn the hash from
`io.blob_stored`. The writer owns the wait for it (ruling V2, 3.2): "not stored" at `rt.started` and 60 s after
its `io.blob_close`; it may write the stream again, which is safe because a blob is named by its content hash, and
it never assumes a blob is stored without the answer. After T530c and T548b a store the driver knows failed is
answered at once (`io.blob_stored.outcome` above 0, 3.2), and a stream left open 120 s is ended and answered
`EXPIRED`; the writer then stops waiting as at its deadline. A handler holds at most two blob windows at once
(4.4 "T548b" item 6).

### 11.10 Port Appendix A.2, one by one

| # | Provided | Where |
|---|---|---|
| H1 | Yes; the admission time is the head's `time_us` of every event of the call (rulings N1 and P), not a payload field | 3.3, D32 |
| H2 | Yes: `call.asked` with the envelope's fixed part and tail; one per subsystem (N6) | 3.3, 11.1 |
| H3 | Yes: families, actions (whose `tool` field carries old tool names), server and endpoint rows in Front's table; byte-identical `tools/list` and `initialize` | D7, D33, 3.4, 5.5, 6.3, 11.5 |
| H4 | Yes, named `call.reply`; the view keeps its budget and an overflow is today's internal-failure answer | 3.3, 4.6, D26 |
| H5 | Yes | D12, 3.5, 11.6 |
| H6 | Yes, `clock.tick` | D18, 11.7 |
| H7 | Yes | D14, 3.8, 6.6 |
| H8 | Yes | 4.11 |
| H9 | Yes, with `to_blob`; `ev_view_blob` through `evhost_set_blobs` (`runtime.md` 3.10) | 3.8, 4.4, 11.9 |
| H10 | Yes, and more (ruling S2): the key fetch itself is `signin.fetch` (T566), generic host code in Front's `mcp`; `signin.fetch_status` (one record when a fetch starts and one when it ends, times in the heads) routed Front to Outside; `signin.fetch_now` routed Outside to Front replaces `sync.requested` for the key fetch; `lib/fmt/keyset` (T537). `port.md` keeps only Front's wiring and Outside's copy | 3.7, 4.13, 7.1 |
| H11 | Yes, `lib/sim/hostsim` | 8 |
| H12 | Yes, `root_main` | 4.12, 7.2 |
| H13 | Yes | 4.9 |
| H14 | Yes | D26, 3.6, 6.4 |

## 12. Open questions for the lead

Rulings P to S settled the questions of revision 2 and the review's findings; AC4 gives the count of Outside's tick
bindings to the port designer; AF1 and AF2 settled the fifteenth pass's questions and AG2 to AG4 the sixteenth's.
Open from the seventeenth pass, each with the decision this file takes until ruled otherwise:

| Question | Decided here | Where |
|---|---|---|
| The served sample is a second application, `demo_served_application`, beside the merged `demo_application`, with a second declaration of tally, so that the runtime's phase 1 exit check (`apps/demo/exit`, about twenty test files on `demo_application`) runs unchanged. The other way, growing `demo_application` as 2.8 used to say, makes every one of those tests a path of T563d and T564 | a second application | 5.6, 2.8, T563d, T564 |
| The kiosk's outlet `desk.answer` has no driver in the served binary, and the root stops on an unbound outlet. A drop binding (`ROOT_DRIVER_DROP`, T551b) takes it. The kiosk cannot be left out: tally must be system 2 (its merged foreign catalog lists `call.request_2`), and without the kiosk's routes the merged counter's `counts.refused` and tally's `roll.present` have no reader (finding 22 in strict mode) | a drop binding, refused for every driven kind | 4.12 "T551b", 5.6 |

`runtime.md` version 4 provides (the same sections in revision 5), as this file declared them (ruling P, Q1 and Q2b):

| Item | Where in `runtime.md` version 4 |
|---|---|
| Blob install call `evhost_set_blobs(evhost *, evhost_blob_fn, void *)` with `evhost_blob_fn(void *context, const unsigned char *hash, uint32_t *bytes)`, before `evhost_open`; the step engine checks that the hash is in the handled payload; `evreplay_config.blobs` | 3.10; decision 16; 12.1 "blobs" |
| `driver_may_use`, `edge_may_use`, `view_may_use` in `tools/evscopes.toml`, equal to this file's lists, plus each kind's own root (ruling R) | 7.4; 12.1 "paths" |
| The delivery interface `evhost_delivery` and `evhost_deliver_fn`, used unchanged (ruling P, Q2) | 3.10; 12.1 "outlets" |

Settled by ruling P and now decisions of this file:

| Question of revision 2 | Decision |
|---|---|
| Q3 sixteen `call.unwrap_<n>` descriptors | D5 |
| Q4 Front's `http` and `mcp` are one subsystem `mcp` | D9 (every host module of Front is in `mcp`; ruling P's `access` holds none of them) |
| Q5 no timer module; due times on `clock.tick` | D18 |
| Q6 endpoints (declined: endpoints are rows) | D33 |
| Q7 no admission time in the envelope | D32 |
| Q8 `<NAME>_HOSTS` lines, listed for the owner | D24, D35, 1.2 |
| Q9 the edge exception, in `decisions.md` | D30 |
| Q10 client differences, listed for the owner | D35, 1.1 (`decisions.md` still says 3,584 for the header values; the figure is now 3,328) |
| Q11 the `clock` library | 2.5, 3.2 |
| Q12 the 656-byte key record as a stored format | 3.7, 2.3 |

What `port.md` must follow from this pass: the `inbox_inputs`, `inbox_bytes` and `step_bytes` of section 7.3 for
its four systems, raising a budget and recomputing `D` if its bounds need it; the foreign-catalog fan-out of D36
(no tool subsystem catalog lists `call.request_<n>` or `endpoints.verdict`; Front's `notify` handles `mcp`'s
`call.request_<front>` in its `ask` and its tool rows are in Front's table); every host module of Front in `mcp`
(D9); the key fetch as T566 with `signin.fetch_now` from Outside; the fetch times taken from heads.

## 13. Changes in this revision

Seventeenth pass (after `git merge wave5` at 5292762: T530c, T534g, T542b, T544b, T545b, T548b, T550 to T556,
T559, T560b, T566 and T567 merged, rulings AG to AN; T557 and T549b building, nothing they build changed):

| Point | Handled in |
|---|---|
| T563a stopped: the sample's tool group was not specified | new 5.6: the typed requests `counts.ask_add`, `counts.ask_show` and the closing `counts.answered` (the merged kiosk path untouched), the catalog edit with every kind number and lock line, the tool rows, Front's rows, `counts.ask`, the counter's growth, `counts.view` with its byte-exact table, `counts.members`, tally's served system, the served application, AE1, AE5 and AE6 per module; 2.8; 7.1; section 9 items 1 and 10 |
| The served sample and the phase 1 check | a second application and a second tally declaration (5.6); section 12 |
| The kiosk's outlet in the served binary | 4.12 "T551b" (`ROOT_DRIVER_DROP`); new task T551b; section 12 |
| AI3: package names unique across an application | `counts_ask`, `counts_view`, `counts_members` (2.8, 5.6) |
| AK1, T552's choices | 2.6 "As merged" |
| AL1 (13 tool systems), AL2, AL3 (a resumed call is never caller 3: the limit stated, no catalog change) | 3.6 "As merged", 7.1, T564's `no_tool_system_is_numbered_above_13` |
| AM1, AM2 | 2.6 "As merged", section 8 |
| T553, T554, T550, T566, T551 choices | 3.6, 2.6, 4.3, 4.13, 4.12 "As merged" (the root sets `reserve_bytes` and `refusal_limit`; `unpoison` is the application's own operator binary, built in phase 6) |
| AN1 | 4.2 "T549b" |
| Merged headers | the blocks of `io_catalog.h`, `signin_catalog.h`, `blobs.h` and `declare.h` are the merged files; their change snippets removed and the prose saying "until it merges" corrected (3.2, 3.7, 4.4, 4.7, 4.13); every block checked again |
| Section 10 | statuses as of 5292762; new row T551b; rows T561, T562b, T563a to T563d, T564, T565 rewritten with every path, kind and test; order and rounds 21 to 25 |

Sixteenth pass (after `git merge wave5` at 6066774, with T549, T556 and the runtime's T516c merged; T560b, T555 and
T552 building and the runtime's T525c: nothing they build changed. Of the tasks next to start, T534g gains the key
store's age (AF1); T530c and T545b are unchanged, T545b's row checked complete):

| Point | Handled in |
|---|---|
| AF1: the sign-in keys' age counted by ticks | D25; 2.2, 2.5, 2.6; 3.7 "The key store's age" (the `signin_store` change, by T534g); 3.11; 4.5 "The key age"; 4.13; 6.7's table; 11.7; tasks T534g (grown), T544b (new: `lib/edge/tokencheck`, with `a_wall_clock_set_back_does_not_keep_old_keys_trusted` and five more), T559 (the fold of the age), T565 (waits for T544b; section 9 item 8 counts the age by ticks and adds a wall clock set back); neither T559 nor T566 waits for T544b (section 10) |
| AF2: a dropped envelope is answered at Front's 100 seconds | D5, 6.4 (a row), 3.11; section 12 question removed |
| T549: the loop spins on a readable socket the driver will not read | 4.2 "T549b": `plis_wait_some` in `lib/io/posix_listen` (new task T567, Sonnet, tested on the scripted and the real seam), the socket driver's waits (T549b, Opus, tested on `socket_kit`'s simulated listener); 2.8, D28; T561's simulated listener |
| T549: a second `http.closed` for a part after `last` | at most one notice per request; a late part dropped and counted in `sock.dropped`; 4.2 "Outlets" corrected, 3.1's `UNKNOWN` never written; T549b |
| T549's choices (notices held while an input is held, a silent close before a frame, the reason table) | 4.2 "T549b"; 2.1 status |
| T556 (a): a tool name taken by the wrong subsystem | 3.4 point (a): `declare_tables_check` with `DECLARE_E_SHARED` and `DECLARE_E_UNRUN` (4.7, new task T542b); the application's wiring test (T564) and the root's start check through `root_config.check` (4.12, 7.2 step 2, T551); 11.5 |
| T556 (b): a row no verdict can name | 3.4 point (b): kept, no verdict; ruled out by the wiring; T557 test `a_row_a_verdict_cannot_name_is_never_sent`; 3.4 rule 1 split as merged |
| T556 (c): an endpoint cannot be removed | 3.4 point (c): intended in this wave; section 12 |
| T556 (d): the 2.5 ms fully checked step | 7.3 "The cost of the state check" |
| T556's choices and its header | 3.4 "As merged" (the whole `endpoints.h`; retiring, zeroed bytes, saturation, `tool_count`, the order byte, `own`); 2.6 |
| T558: the starts rule, D31's count, the dropped envelope | D5 and D27 already say equality and D31 where a count lives (fifteenth pass); AF2 written into D5 and 6.4; 2.6 status |
| T545: presence of empty MCP header values | T545b's row checked complete (the bits, the eight combinations, the comparison with today; no merged test of `lib/drv/socket` pins the byte); unchanged |
| T541b: tag 7 reproduces `resvtool` only | already decided in the fourteenth pass: one more cell kind, tag 8 `ROWS_TAG_MASKED` (T541c, merged); 4.6 unchanged |
| T538h's choices, figures and the size of `lib/fmt/cred` | 4.11 "As merged (T538h)" (a lone surrogate, a malformed escape, an unready index for an empty text, what is not found, 1,968 of 2,000 lines) |
| T543, T544, T547, `evhost_space_read`, the excerpt blocks of `declare.h` and `secrets.h` | already written in by earlier passes (4.8, 4.5, 4.4, 4.1, 4.7); every header block checked again against the merged header |
| "Resumed after a stop"; T516c merged; ruling AG1 | section 10 status (T560b, T555, T552 restarted; T525c running), D28 and T544b (AG1's rule for test files a ruled change breaks) |
| Section 10 | statuses as of 6066774; new rows T542b, T544b, T549b, T567; rows T534g, T551, T557, T559, T561, T562b, T564, T565 changed; the start order and rounds 12 to 20 with at most four building tasks |
| 6.7 | the table row that had swallowed the paragraph after it is closed |

Fifteenth pass (after `git merge wave5` at efb7186, with T533d, T534f, T558 and T560 merged; T549, T555 and T556
building, nothing they build changed: 3.4 and 2.6 for T556 and `caller` for T555 are as they were):

| Point | Handled in |
|---|---|
| AE1: the queue closed a call in the fold of an input | 3.8 "The queue": the fold of `outcall.go` opens a flight, the fold of `outcall.done` closes a call, input folds only mark (`repeat`, `hold_s`, counts); the life table; what a refused step leaves; T560b |
| AE1: the sweep of every module | new 3.11 (one row each: `outcall.queue`, `mcpserve`, `signin.fetch`, `signin.check`, `declare.rows`, `endpoints.table`, `caller.directory`, `http.route`, `call.unwrap_<n>`, `io` and the blob owners); section 1 rules; 3.6; 4.13 (`rt.started` no longer closes the fetch); 2.6 `declare.rows` |
| AE1: the endpoint table after a refused `declare.row` step | 3.11: no verdict left, `declare.rows` sends the row again (at its 60 seconds, or at once from the routed refusal, AE5) and rule 5 answers `ACCEPTED`, `generation` unchanged; T556 unchanged |
| AE2: deadlines count seconds from ticks | D18 (`fresh`, at most a second late, a long stall, unknown time, no stamp compared, V1), section 1, 3.2, 3.6, 3.8, 4.1 "Missed seconds", 4.3, 4.13 (ages), 6.4, 6.6, 6.7 (the changed fields per header), 11.7, D32 (stamps kept for people) |
| AE2: the three clock tests | 6.7; T553, T557, T559, T560b, T566 |
| AE3 | 4.3 "On a hit"; section 12 question removed |
| AC4, AC5 | section 12 rows removed; 4.4 item 6 as merged (`EV_REFUSED_BLOB_WINDOWS`) |
| AE5: a forwarding module handles the routed refusal | 3.6 (the `caller.ask` `seq` too), 3.11, 6.4; T553 and T557 with `a_refusal_routed_back_is_answered` |
| The implementer's choices for 3.8 | 3.8 "As merged": 16 calls, services 1 to 8, the counters, `LIMITED` at once, repeats only of outcomes 1 to 8 with `exchanged` 0, the effective budget in the go, status above 599 as 0, gos only in tick steps |
| The HTTPS driver's `exchanged` | 3.8, 4.3, 2.x; T550 with three tests |
| T558's notes | D5 and D27 (equality), D31 (where a count lives); section 12 (a malformed envelope); T558b noted for the runtime designer |
| Tasks | 10: T560b and T534g new; T550, T553, T554, T557, T559, T566 changed; status, start order, rounds |

Fourteenth pass (after `git merge wave5` at 5d1b950, with T514b, T517c, T538h and T541c merged; T549 and T560
building, nothing they build changed; from the implementer of T556, who stopped before writing code):

| Point | Handled in |
|---|---|
| Blocker 1: a fold cannot apply rule 2 (`NOT_FRONT`) without the view | 3.4: `own` in the state from `initial`, read by the handler and the fold alike; Front's wiring test; the fact-folding alternative and why not |
| Blocker 2: three selectors, one decision | 3.4: one selector `endpoints.table` of `endpoints_state`, one fold, one function of (part, record); readers take parts by offset |
| No `hash` for endpoint rows; `order` not stored; `endpoint_count` | 3.4: `endpoint_hash` in the state (rule 5); the order byte only in the hash; the highest accepted index plus one |
| The header change | 3.4 marked block; T533d before T556 |
| The general rule | section 1 "Rules for module authors"; 3.10; 11.5 |
| The sweep of every module | 3.10's table: `endpoints.table`, `declare.rows`, `signin.check` changed, `mcpserve.serve`'s `due_us` wording; `outcall.queue` (3.8) not affected; 2.6, 4.13, 7.1, 7.2 |
| Tasks | 10: T533d new; T553, T556, T557, T559, T562b, T563d changed; status, start order, rounds |

Thirteenth pass (after `git merge wave5` at d32aa0b, with T531b, T538f, T538g, T547b, T546b, T548, T563e and the
runtime's T520b and T529b merged; rulings AB1 to AB4, AA1, AA2):

| Point | Handled in |
|---|---|
| AB1: every byte the driver stores is searched | 4.3 "Echo check", "Index and bound" (157,696 windows at the caps in 1,310,736 bytes, at most 36 key comparisons per stored byte, 37,748,736 for a 1 MiB body, a build below 6 million), "Answer"; 4.11 `cred_index` (T538h) |
| AB2: forms the driver sent | 4.11 `cred_fill_forms` and the table of the club's forms (the viva base64 is the one unlike a raw value; MACs are not forms) |
| AB3: escapes and hex case | 4.3 "Unescaped text" (a lexical decoder, no parse, every body); the fold of `A` to `F` |
| AB4: nothing stored on a hit | 4.3 "On a hit" (`HTTPS_BAD_ANSWER`, zero lengths, the operator line), 3.8 (the driver's one cause) |
| What stays open | 4.3 "What stays open", "Short secrets"; 11.8 |
| Exit check | 9 item 9, five tests by name; 8 (the HTTPS row) |
| Tasks | 10: T538h, T550 (no longer calls `cred_text_shares`, which stays as an oracle), T530c, T548b; status, start order, rounds |
| AA2: the saved cut | 0.2, 1.2, 7.3 (`cut`, `F`, `S`, `P` for the club and the demo), the row below |
| T546b as merged | 4.1: the merged block, the rows, the accepted deviation (held ticks offered inside a delivery), the implementer's choices, the limits; section 1 "Rules for module authors" (an answer does not repeat its outlet) |
| T548's contract defects | 4.4 "T548b" items 1 to 6; 3.2 (`io.blob_stored.outcome`, T530c); 7.2 step 4; 11.9; 12 (the engine's window count for the runtime designer) |
| Merged blocks | 3.1 (`http_catalog.h`), 4.1 (`drvloop.h`), 4.4 (`blobs.h`, `secrets.h`), 4.11 (`cred.h`); the 4.11 rules table mended (two rows had fallen outside it) |

Twelfth pass (after `git merge wave5` at 6c50529; rulings Z1 and Z2):

| Point | Handled in |
|---|---|
| Z1: presence of the MCP headers by bits, not by a value | 3.1 (`headers` at 47, the bits, the range, the reader's refusal of a part without its bit), D10, 3.6 (`mcpserve.pending` gets the same byte), 4.5 (the edge writes the bits), 4.10 (no `mcpwrap` change: presence travels in `mcp_in_t`'s pointers), 2.6; the earlier value marker removed everywhere |
| Z1 tasks | 10: T531b (http catalog and Front's lock), T534f (mcpserve catalog and Front's lock), T545b (the edge), T553 and T554 read the bits; the lock lines that change and the merged tests that pin the old byte |
| Records that carry header lengths | 3.1: `http.refused` needs no presence (no header values); `mcpserve.pending` does (T534f) |
| Z2: the bound of the driver's check per host | 4.3 "Shared runs", now "Index and bound": at most 32 secrets a host (24 configured with host lines within 48 keys, 8 captured slots), 134,217,728 comparisons per answer |

Eleventh pass (after `git merge wave5` at 9c184b5, with T545, T547, T538c to T538e, T534e, T562a and the runtime's
T519c, T519d and T521c merged; T548 and T546b building, nothing they build changed):

| Point | Handled in |
|---|---|
| X1, X3: one shared-run rule in `cred_capture`, equality kept, an over-long secret-path value refuses every plain field, accepted false refusals | 4.11 "Plain fields" and "What the checks leave"; T538e's row |
| X2: the HTTPS driver applies the same rule to configured and earlier captured secrets | 4.3 "Shared runs", replaced in the thirteenth pass by "Echo check" (rulings AB) (where in the turn, the cost, `REFUSED` field with `ANSWERED` outcome); 4.11, `cred_text_shares` (T538g); `secrets_for_host_at` (T547b, 4.4); T550's row |
| T545: an empty MCP header read as absent | decided again in the twelfth pass (ruling Z1) |
| T545's other choices | 4.5 |
| T547: the block, the choices, the three duties | 4.4 (whole merged `secrets.h`; the duties with tests in T550 and T551); 7.2 step 2 |
| Y1: ten libraries in Front's catalog | 2 (the catalog row), new 3.9 (Front's kinds 4096 to 4141) |
| `evhost_space_read` as merged (four clarifications for T546b, none changing what it builds) | 4.1 T546b item 1; 7.2 item 8 `<free>` in place of `<F>` |
| Stack probes are blind under the sanitizer's fake stack | 8: the probe rule and its models (`lib/fmt/hmac/tests/wipe_test.c`, `lib/fmt/pct/tests/wipe_test.c`); the edge's row |
| Status and the plan | 10: merged, running and waiting; T538e, T538g, T547b rows; the start order; what T549 and T550 wait for |

Clarifications only for the two tasks in flight: T546b, the four points of 4.1 item 1 above (a NULL `space` is not
zeroed; `FULL` for space comes after the input checks; the reading at open during redelivery; `<free>` in 7.2,
which T551 prints, not T546b); T548, none (4.4's blobs block and rules are unchanged).

Tenth pass (after `git merge wave5` at 191e3cf, with T546, T540f, T518b and T521b merged):

| Point | Handled in |
|---|---|
| The low-space alert could never fire: `evhost_run` answers idle before it checks space, and a push below the push mark is `FULL` like a full inbox | 4.1 T546b item 1: `low_space` from the host's figures (`evhost_space_read`, text for `runtime.md` given there); 7.2 item 8 prints `F` and `P` from it in the turn the disk fills |
| Ticks stalled under load, and one held tick held every system's | 4.1 T546b item 2: ticks first in every turn, one inlet per binding; the guarantee "by the start of the second turn at or after second N"; no reserved inbox entry (it would need a runtime change) |
| A turn could spin for ever on an outlet whose delivery pushes again | 4.1 T546b item 3: `DRVLOOP_RUN_STEPS` 64 and `work_left`; why it starves no system |
| Missed seconds were unruled; an hour's stall wrote an inbox-full of ticks | 4.1 T546b item 4, D18, 3.2: one tick per binding per turn with `missed = k - 1`; deadlines are times, never tick counts; 6.7 and 3.2 say "60 s", not "60 ticks" |
| An unbound outlet, `seq` `UINT64_MAX`, the unread `wall` port, `away_ms[]` | 4.1 T546b item 5; 7.2 step 4 (the start finding) |
| T546b | 4.1, 8 (the loop's tests), 10 (row, T551 depends on it) |
| T540f's notes | 4.9: the merged `argpick.h` as the block, `args_ref` in it, rule 51 strings only, the payee range, the kept defects |
| Status and the plan | 10: T540e, T540f, T544, T546 merged; module tasks wait for T521c; the tasks that can start now; the rounds from 9 on |

Ninth pass (after `git merge wave5` at 8ce184b, with T539, T541b, T542, T543, T544, T540e and the runtime's T519b,
T520 and the demo merged):

| Point | Handled in |
|---|---|
| U1: `edgetoken_run` was named, never declared | 4.5: the merged `tokencheck.h` as the block and its rules; 2.2; T544's row |
| U2: the issuer match belongs to the check | 4.5 "The issuer", D25; the edge's own issuer check removed from 4.5's prose |
| U3: keys still expire after 86,400 s; `fetched_utc` was left 0 | D25, 3.7 (the fold copies the head time of `signin.keys_fetched`, 0 when unknown), 4.5, 4.13; T559's tests `keys_take_the_fetch_records_time`, `keys_of_unknown_time_are_never_trusted`; section 9 item 8 `tokens_are_refused_when_the_keys_are_a_day_old` |
| U4: a key record with a modulus above 512 is skipped | 4.5 "One accepted difference" |
| The unchecked claim of log mode is extracted by the edge | D11, 4.5 "Log mode", T545's row |
| T544's notes: byte-for-byte issuer, keys from the future trusted, scratch untouched on an unknown clock | 4.5 |
| `caller_check` named `tokencheck_*` types | 3.1, D11: `edgetoken_verdict_t`, `edgetoken_class_t`, `EDGETOKEN_HAS_EXP`, `EDGETOKEN_HAS_NBF` |
| V1: every wait for a driver's answer has an end at `rt.started` and at a deadline | D37, new 6.7 (every wait, its deadline in ticks, `rt.started`, what "unknown" means, the tests); 3.6, 3.8 (every want gets one `done`; a want not yet gone kept across a start; an unknown outcome is `UNKNOWN`), 4.13, 6.5, 8, 11.7, 11.8; the three tests in T553, T554, T560, T566 |
| `signin.fetch` installed the keys of an answer that came after its wait ended | 4.13: it acts only on the answer to its own go, `signin_pace.go_seq` (new task T534e) |
| V2: the blob stream's wait | 3.2 (60 ticks after the close, "not stored" at `rt.started`, storing again is safe), 4.4, 6.7, 7.2, 11.9 |
| Drivers: "again" and best effort | D23, 7.2 (a column of what each pushes), 6.7 |
| T1, T3, T4 for the generic modules | 0.2, 8, 11.7; each module row of section 10 names its fuzz rule, its unknown-value branch and its T4 tests, or says why one does not apply; `an_empty_email_is_never_admitted` in T555 |
| The bench kit | 0.2, 8, 4.13, 11.7; every module row; module tasks now need the runtime's T521b; no bench helpers of a module's own |
| 4.7: the block left out the guard, the includes and the annotation enum; the tail limit | 4.7: the whole merged `declare.h`; the limit is a compile-time assertion; `DECLARE_E_WIRE` and `DECLARE_E_TWICE` said |
| 3.4: the largest title is 46, not 35; `ENDPOINTS_LIST_MAX`'s reason spoke of a 131,072-byte body | 3.4's caps table |
| 11.5 named "old names" with no row for them | 11.5, 11.10 H3 |
| 4.10: a server without families; the answer pass's arena | 4.10 `MCPWRAP_FAILED` (unreachable in the application) and "Memory" (the answer pass's own arena and its bound) |
| 4.6: tag 7 reproduces `resvtool` only | 4.6: tag 8 `ROWS_TAG_MASKED` with two rules, decided over split cells; new task T541c |
| 4.6: the figure 268,816; the aligned example; four choices of T541b | T541b's row (192,452 bytes of text, 256,076 tail bytes); 4.6's example uses `rows_column(builder) + 10`; the choices written into 4.6 |
| 4.8: T543's choices and the two differences for the owner | 4.8 |
| 4.9: the `argcode` block and the empty code that clears | 4.9: the merged `argcode.h` as the block; the clear of rules 23, 26, 28, 29 and rule 30's `low`; nothing of `argpick` changed (T540f) |
| Merged headers shown as excerpts | every block of a merged header (the ten library catalogs, `httproute`, `tokencheck`, `rows`, `declare`, `caller`, `args`, `argcode`, `mcpwrap`, `cred`) is now the merged file byte for byte; 3.4's two endpoint blocks are one |
| Status and the plan | 2.x and 10: merged, running and waiting from `git log wave5`; the tasks that can start now in order with models; T519b unblocks T546 and so every driver; the rounds from 9 on |

Eighth pass (after `git merge wave5` with T533c, T535b and T541 merged; `mcpwrap` read on branch `task/T539`):

| Point | Handled in |
|---|---|
| Names of two letters in the fixed `mcpwrap` header, refused by the merge check | 4.10: `mcpwrap_out.id` and `mcpwrap_reply.id` are `id_text`, the parameter `in` of `mcpwrap_route` is `request`; T539's row |
| The answer pass's request had no `_meta`, so a modern client's answer would be refused | 4.10 `mcpwrap_answer`: `_meta` with the version header and `{}` capabilities exactly when the header is present and not legacy, which is `mcp_handle`'s own era rule (`era.c`) and what modern admission checks (`docs/mcp-clients.md`) |
| The body buffer was half of today's | 2.7: `body[262144]` (`APP_BODY_CAP`), `answer[262400]`, `mcpwrap_server` 25,600 bytes, `mcpserve_scratch` 1,697,024 bytes, the union about 1.7 MB; 6.3: an answer is up to five `http.send` records (`mcpserve.serve` `most` 5) and a call's answer up to four (`mcpserve.reply` `most` 4); 7.3: `http.received` `(8 + N) × R + 1,712` (club 788,336, demo 591,680), routed `call.reply` `5 × R + 16` = 327,776; the largest bound is still `clock.tick`'s, so `step_bytes`, the inboxes and the free-space marks F, S, D and P do not move. A client sees today's answers: the body, text and arena sizes are today's |
| `mcpwrap` choices where the text was silent | 4.10: route answers an id above 256 bytes itself; `action` is the index within the family; `MCPWRAP_FAILED` (overflow, a call on a view without families) is today's bare 500; arena needs 309,568 bytes (route of a 61,440-byte body) and 4,240 (an answer) |
| `lib/view/rows` counted tail bytes only, so every view needed a 40-line width helper | 4.6: the builder tracks `shown` and `column` in both passes; `rows_pad_to`, `rows_unsigned_right`, `rows_signed_right`, `rows_cents_right`, `rows_shown`, `rows_column`, `rows_restore`; examples of an aligned line and a budget loop; follow-up T541b with the four layouts written without a helper |
| Control bytes shown as spaces | 4.6: a cell kind, `ROWS_TAG_SPACED` 7 and `rows_text_spaced`, since splitting cells costs up to 7 tail bytes per control byte; the other items' wire form is unchanged |
| A text near the cap made of small cells could pass the 65,488-byte tail | 4.6: a cell costs at most 10 tail bytes for 1 rendered byte, so the worst rows form of a 32,767-byte text is 327,670 bytes; such a reply is written flat (one literal, at most 32,773 bytes), so only a text above today's 32,767 bytes is flagged; test `a_full_text_of_small_cells_is_written_flat` |
| `rows` choices where the text was silent | 4.6: a cell before any row opens shape 0; the 32,767-byte effective text limit; a NULL reply sets `overflow`; a fill that disagrees with its measure zeroes the tail; a tail above 65,488 is malformed |
| Names of one or two letters anywhere in the file | Sweep: every fenced C block (30) run through `tools/evlimits.py`'s parser: no short name and no function or prototype with more than 4 parameters remains. Renamed, not built: 4.10 `mcpwrap_out.id`, `mcpwrap_reply.id` → `id_text`, `mcpwrap_route`'s `in` → `request`; 4.9 `args_ref.id` → `number` (`argpick`, T540f); in prose pseudo-code 4.13 `Start(r)` → `Start(reason)`, `backoff(f)` → `backoff(failures)`, `op` → `operation` (also 6.6). Merged blocks: none renamed; 3.1 (`http`) and 3.3 (`call`) rewritten to the merged headers' exact text (they differed only in line breaks and three assert messages); 3.4 now holds the merged endpoint part (`endpoints_endpoint`, `endpoints_rows`, their enums and `endpoints_route_table`) as well as the menu part; every other merged block (the eleven catalogs, `httproute`, `args`, `cred`) equals its header. 4.6 differs from the merged `rows.h` by design until T541b |
| Status | 2 and 10: T533c, T535b, T541 and the runtime's T516b to T519a merged; T539 and T542 running; T541b added; T553, T554, T563b dependencies updated; rounds from 9 rechecked (21 rounds) |

Seventh pass (after `git merge wave5` at 236e98c: what the implementers of T533b and T538 reported):

| Point | Handled in |
|---|---|
| `endpoints.rows` had only its endpoint part; the tools, families, actions and server were undesigned | 3.4: `endpoints_text`, `endpoints_tool` (72 bytes), `endpoints_family` (64), `endpoints_action` (72), `endpoints_server` (80), `endpoints_menu` (26,976: 160 tools, 24 families, 192 actions, one server), `endpoints_texts` (524,296); three selectors of one 551,856-byte state; caps with today's counts and their sources; every layout linted on a scratch source (13 field arrays, 0 findings) and free of implicit padding |
| Where the long texts live | 3.4: in the state, packed in `endpoints.texts`; a replaced or retired row's run is removed so the texts never fragment; not in a blob (no hash in a `tools/list` request) nor in earlier events (a step reads none) |
| How the tools list is built within one step and the 64 KiB event cap | 6.3: one step, `mcp_handle` over the served view, `ENDPOINTS_LIST_MAX` keeping the body within 131,072 bytes, up to three `http.send` records with `offset`, `total` and `last`; 7.3: the `http.received` bound counts three (`(6 + N) × R + 1,712`, club 657,232) |
| How `endpoints.table` folds each row and what each verdict means | 3.4: `endpoints_decide`, eight rules in order (wire and hash, Front-only kinds, one server, caps, names held once, the text caps), one decision for handler and fold; the cross-row `famvalid.c` rules applied when the server is read (4.10), so rows may arrive in any order |
| The merged `endpoints_rows` | 3.4: unchanged; the new types follow it, so the lock and tests only grow; follow-up T533c |
| `endpoints_route_table` keeps a row not accepted as an empty path | 3.4: adopted; `ENDPOINTS_ROWS_MAX` and `ENDPOINTS_PATH_MAX` equal `HTTPROUTE_ROWS_MAX` and `HTTPROUTE_PATH_MAX`, asserted in the catalog once T535b merges (T533c depends on it) |
| The declaration wire's 8-byte header could not hold the server's five lengths or an endpoint's three bytes | 4.7: a 16-byte header with five lengths and the order, annotation, directory, verbs and serve bytes; `declare_table_check` applies the caps of 3.4 (T542 depends on T533c) |
| `lib/fmt/cred` spans: "the parent is a GROUP" was wrong for a GROUP under an encoder | 4.11 "Spans": every enclosing operation is a `GROUP`, or the operation sits in the top-level run, as merged |
| Plain values: compared after decoding escapes, or as cut? | 4.11 "Plain fields": both, as merged; compared with everything seen on a secret path, also when its rule failed; all refused when a secret path appears more than twice |
| A secret shorter than the echo minimum | 4.3 "Short secrets", 4.4: accepted, named once on the operator line at start, not searched; its long derived forms still are; tests `short_secret_loads_and_is_named`, `short_secret_is_not_searched_its_forms_are` |
| A plain value holding a piece of a secret | 4.11 "What the checks leave": refused when the piece is at least the echo minimum long; follow-up T538d, test `piece_of_a_secret_is_refused` |
| Status and what can start | 2 and 10: T533b, T538 (with T538b) and the runtime's T517 merged; T533c and T538d added; T542, T550, T553, T554, T556, T557 rows updated; the tasks that can start now listed; rounds from 8 rechecked |

Sixth pass (after `git merge wave5` at be5baaa: what the implementers of T535, T534c, T534d, T536 and T516
reported; where a README and the merged code differ from this file, the code is taken):

| Point | Handled in |
|---|---|
| `httproute` had no writer for the head of a body answer, though 2.1 named one | 4.5: `bool httproute_write_json(uint16_t status, core_str_t body, core_buf_t *answer)`, today's bytes (`Content-Type: application/json`, `Content-Length`, `Connection: close`, through `httpsrv_write_response` with `keep_alive` false); 2.1 row; 2.7 `mcpserve_scratch` gains `answer[131328]` (1,433,856 bytes, the union about 1.4 MB); 6.3 |
| `httproute`'s caps existed only through its types | 4.5: `enum { HTTPROUTE_ROWS_MAX = 8, HTTPROUTE_ORIGINS_MAX = 8, HTTPROUTE_PATH_MAX = 64 }`, fail-closed above them (404 for the table or the row, 403 for the origins), and a table of what each function does |
| The "other" method code 8 | 4.5: intended, as the recorded code of any method outside the seven; its bit names no method (`endpoints.table` refuses it, 3.4; never matched, never in `Allow`) |
| Where the edge gets the method code | 4.5: `httproute_verb_of` of the frame's bytes from its start to the space before `req.target`, measured after `HTTPSRV_DONE`; 3.1: `verb` 0 only for reason 1 |
| The order of answers was split across texts | 0.1 row, D21, 1.1, 2.6 `http.route`, 4.5, 6.4: framing statuses, then 503 for an unreadable clock, then 403 forged, 403 origin, 404 path, 405 method |
| The header changes need an implementer | 10: T535b (`lib/fmt/httproute` follow-up), round 9; T545, T552, T553, T554 depend on it |
| `signin_store` and `signin_pace` were only described | 3.7: the merged header's constants (`SIGNIN_STORE_*`, `SIGNIN_PACE_*`), structs and asserts copied, offsets stated |
| A keys tail not a whole number of 656-byte records | 4.13 and 3.7: every reader refuses it; test `refuses_keys_not_whole_records`; section 8 |
| Outcomes were numbers in 3.8 | 3.8: `OUTCALL_OUTCOME_OK` 0 to `OUTCALL_OUTCOME_LOST` 10 in the header block, names in the text |
| `credfile`'s contract and the key count | 4.4: the `credfile.h` constants and functions and its README's format, texts and host lines cited for `lib/drv/secrets`; the club's file needs 32 values and 12 host lines, 44 of 48 keys, enough; over 48, raise both caps to 64 |
| `evplan` gained `state-shared`, three dead-wiring results and `evplan_result_name` | 0.2 row: the `evplan_rc` order from the README; 2.8 `apps/demo/app` (the strict wiring test is `EVPLAN_OK`) |
| Status of modules and tasks | 2.1 to 2.6, 2.8: a Status column; 10: a Status column, the merged and running lists, the rounds from 7 rechecked, each waiting task's dependencies listed; 2.8: `hmac` and `pct` are changed by T538c |
| Every merged catalog header against section 3 | the nine merged `lib/mod/*/catalog/*_catalog.h` (all but `endpoints`, T533b) equal section 3's enums and structs (scripted comparison); no change |

Fifth pass (what T538, the `lib/fmt/cred` implementation on branch `task/T538`, found in 4.11):

| Point | Handled in |
|---|---|
| Depth: the d1 manage token nests five operations, `CRED_DEPTH` was 4 and the writer's `open` and `reserved` were unused | 4.11: depth defined as operations counted from 1 at the top-level run, leaves not counted; `CRED_DEPTH` 8; `open` holds the offsets of the open headers, `segments` is new, `reserved` is padding |
| The d1 manage token was written `TRUNCATE 18(BASE64URL(...))`, 18 symbols | 4.11: `BASE64URL(TRUNCATE 18(HMAC_SHA256(...)))`, 24 symbols, as `d1wire_manage_token`; every other form checked against T538's comparisons; viva's configuration names corrected (`VIVA_ACCOUNT_CLIENT_ID`, `VIVA_ACCOUNT_CLIENT_SECRET`); the viva classic Basic, the icash body and the icash session forms added |
| One 4,096-byte cap on every output | 4.11: `CRED_VALUE_MAX` 4,096 for each looked-up or captured value; per output `CRED_AUTHORIZATION_MAX` 8,192, `CRED_PATH_MAX` 2,048, `CRED_BODY_MAX` 16,384, passed as `cred_filled.most`, with their sources; 4.3 (`HTTPS_WORK_BYTES` 53,248, a region of twice each limit) |
| Capture dropped the plain values codecs need (`expires_in`) | 4.11 plain fields (`PLAIN_NUMBER`, `PLAIN_TEXT`, field paths `<key>.<key>`, the safety rule, `cred_captured`, `cred_put_plain`), the table per connector; 3.8 (`outcall.answered` 104 bytes with `plain_count`, `plain_state`, `plain_number`, `plain_bytes_1` to `_4`, tail 65,400; checked with `tools/evlock.py lint` and `check` on a scratch source); 4.3 (`HTTPS_INLINE_MAX` 65,400; a failed secret rule is `ANSWERED` with `captured` 0 and the plain fields); D24 |
| An echoed secret would be stored | 4.3 "Echo check" (every looked-up value and every span `cred_fill` reports, in the body and `Retry-After`; minimum 8 bytes, 10 hex digits, 12 decimal digits, justified there); 4.4 (short values named at start); 3.8; 8 |
| Result codes describing a secret | 4.3 "Fill failures": every fill failure is `NO_SECRET` (`NOT_CONFIGURED`) in events, capture failures only `captured` 0; codes only on the operator line; 3.8; 4.11 "Result codes" |
| `hmac_sha256` leaves its key block on the stack | 10: T538c (`lib/fmt/hmac` with `mbedtls_platform_zeroize`, and `lib/fmt/pct`'s last `%XX` with a volatile store loop; why neither is removed); 4.11 "Zeroing outside" (`lib/io/rs256` holds no secret; `jpull`'s state is zeroed by `cred_capture`); 8 |
| T538's other choices | 4.11, accepted as the contract |
| Header, size, tasks | 4.11 header and its list of changes; 2.3 (1,300 lines), 2.1 (`lib/drv/https`, 950 lines); 10 (T538b, T538c, T550's scope, T534d, rounds 15 to 22 with T538b, T538c and T563e in round 15) |

Fourth pass (the merged `evcat`, `evdecl`, `tools/evlock.py`, `tools/evlimits.py`, `lib/view/args`, `argday`,
`argtext`, `lib/fmt/keyset`; `runtime.md` revision 5; `port.md` D37). Every catalog of section 3 was written as a
scratch catalog source in the form of 2.5 and run through `tools/evlock.py lint` and `check` (locks written from the
sources), `tools/evlimits.py` and the rules of `evcat_entry_check` until none reported a finding; T531's three
hashes come out unchanged.

| Point | Handled in |
|---|---|
| `http.send` had no part field for its tail | 3.1: `uint32_t bytes` (part, 0..65,480) after `total`, `reserved` 7 bytes to 3, still 24 bytes; index 3, after `http.closed`, so T531's lock only grows; 2.5; T531's row in 10 |
| Library entries marked "int" (`io.blob_part`, `io.blob_close`, `call.asked`, `mcpserve.pending`, `mcpserve.resumed`, `signin.keys_wanted`, `signin.keys_fetched`, the six `outcall` entries): `EVCAT_BORDER` refuses an internal entry in a library catalog | 3 (every entry `EV_EXTERNAL`, a "Crosses" column instead of "Border"); D5 |
| `caller.refused` had two fields named `reserved` (`EVCAT_FIELD_TWICE`) | 3.5: `{conn, email_bytes, reason, reserved[5]}`, still 16 bytes |
| `outcall.result` and `outcall.done`: `done_arg` was 56 bytes, the merged `keyset_done_t` and today's `CLUB_NET_DONE_ARG_BYTES` are 48 | 3.8 (both 72 bytes); D14; 4.13; 7.3 bounds (`clock.tick` 855,368 and 658,712, `outcall.answered` 134,488, `rt.started` 263,920) |
| `op` in `outcall.want`, `outcall.go`, `outcall.done` is a two-letter member (`tools/evlimits.py` `short-name`) | 3.8: `operation` |
| `caller_check.times` was never defined | 3.1, D11: `tokencheck_result_t.times`, bit 1 `exp` present, bit 2 `nbf` present, 0..3 |
| `http.closed.reason` had no value list | 3.1: `SENT` 1, `SEND_FAILED` 2, `PEER_GONE` 3, `TIMEOUT` 4, `UNKNOWN` 5 |
| A range for every field that has one, "none" for the others | 3.1 to 3.8, a "Ranges" table per catalog |
| Kind constants, member counts, lock name | 2.5 (one form: `<L>_catalog.h`, `<L>_catalog.c`, `<L>_library`, `<L>_<word>_entry`, every count an enum constant, `<L>.lock` embedded as `<L>_lock`, three tests; no kind constants, slots instead); 3 (the constants by name) |
| Step budgets Venue 4 MiB, Money 8 MiB; free space about 91 MiB | 1.2, D34, 7.3 (`cut` 8,396,888, `F` 24,199,472, `S` 32,596,312, `D` 62,914,560, `P` 95,510,872 after T514b) |
| `keyset`'s scratch is 2,048 bytes | 2.7 (`signin.fetch`: a session of 2,640 and an arena of 4,688), 4.13 |
| Findings by their old numbers | header and 0.2 (`runtime.md` revision 5: findings 1 to 16, 17 to 22, 23 to 25); 10 (T522b) |
| `lib/view/args`, `argday`, `argtext` against 4.9 and 5 | the header and every reader signature match; 4.9 rows now say what the code does on a false `args_open`, the echo cut, `null` members, NULL fields, the range always checked and `args_value` |
| `lib/fmt/keyset` against 4.13 | 4.13 uses `keyset_build` and `keyset_parse` instead of copying their rules; 2.5 (`signin_store` holds a `keyset_store_t`) |
| `declare` and `endpoints` include the `call` catalog header | 10: T533a and T533b depend on T532 |

Third pass (rulings Q, R, S; `review-consistency-2.md`; `runtime.md` version 4):

| Point | Handled in |
|---|---|
| S1, Q6: `inbox_inputs` and the drain bound `D = Σ inbox_inputs × step_bytes` | 0.2 ("Free space", "Inbox"); D34; 7.3 (inputs, bytes and budgets of the club's four systems and the demo's three, `F`, `S`, `D`, `P`, Front's step bound against the wiring and bound checks); 1.2 (about 37 MiB instead of 13.5 GiB); 2.8 (tally) |
| S2: the key fetch is host code | D9, D25; 2.3, 2.5, 2.6 (`lib/mod/signin/fetch`), 2.7; 3.7 (`signin.issuer`, `signin.fetch_now`, new `signin.fetch_status`); 4.12 (`issuer_kind`); 4.13 (events, state, pacing, `Retry-After`, outgoing calls, empty keys after every start, tests); 6.5; 7.1, 7.2 step 5; 8 (key fixture, pre-signed tokens); 9 item 1; 10 (T566); 11.10 H10 |
| S4: no "when" fields | D11, D32; 3.1 (`checked_utc` gone, `caller_check` 24 bytes, `http.received` 56, `http.refused` 48); 3.2 (`clock.tick` 8 bytes); 3.7 (`fetched_utc`, `started_utc`, `ended_utc` gone); 4.1; 11.7. Kept as data, each with its reason: `exp_utc`, `nbf_utc`, `start_by_us`, `deadline_us`, `due_us` (D32) |
| S5: exact runtime dependencies, rounds beside the runtime's | 10 (a "Runtime" column per task, 21 rounds, the first task T537) |
| S6: one catalog directory, one task at a time | 10 (module tasks edit no catalog; T563a is the only phase 2 edit of the `counts` catalog and lists `caller`; T563c after T563a; `tools/evscopes.toml` by T562b and T563d in order) |
| Wiring checks with version 4 (`runtime.md` 6.1, 6.4, 7.1) | D5, D9, D36 (envelopes and verdicts through the target's foreign catalog; Front's own tool subsystems without route or `unwrap`); 2.8, 7.1 (tally's foreign catalog, T563e); D7, 2.6 (rows sent 8 per step); 6.2 (one resumed envelope per step) |
| Citations of `runtime.md` version 4 | header; 0.2 (`inbox_inputs`, `evinbox` 3.13, `evreach` 3.14, findings 1 to 24, the bound 7.2, `evhost_set_blobs`, redelivery while open, `EVHOST_DAMAGED`, decision 48, border lists 7.4); 4.4, 11.9, 12 (the blob call and include lists are provided, no longer future) |
| Review finding 7 (stale citations) | header, 0.2, 4.4, 11.9, 11.10, 12 |
| Review finding 8 (`lib/mod/mcpreply`) | 2.6 and T554: `lib/mod/mcpserve/reply`; `signin.fetch` likewise at `lib/mod/signin/fetch` |
| Short list: `decisions.md` still says 3,584 | 12 (noted for the lead; this file says 3,328) |
| Ruling R: blob retention | 4.4 "Retention" |
| Ruling R: low space from routed records | 0.2, 7.2 step 8 |
| Ruling Q1: redelivery while open | 0.2 "Outlets", 6.5 |
| Driver borders | 4.12 (the root uses only `lib/rt/evhost`; the application's composition gives the template configuration and kind numbers) |

Alignment pass after the merge of revision 2 (rulings O and P, `runtime.md` version 3):

| Point | Handled in |
|---|---|
| P Q6 declined: endpoints are rows | D33; 0.1; D7, D10; 2.2, 2.3, 2.6; 3.1 (`path`, `verb`, reason `ENDPOINT`); 3.4 (row kind 5, rules, `endpoints.rows`); 4.5 (edge reader, `httproute.h`); 4.7 (`declare_endpoint`); 5.5; 6.1, 6.4; 7.2 step 6; 9 items 5; 10; 11.5, 11.10 H3 |
| P Q2: the runtime's delivery interface | 0.2 "Outlets"; 4.1 (`take` receives `evhost_delivery`, head by value; `drv_delivery` removed); 4.2 |
| Citations against `runtime.md` version 3 | 0.2 rewritten: 40-byte COMMIT in `S`, free-space marks and `EVHOST_LOW_SPACE`, `FULL` below `P`, alternating input order, ranges that only widen, the N1 time rule (`rt.started` and redelivered stamps), routed-back refusals with `cause` 0, poison, `evhost_config` fields, `SIMFS_FAULT_DIE` |
| O: the push reserve is the inbox drain bound; low space is an alert | D34; 4.1 (`DRVLOOP_LOW_SPACE`, `drv_turn.low_space`, what each driver does); 7.2 steps 4 and 8; 7.3 (inboxes resized, reserve figures); 1.2; 9 item 6 |
| P Q1, Q2b: provided by `runtime.md` after its next edit | 12 |
| P Q3, Q4, Q5, Q7, Q9, Q11, Q12 accepted; Q8, Q10 listed for the owner | 12 (settled table); D5, D9, D18, D30, D32, D35 |
| Envelopes per step bounded for the static bound | D12, 2.6, 6.2 (one resumed call per step) |
| Header limit lowered to make room for the stored path | 1.1 row 2 (3,328 bytes); 3.1; 3.6 |
| Poisoned file | 7.2 step 4, 1.2 |

Revision 2:

| Finding or ruling | Handled in |
|---|---|
| A1 strict C, fixed part ≤256, memcpy | 3 (every struct), 5.1 |
| A2, A3 typed state, handle structs | 4.1 (`drvloop`, `sock`, `https` as real structs) |
| A4 8-aligned buffers | 2.7 (`_Alignas(16)` arenas) |
| A5, L typed scratch | D15, 2.7 |
| A6 blob window | 3.8, 4.4, 11.9, 12 |
| A7, A8 table dispatch, rows name entries | 5.1, 7.1 |
| A9, A10 instancing, library catalogs | D5, 2.5, 2.6, 7.1 |
| A11 `rt.started` | D12, D25, D27, 6.5 |
| A12 constant selectors | D7, 11.5 |
| A13 one descriptor per module | 2.6 |
| A14 nested structs, `char` arrays | 3.1 (`caller_check`), D11 |
| A15 sealing | 5.1 (emits only through glue) |
| C3 outlets lost in a crash | D23, 7.2 |
| E1 refusals as outlets, routed back | D26, 6.4 |
| G1 connection identity | D2 |
| G3 one envelope per target system | D5, 3.3 |
| G4 families from Front's table | D7, D19 |
| G5 one caller conversation | D12, 3.5, 6.2 |
| G6 the view sees the request | 11.2 |
| G7 tests within the subsystem | 8 |
| G8 paths | D20, 2 |
| G9 old code not edited | D28, 2.8 |
| G10 clock binding | D18, 2.5, 3.2 |
| G11 bounded parse | 3.8 (`to_blob`), 6.6 |
| G12 the first application's composition | 7, 4.12 |
| G13 duplicates per driver | D23, 7.2 |
| H1 checks run by the lead | 10 |
| H2 state check in tests | not this file's: every bench of section 8 runs with the flag set |
| H3 task numbers T530–T569 | 10 |
| H4 one task, one module | 10 |
| H5 stronger model | 10 |
| J1 addresses | D4, 3.3, 8 |
| J2 capture fails closed | D24, 4.3, 4.11, 8 |
| J3 start-by and deadline | D14, 3.8, 6.6 |
| J4 never drop an input | D22, 4.1 |
| J5 keys start empty | D25 |
| J6 the directory | D12 |
| J7 100 s answer | D26, 1.1, 6.4 |
| J8 one thread | D13 |
| J9 what is stored | D10, 3.1, 9 |
| J10 classes and handlers | D14, 6.6 (classes in `port.md` 4.7) |
| J11 56-byte arguments | 3.8 |
| J12 templates | 4.11 |
| J13 secrets bound to hosts | D24, 4.4 |
| J14, K arguments | D6, 4.9, 5 |
| J15 always answer | D26 |
| J16 calls before a restart | D27, 6.5 |
| J17 presentation rows from Front only | D7, 3.4 |
| J18 client differences | 1.1, D21 |
| M2 "again" flag | D23, 4.1 (`take` receives `runtime.md`'s `evhost_delivery`), 4.2, 4.3, 4.4, 7.2 |
| M3 bounds in code | D31, 4.9, 5.1, 8 |
| M7 input order | 0.2 |
| N1 time follows the chain | D18, D32, 3.3, 6.1, 6.4, 6.6 |
| N2 lettered tasks | 10 |
| N5 no extra tick | D18, 11.7 |
| N6 one `call.asked` per subsystem | 3.3 |
| N7 directory re-sent after every start | D12, 3.5, 6.5 |
| Port H1–H14 | 11.10 |
| Review B1 scope | D4 |
| Review B2 capture | D24, 4.11 |
| Review B3 lost then sent | D14, 4.3 (start-by), 6.6 |
| Review B4 full inbox | D22 |
| Review B5 `conn` | D2 |
| Review B6 runtime contracts | 0.2, 12 |
| Review M1 stale keys | D25 |
| Review M2 directory | D12 |
| Review M3 10 s timeout | D26 (100 s, unknown outcome) |
| Review M4 one thread | D13 |
| Review M5 stored requests | D10 |
| Review M6 classes | D14 |
| Review M7 56 bytes | 3.8 |
| Review M8 templates | 4.11 |
| Review M9 hosts | D24 |
| Review M10 arguments | D6 |
| Review M11 no answer | D26 |
| Review m1 wire size | 3 (static assertions) |
| Review m2 socket buffer | 4.2 (77,824) |
| Review m3 client differences | 1.1 |
| Review m4 caller block | D11 |
| Review m5 presentation rows | D7 |
| Review m6 configuration checked first | 7.2 |
| Review m7 tests | 8 |
| Review m8 capacities and mappings | 3.8 (outcome map), 4, 7.4 |
| Review m9 parked calls | D27 |
| Review m10 files disagree | D8, 11 |
| Consistency 1 contract header | 0.2 |
| Consistency 2 generic modules and library entries | 2.5, 2.6 |
| Consistency 3 start event | 0.2, 6.5 |
| Consistency 4 driver to core | 4.1 |
| Consistency 6 argument checking | D6 |
| Consistency 7 caller twice | D12 |
| Consistency 8 task ids | 10 |
| Consistency 9 drivers parse | D30 |
| Consistency 11 module tests | 8 (`evtest_deliver`) |
| Consistency 12 payloads as entries | 3 |
| Consistency 13 border paths | 0.2, 12 |
| Consistency 14 composition | 7 |
| Consistency 15 needs between files | D18, D23, 3.7, 11 |
| Consistency 19 constant selectors | D7 |
| Consistency 21 sample in two places | 2.8 |
| Consistency 22 old code | D28 |
| Consistency 23 one task, one module | 10 |
| Consistency 24 names | 5 (runtime shapes) |
| Consistency 27 clock | D18 |
| Consistency 28 24,000-byte budget | 4.6 |
| Consistency 29 operator changes | 1.2 |
| Consistency 30 model choice | 10 |
