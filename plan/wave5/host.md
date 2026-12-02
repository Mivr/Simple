# Wave 5, phase 2: the host, the drivers and the HTTP and MCP framework

*2026-12-02 · revision 2 · status: design for review · covers phase 2 of [plan/wave5.md](../wave5.md) · binds:
[runtime.md](runtime.md) section 12 (revision 2), [rulings.md](rulings.md) sections A, C3, E1, G, H, J, K, L, M,
N, [arguments.md](arguments.md), [port.md](port.md) Appendix A.2*

This file designs the drivers, the edge libraries, the generic pure modules (HTTP, MCP serving, the caller
directory, the endpoint table, declarations, the call envelope, access, outgoing calls), the argument and view
libraries a subsystem author uses, the root library every application's binary is built on, the simulation, and the
sample application's Front. The core, the contract header and the declaration types are `runtime.md`'s; section 0.2
cites, for every one of them, the section of `runtime.md` that provides it.

Revision 2 applies the rulings of `rulings.md` (M and N included) and answers every finding of `review-host.md`
and of `review-consistency.md` that concerns this file, and every requirement of `port.md` Appendix A.2 (section
11.10). Where rulings M and N change `runtime.md` text that is not yet revised (the "again" flag of an outlet, ranges
that only widen, the input order, the time of a routed step), this file follows the rulings. Section 13 lists where each is handled. Every example value
(names, emails, hosts, keys, amounts) is invented.

## 0. Starting point

### 0.1 What today's code does, and what follows from it

| Fact | Where | Consequence for this design |
|---|---|---|
| One struct holds everything: hub, log, HTTP buffers, MCP server, access check, credentials, outside-call queue, adapter sessions; 37.6 MB, about 90 fields | `systems/club/root/app/app.h`, `app/README.md` "Memory" | Section 7.4 maps every field group to its new home |
| One connection at a time; read 10 s, send 10 s, drain 2 s; every reply says `Connection: close` | `systems/club/root/clubd/src/conn.c` | One request per connection stays; a connection lives across several steps, so it needs an identity the driver makes (D2) |
| Order of answers: framing statuses (400, 411, 413, 431, 501, 505), then 503 when the wall clock cannot be read, then 403 for a forged token, then origin 403, path 404 (`/mcp` only), method 405 (`Allow: POST`), then MCP | `app/src/serve.c` `parse`, `answer`, `route_now`; `systems/club/root/route/src/route.c` | The edge decides every status that needs no state, in the same order; Front answers 503 at its step (D10, D21) |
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

Every row names the section of the revised `runtime.md` that provides it. Nothing else is assumed; what is
missing is at the top of section 12.

| Used | Exact form | runtime.md |
|---|---|---|
| Contract header | `lib/rt/evcontract/evcontract.h`: `ev_head`, `ev_bytes`, `ev_view`, `ev_out`, `ev_reserve`, `ev_commit`, `ev_scratch`, `ev_view_state`, `ev_view_tail`, `ev_view_blob`, `ev_view_kind`, `ev_view_base`, `ev_view_system`, `ev_time_known` | 3.1; 12.1 "contract header" |
| Declaration types and limits | `ev_entry`, `ev_field` (nested structs as dotted names, `EV_CHAR`), `ev_catalog` (`EV_SCOPE_LIBRARY`, `libraries`), `ev_emit`, `ev_handler`, `ev_fold`, `ev_read`, `ev_selector`, `ev_module` (`slots`, `state_bytes`, `scratch_bytes`), `ev_bind`, `ev_instance` (`initial`), `ev_subsystem`, `ev_kind_ref`, `ev_system` (`inputs`, `outlets`, `step_bytes`, `inbox_bytes`), `ev_route`, `ev_application`; the limits of `evdecl.h` | 3.2; decisions 4, 20; 12.1 "limits" |
| Handler shape | `void <module>_on_<event>(const ev_view *, const ev_head *, const <entry> *, ev_out *)`, `event` a local copy | 4.8 item 3; 5.2 "handler thunk"; 12.1 "handler" |
| Fold shape | `void <module>_<selector>_on_<event>(<state> *, const ev_head *, const <entry> *)`, plus `ev_bytes tail` for a tail entry | 4.8 item 4; 5.2 "fold thunk"; 12.1 "typed fold" |
| Typed emit and read | `bool <module>_emit_<entry>(ev_out *, const <entry> *)`; with a tail `unsigned char *<module>_emit_<entry>(ev_out *, const <entry> *, uint32_t)` then `ev_commit`; `<module>_read_<selector>(view)`; fixed part at most 256 bytes; event at most 65,536; at most `most` (64) records of a kind per call | 5.2; 4.6; 12.1 "emitting", "reading" |
| Table dispatch, one descriptor | `const ev_module <module>_module`, glue in the fixed shape | decisions 17, 19; 5.1, 5.2 |
| Scratch | `ev_scratch(out, &bytes)`, module field `scratch_bytes`, zeroed per call, at most 16 MiB; the application declares one union object and passes it in `evhost_config.scratch` | 3.1; 3.10 "Memory"; decision 15; 12.1 "scratch"; open question 4 (accepted, ruling L) |
| Blob window | `ev_view_blob(view, hash, &bytes)`, NULL in phase 1; "phase 2 installs the blob function through one new `evhost` call" | 3.1; decision 16; 12.1 "blobs" (the call is not declared: section 12, Q1) |
| Instance identity | `ev_view_system` (index + 1), `ev_view_base` (`scope × 4096`), `ev_view_kind(view, slot)` | 3.1; 6.2 |
| Kinds and scopes | `scope × 4096 + index`; subsystems 1 to 5, slots 14, foreign 15, runtime 0 | decision 4; 12.1 "kinds" |
| Generic modules and slots | named slots relocate per instance; open slots (`slots[i] = NULL`) only in emit rows, emitted "through a glue function that takes the slot and a byte payload"; binds; fan-in binds; one instance per subsystem | 6.1, 6.2, 4.7; 12.1 "generic modules", "open slots", "fan-in" |
| Library catalogs | `<library>` catalogs, entries `<library>.<word>`, listed by pointer, same hash everywhere; a library name may not equal a subsystem name of a system that lists it | decision 6; 6.3; 12.1 "library catalogs" |
| Constant selectors | a selector with no folds; content from the instance's `initial` object, copied at build and refold | decision 41; 6.6 |
| Runtime kinds | `rt.started {uint64_t starts}` as one input step per system after every open, before any link or pushed input; modules may handle it and fold `rt.step_refused`, emit neither | decision 42; 3.2 runtime catalog; 9.1; 12.1 "runtime kinds", "start event" |
| Refusals | `rt.step_refused` (32 bytes: `at_seq`, `origin_seq`, `origin_system`, reason, instance, kinds; head `seq` = input `seq + 1`, head `cause` = input `seq`) is an outlet of every system and routed back to the origin system for a routed input, where it may be folded and never handled; the input of a refused step is stored | decision 39; 9.4 |
| Routes | one-to-one, one-to-many, many-to-one, into an own kind; kinds external; at most 256 | decision 35; 6.4 |
| Driver input | `evhost_push(evhost *, const evhost_input *)`, `evhost_input {uint16_t system; uint16_t kind; uint32_t len; const void *payload;}`; results `OK`, `NOT_OPEN`, `ARG`, `NOT_INPUT`, `INVALID`, `FULL`; no sequence number; allowed inside `deliver` | 3.10 "`evhost_push`"; 12.1 "driver input" |
| Count of starts | `uint64_t evhost_starts(const evhost *)` | 3.10; 12.1 "count of starts" |
| Outlets | `bool deliver(void *context, uint16_t system, const ev_head *head, const unsigned char *payload)`; declared `ev_system.outlets` plus `rt.step_refused`; after the COMMIT sync, file order, at least once (the last step group again after every open); duplicates by (system, `head->seq`); false closes the host. Ruling M2 adds an "again" flag to a redelivery; its exact form is section 12, Q2 | decision 27; 9.3; 12.1 "outlets"; ruling M2 |
| Host calls | `evhost_memory_bytes`, `evhost_open`, `evhost_run` (`EVHOST_IDLE`), `evhost_close`, `evhost_is_open`, `evhost_starts`, `evhost_selector`, `evhost_state`; `evhost_config` with `ports_lock_t` lock and key, wall clock, outlet, scratch | 3.10; 12.1 "host calls", "configuration" |
| Input order | systems round robin; one system's inputs in push order; a system alternates between its link and its inbox (ruling M7, replacing "link before inbox"). Nothing here depends on the order between link and inbox | 9.1; ruling M7 |
| Budgets | `step_bytes`, `inbox_bytes` (entry `8 + round8(len)`), the static bound with `most` | 3.2 overheads; 7.2 |
| Time | `time_us == INT64_MIN` (`ev_time_known`) when the wall clock is unsynced. Only a driver input is stamped from the wall clock; a step started by a routed record carries its origin's stamp; time in a stream is not monotonic (ruling N1) | decision 10; ruling N1 |
| Ranges | the value check runs at push and at seal only; a range may only widen; a value used as an index, size or count is bounds-checked in code (ruling M3) | decision 23; ruling M3 |
| Module tests | `evtest` bench: `evtest_open`, `evtest_fold`, `evtest_deliver`, `evtest_output`; a test may use modules of its own subsystem | 3.12; 4.3; 12.1 "module tests" |
| Paths and borders | `apps/<application>/`, `systems/<S>/<B>/<M>`, `lib/mod/<L>`, `lib/mod/<L>/catalog`, `lib/drv/**`, `lib/edge/**`, `lib/view/**`; `module_may_use` includes `lib/view` and `lib/mod/*/catalog` | 7.4; 12.1 "paths" (what drivers, edges and views may include is section 12, Q2b) |
| Lock adapter | "a `ports_lock_t` adapter for `lib/io` is host.md's to write" | 2.3 last paragraph; 12.1 "configuration" |
| The sample | `systems/demo_kiosk`, `systems/demo_tally`, `apps/demo/app` (kiosk is system 1, tally system 2), `lib/mod/roll` as the pattern of a generic module | 2.2; 4.4 to 4.7 |

## 1. Decisions

| # | Point | Choice | Reason |
|---|---|---|---|
| D1 | Where the caller's credential is checked and dropped | At the edge: `lib/edge/access`, a pure library the socket driver calls on every read. It frames, checks the token against the key store, drops the token and every header but the three MCP headers it stores, and decides every answer that needs no state. The edge reads the key store only between steps, through a reader the root gives it (`evhost_state` on Front's `signin.keys`) | The check stays pure, fuzzed code; the token never reaches an event; replay uses the stored verdict and never checks again |
| D2 | Connection identity (ruling G1, J1; B5) | The socket driver makes `conn = starts << 32 | counter`, `starts` from `evhost_starts`, `counter` from 1 per start. It is stored in `http.received` and `http.refused` | No sequence number is needed at push; the value is unique for the life of the file because `starts` grows at every open |
| D3 | Matching a reply to its call | `conn` is also the ticket. It travels in the envelope's `call_ticket`, through `call.asked`, the typed request and the closing `answered`, and back in `call.reply`. `cause` links events inside one stream only | One key across streams; a connection carries one call |
| D4 | Addressing a subsystem (J1; B1) | `call_address {uint16_t system; uint16_t slot;}`: the system number (index + 1, as `ev_view_system`) and the subsystem's slot (1 to 5, `ev_view_base / 4096`). Used in the envelope, declaration rows, verdicts, blob stream names and driver bindings (which use `evhost_input.system`) | A bare scope repeats in every system |
| D5 | The envelope (G3, J1, J16) | Front emits one envelope kind per target system: library entries `call.request_1` to `call.request_16`, entry `n` for system number `n`, each routed only to its system. `mcpserve` emits them through open slots the application binds. In the target, the generic `call.unwrap_<n>` instance of each subsystem drops any envelope whose address is not its own or whose `starts` is older than its own start, and re-emits the rest as the subsystem's internal `call.asked` | The route, not a filter, keeps an envelope out of other systems; a named slot needs a fixed entry, so the receiving module is one of 16 descriptors (section 12, Q3) |
| D6 | Arguments (ruling K) | Front checks nothing about arguments beyond what `mcp_handle` does today (`arguments.md` section 1, steps 1 to 8) and the admission of step 9. The envelope's tail is the arguments object exactly as today's tool receives it: `strip_action`'s object written by `json_write`. Each tool group has a pure `ask` module in its subsystem that reads it with `lib/view/args*` in today's order with today's texts and emits the typed request or the closing `answered` with the error text | The measured 95 actions need cross-field rules, state lookups, value texts or an order a table cannot give |
| D7 | Declarations (G4, J17; m5) | Each subsystem's tool rows (name, title, description, schema, annotations, byte for byte) are the constant selector of its `declare.rows` instance. Families, actions and the one server row come only from Front's table, declared by the `declare.rows` instance in Front's serving subsystem. `endpoints.table` accepts or refuses each row and emits `endpoints.verdict`, routed to every declaring system; a `declare.rows` instance folds the verdicts of its own address, and on `rt.started` re-sends every row whose hash is not accepted | Presentation in one place; declared state follows Front's acceptance; an unchanged start writes nothing |
| D8 | Serving MCP without changing `lib/fmt/mcp` | `lib/fmt/mcpwrap` calls `mcp_handle` twice. To route: with an admit hook that admits and a tool function that records the tool index and `json_write`s the arguments; a recorded call becomes an envelope, anything else is the answer. To answer: with a minimal request built from the stored id (written back by `json_write`), headers, family and action names, and a tool function that returns the rendered text, or false for an overflow | Byte-identical answers by construction; `lib/fmt/mcp` (old code, 1,569 lines) gains nothing (G9, m10) |
| D9 | Front's serving subsystem | `http.route`, `mcpserve.serve`, `mcpserve.reply`, `caller.directory`, `endpoints.table` and Front's `declare.rows` are instances in one subsystem, called `mcp` here; `signin.check` is in `access` | They read each other's state; one subsystem keeps each request body stored once (J9). This merges the frame's `http` and `mcp` (section 12, Q4) |
| D10 | What is stored of a request (J9; M5) | Every request leaves one event. A request the edge can answer alone (unframeable, too large, forged in enforce mode, an origin not allowed, a path other than `/mcp`, a method other than `POST`, or an unreadable wall clock) is `http.refused`: status, reason, verdict, lengths and the `kid`, no request bytes. Only a `POST /mcp` with an allowed origin and an unforged token is `http.received`, with the three MCP header values and the body. No other header and no request line is stored. The body is copied once in Front's stream; the answer once, in `http.send` | No stranger's body is kept; nothing is copied between subsystems of Front |
| D11 | The caller check (m4; A14) | `caller_check` (32 bytes, nested in both request kinds) holds `present`, `checked`, `verdict`, `verdict_class`, `mode`, `identity`, `times` and three times. Zero means "not checked, no mode", which admits nobody. The `kid`, the verified email (only on `OK`) and the unchecked claim (only in log mode, only when not `OK`) are separate tail parts | A zeroed block never reads as a pass; a checked and an unchecked email never share a field |
| D12 | The caller directory (G5, J6, N7; M2) | `caller.directory` is a fold of `caller.known` and `caller.gone`, emptied by `rt.started`; it compares emails as `people_by_email` does (ASCII case ignored, no trim). The directory system (`people`) re-sends `caller.known` (conn 0) for every person with an email after every start (ruling N7). An unknown email parks the call and sends `caller.ask` (email and the name `caller.c` computes) once per email; the directory system answers an ask for an email it holds with `caller.known` and the holder; `caller.known` resumes every call parked on that email | Same order and texts as `admit`; parallel first calls and existing people work |
| D13 | Threads (J8; M4) | One host thread. The socket driver accepts no connection while an outgoing request is queued; its read, send and drain deadlines count only time in which it could act (the loop reports the time spent in other drivers' turns) | The RSA check never overlaps a TLS connection; a long exchange does not time out a half-read request |
| D14 | Outgoing calls (J3, J10, J11; B3, M6, M7) | `outcall.queue`, one instance per subsystem that calls out: one call in flight per service, budgets as today, arguments of 56 bytes. `outcall.go` carries a wall-clock `start_by_us` and `deadline_us`; the driver never starts after `start_by_us`. `outcall` reports `UNKNOWN` for a call in flight at a restart and `LOST` when no result came by `deadline_us` plus 15 s; it never repeats a call whose request may have left the host. Each operation's class and its unknown-outcome handler (ask before repeat, repeat, or report) live in the service's sync module, as `port.md` 4.7 tables them; `outcall` repeats on its own only a failure with nothing sent, up to `attempts_max`. `Retry-After` is capped at 3,600 s | An effect is repeated only where the operation's class says it is safe or after asking |
| D15 | Scratch (A5, L) | Each generic module declares its scratch type (section 2.7); the application's union holds them | Parsers need an arena |
| D16 | Configuration | `ACCESS_ISSUER`, `ACCESS_AUDIENCE`, `ACCESS_READER_CLIENT_ID`, `ACCESS_MODE` stay in the credentials file, read only by the edge through the secrets driver. The `--origin` values go from the command line to the edge. Nothing of either is stored | The edge decides origin and token; replay uses the stored verdict |
| D17 | Operator lines | `io.line` events, written by the console part of `lib/drv/root`; the access log lines and their limiter are `signin.check`'s | Printing is I/O |
| D18 | Deadlines and timers (G10, N1, N5; consistency 15, 27) | The clock part of `lib/drv/loop` pushes one `clock.tick` per second into each system that declares it; no extra tick follows a writing request (N5). Every deadline in this file (the 100 s reply, outgoing call deadlines, back-off) is a due time in its owner's state, computed only from the time of a step whose input is a driver input of the owner's own system (`http.received`, `outcall.answered`, `clock.tick`), and compared only with the time of a `clock.tick` step, one comparison per tick, with no assumption that times increase (N1). A due time that would be set in a step with unknown time is set from the first tick with a known time (J7). No timer module and no wake events are built | One clock path, stored like any input; a routed step's time is its origin's and may be old |
| D19 | Who declares what | Tools by the subsystem that answers them; families, actions, the server row by Front's table | As `registry.c` today |
| D20 | Paths (G8) | Drivers `lib/drv/`, edge libraries `lib/edge/`, view and argument libraries `lib/view/`, generic modules and library catalogs `lib/mod/`, the sample's Front `systems/demo_front`, its application `apps/demo` | The border kinds of `runtime.md` 7.4 |
| D21 | Unknown wall clock (J18) | Framing statuses first; then 503 when the edge could not read the wall clock, or when the Front step's time is unknown; then the other statuses | Today's order (`serve.c`) |
| D22 | A full inbox (J4; B4) | A driver never drops an input. On `FULL` it holds the input and pushes it again at its next turn, before anything new. While the socket driver holds one it accepts and reads nothing; while the HTTPS driver holds one it starts no exchange; the clock coalesces held ticks. Inboxes are sized for the worst case (section 7.3) | No request, answer or tick is lost |
| D23 | Duplicates of outlets (C3, G13, M2) | A delivery marked "again" (the redelivery after an open) is never performed. The HTTPS driver pushes an unknown-outcome answer for it; the socket driver drops it (the connection is gone); the blob driver ignores it (its staging files are removed at start); the console drops it. Within one run the loop drops a second delivery of one (system, `seq`). Section 7.2 has the table | An effect requested before a crash is never sent again by a driver; `outcall` and the sync modules decide |
| D24 | Secrets (J2, J12, J13; B2, M8, M9) | Each configured secret names its hosts (`<NAME>_HOSTS` in the credentials file); the driver fills a secret only into a request to one of them. Captured secrets live in their own namespace, values up to 4,096 bytes, 8 slots. A request with capture rules gets back only status and one captured flag per rule, never the body; any failed rule is `BAD_ANSWER` and captures nothing. Credential templates compose base64, base64url, hex-decoding, truncation, JSON-string escaping and HMAC over runs of segments; derived credentials exist only in the driver | No credential can reach an event or another host |
| D25 | The key store (J5; M1) | `signin.keys` is emptied by `rt.started` and replaced whole by each `signin.keys_fetched` of the current start; each fetch names its issuer, and the edge uses keys only of its configured issuer | After a restart nothing is trusted until a fetch succeeds, as today |
| D26 | A client always gets an answer (J7, J15; M3, M11; port H14) | A reply is rendered with today's 32,768-byte text cap; a longer text, or a `call.reply` flagged as overflowing its 65,488-byte tail, gets today's internal-failure answer. A call with no reply after 100 s gets a tool result with `isError` and a fixed text saying the outcome is unknown. A refused Front step whose input was a request gets today's bare 500 from the socket driver, which learns the request's `seq` from the `http.received` outlet and sees an `rt.step_refused` whose head's `cause` is that `seq`. A refused step of another system whose input was an envelope is routed back to Front as `rt.step_refused` with the envelope's `seq` as `origin_seq`; `mcpserve.calls` folds it and `mcpserve.reply` answers that call with today's internal-failure answer at the next tick | No silent connection |
| D27 | Calls from before a restart (J16; m9) | `mcpserve.calls` is cleared by `rt.started`; every `call.unwrap_<n>` drops an envelope whose `starts` is below its own; no driver acts on a delivery marked "again" (D23) | A write never runs for a connection that is gone |
| D28 | Old code (G9; consistency 22) | Nothing under `systems/club` and no existing library is edited. What is needed is copied: `tokencheck` into `lib/edge/tokencheck`, `keywire` into `lib/fmt/keyset`, `credentials.c` into `lib/fmt/credfile`, the route rules into `lib/fmt/httproute`, `famvalid.c` rules into `endpoints.table`, `clubd`'s argument parser into `lib/drv/root`, with new symbol prefixes so old and new can link into one test | The old code stays the oracle |
| D29 | JSON rendering of rows | Deferred; rows keep a shape per row and a key per cell | No tool needs it in this wave |
| D30 | The edge exception (consistency 9) | Edge libraries and the capture rules of `lib/fmt/cred` are the only parsing in a driver's call path; they are pure, fuzzed, and tasks for the stronger model | The frame says drivers parse nothing; the lead records the exception (section 12) |
| D31 | Values from events used as indices (M3) | Every fold and handler of this file checks in code each value it uses as an index, size or count (a tool index, a row index, `keys_bytes`, a tail part, a pending slot), whatever the catalog range says; out-of-range is ignored and counted in the module's state. Fuzz targets feed out-of-range fixed parts to folds and handlers | A range may widen after the record was written |
| D32 | Time of a call (N1) | The admission time of a call is the `time_us` of the Front step that took `http.received`; every event of the chain in every system carries it, so the envelope has no time field. No payload of this file holds a "when this happened" time; `clock.tick.wall_us` and the outgoing call's `start_by_us` and `deadline_us` are data the driver acts on | The owner's rule: the host stamps the first event and the rest follow |

### 1.1 Differences MCP clients can see (J18)

| # | Difference | Why |
|---|---|---|
| 1 | A decoded body above 61,440 bytes is 413 (today 65,536) | One `http.received` event holds it (D10) |
| 2 | The three MCP header values (`MCP-Protocol-Version`, `Mcp-Method`, `Mcp-Name`) above 3,584 bytes together are 431 (today only the 8,192-byte raw head counts, which still applies). The query string counts for nothing: it is not stored and `route` never read it | Same reason; ruling J18 removes the query string |
| 3 | A `tools/call` whose id, as JSON text, is above 256 bytes is 400, `-32600`, id null | The pending call keeps the id text; other methods answer in their step and keep any id. Integer ids of any length are echoed verbatim, as today |
| 4 | A call without a reply after 100 s gets a tool result, `isError` true, text `The server did not finish this call in time. Whether it took effect is unknown; check before trying again.` Today a call has no such limit | J7; under the tunnel's 125 s |
| 5 | Up to four requests are in progress at once; a connection that arrives while an outgoing request is queued waits in the kernel backlog | Timing only |

Not differences: the 503 order (D21); a half-closed connection is still answered (an end of file after a whole
request is not `PEER_GONE`); parallel first calls of a new user are all served (D12); an overflowing text gets
today's internal-failure answer (D26); a refused step gets today's bare 500.

### 1.2 Changes an operator can see (consistency 29)

| Change | Detail |
|---|---|
| The event file | `<dir>/events.raw`, lock `<dir>/events.raw.lock`; the conformance idle check reads this file instead of `club.dlog` and allows `clock.tick` records (ruling G10) |
| The serving line | `serving http://127.0.0.1:P/mcp, events replayed N, torn bytes cut T`: same words; `N` now counts every stored record folded at open |
| `import` | Not in the new binary (decisions.md, open for the owner) |
| Credentials | Every secret sent to an outside host needs a `<NAME>_HOSTS=<host>[,<host>]` line; a secret without one is never sent (`HTTPS_NO_SECRET`, outcome `NOT_CONFIGURED`). Today's lines keep their meaning |
| Ticks | Each system that declares `clock.tick` stores one record per second |

## 2. Modules

Lines are code lines without tests, estimated from the contracts below and the size of the code each copies or
replaces (`inventory.md` section 9 for libraries). Every module stays under 2,000 lines and every file under 500;
"Files" is the planned split. Every declared function has at most four parameters.

### 2.1 Drivers (`lib/drv/`: I/O, state, no decisions)

| Path | What it does | Lines | Files | Depends on |
|---|---|---|---|---|
| `lib/drv/loop` | Driver port types; bindings from (system, kind) to a driver; `drvloop_deliver`, the `evhost_deliver_fn` the root gives the host; the turn: each driver's `turn` with its wait and the time it spent away; `evhost_run` until idle; the periodic clock binding that pushes `clock.tick` | 550 | port, loop, run, ticks | evhost, ports, `lib/mod/clock/catalog` |
| `lib/drv/socket` | Drop every delivery marked "again"; accept on 127.0.0.1 (none while the HTTPS driver is busy or an input is held), read into 77,824-byte buffers, call the edge, push `http.received` or `http.refused` (hold on `FULL`), send `http.send` parts, close, push `http.closed`; learn each request's `seq` from the `http.received` outlet and answer 500 to an `rt.step_refused` whose head's `cause` is that `seq` | 750 | accept, read, push, send, close | loop, `lib/io/posix_listen`, `lib/edge/access`, `lib/mod/http/catalog` |
| `lib/drv/https` | Queue `outcall.request` (8 slots); a request delivered "again" gets an unknown-outcome answer and is never sent; per turn the oldest: refuse after `start_by_us`, fill the templates with host-bound secrets, one exchange to `min(deadline_us, now + budget)`, zero the work memory, capture fail-closed or keep the body inline or as a blob (always as a blob when the request asks), push `outcall.answered` (hold on `FULL`) | 800 | queue, fill, exchange, answer | loop, secrets, blobs, `lib/fmt/cred`, `lib/mod/outcall/catalog`; production transport `lib/io/httpsx` |
| `lib/drv/blobs` | Remove staging files at start and ignore parts delivered "again"; store blobs from drivers and from `io.blob_part` runs under their SHA-256, staging names qualified by system; push `io.blob_stored`; give the host a read window | 500 | store, parts, window | loop, ports kfs, `lib/mod/io/catalog` |
| `lib/drv/secrets` | Load the credentials file through `lib/fmt/credfile`, bind each secret to its hosts, keep captured secrets in a second namespace; no events | 450 | load, hosts, taken | `lib/fmt/credfile` |
| `lib/drv/root` | What every application's binary shares: the command line (copied from `clubd_parse_args`), start checks, the open, the start run, the endpoint check, the serving line, exit codes; the `ports_lock_t` adapter over a lock file (`flock`); the console driver for `io.line` (a line delivered "again" is dropped: it was printed or lost with the process) | 900 | args, start, lock, console, main loop | loop, socket, https, blobs, secrets, evhost, `lib/io/posix_*` |

### 2.2 Edge libraries (`lib/edge/`: pure, called only by drivers)

| Path | What it does | Lines | Files | Depends on |
|---|---|---|---|---|
| `lib/edge/access` | Frames with `httpsrv_parse`; decides frame, unsynced, forged, origin, path and method in today's order (`lib/fmt/httproute`); checks the token (`lib/edge/tokencheck`); writes `http.received` or `http.refused` into the driver's work memory; zeroes the token | 650 | frame, decide, write | `lib/fmt/httpsrv`, `lib/fmt/httproute`, `lib/edge/tokencheck`, `lib/view/caller`, `lib/mod/http/catalog`, `lib/mod/signin/catalog` |
| `lib/edge/tokencheck` | A copy of `systems/club/access/tokencheck`, prefix `edgetoken_`, reading keys from `signin.keys` records | 450 | check, claims, times | `lib/fmt/claims`, `lib/io/rs256`, `lib/fmt/keyset`, `lib/mod/signin/catalog` |

### 2.3 Format libraries (`lib/fmt/`: pure)

| Path | What it does | Lines | Files | Depends on |
|---|---|---|---|---|
| `lib/fmt/httproute` | Copy of `systems/club/root/route`'s rules: origin, path `/mcp`, method, the bare answers and their bytes (`Allow: POST`, `Connection: close`), the answer head for a body | 250 | decide, write | `lib/fmt/httpsrv` |
| `lib/fmt/mcpwrap` | The two passes through `mcp_handle` (D8): `mcpwrap_route`, `mcpwrap_answer`, the server view type | 450 | route, answer, request | `lib/fmt/mcp`, `lib/fmt/jdom`, `lib/fmt/jw` |
| `lib/fmt/cred` | Credential templates (literal, secret, captured, group, HMAC-SHA256, base64, base64url, hex-decode, truncate, JSON string, percent) and capture rules (JSON field, exact name, unescaped, once) | 1,200 | template, encode, fill, capture, check | `lib/fmt/hmac`, `lib/fmt/pct`, `lib/fmt/jpull` |
| `lib/fmt/credfile` | Copy of `app/src/credentials.c`'s parser with today's limits and texts, prefix `credfile_` | 300 | parse, texts | `lib/base/core` |
| `lib/fmt/keyset` | Copy of `systems/club/access/keywire` (key records, the JWKS parse and build, `find`, `issuer_host`, `kid_ok`), prefix `keyset_`; used by the edge and by `port.md`'s key fetch codec (port H10) | 550 | keys, parse, build | `lib/fmt/jpull`, `lib/fmt/claims` |

### 2.4 View and argument libraries (`lib/view/`: stateless, for module authors)

| Path | What it does | Lines | Files |
|---|---|---|---|
| `lib/view/rows` | The row builder a view writes with, the measure-then-fill helpers for `call.reply`, and the renderer `rows_render` (rows to text) | 600 | build, reply, render |
| `lib/view/args` | The reader over a `call.asked` tail: parse, the unknown-key check with its six echo rules, presence, `required`/`optional`/default, booleans, integer literals, exact and ASCII-case words, the error-text builder and value echo; rules 6, 7 and 55 | 750 | open, keys, fields, text |
| `lib/view/argday` | Day, month and time formats and their windows (rules 1 to 4, 20, 21; date order and range length helpers) | 500 | day, month, clock |
| `lib/view/argnum` | Number texts and amounts (rules 8 to 12, 47, 48) | 700 | whole, euro, signed, rates |
| `lib/view/argtext` | Texts (rules 13 to 19, 45, 46) and identifiers given as text or number (rules 5, 36, 37, 39, 40), and `argtext_wallet_id_valid` (rule 39) for other modules (port H13) | 1,000 | printable, people, feedback, ids |
| `lib/view/argcode` | Codes (rules 22 to 32, 44), and the plain validity functions `argcode_iban_valid` (rule 22) and `argcode_eik_valid` (rule 27) that modules other than `ask` call (port H13) | 900 | iban, eik, codes, labels |
| `lib/view/argpick` | References, choices, maps and arrays (rules 33 to 35, 38, 41 to 43, 49 to 54, 56 to 62) | 900 | refs, words, maps, arrays |
| `lib/view/declare` | Row types (tools, families, actions, server), the table check, the wire writer and reader, the row hash | 500 | types, wire, hash |
| `lib/view/caller` | `caller_admit` (today's `decide` and `admit_by_class` texts), the name of a new caller (`caller.c`: the email's local part, or `Invoice reader`), email equality and the reserved-email check, verdict words, the directory refusal texts | 420 | admit, email, words |

### 2.5 Library catalogs (`lib/mod/<library>/catalog`)

Each is a catalog directory with its lock file and lock test. A library name equals no subsystem name of a system
that lists it: Front's subsystems are `mcp` and `access`.

| Library | Entries | Lines |
|---|---|---|
| `clock` | `clock.tick` (ruling G10's name, as `port.md` uses it) | 60 |
| `io` | `io.line`, `io.blob_part`, `io.blob_close`, `io.blob_stored` | 160 |
| `http` | `http.received`, `http.refused`, `http.send`, `http.closed`; the nested `caller_check` | 220 |
| `call` | `call.request_1` to `call.request_16`, `call.asked`, `call.reply`; the nested `call_ticket`, `call_address` | 350 |
| `declare` | `declare.row` | 80 |
| `endpoints` | `endpoints.verdict`; the table's state types | 120 |
| `caller` | `caller.ask`, `caller.known`, `caller.gone`, `caller.refused`; the directory's state type | 200 |
| `mcpserve` | `mcpserve.pending`, `mcpserve.resumed`; the pending table's state type | 150 |
| `signin` | `signin.keys_wanted`, `signin.keys_fetched`, `signin.fetch_status`; the key record and store types | 200 |
| `outcall` | `outcall.want`, `outcall.go`, `outcall.result`, `outcall.done`, `outcall.request`, `outcall.answered` | 250 |

State types that modules of another library read (the endpoint table, the directory, the pending table, the key
store) live in the owning library's catalog header, because a generic module may include catalogs and nothing else
under `lib/mod/` (runtime.md 7.4).

### 2.6 Generic modules (`lib/mod/<library>`)

| Path | Module | What it does | Lines |
|---|---|---|---|
| `lib/mod/http` | `http.route` | On `http.refused`: today's bare answer for its status (503 first when the step's time is unknown and the status is not a framing status). On `http.received`: 503 when the step's time is unknown, else nothing (`mcpserve.serve` takes it) | 250 |
| `lib/mod/mcpserve` | `mcpserve.serve` | On `http.received`: route through `mcpwrap_route`; answer a non-call at once; for a call admit the caller (`lib/view/caller`, the directory), then emit the envelope to the tool's address, or park and ask, or answer the refusal; on `caller.known` and `caller.refused` resume or answer every call parked on that email. Folds `mcpserve.calls` | 1,150 |
| `lib/mod/mcpreply` | `mcpserve.reply` | On `call.reply`: render the rows, answer through `mcpwrap_answer`, emit `http.send` parts. On `clock.tick`: answer every call past its 100 s due time with the unknown-outcome text | 600 |
| `lib/mod/caller` | `caller.directory` | Fold only: `caller.emails` from `caller.known` (replaces the entry of that person and of that email) and `caller.gone`, emptied by `rt.started` | 300 |
| `lib/mod/endpoints` | `endpoints.table` | On `declare.row`: the structural check (copied `famvalid.c` rules, J1 names, J17 sources), emit `endpoints.verdict`; folds `endpoints.rows` with the same decision function | 1,000 |
| `lib/mod/declare` | `declare.rows` | Holds the subsystem's table (constant selector `declare.table`) and folds `declare.accepted` from verdicts of its own address; on `rt.started` emits `declare.row` for every row not accepted with its current hash | 400 |
| `lib/mod/call` | `call.unwrap_1` to `call.unwrap_16` | On the system's envelope: drop it unless its address is the instance's own and its `starts` is the instance's; else emit `call.asked` with the ticket and the arguments. Sixteen descriptors over one set of thunks | 450 |
| `lib/mod/signin` | `signin.check` | Access log lines with today's limiter (`io.line`); `signin.keys_wanted` on start and on `NO_KEYS` or `KID_UNKNOWN`; folds `signin.keys` (emptied on start, replaced by a fetch) | 700 |
| `lib/mod/outcall` | `outcall.queue` | Queue, one call in flight per service, budgets, start-by and deadline, `UNKNOWN` at start and `LOST` after the deadline, repeats of failures with nothing sent, back-off with `Retry-After` capped at 3,600 s; `outcall.go` only in steps started by `clock.tick` or `outcall.answered` (D18) | 800 |

### 2.7 Scratch types (ruling A5, L)

| Module | Scratch type | Bytes |
|---|---|---|
| `http.route` | `http_route_scratch {char answer[512];}` | 512 |
| `mcpserve.serve` | `mcpserve_scratch {_Alignas(16) unsigned char arena[1048576]; char text[32768]; char body[131072]; char args[65536]; mcpwrap_server server;}` | 1,302,528 |
| `mcpserve.reply` | the same type as `mcpserve.serve` | 1,302,528 |
| `caller.directory` | none | 0 |
| `endpoints.table` | none (rows are read in place from the tail) | 0 |
| `declare.rows` | `declare_scratch {unsigned char wire[32768];}` | 32,768 |
| `call.unwrap_<n>` | none | 0 |
| `signin.check` | `signin_scratch {char line[1024];}` | 1,024 |
| `outcall.queue` | none | 0 |
| an `ask` module (recommended) | `<subsystem>_ask_scratch {_Alignas(16) unsigned char arena[262144]; char text[4096];}` | 266,240 |
| a view | none (`rows_fill` writes into the reserved tail) | 0 |

`mcpwrap_server` is the `mcp_server_t` view of the endpoint table with its toolset and tool arrays (at most 160
tools, 24 families, 192 actions), about 20 KB. The sample's union is therefore about 1.3 MB.

### 2.8 Simulation, the sample and existing code

| Path | What | Lines |
|---|---|---|
| `lib/sim/hostsim` | Test library: the real core and drivers with `simclock`, `simfs` (event file, blobs), an in-memory `plis_sys_t` driven by scripted MCP clients, a scripted HTTPS transport that counts exchanges per logical request, crash and restart at every write point, fixture applications in its `tests/` | 1,000 |
| `systems/demo_front/mcp/catalog` | Front's serving catalog: lists the libraries `clock`, `io`, `http`, `call`, `declare`, `endpoints`, `caller`, `mcpserve`, `signin` | 120 |
| `systems/demo_front/system` | Front's declaration: the instances, Front's table (server, family `counter`, its actions), binds, inputs, outlets, budgets | 250 |
| `systems/demo_tally/counts/ask` | The `counts` tool group's `ask` module and its tool rows; grows `systems/demo_tally/counts/catalog` (catalogs only grow) | 250 |
| `systems/demo_tally/counts/view` | The `counts` view | 200 |
| `systems/demo_tally/counts/members` | A minimal caller directory: every well-formed email gets the next person number; answers `caller.ask`, and re-sends `caller.known` for every member after every start (N7) | 250 |
| `systems/demo_tally/system` | Grows: the instances `declare.rows`, `call.unwrap_2`, `counts.ask`, `counts.view`, `counts.members`, `clock.tick` input | 80 |
| `apps/demo/app` | Grows: system `demo_front`, the routes of section 7.1, plan sizes, the wiring test | 120 |
| `apps/demo/root` | The sample binary on `lib/drv/root` and the phase 2 exit tests (section 9) | 900 in 1 binary and 4 test files |

| Existing path | Phase 2 |
|---|---|
| `lib/fmt/mcp`, `lib/fmt/httpsrv`, `lib/fmt/jdom`, `lib/fmt/jw`, `lib/fmt/claims`, `lib/fmt/hmac`, `lib/fmt/pct`, `lib/fmt/jpull`, `lib/fmt/eutime` | used, unchanged |
| `lib/io/posix_listen`, `posix_clock`, `posix_fs`, `httpsx`, `tls_stream`, `posix_net`, `cabundle`, `rs256` | used, unchanged |
| `systems/club/**` (`tokencheck`, `keywire`, `route`, `app`, `clubd`, every tool module) | unchanged until phase 6; read and copied only (D28) |
| `lib/sim/simfs`, `simclock`, `simrng`, `simhost` | used, unchanged |

## 3. Event kinds

Every struct is little-endian, fixed-width, explicitly padded, its size a multiple of 8 and at most 256. "Tail"
gives the parts in field order and the most bytes; the fixed part plus the tail plus the 32-byte head is at most
65,536. Borders: "ext" crosses a subsystem border, "int" stays inside it. All are library entries; a subsystem lists
the ones it uses (section 7.1).

### 3.1 `http` (`lib/mod/http/catalog/http_catalog.h`)

```c
typedef struct {
    uint8_t present;
    uint8_t checked;
    uint8_t verdict;
    uint8_t verdict_class;
    uint8_t mode;
    uint8_t identity;
    uint8_t times;
    uint8_t reserved;
    int64_t checked_utc;
    int64_t exp_utc;
    int64_t nbf_utc;
} caller_check;

typedef struct {
    uint64_t conn;
    caller_check check;
    uint16_t listener;
    uint16_t kid_bytes;
    uint16_t email_bytes;
    uint16_t claim_bytes;
    uint16_t version_bytes;
    uint16_t method_bytes;
    uint16_t name_bytes;
    uint16_t reserved;
    uint32_t body_bytes;
    uint32_t reserved_body;
} http_received;

typedef struct {
    uint64_t conn;
    caller_check check;
    uint16_t listener;
    uint16_t status;
    uint8_t reason;
    uint8_t kid_bytes;
    uint16_t reserved;
    uint32_t head_bytes;
    uint32_t body_bytes;
} http_refused;

typedef struct {
    uint64_t conn;
    uint32_t offset;
    uint32_t total;
    uint8_t last;
    uint8_t reserved[7];
} http_send;

typedef struct {
    uint64_t conn;
    uint32_t sent;
    uint8_t reason;
    uint8_t reserved[3];
} http_closed;

_Static_assert(sizeof(caller_check) == 32, "caller_check is 32 bytes");
_Static_assert(sizeof(http_received) == 64, "http.received has a 64-byte fixed part");
_Static_assert(sizeof(http_refused) == 56, "http.refused has a 56-byte fixed part");
_Static_assert(sizeof(http_send) == 24, "http.send has a 24-byte fixed part");
_Static_assert(sizeof(http_closed) == 16, "http.closed has a 16-byte fixed part");
```

| Entry | Tail parts (most) | Border | From | To |
|---|---|---|---|---|
| `http.received` | `kid` (128), `email` (254, only on `OK`), `claim` (254, only in log mode when not `OK`), `version`, `method`, `name` (together 3,584), `body` (61,440); at most 65,440 | ext | socket driver (input of Front) | `http.route`, `mcpserve.serve`, `signin.check`; also an outlet of Front for the socket driver |
| `http.refused` | `kid` (128) | ext | socket driver (input) | `http.route`, `signin.check` |
| `http.send` | the response bytes `[offset, offset + len)`; 65,480 | ext | `http.route`, `mcpserve.serve`, `mcpserve.reply` | socket driver (outlet) |
| `http.closed` | none | ext | socket driver (input) | `mcpserve.serve` folds it (drops the pending call) |

`caller_check`: `present` 1 when the token header was there; `checked` 0 when no check ran (no token, or no
time), 1 when `tokencheck` ran; `verdict` and `verdict_class` are the copied `tokencheck` values, meaningful only
when `checked` is 1; `mode` 0 none, 1 enforce, 2 log; `identity` 0 none, 1 email, 2 service reader, 3 other
service, set only on `OK`. The field rows bound `checked` to 0..1, `mode` to 0..2 and `identity` to 0..3, so the
value check refuses anything else at push. `http.refused.reason`: 1 frame (`status` is the framing status), 2
unsynced (503), 3 forged (403), 4 origin (403), 5 path (404), 6 method (405).

The sizes add up: with both `email` and `claim` full the tail would be 128 + 254 + 254 + 3,584 + 61,440 = 65,660,
above the 65,440 the entry allows; the edge never writes both (one is for `OK`, the other for not `OK`), so the
largest tail it writes is 128 + 254 + 3,584 + 61,440 = 65,406.

### 3.2 `clock` and `io` (`lib/mod/clock/catalog/clock_catalog.h`, `lib/mod/io/catalog/io_catalog.h`)

| Entry | Fixed part | Tail | Border | From | To |
|---|---|---|---|---|---|
| `clock.tick` | 16: `wall_us` i64, `missed` u32, reserved u32 | none | ext | clock part of `lib/drv/loop` (input of each system that declares it) | `mcpserve.reply`, `outcall.queue`, `signin.check` (limiter window), port.md's watchers |
| `io.line` | 16: `starts` u64, `bytes` u16, `stream` u8 (1 out, 2 error), reserved [5] | the line without newline; 1,024 | ext | `signin.check`, any module that reports | console part of `lib/drv/root` (outlet) |
| `io.blob_part` | 24: `starts` u64, `stream` u64, `index` u32, `bytes` u32 | bytes; 65,480 | int | a module | blob driver (outlet) |
| `io.blob_close` | 32: `starts` u64, `stream` u64, `parts` u32, reserved u32, `bytes` u64 | none | int | the same module | blob driver (outlet) |
| `io.blob_stored` | 56: `stream` u64, `bytes` u64, `system` u16, `source` u8 (1 driver, 2 parts), reserved [5], `hash` [32] | none | ext | blob driver (input) | the module that wrote the stream, and any fold that tracks blobs |

`missed` counts ticks the clock coalesced while one was held (D22).

### 3.3 `call` (`lib/mod/call/catalog/call_catalog.h`)

```c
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

_Static_assert(sizeof(call_address) == 4, "call_address is 4 bytes");
_Static_assert(sizeof(call_ticket) == 16, "call_ticket is 16 bytes");
_Static_assert(sizeof(call_request) == 32, "call.request_<n> has a 32-byte fixed part");
_Static_assert(sizeof(call_reply) == 16, "call.reply has a 16-byte fixed part");
```

| Entry | Tail | Border | From | To |
|---|---|---|---|---|
| `call.request_<n>`, n = 1..16 | the arguments object (`json_write` of `strip_action`'s object); 65,472 | ext | `mcpserve.serve` (open slot `n - 1`) | system `n` by one route; `call.unwrap_<n>` of each subsystem there |
| `call.asked` | fixed part `call_request`, as the envelope; the arguments; 65,472 | int | `call.unwrap_<n>`, one entry per subsystem that answers tools (ruling N6) | the subsystem's `ask` modules |
| `call.reply` | rows (section 4.6); 65,488 | ext | a view | Front's `call.reply` kind, many to one; `mcpserve.reply` |

`call_ticket.caller`: 1 a person (the directory's person in `person`), 2 the service reader (`person` is the service
person, 0 when the server row has no directory), 3 a caller admitted in log mode (as 1). `tool` is the tool's index
in its subsystem's table. The ticket is copied unchanged into the typed request and the closing `answered`.
`call.asked` is the envelope re-emitted byte for byte (port H2). No entry holds the admission time: it is the
`time_us` of every event of the call's chain (D32). `call.unwrap_<n>` checks `args_bytes` against the tail it was
given before it copies (D31).

### 3.4 `declare` and `endpoints`

```c
typedef struct {
    call_address address;
    uint8_t row_kind;
    uint8_t reserved;
    uint16_t row;
    uint32_t wire_bytes;
    uint32_t reserved_wire;
    uint8_t hash[32];
} declare_row;

typedef struct {
    call_address address;
    uint8_t row_kind;
    uint8_t verdict;
    uint16_t row;
    uint32_t generation;
    uint32_t reserved;
    uint8_t hash[32];
} endpoints_verdict;

_Static_assert(sizeof(declare_row) == 48, "declare.row has a 48-byte fixed part");
_Static_assert(sizeof(endpoints_verdict) == 48, "endpoints.verdict has a 48-byte fixed part");
```

| Entry | Tail | Border | From | To |
|---|---|---|---|---|
| `declare.row` | the row's wire form (section 4.7); 32,768 | ext | `declare.rows` | Front's `declare.row` kind, many to one; `endpoints.table` |
| `endpoints.verdict` | none | ext | `endpoints.table` | every system with a `declare.rows` instance, one route each; `declare.rows` folds those of its own address |

Row kinds: `TOOL` 1, `FAMILY` 2, `ACTION` 3, `SERVER` 4. A row is (address, kind, index); tables only grow, and a
retired row keeps its index with an empty name (as `registry.c`). Verdicts: `ACCEPTED` 1, `NOT_FRONT` 2 (a family,
action or server row from any address but Front's table), `SECOND_SERVER` 3, `NAME_TAKEN` 4 (a tool name another
address holds), `FULL` 5, `MALFORMED` 6 (the wire or a `famvalid.c` rule). `generation` counts accepted changes.

### 3.5 `caller`

| Entry | Fixed part | Tail | Border | From | To |
|---|---|---|---|---|---|
| `caller.ask` | 16: `conn` u64, `email_bytes` u16, `name_bytes` u16, `reader` u8, reserved [3] | email (254), then the name `caller.c` computes: the email's local part, or `Invoice reader` for the reader client (64) | ext | `mcpserve.serve` | the directory system |
| `caller.known` | 16: `conn` u64 (0 when not an answer), `person` u32, `email_bytes` u16, reserved u16 | email; 254 | ext | the directory system: on every add and email change, for every person with an email after every start (N7), and as the answer to an ask (with the holder when the email was already held) | `caller.directory` folds; `mcpserve.serve` resumes |
| `caller.gone` | 8: `person` u32, reserved u32 | none | ext | the directory system, when an email is cleared or its person removed | `caller.directory` |
| `caller.refused` | 16: `conn` u64, `reason` u8 (1 bad email, 2 full, 3 not added), reserved u8, `email_bytes` u16, reserved u32 | email; 254 | ext | the directory system | `mcpserve.serve` answers every call parked on that email |

`caller.emails` holds at most 256 entries of `{person u32, email_bytes u16, email char[64]}`: the directory's
emails are `people`'s, at most 64 bytes; a longer sign-in email is never known and its ask is refused by `people`
as a bad email. A `caller.known` at the cap replaces nothing and is counted (D31).

### 3.6 `mcpserve`

```c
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
    uint16_t reserved;
    uint32_t args_bytes;
} mcpserve_pending;

typedef struct {
    uint64_t conn;
    uint32_t person;
    uint8_t outcome;
    uint8_t reserved[3];
} mcpserve_resumed;
```

| Entry | Tail | Border | From | To |
|---|---|---|---|---|
| `mcpserve.pending` (40 bytes, emitted right after the envelope it describes, so its `seq` minus 1 is the envelope's `seq`) | `id` (256), `version`, `method`, `name` (3,584), `email` (254, parked only), `args` (parked only); 65,464 | int | `mcpserve.serve` when it sends (`state` 1) or parks (`state` 2) a call | folded into `mcpserve.calls` |
| `mcpserve.resumed` (16 bytes) | none | int | `mcpserve.serve` when a parked call is sent (`outcome` 1) or answered with a refusal (2) | folded |

`mcpserve.serve` checks every tail before it emits: a call whose id, headers, email and arguments would not fit
`mcpserve.pending`, or whose arguments would not fit the envelope, gets today's internal-failure answer. This can
happen only when `json_write` writes the arguments longer than the client did inside a body of at most 61,440
bytes; no such client is known.

`due_us` is the step time plus 100 s, or 0 when the step's time is unknown; `mcpserve.reply` sets it from the
first tick with a known time (D18). A pending call leaves the table when the fold sees the `http.send` with `last`
for its `conn`, or `http.closed` for it, or `rt.started`. The fold also keeps each sent call's envelope `seq`
(runtime.md decision 9: records committed by one handler call are numbered in commit order) and marks the call
refused when Front stores an `rt.step_refused` whose `origin_seq` is that `seq` (port H14).

### 3.7 `signin`

| Entry | Fixed part | Tail | Border | From | To |
|---|---|---|---|---|---|
| `signin.keys_wanted` | 16: `starts` u64, `reason` u8 (1 start, 2 no keys, 3 kid unknown), reserved [7] | none | ext | `signin.check` | the key fetch codec (port.md, Front) |
| `signin.keys_fetched` | 24: `starts` u64, `fetched_utc` i64, `issuer_bytes` u16, reserved u16, `keys_bytes` u32 | two text parts: the issuer host (253), then the keys, a multiple of 656 bytes, each today's `keywire_key_t` layout read with `memcpy` (at most 4); 2,877 | ext | the key fetch codec | `signin.check` folds `signin.keys` |
| `signin.fetch_status` | 32: `starts` u64, `started_utc` i64, `ended_utc` i64, `outcome` u8 (the `outcall` outcome), `keys` u8, `phase` u8 (1 started, 2 ended), reserved [5] | none | ext | the key fetch codec | routed Front to Outside for `port.md`'s sync copy (port H10) |

A tail of records and a text part in one entry is not a form `runtime.md` 3.2 allows, so the keys are the second
text part; `signin.check` refuses a part that is not a multiple of 656 or holds more than 4. The fuzz target
`signin_keys_fetched_fuzz` covers the fold (m7).

### 3.8 `outcall`

```c
typedef struct {
    uint32_t call;
    uint16_t service;
    uint16_t op;
    uint32_t budget_ms;
    uint8_t attempts_max;
    uint8_t reserved[3];
    uint8_t arg[56];
} outcall_want;

typedef struct {
    uint64_t starts;
    int64_t start_by_us;
    int64_t deadline_us;
    uint32_t call;
    uint16_t service;
    uint16_t op;
    uint32_t budget_ms;
    uint8_t attempt;
    uint8_t reserved[3];
    uint8_t arg[56];
} outcall_go;

typedef struct {
    uint64_t go_seq;
    uint32_t retry_after_s;
    uint32_t commands;
    uint16_t http_status;
    uint8_t outcome;
    uint8_t exchanged;
    uint8_t reserved[4];
    uint8_t done_arg[56];
} outcall_result;

typedef struct {
    uint32_t call;
    uint16_t service;
    uint16_t op;
    uint32_t retry_after_s;
    uint32_t commands;
    uint16_t http_status;
    uint8_t outcome;
    uint8_t attempts;
    uint32_t reserved;
    uint8_t done_arg[56];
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
    uint8_t reserved[7];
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
    uint8_t reserved[7];
    uint8_t blob_hash[32];
} outcall_answered;

_Static_assert(sizeof(outcall_want) == 72, "outcall.want is 72 bytes");
_Static_assert(sizeof(outcall_go) == 96, "outcall.go is 96 bytes");
_Static_assert(sizeof(outcall_result) == 80, "outcall.result is 80 bytes");
_Static_assert(sizeof(outcall_done) == 80, "outcall.done is 80 bytes");
_Static_assert(sizeof(outcall_request) == 64, "outcall.request has a 64-byte fixed part");
_Static_assert(sizeof(outcall_answered) == 64, "outcall.answered has a 64-byte fixed part");
```

| Entry | Tail | Border | From | To |
|---|---|---|---|---|
| `outcall.want` | none | int | the service's sync module | `outcall.queue` |
| `outcall.go` | none | int | `outcall.queue` | the service's codec module |
| `outcall.request` | method, host, path, content type, authorization template, capture rules, body template; 65,440 | int | codec module | HTTPS driver (outlet) |
| `outcall.answered` | the body when inline and no capture rule; 65,440 | int | HTTPS driver (input) | codec module |
| `outcall.result` | none | int | codec module | `outcall.queue` |
| `outcall.done` | none | int | `outcall.queue` | the sync module |

Outcomes keep today's values (`club_net_outcome_t`, `kit.h`): `OK` 0, `REFUSED` 1, `UNREACHABLE` 2, `TIMEOUT` 3,
`BAD_ANSWER` 4, `TOO_LARGE` 5, `UNAUTHORIZED` 6, `LIMITED` 7, `NOT_CONFIGURED` 8, and add `UNKNOWN` 9 (in flight at
a restart, or delivered "again") and `LOST` 10 (no result by `deadline_us` plus 15 s). Both reach the sync module
like any outcome, where `port.md` 4.7's handlers apply. The driver's own outcomes map as `ANSWERED` to the codec's
reading, `UNREACHABLE` and `TLS` to `UNREACHABLE`, `TIMEOUT` to `TIMEOUT`, `TOO_LARGE` and `NO_ROOM` to
`TOO_LARGE`, `BAD_ANSWER` and a failed capture to `BAD_ANSWER`, `NO_SECRET` (missing or not bound to the host) to
`NOT_CONFIGURED`, `BUSY` to `LIMITED` (m8), `AGAIN` to `UNKNOWN`. `to_blob` asks that the body be stored as a blob
whatever its size (port H9). `exchanged` is 0 when no request byte left the host (refused before
the exchange, start-by passed, connect failed), else 1. `outcall_request.go_seq` and `outcall_result.go_seq` are the
`seq` of the `outcall.go` served, which the codec reads from `head->seq`.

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
    uint8_t reserved[7];
} drv_turn;

typedef struct {
    uint16_t system;
    bool again;
    uint8_t reserved[5];
    const ev_head *head;
    const unsigned char *payload;
} drv_delivery;

typedef struct {
    void *self;
    bool (*take)(void *self, const drv_delivery *delivery);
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

typedef enum { DRVLOOP_OK = 0, DRVLOOP_ARG, DRVLOOP_HOST, DRVLOOP_DRIVER } drvloop_rc;

typedef struct {
    evhost *host;
    ports_clock_t mono;
    ports_wall_t wall;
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
    drv_inlet tick_inlet;
    unsigned char tick_bytes[16];
    uint64_t last_seq[EV_MAX_SYSTEMS];
    uint64_t away_ms[DRVLOOP_DRIVERS];
    int64_t next_tick_ms;
    uint32_t missed[DRVLOOP_TICKS];
    evhost_rc host_rc;
    bool stopped;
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
| `drvloop_deliver` | The outlet callback of the root's `evhost_outlet`, in the form ruling M2 gives it (`evhost_delivery {system, again, head, payload}` is this file's reading; section 12, Q2). Within one run it drops a (system, `seq`) not above the last it delivered for that system; then it calls `take` of every driver bound to (system, `head->kind`), passing `again`; `rt.step_refused` is bound with kind 0. A `take` that returns false makes it return false (the host closes) |
| `drvloop_turn` | Turns every driver once in array order, the socket driver last with `wait_ms` = the least `idle_ms` of all (at most 1,000); `away_ms` is the monotonic time the driver spent outside its own turns since its last one; `accept` is false while any driver reports `busy` (J8); `starts` is `evhost_starts`. Then pushes due ticks, then calls `evhost_run` until `EVHOST_IDLE`; any other result stops the loop (`DRVLOOP_HOST`) |
| Ticks | One `clock.tick {wall_us, missed}` per second of the monotonic clock into each (system, kind) of `ticks`. A held tick is not followed by another: `missed` counts the seconds coalesced. With the wall clock unsynced the tick is still pushed; its step's `time_us` is unknown and modules ignore it (G10) |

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
| Outlets | A delivery marked `again`: dropped, whatever its kind (the connection belonged to the process that died; M2). `http.send` for a `conn` of this start: append to the slot's send buffer, send within 10 s of socket time; after `last` close. For a `conn` of this start with no slot: push `http.closed {UNKNOWN}`. For a `conn` of an earlier start: ignore (D23). `http.received` of this start: record its `head->seq` as the slot's `request_seq`. `rt.step_refused` whose head's `cause` is a slot's `request_seq`: send today's bare 500 and close (D26) |
| Close | After the last part (`SENT`), a failed send (`SEND_FAILED`), a peer reset before the answer (`PEER_GONE`), or 110 s of socket time after the push with no `last` (`TIMEOUT`, above the 100 s reply deadline); push `http.closed`. After a refused frame, drain up to 2 s before closing (as `clubd`). An end of file after a whole request is not `PEER_GONE` (half-close, m3) |
| Time | `away_ms` is subtracted from every deadline (J8); the edge gets the wall clock read once per frame attempt |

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

enum {
    HTTPS_QUEUE = 8,
    HTTPS_BUDGET_DEFAULT_MS = 10000,
    HTTPS_BUDGET_MAX_MS = 15000,
    HTTPS_BODY_MAX = 1048576,
    HTTPS_INLINE_MAX = 65440,
    HTTPS_REQUEST_MAX = 65504,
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
    unsigned char work[8192];
    unsigned char answer[HTTPS_BODY_MAX];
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
| `turn` | Retry a held input first. Then the oldest request. Wall now at or past `start_by_us`, or the wall clock unsynced: `TIMEOUT`, `exchanged` 0, no exchange (J3). Fill the authorization and body templates (`cred_fill`) with secrets bound to the request's host; a missing or unbound secret is `NO_SECRET` with no exchange (J13). One exchange with the deadline `min(deadline_us, now + budget)` mapped to the monotonic clock (budget 0 is 10,000 ms, above 15,000 is 15,000). Zero `work` (the filled request) |
| Answer | With capture rules (J2): run `cred_capture` on the body; all rules found once, each value 1 to 4,096 printable bytes: store each with `secrets_take` under the request's host, push `ANSWERED` with `captured` set and no body; any rule failed: `BAD_ANSWER`, nothing stored, no body. Without capture rules: a body up to `HTTPS_INLINE_MAX` inline; larger up to `answer_max` (at most 1 MiB), or any size when `to_blob` is set, through `blobs_put` (which pushes `io.blob_stored` first) with `in_blob`; larger is `TOO_LARGE`. Zero `answer` |
| Retry-After | Passed as received; `outcall.queue` caps it at 3,600 s |
| Transport | Production wraps `httpsx_exchange` as `clubd/src/main.c` does; it follows no redirect and returns no header but `Retry-After` |

### 4.4 `lib/drv/blobs/blobs.h` and `lib/drv/secrets/secrets.h`

```c
typedef struct {
    uint16_t system;
    uint8_t source;
    uint8_t reserved[5];
    uint64_t stream;
    const unsigned char *bytes;
    uint64_t len;
} blobs_put_request;

bool blobs_init(blobs *store, const blobs_config *config);
drv blobs_driver(blobs *store);
bool blobs_put(blobs *store, const blobs_put_request *put, unsigned char *hash);
const unsigned char *blobs_window(const blobs *store, const unsigned char *hash, uint32_t *bytes);
```

```c
typedef enum { SECRETS_OK = 0, SECRETS_E_ARG, SECRETS_E_FILE, SECRETS_E_FULL, SECRETS_E_TOO_LONG } secrets_rc;

enum { SECRETS_KEYS = 48, SECRETS_NAME_MAX = 64, SECRETS_VALUE_MAX = 4096, SECRETS_TAKEN = 8, SECRETS_HOSTS = 4 };

secrets_rc secrets_load(secrets *store, ports_kfs_t dir, core_str_t file, core_buf_t *why);
core_str_t secrets_local(const secrets *store, core_str_t name);
core_str_t secrets_for_host(const secrets *store, core_str_t name, core_str_t host);
secrets_rc secrets_take(secrets *store, core_str_t name, core_str_t host, core_str_t value);
core_str_t secrets_taken(const secrets *store, core_str_t name, core_str_t host);
void secrets_forget(secrets *store);
```

| Rule | Detail |
|---|---|
| Blob files | One file per blob in `<dir>/blobs`, named by the 64 hex digits of its hash, written with `replace` (mode 0600). Parts go to `part-<system as 4 hex>-<stream as 16 hex>` with `append_sync` (m8); `io.blob_close` hashes, replaces into the final name and removes the part file; at start every part file is removed. A blob that exists is never rewritten. `blobs_window` is what the root installs as the view's blob function once runtime.md declares the call (section 12, Q1) |
| Parts delivered `again` | Ignored (M2; their staging file was removed at start); the owner saw no `io.blob_stored` and starts its stream again |
| `secrets_load` | Today's file format, limits and refusal texts through `lib/fmt/credfile`. A line `<NAME>_HOSTS=<host>[,<host>]` (at most 4 hosts) binds `<NAME>`; it is not itself a secret |
| `secrets_local` | Values the host uses itself and never sends (`ACCESS_*`): only names without a `_HOSTS` line |
| `secrets_for_host` | The value only when `host` equals one of its bound hosts (exact, ASCII case ignored), else empty |
| Taken secrets | A second namespace (J13): `secrets_take` stores a captured value for the host that sent it; `secrets_taken` returns it only for that host; a taken name never shadows a loaded one. Values up to 4,096 bytes, 8 slots (B2). Memory only: after a restart a codec finds its session missing and logs in again |

### 4.5 `lib/edge/access/access.h`

```c
#ifndef LIB_EDGE_ACCESS_ACCESS_H
#define LIB_EDGE_ACCESS_ACCESS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/signin/catalog/signin_catalog.h"

enum { EDGE_ORIGINS = 8, EDGE_HEADERS_MAX = 3584, EDGE_BODY_MAX = 61440 };

typedef enum { EDGE_NEED_MORE = 0, EDGE_RECEIVED, EDGE_REFUSED } edge_rc;

typedef const signin_store *(*edge_keys_fn)(void *context);

typedef struct {
    edge_keys_fn keys;
    void *keys_context;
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
    uint16_t listener;
    uint32_t reserved;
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
reason 2 (503, the token is not checked); the token is checked with `edgetoken_run` against `config->keys`'
records whose issuer is `config->issuer` (J5); in enforce mode a forged token is reason 3; then origin (4), path other
than `/mcp` (5), method other than `POST` (6) by `httproute_decide`. Anything refused is written as `http.refused`
with no request byte (J9); the rest as `http.received` with the `kid`, the email or claim as D11 says, the three
MCP header values and the decoded body. Before it returns, the token bytes in `frame->bytes` are zeroed. The keys
reader returns the state `evhost_state` gives for Front's `signin.keys`; the socket driver calls the edge only in
its turn, never inside a step.

### 4.6 `lib/view/rows/rows.h`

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
    ROWS_TAG_CENTS = 6
};

typedef enum { ROWS_RENDERED = 0, ROWS_MALFORMED, ROWS_TOO_LONG } rows_render_rc;

typedef struct {
    unsigned char *bytes;
    uint32_t capacity;
    uint32_t used;
    uint16_t rows;
    bool counting;
    bool overflow;
    uint32_t reserved;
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

uint32_t rows_prepare(const rows_reply *reply, uint64_t conn, call_reply *fixed);
void rows_fill(const rows_reply *reply, unsigned char *tail, uint32_t bytes);
rows_render_rc rows_render(const unsigned char *tail, uint32_t bytes, core_buf_t *text);

#endif
```

Encoding: `ROW` then `shape` u16; `LITERAL` then `len` u16 and bytes; `TEXT` then `key` u8, `len` u16 and bytes;
`UNSIGNED`, `SIGNED`, `CENTS` then `key` u8 and 8 bytes, all little-endian and unaligned. `rows_prepare` runs `fill`
in counting mode and fills `call_reply`: `conn`, `is_error`, `rows`, `bytes`; when the count is above
`ROWS_TAIL_MAX` it sets `overflow` 1 and `bytes` 0 and returns 0 (J15). The view then calls its glue emit function
with that many tail bytes and, when not 0, `rows_fill` writes exactly those bytes. `rows_render` concatenates
every cell in order (a number in decimal, cents as `-?D+.DD`), ignoring shapes and keys; a malformed tail renders
nothing; a text above `ROWS_TEXT_MAX` (today's `APP_TEXT_CAP`) is `ROWS_TOO_LONG`. A view writes only `fill`
functions and one handler per closing event; it keeps its tool's 24,000-byte budget and "more" line as today
(consistency 28); the cap of the rows is a last resort, never the budget.

### 4.7 `lib/view/declare/declare.h`

```c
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
    const declare_tool *tools;
    const declare_family *families;
    const declare_action *actions;
    const declare_server *server;
    uint16_t tool_count;
    uint16_t family_count;
    uint16_t action_count;
    uint16_t reserved;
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
    uint32_t reserved;
} declare_view;

typedef enum {
    DECLARE_FINE = 0,
    DECLARE_E_COUNT,
    DECLARE_E_TEXT,
    DECLARE_E_WIRE,
    DECLARE_E_TWICE
} declare_problem;

declare_problem declare_table_check(const declare_table *table);
uint32_t declare_wire_bytes(const declare_table *table, declare_ref ref);
uint32_t declare_wire_write(const declare_table *table, declare_ref ref, unsigned char *wire, uint32_t capacity);
bool declare_wire_read(const unsigned char *wire, uint32_t bytes, uint8_t row_kind, declare_view *view);
void declare_wire_hash(const unsigned char *wire, uint32_t bytes, unsigned char *hash);
```

Annotations: `DECLARE_READ_ONLY` 1, `DESTRUCTIVE` 2, `IDEMPOTENT` 4 (the values of `MCP_TOOL_*`). The wire form of a
row is an 8-byte header (`u16` lengths of up to four strings, then the order or flags) followed by the strings
without terminators, in the order of the struct: a tool's name, title, description and schema are byte for byte
today's constants (K4). `declare_wire_hash` is SHA-256 (mbedTLS, as `lib/fmt/hmac` uses it). A tool's index in
`tools` is its `call_ticket.tool`; tables only grow.

### 4.8 `lib/view/caller/caller.h`

```c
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
```

`caller_admit` is `app/src/access.c` `decide` and `admit_by_class` with their texts: `checked` 0 or `mode` 0 is
`NONE` (`Refused: no signed-in caller. This server answers tool calls only for requests that pass its sign-in
proxy.`); in log mode the claim; in enforce mode `FORGED`, the refusal texts of `STALE`, `NO_EMAIL`,
`UNCHECKABLE`, another service and a reserved email, or the identity, which must be other than none for a pass
(m4). `caller_name` writes the name `caller.c` gives a new person (the local part of the email, or `Invoice
reader` when `reader`), false when it does not fit 64 bytes. `caller_email_equal` is `people_email_equal` copied (ASCII case ignored). `caller_refusal_text` gives the
three texts of `caller.c` for `caller.refused` reasons 1 to 3 and `Refused: this server has no people list.` for a
server row without a directory.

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
| `args_open` | Parses the `call.asked` tail with `json_parse` and `json_limits_default` into the ask module's scratch arena. The tail was written by `json_write` from an object `mcp_handle` accepted, so a parse failure is a defect: the ask answers the internal-failure text of its module (`the change could not be recorded` or the module's equivalent) and counts it (D31) |
| `args_known` | Today's unknown-key check: the whole object in source order before any value; the first unknown key answers `before`, then the key shown by `echo`, then `after`. `ARGS_ECHO_NONE` shows no key (people, calendar, pos: the constant text per action is `before` alone). `args_known_in` does the same inside a nested object with a prefix (books' `lines[<i>].`): the prefix and key are cut to 127 bytes, then shown cut to 64 |
| Echo rules | The six rules of `arguments.md` section 2: `NONE`; `RAW` (sync: raw bytes cut to 64 at a UTF-8 boundary); `MARK_CUT` (feedback: cut to 64, bytes below 0x20 and 0x7F as `?`, `...` when cut); `KEEP_CONTROL` (money, cash: cut to 64, control bytes kept); `QUESTION` (notifications, bank, invoices, books, monthend, labour, shifts: cut to 64, `?` for control, no `...`); `SPACE_DASH` (reservations: cut to 64 and `...`, control as a space, an empty key as `-`). `args_put_shown` is the same rule for values a text echoes |
| Fields | `missing` NULL means optional: an absent field is `ARGS_ABSENT` and the caller keeps its default; else `missing` is written and the result is `ARGS_FAILED`. `wrong` is the text for a wrong JSON type, `bad` for a value outside the format (`wrong` when NULL). `low` and `high` bound the readers that take a range |
| Order | A reader does nothing once `failed` is set and returns `ARGS_FAILED`, so an ask is a straight sequence of calls in the old order and one check of `args_failing` at the end. A reader never writes when it passes |
| Texts | Every text is a constant of the ask module or built by `args_fail_named` (`<name>` then `rest`) and `args_put_shown`; a module that ends failures with `\n` adds it in its view, as today's `*_fail` functions do |
| `today` | The day of the step's time (D32), set by the ask before a reader that needs it (rule 4). With the step's time unknown, rule 4 fails as today's tool does when its clock read fails |
| Two JSON types | A reader of a format that accepts a string or a number (rules 12, 36, 37, 51) takes both and its texts say so, as today |
| Bounds | Every reader checks lengths and counts in code; nothing trusts a schema (D31) |

Each format reader has the shape `args_rc <reader>(args_reader *reader, const args_field *field, <value> *value)`.
A reader that resolves a reference against state returns the parsed reference (`args_ref {uint64_t id; core_str_t
name; uint8_t by_name; uint8_t reserved[7];}`); the ask looks it up in its own selector, as K5 says. The plain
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
    core_buf_t *id;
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
    core_str_t id;
    uint16_t family;
    uint16_t action;
    uint8_t is_error;
    uint8_t failed;
    uint8_t reserved[2];
    core_str_t text;
} mcpwrap_reply;

void mcpwrap_bind(mcpwrap_server *server);
mcpwrap_rc mcpwrap_route(mcpwrap_server *server, const mcp_in_t *in, mcpwrap_out *out);
bool mcpwrap_answer(mcpwrap_server *server, const mcpwrap_reply *reply, mcpwrap_out *out);
bool mcpwrap_bad_id(mcpwrap_out *out);

#endif
```

| Rule | Detail |
|---|---|
| The server | `mcpserve` fills the arrays from `endpoints.rows` (one toolset per address in table order, tools by index, families and actions from Front's rows) and calls `mcpwrap_bind`, which points every tool's `call` and the `admit` hook at the wrapper's own functions with `work` as context. Strings point into the selector's state, valid for the step |
| `mcpwrap_route` | Runs `mcp_handle` with an admit hook that records toolset and tool and admits, and a tool function that `json_write`s the arguments into `out->args` and returns true. When no tool ran, the answer `mcp_handle` wrote is the answer (`MCPWRAP_ANSWERED`: every method but a resolved `tools/call`, every step 1 to 7 error, old names). When a tool ran, the body is parsed again to `json_write` its `id` into `out->id` and the family and action indices are found; `MCPWRAP_CALL`, and the body `mcp_handle` wrote is discarded. `MCPWRAP_FAILED` on an overflow of any buffer |
| `mcpwrap_answer` | Builds `{"jsonrpc":"2.0","id":<id>,"method":"tools/call","params":{"name":"<family>","arguments":{"action":"<action>"}}}` in `out->args` and runs `mcp_handle` with the stored header values, an admit hook that admits, and a tool function that writes `reply->text` and `is_error`, or returns false when `failed` (today's internal-failure answer). Every byte of the answer is `mcp_handle`'s |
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

enum { CRED_SEGMENTS = 32, CRED_DEPTH = 4, CRED_OUT_MAX = 4096, CRED_RULES = 4, CRED_RULE_NAME_MAX = 64 };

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
    CRED_PERCENT
} cred_kind;

typedef enum { CRED_OK = 0, CRED_MALFORMED, CRED_NO_SECRET, CRED_TOO_LONG, CRED_NOT_FOUND, CRED_TWICE } cred_rc;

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
    core_str_t names[CRED_RULES];
    core_str_t values[CRED_RULES];
    uint8_t count;
    uint8_t reserved[7];
} cred_captured;

typedef struct {
    core_buf_t *out;
    uint8_t depth;
    uint8_t open[CRED_DEPTH];
    uint8_t reserved[3];
} cred_writer;

cred_rc cred_check(core_str_t template_bytes);
cred_rc cred_fill(core_str_t template_bytes, const cred_source *source, core_buf_t *out);
cred_rc cred_capture(core_str_t rules, core_str_t body, cred_captured *captured);
void cred_put_literal(cred_writer *writer, core_str_t literal);
void cred_put_name(cred_writer *writer, uint8_t kind, core_str_t name);
void cred_open(cred_writer *writer, uint8_t kind, uint16_t bytes);
void cred_close(cred_writer *writer);

#endif
```

| Rule | Detail |
|---|---|
| Wire | A template is a run of segments, each a 4-byte header and its bytes. `LITERAL`, `SECRET`, `TAKEN`: `bytes` of text (a name for the last two). Every other kind applies to the `operands` segments that follow it: `GROUP` concatenates, `HMAC_SHA256` takes two (key, message), the encoders and `TRUNCATE` (to `bytes` bytes) take one. At most 32 segments, depth 4, every output at most 4,096 bytes |
| Where | The path, the authorization value and the body of `outcall.request` are templates; a template of one `LITERAL` is a plain value. Capture rules are a run of rule names |
| `cred_fill` | Runs only in the HTTPS driver, with a lookup over `secrets_for_host` and `secrets_taken` for the request's host; a missing or unbound name is `CRED_NO_SECRET` and nothing is sent. The output buffer is zeroed after the exchange |
| `cred_capture` | Each rule names one top-level JSON string field of the answer: found exactly once, unescaped, 1 to 4,096 printable bytes. Any rule not met fails the whole capture (J2) |
| Writer | Codec modules build templates with the writer into their emit tail; they never see a secret value |

Every real credential form has a test with invented values:

| Form | Template |
|---|---|
| viva Basic for the token call | `GROUP(LITERAL "Basic ", BASE64(GROUP(SECRET VIVA_CLIENT_ID, LITERAL ":", SECRET VIVA_CLIENT_SECRET)))` |
| viva OAuth token | capture rule `access_token` on the token call; then `GROUP(LITERAL "Bearer ", TAKEN access_token)` |
| icash signature | `HEX_UPPER(HMAC_SHA256(SECRET ICASH_SECRET, GROUP(LITERAL "<nonce digits>", SECRET ICASH_WAREHOUSE, SECRET ICASH_KEY)))`, equal to `icash_sign` byte for byte; the session value: capture rule `ses`, then `TAKEN ses` |
| d1 bearer | `GROUP(LITERAL "Bearer ", SECRET D1_TOKEN)` |
| d1 manage token in the body | `JSON_STRING(TRUNCATE 18(BASE64URL(HMAC_SHA256(HEX_DECODE(SECRET D1_MANAGE_KEY), LITERAL "3f2a6c1e-8d4b-4e7a-9c5d-1a2b3c4d5e6f"))))` |

The secret names are the configuration names the codec tasks find in `app/src/credentials.c` users; the table
above shows the form, and each codec task pins its own names in a test against the old builder.

### 4.12 `lib/drv/root/root.h`

```c
#ifndef LIB_DRV_ROOT_ROOT_H
#define LIB_DRV_ROOT_ROOT_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

typedef enum {
    ROOT_DRIVER_SOCKET = 1,
    ROOT_DRIVER_HTTPS,
    ROOT_DRIVER_BLOBS,
    ROOT_DRIVER_CONSOLE,
    ROOT_DRIVER_CLOCK
} root_driver;

typedef struct {
    ev_kind_ref kind;
    uint8_t driver;
    uint8_t reserved[7];
} root_binding;

typedef struct {
    const ev_application *application;
    const char *program;
    const root_binding *bindings;
    uint16_t binding_count;
    uint16_t front;
    uint32_t reserved;
    const char *keys_selector;
    const char *endpoints_selector;
    void *scratch;
    uint64_t scratch_bytes;
} root_config;

int root_main(const root_config *config, int count, char **words);

#endif
```

`root_main` is the whole binary: an application's `main` is one call. It resolves each binding's `ev_kind_ref` with
the rule of `runtime.md` decision 4 and exits 1 with `<program>: binding <entry> of system <n> does not resolve`
when one does not; the rest is section 7.2. `apps/club/clubd` calls it with the club application and `program`
`clubd` (port H12).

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

## 6. Paths

### 6.1 A tool call

1. The socket driver reads `POST /mcp`; the edge frames, checks the origin and the token, and writes
   `http.received` with `conn`, the caller check, the `kid`, the verified email, the three header values and the
   body. The driver pushes it into Front (hold on `FULL`).
2. Front's step (time T, stamped by the host): `http.route` passes (time known). `mcpserve.serve` runs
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
resumes every call parked on that email: envelope, then `mcpserve.resumed {1}`; on `caller.refused` it answers
each with `caller_refusal_text` and `mcpserve.resumed {2}`. Today's texts and order hold: admission runs before any
argument is read.

### 6.3 `tools/list` and `initialize`

Answered in Front's step by `mcpwrap_route` from `endpoints.rows`: the body (61,272 bytes for the club today) is
built in the scratch's 131,072-byte `body` and emitted as `http.send` parts of at most 65,480 bytes each, so a
larger list later still goes out. Byte equality with today is the test of section 8.

### 6.4 Refusals and timeouts

| Case | Who answers | What |
|---|---|---|
| Unframeable, too large, forged, origin, path, method | `http.route` on `http.refused` | today's bare answer |
| Wall clock unknown | `http.route` | 503 after the framing statuses (D21) |
| No reply 100 s after admission | `mcpserve.reply` on the first `clock.tick` step whose time is at or past `due_us` | tool result, `isError`, the unknown-outcome text |
| Front step refused | socket driver on `rt.step_refused` | bare 500 |
| Step of system `n` refused while handling the envelope | `mcpserve.reply` at the next tick, from the folded routed refusal | today's internal-failure answer |
| Text above 32,768 bytes or an overflowing reply | `mcpserve.reply` | today's internal-failure answer |

The due time is compared only in `clock.tick` steps of Front, whose time is the wall clock of that tick; a
`call.reply` step carries the admission time T and never decides a timeout (N1).

### 6.5 A restart

1. `evhost_open` refolds, redelivers the last step group with the "again" flag (each driver as D23), then
   `rt.started` reaches every system.
2. Front: `mcpserve.calls`, `caller.emails` and `signin.keys` are emptied; `signin.check` emits
   `signin.keys_wanted {start}`; every `declare.rows` re-sends rows not accepted; the directory system re-sends
   `caller.known` for its people (N7).
3. Every `call.unwrap_<n>` takes the new `starts`; an envelope still on a link from the old start is dropped.
4. `outcall.queue` turns every call in flight into `outcall.done {UNKNOWN}` for its sync module.
5. The socket driver listens again with a new `starts`; nothing of the old connections is used.

### 6.6 An outgoing call

1. A sync module emits `outcall.want {call, service, op, budget_ms, attempts_max, arg}` in any step.
2. `outcall.queue` queues it. In the next step started by a driver input of its own system (`clock.tick` or
   `outcall.answered`), with a known time `now`, and no call in flight for the service and no back-off running, it
   emits `outcall.go` with `start_by_us = now + 5 s` and `deadline_us = start_by_us + budget` (budget as today:
   0 is 10 s, above 15 s is 15 s), and keeps `lost_at = deadline_us + 15 s`.
3. The codec module turns `outcall.go` into `outcall.request` (templates, capture rules, `to_blob` for a paged
   read); it is an outlet.
4. The HTTPS driver, at its turn: past `start_by_us` it pushes `TIMEOUT` with `exchanged 0`; else one exchange
   ending by `deadline_us`, then `outcall.answered`.
5. The codec reads the answer (or walks the blob with its `parse_next` continuation, `port.md` 4.7) and emits
   `outcall.result`. `outcall.queue` emits `outcall.done` with the outcome; a failure with `exchanged 0` is queued
   again while attempts remain (club operations have `attempts_max` 1); `Retry-After` starts a back-off of at most
   3,600 s, counted from the first `clock.tick` step after the result.
6. In a `clock.tick` step at or past `lost_at` with no result, `outcall.done {LOST}`. A result that comes after
   `LOST` or `UNKNOWN` is folded and ignored. The sync module handles `UNKNOWN` and `LOST` with its class's handler
   (`port.md` 4.7): set `pull_before_push`, go to `CHECK`, or retry a read.

Every comparison of a due time is in a `clock.tick` step; every due time is computed in a step started by the
system's own driver input. Neither assumes that times increase: a tick whose time is below a due time does
nothing, and a due time is never moved by a later, smaller time.

## 7. Composition

### 7.1 What each system declares

| Generic module | Catalogs the subsystem lists | Instances, binds and slots |
|---|---|---|
| `http.route`, `mcpserve.serve`, `mcpserve.reply`, `caller.directory`, `endpoints.table`, Front's `declare.rows` | Front's `mcp` subsystem: `clock`, `io`, `http`, `call`, `declare`, `endpoints`, `caller`, `mcpserve` | `mcpserve.serve`'s open slots 0 to 15 bound to `call.request_1` to `call.request_16`, only for the systems that exist |
| `signin.check` | Front's `access`: `clock`, `io`, `signin`; the key fetch codec (port) lists `outcall` | none |
| `declare.rows`, `call.unwrap_<n>` | every tool subsystem: `declare`, `endpoints`, `call` | `call.unwrap_<n>` for its own system `n`; `declare.table` initial content = the subsystem's tool rows |
| `outcall.queue` | each subsystem that calls out: `clock`, `outcall`, `io` (blobs) | one instance |

| Route | From | To |
|---|---|---|
| `call.request_<n>` | Front | system `n`, one-to-one |
| `call.reply` | every system with views | Front, many-to-one |
| `declare.row` | every system with `declare.rows` | Front, many-to-one |
| `endpoints.verdict` | Front | every system with `declare.rows`, one-to-many |
| `caller.ask` | Front | the directory system (Venue for the club, `demo_tally` for the sample) |
| `caller.known`, `caller.gone`, `caller.refused` | the directory system | Front |
| `signin.fetch_status` | Front | Outside (port H10) |

| System | Inputs | Outlets |
|---|---|---|
| Front | `http.received`, `http.refused`, `http.closed`, `clock.tick`, `outcall.answered`, `io.blob_stored` | `http.send`, `http.received` (for the 500 rule), `io.line`, `outcall.request` |
| A system that calls out | `clock.tick`, `outcall.answered`, `io.blob_stored` | `outcall.request`, `io.blob_part`, `io.blob_close` |
| Every system | `clock.tick` when a module handles it; `rt.started` without listing | `rt.step_refused` without listing |

### 7.2 The root and the start

`root_main` in this order:

1. Parse the command line (`clubd_parse_args` copied, with its usage text and exit code 2), minus `import`.
2. Load the credentials through `secrets_load`; check the access configuration (`ACCESS_*`, mode, the
   `--origin` values) at once, before any file is opened or any call made (m6); exit 1 with today's texts.
3. Initialise the drivers and the loop; take the event file lock through the `ports_lock_t` adapter (`flock` on
   `<dir>/events.raw.lock`, today's "already running" text and exit code).
4. `evhost_open` with `drvloop_deliver` as the outlet, the clock and wall clock, the scratch union and a refusal
   limit of 8 (E3). The open delivers the last group "again" and then `rt.started`.
5. Run to idle, letting the HTTPS driver make at most four exchanges (the key fetch).
6. Read `endpoints.rows` through `evhost_state`; an invalid table exits 1 with `clubd: the tool table is
   invalid: <problem>` as today.
7. Listen, print the serving line, then `drvloop_turn` until a signal or a host failure; an append failure exits 3
   as today.

What each driver does with a delivery marked "again" (M2):

| Driver | Outlet kinds | On "again" |
|---|---|---|
| HTTPS | `outcall.request` | never sent; pushes `outcall.answered {AGAIN, exchanged 1}`, which the codec reports as `UNKNOWN` |
| socket | `http.send`, `http.received`, `rt.step_refused` | dropped: the connection belonged to the dead process |
| blobs | `io.blob_part`, `io.blob_close` | ignored: staging was removed at start; the owner starts its stream again after `rt.started` |
| console | `io.line` | dropped: printed or lost with the process; an operator line is never repeated |
| clock | none | nothing to do |

The exit test of section 9 uses a counting fake of every driver: across a crash after delivery no effect is seen
twice.

### 7.3 Budgets and inboxes

| System | `inbox_bytes` | `step_bytes` | Why |
|---|---|---|---|
| Front | 393,216 | 1 MiB | four requests in progress (4 × 65,544) plus ticks and answers; a step writes at most two `http.send` parts, an envelope and a pending entry, each at most 65,536 |
| Outside (club) | 655,360 | 1 MiB | eight answers of at most 65,544 plus blob notices and ticks |
| Venue, Money (club) | 65,536 | 512 KiB | ticks only; envelopes come by link |
| `demo_tally` | 65,536 | 256 KiB | ticks |

### 7.4 Where `app_t` goes (consistency 14, m8)

| Field group of `systems/club/root/app/app.h` | New home |
|---|---|
| hub, log, replay | `lib/rt` (`evhost`) |
| HTTP buffers, connection state | `lib/drv/socket` |
| MCP server, registry, families | `endpoints.table`, Front's table, `mcpserve` scratch |
| access check, key store, access log limiter | `lib/edge/access`, `signin.check` |
| credentials | `lib/drv/secrets` |
| outside-call queue, budgets | `outcall.queue` |
| adapter sessions | captured secrets in `lib/drv/secrets` |
| text scratch (`APP_TEXT_CAP`) | `mcpserve` scratch, `rows_render` |
| slices of every tool group | the subsystems' states (`port.md`) |

## 8. Tests and simulation

| Area | Tests |
|---|---|
| Edge | every framing status and its order; origin, path and method; a forged token in both modes; the token never in any pushed payload; the work memory zero after each request; fuzz `edge_access_frame` |
| Socket | read and send deadlines minus away time; four slots; a held push stops accepting; buffers zero on every close; "again" dropped; 500 on a refused Front step |
| HTTPS | start-by passed gives `TIMEOUT` with no exchange; host-bound secrets; capture: too long, twice, escaped, error body, each fails closed; "again" never sent; exchanges per logical request counted by the scripted transport |
| Secrets | a scan of every pushed payload and every blob file for the invented secret values (J2) |
| `lib/fmt/cred` | every form of section 4.11 against the old builders; fuzz `cred_fill` and `cred_capture` |
| `lib/fmt/mcpwrap` | the byte comparison of section 4.10; fuzz route |
| `lib/view/args*` | every argument case of `arguments.md` per reader; fuzz each reader |
| `lib/view/rows` | measure equals fill; render of every cell; fuzz `rows_render` |
| Generic modules | `evtest` benches (`evtest_deliver`, not a recording `ev_out`; consistency 11); out-of-range fixed parts into every fold and handler (M3); `signin_keys_fetched_fuzz` |
| Two systems, one slot | the J1 test in `lib/sim/hostsim/tests`: two systems both with a tool subsystem in slot 1; each call reaches only its own |
| Directory | parallel first calls of a new email; an existing person after a restart (N7); case-different emails |
| Time | a routed step with an old time never fires a timeout; a tick with a smaller time than the last does nothing |
| Full inbox | every driver holds and repeats; no input lost |

`lib/sim/hostsim` gives port H11: a simulated clock, scripted MCP clients on an in-memory socket, scripted HTTPS
answers by service and operation, a crash at every write point and a restart, `hostsim_quiesce` (run every
system and driver until nothing moves), and a count of exchanges per logical request.

## 9. Exit check of phase 2 (`apps/demo/root/tests`)

1. The sample binary serves `tools/list`, `initialize` and a `counter` call through real drivers and a real
   socket; the answers equal fixtures written by hand from today's `mcp_handle` output.
2. A new caller's first two parallel calls are both served; the directory system holds one member.
3. Crash at every write point of a call and restart: every call gets exactly one answer or none, the client sees
   no answer twice, no effect is seen twice by the counting fakes (M2), and the file replays `SAME`.
4. An idle server appends nothing but `clock.tick` records.
5. The sample has no tool code in Front: `systems/demo_front` holds only declarations.
6. The phase's stored bytes per kind of request are measured and recorded (J9).

## 10. Tasks

One task, one module; a task may also hold the one catalog directory it needs (H4, L). Lettered tasks share a
number (N2); each is one module, one worktree, one branch. "Opus" for a parser, an access decision or a file format
(H5); `lib/mod/http` is Opus as asked.

| Task | Path | Model | After |
|---|---|---|---|
| T530a | `lib/mod/clock/catalog` | Sonnet | runtime T510s |
| T530b | `lib/mod/io/catalog` | Sonnet | runtime |
| T531 | `lib/mod/http/catalog` | Sonnet | runtime |
| T532 | `lib/mod/call/catalog` | Sonnet | runtime |
| T533a | `lib/mod/declare/catalog` | Sonnet | runtime |
| T533b | `lib/mod/endpoints/catalog` | Sonnet | T533a |
| T534a | `lib/mod/caller/catalog` | Sonnet | runtime |
| T534b | `lib/mod/mcpserve/catalog` | Sonnet | runtime |
| T534c | `lib/mod/signin/catalog` | Sonnet | runtime |
| T534d | `lib/mod/outcall/catalog` | Sonnet | runtime |
| T535 | `lib/fmt/httproute` | Opus | |
| T536 | `lib/fmt/credfile` | Opus | |
| T537 | `lib/fmt/keyset` | Opus | |
| T538 | `lib/fmt/cred` | Opus | |
| T539 | `lib/fmt/mcpwrap` | Opus | |
| T540a | `lib/view/args` | Opus | |
| T540b | `lib/view/argday` | Opus | T540a |
| T540c | `lib/view/argnum` | Opus | T540a |
| T540d | `lib/view/argtext` | Opus | T540a |
| T540e | `lib/view/argcode` | Opus | T540a |
| T540f | `lib/view/argpick` | Opus | T540a |
| T541 | `lib/view/rows` | Opus | T532 |
| T542 | `lib/view/declare` | Opus | |
| T543 | `lib/view/caller` | Opus | T531 |
| T544 | `lib/edge/tokencheck` | Opus | T534c, T537 |
| T545 | `lib/edge/access` | Opus | T531, T535, T543, T544 |
| T546 | `lib/drv/loop` | Sonnet | T530a |
| T547 | `lib/drv/secrets` | Opus | T536 |
| T548 | `lib/drv/blobs` | Opus | T546 |
| T549 | `lib/drv/socket` | Opus | T545, T546 |
| T550 | `lib/drv/https` | Opus | T538, T547, T548, T534d |
| T551 | `lib/drv/root` | Opus | T549, T550 |
| T552 | `lib/mod/http` | Opus | T531, T535 |
| T553 | `lib/mod/mcpserve` | Opus | T534b, T539, T543, T533b |
| T554 | `lib/mod/mcpreply` | Sonnet | T553, T541 |
| T555 | `lib/mod/caller` | Sonnet | T534a |
| T556 | `lib/mod/endpoints` | Opus | T533b, T542 |
| T557 | `lib/mod/declare` | Sonnet | T533a, T542 |
| T558 | `lib/mod/call` | Sonnet | T532 |
| T559 | `lib/mod/signin` | Opus | T534c |
| T560 | `lib/mod/outcall` | Opus | T534d |
| T561 | `lib/sim/hostsim` | Sonnet | T551 |
| T562a | `systems/demo_front/mcp/catalog` | Sonnet | T530 to T534 |
| T562b | `systems/demo_front/system` | Sonnet | T562a, T552 to T559 |
| T563a | `systems/demo_tally/counts/ask` (and the `counts` catalog) | Sonnet | T540a, T558 |
| T563b | `systems/demo_tally/counts/view` | Sonnet | T563a, T541 |
| T563c | `systems/demo_tally/counts/members` | Sonnet | T534a |
| T563d | `systems/demo_tally/system` | Sonnet | T563a to T563c |
| T564 | `apps/demo/app` | Sonnet | T562b, T563d |
| T565 | `apps/demo/root` (binary and exit tests) | Opus | T551, T561, T564 |

T566 to T569 are free. `tools/evscopes.toml` lines for these paths are edited by T562b and T563d only, never by two
tasks at once.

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
`rows_cents`, `rows_prepare`, `rows_fill`. Text cap 32,768; the view keeps its budget and "more" line.

### 11.5 Declarations

`lib/view/declare` as section 4.7: `declare_tool {name, title, description, schema, annotations}` rows and a
`declare_table`, given as the `initial` content of the subsystem's `declare.rows` instance (constant selector
`declare.table`). Families, actions, old names and the server row are only in the application's Front table. The
endpoint path is the constant `/mcp`; there are no endpoint rows.

### 11.6 The caller conversation

`caller.ask {conn, email_bytes, name_bytes, reader}` + email + name; `caller.known {conn, person, email_bytes}` +
email (conn 0 when not an answer); `caller.gone {person}`; `caller.refused {conn, reason 1 bad email, 2 full, 3 not
added, email_bytes}` + email. The directory system re-sends `caller.known` for every person with an email after
every start, in steps of at most 64 (N7). Front's directory holds 256 entries.

### 11.7 Clock and deadlines

`clock.tick {int64_t wall_us; uint32_t missed; uint32_t reserved;}` once a second into each system that declares
it. No timer module: a due time is computed in a step started by a driver input of the system and compared in
`clock.tick` steps (D18). No extra tick after a writing request (N5).

### 11.8 Outgoing calls

`outcall.want`, `outcall.go`, `outcall.result`, `outcall.done`, `outcall.request`, `outcall.answered` as section
3.8: 56 argument bytes, outcomes 0 to 8 plus `UNKNOWN` 9 and `LOST` 10, one call in flight per service,
`attempts_max` per want (1 for every club operation), `Retry-After` capped at 3,600 s. The request's path,
authorization and body are `lib/fmt/cred` templates; capture rules name JSON fields; `to_blob` stores the body as a
blob.

### 11.9 Blobs

`outcall.answered {in_blob 1, blob_hash}` names the blob, after `io.blob_stored` for it; a module that handles
that event reads it with `ev_view_blob(view, hash, &bytes)` once `runtime.md` declares the install call (section
12, Q1). Modules write blobs with `io.blob_part` and `io.blob_close` runs and learn the hash from
`io.blob_stored`.

### 11.10 Port Appendix A.2, one by one

| # | Provided | Where |
|---|---|---|
| H1 | Yes, except the admission time, which is the head's `time_us` (ruling N1 overrides the payload field) | 3.3, D32 |
| H2 | Yes: `call.asked` with the envelope's fixed part and tail; one per subsystem (N6) | 3.3, 11.1 |
| H3 | Yes for families, actions, old names, server rows and byte-identical `tools/list` and `initialize`. No endpoint rows: the path is the constant `/mcp` as today (section 12, Q6) | D7, 6.3, 11.5 |
| H4 | Yes, named `call.reply`; the view keeps its budget and an overflow is today's internal-failure answer | 3.3, 4.6, D26 |
| H5 | Yes | D12, 3.5, 11.6 |
| H6 | Yes, `clock.tick` | D18, 11.7 |
| H7 | Yes | D14, 3.8, 6.6 |
| H8 | Yes | 4.11 |
| H9 | Yes, with `to_blob`; `ev_view_blob` needs the install call | 3.8, 11.9, Q1 |
| H10 | Yes: `signin.fetch_status` (phase started, ended with outcome and time) routed Front to Outside; `signin.keys_wanted`, `signin.keys_fetched`; `lib/fmt/keyset` (a copy of `keywire`) for `keyfetch` | 3.7, 2.3 |
| H11 | Yes, `lib/sim/hostsim` | 8 |
| H12 | Yes, `root_main` | 4.12, 7.2 |
| H13 | Yes | 4.9 |
| H14 | Yes | D26, 3.6, 6.4 |

## 12. Open questions for the lead

Missing from `runtime.md`, with the exact declarations this file assumes:

| # | Needed | Declaration |
|---|---|---|
| Q1 | The blob install call (decision 16 promises "one new `evhost` call") | `typedef const unsigned char *(*evhost_blob_fn)(void *context, const unsigned char *hash, uint32_t *bytes);` and `void evhost_set_blobs(evhost *host, evhost_blob_fn window, void *context);`, called before `evhost_open`; `ev_view_blob` returns NULL for a hash not named in the handled event |
| Q2 | The "again" flag of ruling M2 | `typedef struct { uint16_t system; bool again; uint8_t reserved[5]; const ev_head *head; const unsigned char *payload; } evhost_delivery;` and `typedef bool (*evhost_deliver_fn)(void *context, const evhost_delivery *delivery);` (review-runtime-2 finding 2's first form) |
| Q2b | What drivers, edges and views may include | `lib/drv/**`: `lib/rt/evhost`, `lib/rt/evcontract`, `lib/mod/*/catalog`, `lib/edge/**`, `lib/fmt/**`, `lib/io/**`, `lib/base/**`. `lib/edge/**`: `lib/fmt/**`, `lib/io/rs256`, `lib/view/caller`, `lib/mod/*/catalog`, `lib/base/**`. `lib/view/**`: `lib/fmt/**`, `lib/base/**`, `lib/mod/*/catalog`, `lib/rt/evcontract` |

Conflicts and choices to confirm, each with a recommendation:

| # | Question | Recommendation |
|---|---|---|
| Q3 | A named slot needs a fixed entry, so the receiver of `call.request_<n>` is one of 16 descriptors `call.unwrap_1..16` over shared thunks. Alternative: open handler slots in `runtime.md` | Keep the 16 descriptors; no runtime change |
| Q4 | Front's `http` and `mcp` subsystems of the frame are merged into one `mcp` subsystem so that a body is stored once (J9) | Accept |
| Q5 | No `timer` module and no wakes (ruling J1 names "clock wakes" in addresses; `port.md` A.1 lists `timer`) | Accept: `port.md` already uses `clock.tick` for every watch |
| Q6 | No endpoint rows (port H3): the path stays the constant `/mcp` of today's `route` | Accept; rows can be added when a second path exists |
| Q7 | The envelope holds no admission time (port H1) because N1 puts it in the head | `port.md` drops the field |
| Q8 | `<NAME>_HOSTS` lines in the credentials file, an operator change | Owner accepts; listed in 1.2 |
| Q9 | The edge exception to "drivers parse nothing" (D30) | Record it in `decisions.md` |
| Q10 | Client differences 1 to 5 of section 1.1 | Owner accepts |
| Q11 | The library `clock` holds only `clock.tick` so that the entry has ruling G10's name | Accept |
| Q12 | `signin.keys_fetched` carries `keywire_key_t` records (656 bytes) by `memcpy`; their layout becomes a stored format | Accept; `lib/fmt/keyset` pins it with a static assertion and a lock test |

## 13. Changes in this revision

| Finding or ruling | Handled in |
|---|---|
| A1 strict C, fixed part ≤256, memcpy | 3 (every struct), 5.1 |
| A2, A3 typed state, handle structs | 4.1 (`drvloop`, `sock`, `https` as real structs) |
| A4 8-aligned buffers | 2.7 (`_Alignas(16)` arenas) |
| A5, L typed scratch | D15, 2.7 |
| A6 blob window | 3.8, 4.4, 11.9, Q1 |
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
| G10 clock binding | D18, 3.2, Q11 |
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
| M2 "again" flag | D23, 4.1 (`drv_delivery`), 4.2, 4.3, 4.4, 7.2, Q2 |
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
| Consistency 9 drivers parse | D30, Q9 |
| Consistency 11 module tests | 8 (`evtest_deliver`) |
| Consistency 12 payloads as entries | 3 |
| Consistency 13 border paths | 0.2, Q2b |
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
