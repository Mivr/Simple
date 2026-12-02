# Wave 5, phase 2: the host, the drivers and the HTTP and MCP framework

*2026-12-02 · status: design for review · covers phase 2 of [plan/wave5.md](../wave5.md) · bound by its sections 2,
3 and 4*

This file designs the drivers, the generic pure modules (HTTP, MCP, access, outgoing calls, declarations, timers),
the endpoint table, views and the renderer, and the composition root that replaces `systems/club/root/app` and
`systems/club/root/clubd`. The core (sequencer, raw event file, selector state, replay) and the module contract
header are `plan/wave5/runtime.md`'s; this file uses them and lists, in section 0.2, exactly what it needs from them.

Every fact about today's code is quoted with its path. Every example value (names, emails, hosts, keys) is invented.

## 0. Starting point

### 0.1 What today's code does, and what follows from it

| Fact | Where | Consequence for this design |
|---|---|---|
| One struct holds everything: the hub, the log, the HTTP buffers, the MCP server, the access check, the credentials, the queue of outside calls and the adapter sessions; 37.6 MB, about 90 fields | `systems/club/root/app/app.h`, `app/README.md` "Memory" | Section 7 maps every field group to its new home; nothing of `app_t` is left |
| One connection at a time: `clubd` reads until `app_serve` has a reply, sends it, drains, closes. Request read 10 s, send 10 s, drain 2 s; every reply says `Connection: close` | `systems/club/root/clubd/src/conn.c`, `clubd/README.md` | One request per connection stays; a connection now lives across several host steps, so it needs an identity in events (D2) |
| A tool is `mcp_tool_t.call(ctx, args, text, is_error)`: it parses its JSON arguments by hand, submits commands through `club_submit`, reads the facts back and writes text | `lib/fmt/mcp/mcp.h`, `systems/club/people/peopletool/src/*.c`, `systems/club/base/kit/kit.h` | Replaced by a declaration row, a field table and a view (sections 1, 5) |
| `admit` resolves the caller before any tool runs and adds an unknown sign-in email to `people` | `systems/club/root/app/src/caller.c` | Front keeps a caller directory folded from `people`'s events and parks a call while an unknown caller is added (D12) |
| The access check runs per request before routing; nothing of the token is kept; `tokencheck` is pure except that `rs256_verify` installs mbedTLS's process-global allocator hook, so it must never run between a TLS connect and its close | `app/src/access.c`, `systems/club/access/tokencheck/README.md`, `lib/io/rs256/README.md` | The check runs at the edge, before anything is stored, on the one host thread, never during an HTTPS exchange (D1, D13) |
| Clients see 15 families over 99 inner tools; `tools/list` is 61,272 bytes; the family layer is in `lib/fmt/mcp` (`famlist.c`, `famcall.c`, `famschema.c`) | `app/README.md` "Registry", `app/src/registry.c` | The same `lib/fmt/mcp` code renders the list from the endpoint table, so names, descriptions and schemas stay byte for byte |
| A tool's text is at most `APP_TEXT_CAP` = 32,768 bytes; a request body at most `APP_REQUEST_BODY_MAX` = 65,536; a head at most `HTTPSRV_MAX_HEAD` = 8,192 | `app/app.h`, `lib/fmt/httpsrv/httpsrv.h` | Every reply's rows fit one event; a request needs a slightly lower body limit to fit one event (D10) |
| The executor makes at most one exchange per loop turn; budget 0 means 10 s, above 15 s is 15 s; one queued or in-flight call per adapter, a second is answered `LIMITED` | `app/src/netturn.c`, `app/src/netqueue.c` | Kept as the defaults of the generic outgoing-calls module (D14) |
| An adapter session holds a secret received from outside: the POS session value `ses` arrives in a login answer and is sent with every later call | `systems/club/icash/icashwire/README.md` "Secrets" | A secret can arrive in an answer, not only leave in a request; the edge must capture it before the answer is stored (D7) |
| `httpsrv_parse` decodes a chunked body in place, so after `DONE` the buffer differs from what was received | `lib/fmt/httpsrv/README.md` | The edge stores a canonical form of the request, not the raw bytes (D8) |

### 0.2 What this file assumes from runtime.md

These are needs, not decisions of this file. Section 11 asks the lead to confirm the ones runtime.md may not cover.

| # | Assumption | Used by |
|---|---|---|
| A1 | The contract header (path written here as `lib/rt/contract/contract.h`) declares `ev_head`, `ev_view`, `ev_out`, `ev_reserve`, `ev_commit` and the entry point exactly as design section 4.1 sketches them | every module and view |
| A2 | A handler can get zeroed scratch memory for the duration of one call (written here as `void *ev_scratch(ev_out *out, uint32_t *bytes)`), sized by the module's declared budget, never stored, zeroed after the call | HTTP, MCP and argument parsing (Q1) |
| A3 | The core takes driver input through `drv_inlet_t.push` (section 4.1) and returns the sequence number the input will carry | connection identity (D2), outgoing call ids |
| A4 | After a step is synced, the core calls an outlet for each event of that step; the driver loop binds kinds to drivers | every driver |
| A5 | At every start the core emits one `host.started` event into each system, after replay and before any driver input | declarations, timers, outgoing calls |
| A6 | An input taken while the wall clock is unsynced carries `time_us` 0 | HTTP answers 503 (D21) |
| A7 | Entries defined once in a library header (driver events, `call.request`, `reply.rows`, declarations, timer and outgoing-call events) may be listed in the catalog of every subsystem that uses them; their identity is their layout hash | Q2 |
| A8 | A selector may be constant: registered with initial content and no fold | declaration tables (Q4) |
| A9 | During a handler, the view can give a read-only window on a blob the module was told is ready | blob reads (Q6) |

## 1. Decisions

| # | Open point | Choice | Reason |
|---|---|---|---|
| D1 | Where the caller's credential is checked and dropped (design open question 20) | At the edge: a pure library function (`lib/edge/access`) that the socket driver calls on every framed request, before the core stores anything. It checks the token, removes it and every other non-allowlisted header, and writes a caller block that is stored inside `sock.received` | The check stays pure, tested and fuzzed code; the token never reaches an event; replay uses the stored block and never checks again |
| D2 | How a connection is identified in events | `conn` is the sequence number of the connection's `sock.received` event in Front's stream (u64). The socket driver learns it from `drv_inlet_t.push` and keeps a map from slot to `conn` | Unique for the life of the raw event file, identical on replay, no counter that restarts |
| D3 | How the MCP module matches a reply to its request | A connection carries exactly one request, so `conn` is also the call's ticket. `call.request` carries the ticket in its `call_prefix_t`; every answer event and `reply.rows` carries it back. `cause` links the events inside one system; it cannot cross systems, because each system has its own sequence numbers | `cause` is the chain inside a stream; the ticket is the explicit key across streams |
| D4 | A reply above the event cap | A view's rows are one `reply.rows` event (tail up to 65,488 bytes), always: today every tool text fits `APP_TEXT_CAP` = 32,768 and rows cost about 3 bytes per cell on top of the text. A view that could exceed it must page, as tools already do with `offset`. The rendered answer (JSON, HTTP) may be larger: `mcp.answer` and `sock.send` are sent as a run of parts with `offset` and `total`. Only an HTTPS answer above the cap becomes a blob | A fixed upper bound per reply keeps the view testable to capacity; outgoing bytes need no blob because they are sent once and the parts are stored |
| D5 | How the endpoint table avoids growing the event file on every start | Each subsystem's declaration rows are a constant selector. On `host.started` the generic `declare` module hashes each row (SHA-256 of its wire form) and compares it with the subsystem's own declared-state selector; it emits `declare.row` only for a new or changed row and `declare.withdrawn` for a row that disappeared. Front's endpoint table is a selector over the declarations it received | An unchanged start writes no declaration; Front's table is rebuilt by replay like any state |
| D6 | How JSON arguments become a request event before the generator exists | A hand-written field table per tool in a fixed shape (`declare_field_t`, section 4.9): name, type, check, flags, offset, size, length offset, range and the four error texts, with `offsetof` and `sizeof` from the request struct. `lib/fmt/argtab` applies it generically. G4 later generates the same rows; the wire form does not change | The compiler computes offsets, so a table cannot drift from its struct; a per-table test checks the rest |
| D7 | How sessions of outside services are held as state, not in a driver | A session is split. Its non-secret part (logged in or not, expiry, nonce, the name under which the secret is held) is ordinary state folded from the codec's events. Its secret part (a session token, an OAuth access token) is held by the secrets driver under a name: the HTTPS driver's ingress captures it from the answer by a capture rule named in the request, masks it in the body before the answer is stored, and its egress fills it into later requests by name | No secret in an event, and still no decision in the driver: what to capture and where to fill are data in the request event; finding and replacing is the pure `lib/fmt/cred` |
| D8 | Secrets other than the access token | The edge keeps only allowlisted headers (`Host`, `Origin`, `Content-Type`, `Accept`, `User-Agent`, `MCP-Protocol-Version`, `Mcp-Method`, `Mcp-Name`) and writes a canonical request: the request line, those header lines as received, `Content-Length` of the decoded body, the decoded body | `Cookie`, `Authorization` and `Cf-Access-Client-Secret` can carry credentials too; an allowlist is safe by default. Re-parsing the canonical form gives the same values |
| D9 | Connections | One request per connection, `Connection: close`, as today. Up to `SOCK_CONNECTIONS` = 4 connections are open at once (the slots `lib/io/posix_listen` already has) because a reply now takes several steps | Same transport for clients; no request waits for another one's whole call |
| D10 | Request size | A decoded body above 61,440 bytes is 413; a canonical head above 3,584 bytes is 431. The raw head limit (8,192, 431) is unchanged | The canonical request plus the caller block must fit one `sock.received` event (section 3.1) |
| D11 | How the generic MCP module emits a subsystem's request kind | It emits one generic envelope, `call.request`, addressed to the declaring scope. A generic `unwrap` module in each subsystem checks it against the subsystem's own declaration table and re-emits it as the subsystem's typed request event | Front cannot emit another system's kinds; the envelope keeps G4's "only declared emits" true |
| D12 | The caller | Front's `mcpcall` folds a caller directory from `caller.known` and `caller.gone`, which the directory subsystem (`people`) emits whenever an email-to-person link changes. A known email gets its person at once. An unknown one parks the call (`mcp.parked`) and sends `caller.ask`; the answer `caller.known` or `caller.refused` resumes it | Same order and texts as `admit` today; Front never reads Venue's state |
| D13 | Threads | One host thread. The HTTPS driver makes at most one blocking exchange per loop turn, between socket turns, as `clubd` does today | The edge's RSA check and a TLS connection never overlap (the mbedTLS hook rule), and the loop stays the one `clubd` has |
| D14 | Outgoing calls | `lib/mod/outcall`, one instance per subsystem that calls out, holds the queue (one call in flight per service, as today), the budget (0 is 10 s, at most 15 s), a deadline (budget plus 5 s), and retries for operations declared idempotent. A call in flight at a crash is reported `UNKNOWN` after restart and never re-sent unless declared idempotent. Club operations keep `attempts_max` 1, so they behave as today | The request event is stored before the driver acts and the driver never runs on replay, so each request is sent at most once by construction; the simulation proves it (section 8.4) |
| D15 | Scratch memory of a pure module | Requested from runtime.md (A2, Q1). HTTP, MCP and argument parsing reuse `jdom`, `jsonrpc` and `lib/fmt/mcp`, which need an arena; a module has no writable memory and a 512-byte frame | The alternative (pull parsing into fixed spans) is about 800 more lines and new parser code where the design says parsers are not rewritten |
| D16 | Access settings and other configuration | `ACCESS_ISSUER`, `ACCESS_AUDIENCE`, `ACCESS_READER_CLIENT_ID` and `ACCESS_MODE` stay in the credentials file and are read only by the edge, through the secrets driver; the edge writes the mode it used into the caller block. Settings a pure module needs (the `--origin` values today; the POS register lists later) enter as one `setting.values` event per start, pushed by the composition root | Today none of the access values is ever logged; a few hundred bytes per start record what was in effect |
| D17 | Operator lines | A sixth driver, `console`, writes `console.line` events to standard output or standard error. The access log lines and their limiter move into the pure access module | The lines `clubd` prints today stay; printing is I/O, so it is a driver |
| D18 | Timers | A generic `timer` module per subsystem keeps its wakes as state and arms only its earliest one with the clock driver; `host.started` re-arms it | The clock driver then holds at most one wake per subsystem and needs no durable state |
| D19 | Who declares what | Tools are declared by the subsystem that answers them. Families, actions, the server identity (name, version, instructions, service caller) and the `/mcp` endpoint are declared by the application's Front table, as `registry.c` declares families today | Presentation decisions stay in one place; tools stay with their subsystem |
| D20 | Paths and kinds | Drivers under `lib/drv/`, edge libraries (called only by drivers, may use `lib/io`) under `lib/edge/`, libraries a view author uses under `lib/view/`, generic pure modules under `lib/mod/` | One path prefix per kind lets G1's scope file and G2's rules apply by pattern |
| D21 | Unsynced wall clock | The HTTP module answers 503 to a request whose `time_us` is 0 (A6), before any other rule; the access module writes no line for it | Same as `app_serve` today, and the decision is in pure code |
| D22 | JSON rendering of rows | Deferred until a JSON endpoint exists. The rows format already carries a shape per row and a key per cell, so adding it changes no stored event | No tool needs it in this wave |

### 1.1 Differences MCP clients can see

| # | Difference | Why |
|---|---|---|
| 1 | A request whose decoded body exceeds 61,440 bytes is 413 (today 65,536); a request whose allowlisted headers exceed 3,584 bytes is 431 | The canonical request must fit one event (D10). The largest tool arguments today are a few kilobytes |
| 2 | A `tools/call` with a string `id` longer than 256 bytes is answered 400, `-32600`, `id` null | The pending call keeps the id as state with a fixed bound. Other methods answer in the same step and keep any id |
| 3 | A call whose reply does not arrive within 10 s is answered 500, `-32603` | Today a tool answers synchronously; now a lost or missing reply needs a defined answer (design section 4.4) |
| 4 | Up to four requests are in progress at once | Only timing changes; answers do not |

Not visible to clients: `CLUB_CALLED` is no longer written (the stored `call.request` records caller and tool); the
access log limiter counts its 60 s window on event time instead of the monotonic clock.

## 2. Module list

Lines are code lines, tests not counted. Every module stays under 2,000; every file under 500.

### 2.1 Drivers (`lib/drv/`; may do I/O and hold state)

| Path | What it does | Lines | Depends on | Reuses |
|---|---|---|---|---|
| `lib/drv/loop` | The driver port types (`drv_t`, `drv_inlet_t`) and the loop: binds event kinds to drivers, hands each synced event to its driver, waits for the shortest idle time and turns each driver | 250 | contract header | none |
| `lib/drv/socket` | Accepts connections on 127.0.0.1, reads, hands the bytes to the edge until it frames a request, pushes `sock.received`. Sends `sock.send` parts, closes after the last, pushes `sock.closed` | 450 | loop, `lib/io/posix_listen` | `clubd/src/conn.c` (read, send, drain rules) |
| `lib/drv/https` | Takes `https.request`, fills its templates from the secrets driver, makes one exchange per turn, captures and masks named secrets in the answer, pushes `https.answered` with the body inline or as a blob | 500 | loop, `lib/fmt/cred`, secrets, blobs, `lib/io/httpsx` (production transport) | `clubd/src/main.c` HTTPS shim and outcome mapping |
| `lib/drv/clock` | Takes `clock.wake`, pushes `clock.woke` when the wall clock reaches the due time | 200 | loop, `lib/io/posix_clock` | none |
| `lib/drv/blobs` | Stores blobs from drivers and from part events under their SHA-256, answers `blob.want`, gives the core a read window | 450 | loop, `lib/base/ports` kfs | `lib/io/posix_fs` |
| `lib/drv/secrets` | Loads the credentials file, answers lookups by name, holds secrets captured at run time in memory only. Has no events | 250 | `lib/fmt/credfile` | `app/src/credentials.c` (moved to `lib/fmt/credfile`) |
| `lib/drv/console` | Writes `console.line` to standard output or error | 100 | loop | `clubd/src/main.c` `say_line` |

### 2.2 Edge library (`lib/edge/`; pure functions called only by drivers)

| Path | What it does | Lines | Depends on | Reuses |
|---|---|---|---|---|
| `lib/edge/access` | Frames an HTTP request, checks the access token against the key state, drops it and every non-allowlisted header, writes the canonical request and the caller block | 550 | `lib/fmt/httpsrv`, `lib/edge/tokencheck`, `lib/view/caller`, secrets | `app/src/access.c` (identity rules) |
| `lib/edge/tokencheck` | Today's `tokencheck`, moved unchanged | (moved) | `lib/fmt/claims`, `lib/io/rs256`, `lib/fmt/keywire`, `lib/fmt/tokenverdict` | `systems/club/access/tokencheck` |

### 2.3 Libraries (`lib/view/`, `lib/fmt/`; stateless, no I/O)

| Path | What it does | Lines | Depends on | Reuses |
|---|---|---|---|---|
| `lib/view/declare` | The row types a subsystem author writes (tools, fields, families, actions, server, endpoints), `call_prefix_t`, the serializer to wire form and the row hash | 450 | `lib/fmt/argtab` (wire structs), `lib/fmt/hmac` (SHA-256) | `lib/fmt/mcp` family and tool shapes |
| `lib/view/rows` | The row builder a view writes with, and `reply_emit`, which counts, reserves and fills one `reply.rows` | 300 | contract header, `lib/view/declare` | none |
| `lib/view/render` | Checks a rows tail and renders it as text: length, then bytes | 250 | `lib/base/core` | none |
| `lib/view/caller` | The caller block stored in `sock.received`, the `caller.*` directory entries and `caller_admit`, which turns a block into "no caller", "forged", a refusal text or an identity | 300 | `lib/fmt/tokenverdict` | `app/src/access.c`, `app/src/caller.c` texts |
| `lib/fmt/argtab` | Wire form of field tables; turns a JSON argument object into request bytes or the first error text, in today's check order | 700 | `lib/fmt/jdom` | `peopletool_args.c` rules |
| `lib/fmt/mcp` | Gains `mcp_route` (everything `mcp_handle` does except run a tool) and `mcp_answer_text` (the `tools/call` result for given id, era, text and error flag) | +300 | unchanged | itself |
| `lib/fmt/cred` | Request templates (literal and secret segments, HMAC) and capture rules: the writer modules use, the filler and the capturer the HTTPS driver uses | 600 | `lib/fmt/hmac`, `lib/fmt/pct`, `lib/fmt/jpull` | `icashwire` signing, percent-encoding |
| `lib/fmt/credfile` | The credentials file parser with today's texts | 250 | `lib/base/core` | `app/src/credentials.c` |
| `lib/fmt/tokenverdict` | The verdict enum, classes and words of `tokencheck`, split out so modules can read a stored verdict without linking RSA | 80 | none | `tokencheck` |
| `lib/fmt/keywire` | Today's `keywire`, moved unchanged | (moved) | as today | `systems/club/access/keywire` |

### 2.4 Generic pure modules (`lib/mod/`; one entry point, no state, no I/O)

| Path | What it does | Lines | Subscribes | Reuses |
|---|---|---|---|---|
| `lib/mod/declare` | On `host.started`, compares the subsystem's constant declaration table with its declared-state selector and emits only new, changed and withdrawn rows. Holds that selector | 350 | `host.started` | none |
| `lib/mod/unwrap` | Turns a `call.request` addressed to its subsystem into the subsystem's typed request event, after checking kind and length against the declaration table | 150 | `call.request` | none |
| `lib/mod/timer` | Keeps the subsystem's wakes as state, arms the earliest with the clock driver, emits `timer.fired`, re-arms on start | 300 | `timer.after`, `timer.cancel`, `clock.woke`, `host.started` | none |
| `lib/mod/endpoints` | Front's endpoint table: a selector folded from `declare.row` and `declare.withdrawn`, with a structural check and a generation counter | 700 | (fold only) | `famvalid.c` rules |
| `lib/mod/http` | Parses the canonical request, answers 503, 403 (forged token or origin), 404, 405, and the framing statuses; passes `POST` to an MCP endpoint on as `mcp.received`; writes `mcp.answer` parts as HTTP `sock.send` parts. Holds the origins from `setting.values` | 700 | `sock.received`, `mcp.answer`, `setting.values` | `systems/club/root/route`, `lib/fmt/httpsrv` |
| `lib/mod/mcpserve` | Builds an `mcp_server_t` view of the endpoint table, routes with `lib/fmt/mcp`, answers everything but a call; for a call emits `mcp.call` and arms a 10 s timer; renders `reply.rows` into the JSON result. Holds the pending calls. Checks the table on start (`mcp.checked`) | 1,100 | `mcp.received`, `reply.rows`, `timer.fired`, `sock.closed`, `host.started`, declarations | `lib/fmt/mcp`, `app/src/bind.c` self-test |
| `lib/mod/mcpcall` | Admits the caller, resolves the person through its caller directory or parks and asks, applies the tool's field table and emits `call.request`, or a refusal or argument error as `reply.rows` | 1,000 | `mcp.call`, `caller.known`, `caller.gone`, `caller.refused` | `app/src/caller.c`, `lib/fmt/argtab` |
| `lib/mod/access` | Writes the access log lines with today's limiter, asks for a key fetch on `NO_KEYS` or `KID_UNKNOWN`, holds the key store the edge reads | 500 | `sock.received`, `keys.fetched` | `app/src/accesslog.c`, `app/src/access.c` trigger |
| `lib/mod/outcall` | Queue, one call in flight per service, budgets, deadlines, retries for idempotent operations, `UNKNOWN` after a crash | 800 | `outcall.want`, `outcall.result`, `timer.fired`, `host.started` | `app/src/netqueue.c`, `netturn.c` rules |

### 2.5 Simulation and the sample

| Path | What it does | Lines |
|---|---|---|
| `lib/sim/hostsim` | Test library: an in-memory listener seam with scripted clients, a scripted HTTPS transport that counts every request, simfs for the raw event file and blobs, a crash-and-restart driver, a scripted MCP client | 900 |
| `systems/sample/front` | The sample application's Front: its declaration table (server, family, `/mcp`), its wiring of the generic modules, its exit tests | 250 |

### 2.6 What happens to existing code

| Path | Fate |
|---|---|
| `lib/fmt/httpsrv` | Unchanged. Used twice: by the edge to frame, by the HTTP module to parse the stored canonical form |
| `lib/fmt/mcp` | Extended (`mcp_route`, `mcp_answer_text`). `mcp_handle`, `mcp_tool_fn` and `admit` stay until phase 6 for the old app, then are removed |
| `lib/io/httpsx`, `tls_stream`, `posix_net`, `cabundle` | Unchanged; the production transport of the HTTPS driver |
| `lib/io/posix_listen` | Unchanged; the socket driver's seam (its `#define` constants wait for the style sweep) |
| `lib/io/posix_clock`, `posix_fs` | Unchanged; clock, blobs, secrets and the core's raw file |
| `lib/io/rs256` | Unchanged; reached only from the edge |
| `lib/io/osal`, `posix_rand` | Not used by the host in this phase (one thread; no randomness is needed) |
| `systems/club/access/tokencheck`, `keywire` | Moved to `lib/edge/tokencheck` and `lib/fmt/keywire` without code changes (T535); the verdict words move to `lib/fmt/tokenverdict` |
| `systems/club/root/route` | Its rules move into `lib/mod/http`; deleted in phase 6 |
| `systems/club/root/app` | Replaced by the core, the drivers and the generic modules; `credentials.c` becomes a caller of `lib/fmt/credfile` (T539); deleted in phase 6 |
| `systems/club/root/clubd` | Its argument parser and exit codes are reused by the new binary (section 7); the loop is replaced by `lib/drv/loop`; deleted in phase 6. `clubd import` stays with the old binary; its replacement belongs to phase 5 (port.md) |
| `systems/club/root/synctool` | Becomes views of the Outside subsystems (port.md, phase 4) |
| `systems/club/base/kit/kit.h` | `club_toolset_t`, `club_env_t`, `club_sink_t` are replaced by declaration rows and views; `club_adapter_t`, `club_request_t`, `club_net_wanted_t`, `club_net_done_t` by codec modules, `https.request`, `outcall.want` and `outcall.done`. Deleted with the last tool module (phase 6) |

## 3. Event kinds

Every struct is little-endian, fixed-width, explicitly padded, size a multiple of 8. "Max" is the tail's maximum;
the fixed part plus the tail plus the 32-byte head is at most 65,536. "Ext" means external (it crosses a subsystem
border); "int" stays in its subsystem. Events to and from drivers are listed in the catalog of the subsystem that
uses the driver (A7).

### 3.1 Socket driver (`lib/drv/socket/socket.h`)

```c
typedef struct {
    uint16_t listener;
    uint16_t frame_status;
    uint16_t edge_len;
    uint16_t reserved;
    uint32_t bytes_len;
    uint32_t reserved_tail;
} sock_received_t;

typedef struct {
    uint64_t conn;
    uint32_t offset;
    uint32_t total;
    uint8_t last;
    uint8_t reserved[7];
} sock_send_t;

typedef struct {
    uint64_t conn;
    uint32_t sent;
    uint8_t reason;
    uint8_t reserved[3];
} sock_closed_t;
```

| Kind | Fixed | Tail, max | Scope | Emitted by | Consumed by |
|---|---|---|---|---|---|
| `sock.received` | 16 | caller block (`edge_len`, 424) then canonical request (`bytes_len`); 65,488. A refused frame (`frame_status` 400, 411, 413, 431, 501, 505, as `route_parse_error` and `app_serve` answer today; 400 also when the peer ends mid-request) has the block and no bytes | ext | socket driver (through the edge) | `http`, `access` |
| `sock.send` | 24 | bytes `[offset, offset + len)` of a response of `total` bytes; 65,480 | int (http) | `http` | socket driver |
| `sock.closed` | 16 | none | ext | socket driver: `SENT`, `PEER_GONE`, `TIMEOUT`, `UNKNOWN` (no such conn, also after a restart), `SEND_FAILED` | `mcpserve` (drops a pending call) |

Sizes: 65,488 = 424 + 65,064, and the canonical request is at most 3,584 + 61,440 = 65,024 bytes (D10).

### 3.2 Caller block and directory (`lib/view/caller/caller.h`)

`caller_block_t` (424 bytes) is in section 4.11. The directory entries:

| Kind | Fixed | Tail, max | Scope | Emitted by | Consumed by |
|---|---|---|---|---|---|
| `caller.ask` | 16: `ticket` u64, `email_len` u16, `name_len` u16, reserved u32 | email then name; 384 | ext | `mcpcall` | the directory subsystem (`people`) |
| `caller.known` | 16: `ticket` u64 (0 when not an answer), `person` u32, `email_len` u16, reserved u16 | email; 256 | ext | the directory, on every add and email change, and as the answer to `caller.ask` | `mcpcall` (fold and resume) |
| `caller.gone` | 8: `person` u32, reserved u32 | none | ext | the directory, when an email is cleared or its person removed | `mcpcall` (fold) |
| `caller.refused` | 16: `ticket` u64, `reason` u8 (`BAD_EMAIL`, `FULL`, `NOT_ADDED`), reserved | none | ext | the directory | `mcpcall` |

### 3.3 HTTP (`lib/mod/http`)

| Kind | Fixed | Tail, max | Scope | Emitted by | Consumed by |
|---|---|---|---|---|---|
| `mcp.received` | 448: `conn` u64, `version_len`, `method_len`, `name_len`, reserved u16, `body_len` u32, reserved u32, `caller_block_t` | the three header values (`MCP-Protocol-Version`, `Mcp-Method`, `Mcp-Name`) then the body; 65,056 | ext | `http` | `mcpserve` |
| `mcp.answer` | 24: `conn` u64, `offset` u32, `total` u32, `status` u16, `has_body` u8, `last` u8, reserved u32 | body bytes `[offset, offset + len)`; 65,480 | ext | `mcpserve` | `http` |
| `setting.values` | 8: `count` u16, reserved u16, `bytes` u32 | records `{key_len u8, reserved u8, value_len u16, key, value}`; 16,384 | ext | composition root, once per start | `http` (origins), later others |

### 3.4 MCP (`lib/mod/mcpserve`, `lib/mod/mcpcall`)

| Kind | Fixed | Tail, max | Scope | Emitted by | Consumed by |
|---|---|---|---|---|---|
| `mcp.call` | 464: `conn` u64; `tool_slot`, `family_slot`, `action_slot` u16, `modern` u8, `id_kind` u8; `id_number` i64; `id_len` u16, reserved u16, `args_len` u32; `table_generation` u32, reserved u32; `caller_block_t` | id text (at most 256) then the arguments without `action`, as compact JSON; 65,040 | int | `mcpserve` | `mcpcall`; folded into the pending table |
| `mcp.parked` | 16: `conn` u64, `table_generation` u32, reserved u32 | none | int | `mcpcall` | pending fold |
| `mcp.checked` | 16: `ok` u8, `problem` u8, reserved u16, `generation` u32, `list_bytes` u32, reserved u32 | problem text; 256 | int | `mcpserve` on `host.started` and after a declaration | composition root (start check) |
| `call.request` | 16: `scope` u32, `request_kind` u16, `tool_row` u16, `request_len` u32, reserved u32 | the request struct, `call_prefix_t` first; 65,488 | ext (Front to the declaring system) | `mcpcall` | `unwrap` of every subsystem; only the addressed scope acts |
| `reply.rows` | 16 (`reply_rows_t`, section 4.10) | rows; 65,488 | ext (to Front) | a view, `mcpcall` (refusals, argument errors), `unwrap` (mismatch) | `mcpserve` |

### 3.5 Declarations (`lib/view/declare`, `lib/mod/declare`)

| Kind | Fixed | Tail, max | Scope | Emitted by | Consumed by |
|---|---|---|---|---|---|
| `declare.row` | 48: `scope` u32, `row_kind` u8, reserved u8, `row` u16, `wire_len` u32, reserved u32, `hash` [32] | the wire form of one row; 32,768 | ext (to Front) | `declare` | its own declared-state fold; Front's `endpoints` |
| `declare.withdrawn` | 8: `scope` u32, `row_kind` u8, reserved u8, `row` u16 | none | ext | `declare` | same |

Row kinds: `TOOL` 1, `FAMILY` 2, `ACTION` 3, `SERVER` 4, `ENDPOINT` 5. A row is identified by (scope, kind, index);
tables are append-only like `registry.c` today, and a retired row keeps its index with an empty name.

Wire forms (in `lib/fmt/argtab/argtab.h`, because `argtab` reads them):

```c
typedef struct {
    uint16_t request_kind;
    uint16_t request_size;
    uint32_t tail_max;
    uint8_t flags;
    uint8_t field_count;
    uint16_t one_of;
    uint16_t name_len;
    uint16_t title_len;
    uint16_t description_len;
    uint16_t schema_len;
    uint16_t unknown_len;
    uint16_t one_of_len;
    uint32_t reserved;
} argtab_tool_wire_t;

typedef struct {
    uint8_t type;
    uint8_t check;
    uint8_t flags;
    uint8_t given_bit;
    uint16_t offset;
    uint16_t size;
    uint16_t length_offset;
    uint16_t name_len;
    uint16_t text_len[4];
    uint32_t reserved;
    int64_t minimum;
    int64_t maximum;
    int64_t absent_value;
} argtab_field_wire_t;
```

A tool row's wire form is `argtab_tool_wire_t` (32 bytes), then `field_count` × `argtab_field_wire_t` (48 bytes),
then the text block: name, title, description, schema, unknown text, one-of text, then per field its name and its
four texts, each without terminator. Family, action, server and endpoint rows are a 16-byte header of lengths and
flags followed by their strings in the order of the source struct.

### 3.6 Timers and the clock (`lib/mod/timer`, `lib/drv/clock`)

| Kind | Fixed | Scope | Emitted by | Consumed by |
|---|---|---|---|---|
| `timer.after` | 16: `token` u64, `delay_ms` u32, reserved u32 | int | any module of the subsystem | `timer` |
| `timer.cancel` | 8: `token` u64 | int | same | `timer` |
| `timer.fired` | 16: `token` u64, `due_us` i64 | int | `timer` | the module that set it |
| `clock.wake` | 16: `token` u64, `due_us` i64 | int | `timer` | clock driver |
| `clock.woke` | 16: `token` u64, `due_us` i64 | int | clock driver | `timer` |

A token is the sequence number of an event of the same system, so tokens of different modules never collide
(`mcpserve` uses `conn`, `outcall` the sequence number of `outcall.go`).

### 3.7 Outgoing calls (`lib/mod/outcall`) and the HTTPS driver (`lib/drv/https`)

```c
typedef struct {
    uint32_t call;
    uint16_t service;
    uint16_t op;
    uint32_t budget_ms;
    uint8_t attempts_max;
    uint8_t idempotent;
    uint16_t reserved;
    uint8_t arg[48];
} outcall_want_t;

typedef struct {
    uint32_t call;
    uint16_t service;
    uint16_t op;
    uint32_t budget_ms;
    uint8_t attempt;
    uint8_t reserved[3];
    uint8_t arg[48];
} outcall_go_t;

typedef struct {
    uint64_t go_seq;
    uint8_t outcome;
    uint8_t reserved;
    uint16_t http_status;
    uint16_t retry_after_s;
    uint16_t reserved_status;
    uint32_t commands;
    uint32_t reserved_count;
    uint8_t done_arg[48];
} outcall_result_t;

typedef struct {
    uint32_t call;
    uint16_t service;
    uint16_t op;
    uint8_t outcome;
    uint8_t attempts;
    uint16_t http_status;
    uint16_t retry_after_s;
    uint16_t reserved;
    uint32_t commands;
    uint32_t reserved_count;
    uint8_t done_arg[48];
} outcall_done_t;
```

| Kind | Fixed | Tail, max | Scope | Emitted by | Consumed by |
|---|---|---|---|---|---|
| `outcall.want` | 64 | none | int | the service's sync module | `outcall` |
| `outcall.go` | 64 | none | int | `outcall` | the service's codec module |
| `https.request` | 32 (`https_request_t`, section 4.4) | method, host, path, content type, authorization template, capture rules, body template; 65,472 | int | codec module | HTTPS driver |
| `https.answered` | 56 (`https_answered_t`) | body when inline; 65,448 | int | HTTPS driver | codec module |
| `outcall.result` | 72 | none | int | codec module (also for a refused build and for every transport outcome) | `outcall` |
| `outcall.done` | 72 | none | int | `outcall` | the sync module |

Outcomes keep the values of `club_net_outcome_t` (`kit.h`): `OK` 0, `REFUSED` 1, `UNREACHABLE` 2, `TIMEOUT` 3,
`BAD_ANSWER` 4, `TOO_LARGE` 5, `UNAUTHORIZED` 6, `LIMITED` 7, `NOT_CONFIGURED` 8, and add `UNKNOWN` 9 (in flight at a
crash) and `LOST` 10 (no answer by the deadline). `https.request.call` is the sequence number of the `outcall.go`
it serves, so every attempt is its own request.

### 3.8 Blobs, console, access keys

| Kind | Fixed | Tail, max | Scope | Emitted by | Consumed by |
|---|---|---|---|---|---|
| `blob.part` | 16: `stream` u64, `index` u32, `len` u32 | bytes; 65,488 | int | a module | blob driver |
| `blob.close` | 24: `stream` u64, `parts` u32, reserved u32, `len` u64 | none | int | the same module | blob driver |
| `blob.want` | 32: `hash` [32] | none | int | a module | blob driver |
| `blob.stored` | 56: `stream` u64, `len` u64, `source` u8, reserved [7], `hash` [32] | none | int | blob driver (also for blobs the HTTPS driver stores) | the module that asked; any fold that tracks blobs |
| `blob.ready` | 48: `len` u64, `present` u8, reserved [7], `hash` [32] | none | int | blob driver | the module that asked |
| `console.line` | 8: `len` u16, `stream` u8, reserved [5] | the line without newline; 1,024 | int | `access`, any module that reports to the operator | console driver |
| `keys.wanted` | 8: `reason` u8, reserved [7] | none | int | `access` | Front's key fetch (port.md, phase 4) |
| `keys.fetched` | 16: `fetched_utc` i64, `count` u8, reserved [7] | `count` × `keywire_key_t` (656); 2,624 | int | Front's key fetch codec | `access` (fold: the key store the edge reads) |

## 4. Public headers

These become fixed contracts once merged. Include paths follow the repository's rule (`lib/<tier>/<module>/<module>.h`).

### 4.1 `lib/drv/loop/drvport.h`

```c
#ifndef DRVPORT_H
#define DRVPORT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/contract/contract.h"

typedef struct {
    uint32_t scope;
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    uint32_t reserved_len;
    const void *payload;
} drv_input_t;

typedef enum { DRV_PUSHED = 0, DRV_FULL, DRV_STOPPED } drv_push_rc_t;

typedef struct {
    void *core;
    drv_push_rc_t (*push)(void *core, const drv_input_t *input, uint64_t *seq);
} drv_inlet_t;

typedef struct {
    void *self;
    bool (*take)(void *self, uint32_t scope, const ev_head *head, const void *payload);
    uint32_t (*idle_ms)(const void *self);
    void (*turn)(void *self, uint32_t wait_ms);
} drv_t;

typedef struct {
    uint32_t scope;
    uint16_t kind;
    uint8_t driver;
    uint8_t reserved;
} drv_binding_t;

_Static_assert(sizeof(drv_binding_t) == 8, "drv_binding_t is 8 bytes");
#endif
```

### 4.2 `lib/drv/loop/drvloop.h`

```c
#ifndef DRVLOOP_H
#define DRVLOOP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/loop/drvport.h"

enum { DRVLOOP_DRIVERS = 8, DRVLOOP_BINDINGS = 64, DRVLOOP_WAIT_MAX_MS = 1000 };

typedef struct {
    const drv_t *drivers;
    const drv_binding_t *bindings;
    uint8_t driver_count;
    uint8_t reserved;
    uint16_t binding_count;
    uint32_t reserved_count;
} drvloop_config_t;

typedef struct {
    drv_t drivers[DRVLOOP_DRIVERS];
    drv_binding_t bindings[DRVLOOP_BINDINGS];
    uint8_t driver_count;
    uint8_t reserved;
    uint16_t binding_count;
    uint32_t unbound;
} drvloop_t;

bool drvloop_init(drvloop_t *loop, const drvloop_config_t *config);

bool drvloop_outlet(void *loop, uint32_t scope, const ev_head *head, const void *payload);

uint32_t drvloop_wait_ms(const drvloop_t *loop);

void drvloop_turn(drvloop_t *loop);
#endif
```

`drvloop_outlet` is what the core calls for every synced event (A4); an event with no binding is ignored and counted
in `unbound`. `drvloop_turn` takes the least `idle_ms` of all drivers (at most 1,000), gives it to the socket driver's
`turn` as its wait, and turns every other driver with 0.

### 4.3 `lib/drv/socket/socket.h`

```c
#ifndef SOCKET_H
#define SOCKET_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"
#include "lib/io/posix_listen/posix_listen.h"

enum {
    SOCK_CONNECTIONS = 4,
    SOCK_READ_BYTES = 73728,
    SOCK_EDGE_BYTES = 424,
    SOCK_KEPT_MAX = 65064,
    SOCK_SEND_TAIL_MAX = 65480,
    SOCK_REQUEST_MS = 10000,
    SOCK_SEND_MS = 10000,
    SOCK_DRAIN_MS = 2000,
    SOCK_HOLD_MS = 30000,
    SOCK_STATE_BYTES = 368640
};

typedef enum { SOCK_EDGE_NEED_MORE = 0, SOCK_EDGE_FRAMED, SOCK_EDGE_REFUSED } sock_edge_rc_t;

typedef enum {
    SOCK_CLOSED_SENT = 1,
    SOCK_CLOSED_PEER_GONE,
    SOCK_CLOSED_TIMEOUT,
    SOCK_CLOSED_UNKNOWN,
    SOCK_CLOSED_SEND_FAILED
} sock_closed_reason_t;

typedef struct {
    uint16_t listener;
    uint16_t frame_status;
    uint16_t edge_len;
    uint16_t reserved;
    uint32_t bytes_len;
    uint32_t reserved_tail;
} sock_received_t;

typedef struct {
    uint64_t conn;
    uint32_t offset;
    uint32_t total;
    uint8_t last;
    uint8_t reserved[7];
} sock_send_t;

typedef struct {
    uint64_t conn;
    uint32_t sent;
    uint8_t reason;
    uint8_t reserved[3];
} sock_closed_t;

_Static_assert(sizeof(sock_received_t) == 16, "sock_received_t is 16 bytes");
_Static_assert(sizeof(sock_send_t) == 24, "sock_send_t is 24 bytes");
_Static_assert(sizeof(sock_closed_t) == 16, "sock_closed_t is 16 bytes");

typedef struct {
    char *bytes;
    uint32_t len;
    uint32_t capacity;
    int64_t now_utc;
    uint8_t peer_done;
    uint8_t reserved[7];
} sock_frame_t;

typedef struct {
    unsigned char *edge;
    char *kept;
    uint32_t edge_len;
    uint32_t kept_len;
    uint16_t status;
    uint16_t reserved;
    uint32_t reserved_len;
} sock_edge_out_t;

typedef sock_edge_rc_t (*sock_edge_fn)(void *edge, sock_frame_t *frame, sock_edge_out_t *out);

typedef struct {
    drv_inlet_t inlet;
    plis_t *listener;
    ports_clock_t mono;
    ports_wall_t wall;
    sock_edge_fn edge;
    void *edge_ctx;
    uint32_t scope;
    uint16_t received_kind;
    uint16_t closed_kind;
} sock_config_t;

typedef struct {
    _Alignas(16) unsigned char opaque[SOCK_STATE_BYTES];
} sock_t;

bool sock_init(sock_t *sock, const sock_config_t *config);

bool sock_listen(sock_t *sock, uint16_t *port);

drv_t sock_driver(sock_t *sock);
#endif
```

Rules: after every read the driver calls `edge`; `NEED_MORE` reads on until 10 s from the accept (then closes with no
event, as `clubd` does), `FRAMED` and `REFUSED` push one `sock.received` and zero the connection's buffer; the
returned sequence number becomes `conn`. `take` of `sock.send` sends the part within 10 s; after `last` (or a failed
send) it closes and pushes `sock.closed`. After a refused frame it drains up to 2 s before closing. A connection not
closed 30 s after its frame was pushed is closed with `TIMEOUT`.

### 4.4 `lib/drv/https/https.h`

```c
#ifndef HTTPS_H
#define HTTPS_H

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
    HTTPS_INLINE_MAX = 65448,
    HTTPS_REQUEST_TAIL_MAX = 65472,
    HTTPS_HASH_BYTES = 32,
    HTTPS_STATE_BYTES = 1703936
};

typedef enum {
    HTTPS_ANSWERED = 0,
    HTTPS_UNREACHABLE,
    HTTPS_TLS,
    HTTPS_TIMEOUT,
    HTTPS_TOO_LARGE,
    HTTPS_BAD_ANSWER,
    HTTPS_REFUSED,
    HTTPS_NO_SECRET,
    HTTPS_BUSY,
    HTTPS_NO_ROOM
} https_outcome_t;

typedef struct {
    uint64_t call;
    uint32_t budget_ms;
    uint32_t answer_max;
    uint16_t method_len;
    uint16_t host_len;
    uint16_t path_len;
    uint16_t type_len;
    uint16_t auth_len;
    uint16_t capture_len;
    uint32_t body_len;
} https_request_t;

typedef struct {
    uint64_t call;
    uint8_t outcome;
    uint8_t in_blob;
    uint16_t status;
    uint32_t retry_after_s;
    uint32_t body_len;
    uint32_t reserved;
    uint8_t blob_hash[HTTPS_HASH_BYTES];
} https_answered_t;

_Static_assert(sizeof(https_request_t) == 32, "https_request_t is 32 bytes");
_Static_assert(sizeof(https_answered_t) == 56, "https_answered_t is 56 bytes");

typedef struct {
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t content_type;
    core_str_t authorization;
    core_str_t body;
} https_wire_t;

typedef struct {
    const https_wire_t *wire;
    uint64_t deadline_ms;
    char *body;
    size_t capacity;
} https_exchange_t;

typedef struct {
    uint16_t status;
    uint16_t reserved;
    uint32_t retry_after_s;
    size_t body_len;
} https_reply_t;

typedef struct {
    void *ctx;
    https_outcome_t (*exchange)(void *ctx, const https_exchange_t *exchange, https_reply_t *reply);
} https_transport_t;

typedef struct {
    drv_inlet_t inlet;
    https_transport_t transport;
    secrets_t *secrets;
    blobs_t *blobs;
    ports_clock_t mono;
    uint16_t answered_kind;
    uint16_t reserved[3];
} https_config_t;

typedef struct {
    _Alignas(16) unsigned char opaque[HTTPS_STATE_BYTES];
} https_t;

bool https_init(https_t *https, const https_config_t *config);

drv_t https_driver(https_t *https);
#endif
```

Rules: `take` copies the request into a free queue slot (none free: `HTTPS_BUSY` at once). `turn` handles the oldest:
fills the templates (`cred_fill`; a missing secret is `HTTPS_NO_SECRET` with no exchange), computes the deadline as
monotonic now plus `budget_ms` (0 is 10,000, above 15,000 is 15,000), exchanges, zeroes the filled request, runs the
capture rules on the body (`cred_take`), then pushes `https.answered` with the body inline when it fits
`HTTPS_INLINE_MAX`, else stores it with `blobs_put` (which pushes `blob.stored` first) and sets `in_blob`. A body above
`answer_max` is `HTTPS_TOO_LARGE`. The production transport wraps `httpsx_exchange` exactly as `clubd/src/main.c`
does today.

### 4.5 `lib/drv/clock/clockdrv.h`

```c
#ifndef CLOCKDRV_H
#define CLOCKDRV_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"

enum { CLOCKDRV_WAKES = 32, CLOCKDRV_STATE_BYTES = 1024 };

typedef struct {
    uint64_t token;
    int64_t due_us;
} clockdrv_wake_t;

_Static_assert(sizeof(clockdrv_wake_t) == 16, "clock.wake and clock.woke are 16 bytes");

typedef struct {
    drv_inlet_t inlet;
    ports_clock_t mono;
    ports_wall_t wall;
    uint16_t woke_kind;
    uint16_t reserved[3];
} clockdrv_config_t;

typedef struct {
    _Alignas(8) unsigned char opaque[CLOCKDRV_STATE_BYTES];
} clockdrv_t;

bool clockdrv_init(clockdrv_t *clock_driver, const clockdrv_config_t *config);

drv_t clockdrv_driver(clockdrv_t *clock_driver);
#endif
```

One wake per (scope, token); a new `clock.wake` for the same scope replaces the earlier one, since each timer instance
arms only its earliest (D18). `clock.woke` carries the due time it was asked for.

### 4.6 `lib/drv/blobs/blobs.h`

```c
#ifndef BLOBS_H
#define BLOBS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"

enum {
    BLOBS_HASH_BYTES = 32,
    BLOBS_STREAMS = 4,
    BLOBS_WINDOW_MAX = 1048576,
    BLOBS_STATE_BYTES = 1052672
};

typedef enum { BLOBS_FROM_DRIVER = 1, BLOBS_FROM_PARTS, BLOBS_FROM_STATE } blobs_source_t;

typedef struct {
    uint64_t stream;
    uint32_t index;
    uint32_t len;
} blob_part_t;

typedef struct {
    uint64_t stream;
    uint32_t parts;
    uint32_t reserved;
    uint64_t len;
} blob_close_t;

typedef struct {
    uint8_t hash[BLOBS_HASH_BYTES];
} blob_want_t;

typedef struct {
    uint64_t stream;
    uint64_t len;
    uint8_t source;
    uint8_t reserved[7];
    uint8_t hash[BLOBS_HASH_BYTES];
} blob_stored_t;

typedef struct {
    uint64_t len;
    uint8_t present;
    uint8_t reserved[7];
    uint8_t hash[BLOBS_HASH_BYTES];
} blob_ready_t;

_Static_assert(sizeof(blob_part_t) == 16, "blob_part_t is 16 bytes");
_Static_assert(sizeof(blob_close_t) == 24, "blob_close_t is 24 bytes");
_Static_assert(sizeof(blob_stored_t) == 56, "blob_stored_t is 56 bytes");
_Static_assert(sizeof(blob_ready_t) == 48, "blob_ready_t is 48 bytes");

typedef struct {
    uint32_t scope;
    uint8_t source;
    uint8_t reserved[3];
    const void *bytes;
    uint64_t len;
} blobs_put_t;

typedef struct {
    const unsigned char *bytes;
    uint64_t len;
} blobs_window_t;

typedef struct {
    drv_inlet_t inlet;
    ports_kfs_t dir;
    uint16_t stored_kind;
    uint16_t ready_kind;
    uint32_t reserved;
} blobs_config_t;

typedef struct {
    _Alignas(16) unsigned char opaque[BLOBS_STATE_BYTES];
} blobs_t;

bool blobs_init(blobs_t *blobs, const blobs_config_t *config);

drv_t blobs_driver(blobs_t *blobs);

bool blobs_put(blobs_t *blobs, const blobs_put_t *put, uint8_t hash[BLOBS_HASH_BYTES]);

bool blobs_window(blobs_t *blobs, const uint8_t hash[BLOBS_HASH_BYTES], blobs_window_t *window);
#endif
```

File layout: one file per blob in the blob directory, named by the 64 lowercase hex digits of its hash
(`PORTS_KFS_NAME_MAX` is 64), written with `replace` (mode 0600). Parts go to `part-<stream as 16 hex digits>` with
`append_sync`; `blob.close` hashes the staging file, replaces it into its final name and removes it. On start, staging
files are removed; the module that owned the stream sees no `blob.stored` and re-sends after its timeout. A blob that
exists is never rewritten.

### 4.7 `lib/drv/secrets/secrets.h`

```c
#ifndef SECRETS_H
#define SECRETS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"

enum {
    SECRETS_FILE_BYTES = 16384,
    SECRETS_KEYS = 48,
    SECRETS_NAME_MAX = 64,
    SECRETS_VALUE_MAX = 4096,
    SECRETS_TAKEN = 8,
    SECRETS_TAKEN_VALUE_MAX = 512,
    SECRETS_STATE_BYTES = 21504
};

typedef enum { SECRETS_OK = 0, SECRETS_E_ARG, SECRETS_E_FILE, SECRETS_E_FULL, SECRETS_E_TOO_LONG } secrets_rc_t;

typedef struct {
    _Alignas(8) unsigned char opaque[SECRETS_STATE_BYTES];
} secrets_t;

secrets_rc_t secrets_load(secrets_t *secrets, ports_kfs_t dir, core_str_t name, core_buf_t *why);

core_str_t secrets_get(const secrets_t *secrets, core_str_t name);

secrets_rc_t secrets_take(secrets_t *secrets, core_str_t name, core_str_t value);

void secrets_drop(secrets_t *secrets, core_str_t name);

void secrets_forget(secrets_t *secrets);
#endif
```

`secrets_load` keeps today's file format and every refusal text of `app_load_credentials` (`app/README.md`, "The
credentials file"), through `lib/fmt/credfile`. Taken secrets (captured session values) live in memory only and are
lost on restart; a codec that finds its session secret missing logs in again. Nothing here is ever logged or pushed.

### 4.8 `lib/drv/console/console.h`

```c
#ifndef CONSOLE_H
#define CONSOLE_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/drv/loop/drvport.h"

enum { CONSOLE_LINE_MAX = 1024 };

typedef enum { CONSOLE_OUT = 1, CONSOLE_ERROR = 2 } console_stream_t;

typedef struct {
    uint16_t len;
    uint8_t stream;
    uint8_t reserved[5];
} console_line_t;

_Static_assert(sizeof(console_line_t) == 8, "console_line_t is 8 bytes");

typedef struct {
    void *ctx;
    void (*write)(void *ctx, uint8_t stream, core_str_t line);
} console_sink_t;

typedef struct {
    console_sink_t sink;
    uint64_t written;
} console_t;

void console_init(console_t *console, console_sink_t sink);

drv_t console_driver(console_t *console);
#endif
```

### 4.9 `lib/view/declare/declare.h`

```c
#ifndef DECLARE_H
#define DECLARE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/argtab/argtab.h"

enum {
    DECLARE_HASH_BYTES = 32,
    DECLARE_FIELDS_MAX = 16,
    DECLARE_WIRE_MAX = 32768,
    DECLARE_ID_TEXT_MAX = 256
};

enum { DECLARE_READ_ONLY = 1, DECLARE_DESTRUCTIVE = 2, DECLARE_IDEMPOTENT = 4 };

enum { DECLARE_TOOL = 1, DECLARE_FAMILY = 2, DECLARE_ACTION = 3, DECLARE_SERVER = 4, DECLARE_ENDPOINT = 5 };

enum { DECLARE_ARG_TEXT = 1, DECLARE_ARG_UNSIGNED = 2, DECLARE_ARG_SIGNED = 3, DECLARE_ARG_BOOL = 4 };

enum { DECLARE_CHECK_NONE = 0, DECLARE_CHECK_UTF8_LINE = 1, DECLARE_CHECK_EMAIL = 2 };

enum { DECLARE_REQUIRED = 1, DECLARE_TRIM = 2, DECLARE_EMPTY_SKIPS_CHECK = 4, DECLARE_IN_TAIL = 8 };

enum { DECLARE_METHOD_GET = 1, DECLARE_METHOD_POST = 2 };

enum { DECLARE_TARGET_MCP = 1 };

typedef struct {
    uint64_t ticket;
    uint32_t caller;
    uint16_t tool;
    uint16_t given;
} call_prefix_t;

_Static_assert(sizeof(call_prefix_t) == 16, "call_prefix_t is 16 bytes");

typedef struct {
    const char *missing;
    const char *wrong_type;
    const char *out_of_range;
    const char *failed_check;
} declare_texts_t;

typedef struct {
    const char *name;
    uint8_t type;
    uint8_t check;
    uint8_t flags;
    uint8_t given_bit;
    uint16_t offset;
    uint16_t size;
    uint16_t length_offset;
    uint16_t reserved;
    int64_t minimum;
    int64_t maximum;
    int64_t absent_value;
    declare_texts_t texts;
} declare_field_t;

typedef struct {
    const char *name;
    const char *title;
    const char *description;
    const char *schema;
    const char *unknown_text;
    const char *one_of_text;
    const declare_field_t *fields;
    uint8_t field_count;
    uint8_t flags;
    uint16_t one_of;
    uint16_t request_kind;
    uint16_t request_size;
    uint32_t tail_max;
} declare_tool_t;

typedef struct {
    const char *name;
    const char *title;
    const char *summary;
} declare_family_t;

typedef struct {
    const char *family;
    const char *name;
    const char *summary;
    const char *tool;
} declare_action_t;

typedef struct {
    const char *name;
    const char *version;
    const char *instructions;
    const char *service_email;
    const char *service_name;
    uint8_t has_directory;
    uint8_t reserved[7];
} declare_server_t;

typedef struct {
    const char *path;
    uint8_t methods;
    uint8_t target;
    uint8_t reserved[6];
} declare_endpoint_t;

typedef struct {
    uint32_t scope;
    uint16_t tool_count;
    uint16_t family_count;
    uint16_t action_count;
    uint16_t endpoint_count;
    uint8_t server_count;
    uint8_t reserved[3];
    const declare_tool_t *tools;
    const declare_family_t *families;
    const declare_action_t *actions;
    const declare_server_t *server;
    const declare_endpoint_t *endpoints;
} declare_table_t;

typedef struct {
    uint8_t row_kind;
    uint8_t reserved;
    uint16_t row;
    uint32_t reserved_row;
} declare_row_ref_t;

typedef enum {
    DECLARE_FINE = 0,
    DECLARE_E_COUNT,
    DECLARE_E_FIELD_RANGE,
    DECLARE_E_FIELD_OVERLAP,
    DECLARE_E_GIVEN_BIT,
    DECLARE_E_TEXT_TOO_LONG,
    DECLARE_E_WIRE_TOO_LONG
} declare_problem_t;

declare_problem_t declare_table_check(const declare_table_t *table);

uint32_t declare_wire_length(const declare_table_t *table, const declare_row_ref_t *ref);

bool declare_wire_write(const declare_table_t *table, const declare_row_ref_t *ref, void *wire, uint32_t capacity);

void declare_row_hash(const void *wire, uint32_t len, uint8_t hash[DECLARE_HASH_BYTES]);
#endif
```

Field semantics, applied by `argtab` in this order (the order `peopletool_args.c` uses): first an unknown key gives
`unknown_text`; then each field in table order (the schema's order): absent and `DECLARE_REQUIRED` gives `missing`;
absent otherwise writes `absent_value` and does not set its `given_bit`; the wrong JSON type gives `wrong_type`; for
text, `DECLARE_TRIM` trims ASCII white space (`core_str_trim`), then a byte length outside `minimum..maximum` gives
`out_of_range`, then `check` (skipped for an empty value under `DECLARE_EMPTY_SKIPS_CHECK`) gives `failed_check`; for
numbers, an integer literal outside `minimum..maximum` (or not an integer) gives `out_of_range` (or `wrong_type`,
whichever text the row gives; `peopletool` uses one text for both). Last, `one_of` (a mask of given bits) with none
given gives `one_of_text`. `DECLARE_CHECK_UTF8_LINE` is the rule of `people_name_ok`, `DECLARE_CHECK_EMAIL` that of
`people_email_ok` (`systems/club/people/people/README.md`, "Values"); a conformance test runs both on fuzz input.
New types (dates, times, amounts, choices, lists of records) are appended to the enums when inventory.md shows a tool
that needs them; the values above never change.

### 4.10 `lib/view/rows/rows.h`

```c
#ifndef ROWS_H
#define ROWS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/contract/contract.h"

enum {
    ROWS_TAIL_MAX = 65488,
    ROWS_TEXT_MAX = 65535,
    ROWS_TAG_ROW = 1,
    ROWS_TAG_LITERAL = 2,
    ROWS_TAG_TEXT = 3,
    ROWS_TAG_UNSIGNED = 4,
    ROWS_TAG_SIGNED = 5,
    ROWS_TAG_CENTS = 6
};

typedef struct {
    uint64_t ticket;
    uint8_t is_error;
    uint8_t reserved;
    uint16_t rows;
    uint32_t bytes;
} reply_rows_t;

_Static_assert(sizeof(reply_rows_t) == 16, "reply_rows_t is 16 bytes");

typedef struct {
    unsigned char *bytes;
    uint32_t capacity;
    uint32_t used;
    uint16_t rows;
    uint8_t overflow;
    uint8_t reserved;
    uint32_t reserved_used;
} rows_t;

void rows_count(rows_t *rows);

void rows_into(rows_t *rows, void *tail, uint32_t capacity);

void rows_begin(rows_t *rows, uint16_t shape);

void rows_literal(rows_t *rows, const char *literal);

void rows_text(rows_t *rows, uint8_t key, core_str_t text);

void rows_unsigned(rows_t *rows, uint8_t key, uint64_t value);

void rows_signed(rows_t *rows, uint8_t key, int64_t value);

void rows_cents(rows_t *rows, uint8_t key, int64_t cents);

bool rows_fine(const rows_t *rows);

typedef void (*reply_fill_fn)(rows_t *rows, const void *subject);

typedef struct {
    uint16_t kind;
    uint8_t is_error;
    uint8_t reserved;
    uint32_t reserved_kind;
    reply_fill_fn fill;
    const void *subject;
} reply_t;

bool reply_emit(ev_out *out, uint64_t ticket, const reply_t *reply);
#endif
```

Encoding of the tail: `ROW` then `shape` u16; `LITERAL` then `len` u16 and the bytes; `TEXT` then `key` u8, `len` u16
and the bytes; `UNSIGNED` and `SIGNED` then `key` u8 and 8 bytes; `CENTS` then `key` u8 and 8 bytes, rendered as
`-?D+.DD` (`650` is `6.50`, `-5` is `-0.05`). All little-endian, no alignment. `reply_emit` calls `fill` twice: once
with `rows_count` to measure, then into the memory `ev_reserve` returned for exactly that length; it returns false and
commits nothing when the rows overflow `ROWS_TAIL_MAX` or the reserve fails. A view writes only `fill` functions.

### 4.11 `lib/view/render/render.h` and `lib/view/caller/caller.h`

```c
#ifndef RENDER_H
#define RENDER_H

#include <stdint.h>

#include "lib/base/core/buf.h"

typedef enum { RENDER_OK = 0, RENDER_E_FORMAT, RENDER_E_SPACE } render_rc_t;

render_rc_t render_check(const void *rows, uint32_t len, uint16_t *row_count);

render_rc_t render_text_length(const void *rows, uint32_t len, uint32_t *text_len);

render_rc_t render_text(const void *rows, uint32_t len, core_buf_t *text);
#endif
```

Text rendering concatenates every cell in order and ignores `ROW` tags and keys: a literal as its bytes, a text as its
bytes, a number in decimal, cents as above. A malformed tail (unknown tag, a length past the end) is
`RENDER_E_FORMAT` and renders nothing.

```c
#ifndef CALLER_H
#define CALLER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { CALLER_KID_BYTES = 128, CALLER_EMAIL_BYTES = 256, CALLER_EMAIL_MAX = 254 };

typedef enum { CALLER_MODE_ENFORCE = 0, CALLER_MODE_LOG = 1 } caller_mode_t;

typedef enum {
    CALLER_IDENTITY_NONE = 0,
    CALLER_IDENTITY_EMAIL,
    CALLER_IDENTITY_SERVICE_READER,
    CALLER_IDENTITY_SERVICE_OTHER
} caller_identity_t;

typedef struct {
    uint8_t token;
    uint8_t verdict;
    uint8_t verdict_class;
    uint8_t mode;
    uint8_t identity;
    uint8_t kid_len;
    uint16_t email_len;
    int64_t checked_utc;
    int64_t exp_utc;
    int64_t nbf_utc;
    uint8_t times;
    uint8_t reserved[7];
    char kid[CALLER_KID_BYTES];
    char email[CALLER_EMAIL_BYTES];
} caller_block_t;

_Static_assert(sizeof(caller_block_t) == 424, "caller_block_t is 424 bytes");

typedef enum {
    CALLER_ADMIT_NONE = 0,
    CALLER_ADMIT_FORGED,
    CALLER_ADMIT_REFUSED,
    CALLER_ADMIT_EMAIL,
    CALLER_ADMIT_SERVICE
} caller_admit_kind_t;

typedef struct {
    uint8_t kind;
    uint8_t reserved[7];
    core_str_t refusal;
    core_str_t email;
} caller_admit_t;

caller_admit_t caller_admit(const caller_block_t *block, core_str_t service_email);

bool caller_email_reserved(core_str_t email, core_str_t service_email);

const char *caller_no_caller_text(void);
#endif
```

The block: `token` is 1 when the token header was present; `verdict` and `verdict_class` are `tokencheck`'s;
`identity` is set only on `TOKENCHECK_OK`; `email` is the verified email on `OK`, otherwise the unchecked `email` claim
(for log mode), empty when none; a service token's client id is compared at the edge with `ACCESS_READER_CLIENT_ID`
and never stored. `caller_admit` is `app/src/access.c` `decide` and `admit_by_class` with the same texts: in log mode
the unchecked email; in enforce mode `FORGED`, or the refusal texts of `STALE`, `NO_EMAIL`, `UNCHECKABLE`, other
service and reserved email, or the identity.

## 5. What a subsystem author writes per tool: `people`

The people subsystem's own catalog entries and module are port.md's (phase 3); this example assumes these request and
answer entries in `people`'s catalog, each a new entry beside today's facts:

```c
typedef struct {
    call_prefix_t call;
    uint8_t include_removed;
    uint8_t reserved[7];
} people_list_asked_t;

typedef struct {
    call_prefix_t call;
    uint32_t person;
    uint32_t reserved;
} people_remove_asked_t;

typedef struct {
    uint64_t ticket;
    uint32_t person;
    uint8_t changed;
    uint8_t reserved[3];
} people_remove_answered_t;

typedef struct {
    uint64_t ticket;
    uint32_t person;
    uint32_t holder;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
    uint16_t email_len;
    uint16_t reserved_len;
} people_refused_t;

_Static_assert(sizeof(people_list_asked_t) == 24, "people_list_asked_t is 24 bytes");
_Static_assert(sizeof(people_remove_asked_t) == 24, "people_remove_asked_t is 24 bytes");
_Static_assert(sizeof(people_remove_answered_t) == 16, "people_remove_answered_t is 16 bytes");
_Static_assert(sizeof(people_refused_t) == 24, "people_refused_t is 24 bytes");
```

`people.refused` has a tail of at most 64 bytes: the trimmed email argument, used by the `EMAIL_TAKEN` text. The
people module answers `people.remove_asked` with `people.removed` (today's fact, when the person was active) and then
`people.remove_answered {ticket, person, changed}`, or with `people.refused {ticket, person, 0, REMOVE, NO_PERSON}`.
A read needs no module: the view answers `people.list_asked` itself.

What the author writes, in full: the declaration rows (data), the field tables (data), and the view. No argument
parsing, no JSON, no submit, no MCP or HTTP code.

### 5.1 Declaration rows and field tables

The descriptions and schemas are today's constants of `peopletool/src/peopletool.c`, moved unchanged; they are
abbreviated here as `list_description`, `list_schema`, `remove_description`, `remove_schema`.

```c
static const declare_field_t list_fields[] = {
    {
        .name = "include_removed",
        .type = DECLARE_ARG_BOOL,
        .offset = offsetof(people_list_asked_t, include_removed),
        .size = sizeof(uint8_t),
        .given_bit = 0,
        .texts = {.wrong_type = "include_removed must be true or false"},
    },
};

static const declare_field_t remove_fields[] = {
    {
        .name = "person",
        .type = DECLARE_ARG_UNSIGNED,
        .flags = DECLARE_REQUIRED,
        .offset = offsetof(people_remove_asked_t, person),
        .size = sizeof(uint32_t),
        .given_bit = 0,
        .minimum = 1,
        .maximum = 4294967295,
        .texts =
            {
                .missing = "person is required",
                .wrong_type = "person must be an integer from 1 to 4294967295",
                .out_of_range = "person must be an integer from 1 to 4294967295",
            },
    },
};

static const declare_tool_t people_tools[] = {
    {
        .name = "list_people",
        .title = "List people",
        .description = list_description,
        .schema = list_schema,
        .unknown_text = "unknown argument; the argument is include_removed",
        .fields = list_fields,
        .field_count = 1,
        .flags = DECLARE_READ_ONLY,
        .request_kind = PEOPLE_LIST_ASKED,
        .request_size = sizeof(people_list_asked_t),
    },
    {
        .name = "remove_person",
        .title = "Remove a person",
        .description = remove_description,
        .schema = remove_schema,
        .unknown_text = "unknown argument; the argument is person",
        .fields = remove_fields,
        .field_count = 1,
        .flags = DECLARE_DESTRUCTIVE | DECLARE_IDEMPOTENT,
        .request_kind = PEOPLE_REMOVE_ASKED,
        .request_size = sizeof(people_remove_asked_t),
    },
};

const declare_table_t people_declarations = {
    .scope = PEOPLE_SCOPE,
    .tool_count = 2,
    .tools = people_tools,
};
```

The family `people` and its actions `list` and `remove` stay in the application's Front table, with today's
summaries from `app/src/registry.c` (`{"remove", "Remove a person from the active list; cannot be undone.",
"remove_person"}`). A text field, for contrast, from `update_person` (same rules as `peopletool_read_name` and
`peopletool_read_email`):

```c
static const declare_field_t update_fields[] = {
    {.name = "person", .type = DECLARE_ARG_UNSIGNED, .flags = DECLARE_REQUIRED,
     .offset = offsetof(people_update_asked_t, person), .size = sizeof(uint32_t), .given_bit = 0,
     .minimum = 1, .maximum = 4294967295,
     .texts = {.missing = "person is required",
               .wrong_type = "person must be an integer from 1 to 4294967295",
               .out_of_range = "person must be an integer from 1 to 4294967295"}},
    {.name = "name", .type = DECLARE_ARG_TEXT, .check = DECLARE_CHECK_UTF8_LINE, .flags = DECLARE_TRIM,
     .offset = offsetof(people_update_asked_t, name), .size = PEOPLE_NAME_BYTES,
     .length_offset = offsetof(people_update_asked_t, name_len), .given_bit = 1, .minimum = 1, .maximum = 64,
     .texts = {.wrong_type = "name must be a string",
               .out_of_range = "name must be 1 to 64 bytes (about 32 Cyrillic letters)",
               .failed_check = "name must be valid UTF-8 without control characters"}},
    {.name = "email", .type = DECLARE_ARG_TEXT, .check = DECLARE_CHECK_EMAIL,
     .flags = DECLARE_TRIM | DECLARE_EMPTY_SKIPS_CHECK,
     .offset = offsetof(people_update_asked_t, email), .size = PEOPLE_EMAIL_BYTES,
     .length_offset = offsetof(people_update_asked_t, email_len), .given_bit = 2, .minimum = 0, .maximum = 64,
     .texts = {.wrong_type = "email must be a string",
               .out_of_range = "email must be at most 64 bytes",
               .failed_check = "email must look like name@example.com: printable ASCII, no spaces, exactly one @"}},
};
```

with `.one_of = 6` (bits of `name` and `email`) and `.one_of_text = "give name, email or both"` in its tool row.

### 5.2 The view

`people_state` is the typed read accessor G4 will generate; until then it is one hand-written line over the view.
Likewise the typed handlers below are reached through a dispatcher G4 will generate; until then it is a hand-written
`switch` on `head->kind` in a fixed shape (length check, cast, call), one case per subscribed kind.
`PEOPLE_REPLY_ROWS` is the index of `reply.rows` in `people`'s catalog. Shapes and keys are for the later JSON
renderer.

```c
enum { PEOPLE_SHAPE_HEAD = 1, PEOPLE_SHAPE_PERSON = 2, PEOPLE_SHAPE_OUTCOME = 3 };

enum { PEOPLE_KEY_PERSON = 1, PEOPLE_KEY_NAME = 2, PEOPLE_KEY_EMAIL = 3, PEOPLE_KEY_COUNT = 4 };

typedef struct {
    const people_slice_t *people;
    uint32_t person;
    uint8_t flag;
    uint8_t reserved[3];
} people_subject_t;

static void put_person(rows_t *rows, const people_slice_t *people, uint32_t person) {
    core_str_t email = people_email(people, person);
    if (!people_exists(people, person)) {
        return;
    }
    rows_begin(rows, PEOPLE_SHAPE_PERSON);
    rows_literal(rows, "person ");
    rows_unsigned(rows, PEOPLE_KEY_PERSON, person);
    rows_literal(rows, ": ");
    rows_text(rows, PEOPLE_KEY_NAME, people_name(people, person));
    if (email.len > 0) {
        rows_literal(rows, "; email ");
        rows_text(rows, PEOPLE_KEY_EMAIL, email);
    } else {
        rows_literal(rows, "; no email");
    }
    rows_literal(rows, people_active(people, person) ? "; active\n" : "; removed\n");
}

static uint32_t count_active(const people_slice_t *people) {
    uint32_t active = 0;
    for (uint32_t person = 1; person <= people_count(people); person++) {
        active += people_active(people, person) ? 1u : 0u;
    }
    return active;
}

static void put_head(rows_t *rows, const people_slice_t *people, bool include_removed) {
    uint32_t all = people_count(people);
    uint32_t active = count_active(people);
    rows_begin(rows, PEOPLE_SHAPE_HEAD);
    if (!include_removed) {
        rows_literal(rows, "Active people: ");
        rows_unsigned(rows, PEOPLE_KEY_COUNT, active);
        rows_literal(rows, ".\n");
        return;
    }
    rows_literal(rows, "People: ");
    rows_unsigned(rows, PEOPLE_KEY_COUNT, all);
    rows_literal(rows, " (");
    rows_unsigned(rows, PEOPLE_KEY_COUNT, active);
    rows_literal(rows, " active, ");
    rows_unsigned(rows, PEOPLE_KEY_COUNT, all - active);
    rows_literal(rows, " removed).\n");
}

static void fill_list(rows_t *rows, const void *subject) {
    const people_subject_t *list = subject;
    put_head(rows, list->people, list->flag != 0);
    for (uint32_t person = 1; person <= people_count(list->people); person++) {
        if (list->flag != 0 || people_active(list->people, person)) {
            put_person(rows, list->people, person);
        }
    }
}

static void fill_removed(rows_t *rows, const void *subject) {
    const people_subject_t *removed = subject;
    rows_begin(rows, PEOPLE_SHAPE_OUTCOME);
    rows_literal(rows, removed->flag != 0 ? "Removed.\n" : "Already removed.\n");
    put_person(rows, removed->people, removed->person);
}

static void fill_no_person(rows_t *rows, const void *subject) {
    const people_subject_t *refused = subject;
    rows_begin(rows, PEOPLE_SHAPE_OUTCOME);
    rows_literal(rows, "Refused: there is no person ");
    rows_unsigned(rows, PEOPLE_KEY_PERSON, refused->person);
    rows_literal(rows, ".\n");
}

void on_people_list_asked(const ev_view *view, const people_list_asked_t *asked, ev_out *out) {
    people_subject_t subject = {people_state(view), 0, asked->include_removed, {0}};
    reply_t reply = {PEOPLE_REPLY_ROWS, 0, 0, 0, fill_list, &subject};
    (void)reply_emit(out, asked->call.ticket, &reply);
}

void on_people_remove_answered(const ev_view *view, const people_remove_answered_t *answered, ev_out *out) {
    people_subject_t subject = {people_state(view), answered->person, answered->changed, {0}};
    reply_t reply = {PEOPLE_REPLY_ROWS, 0, 0, 0, fill_removed, &subject};
    (void)reply_emit(out, answered->ticket, &reply);
}

void on_people_refused(const ev_view *view, const people_refused_t *refused, ev_out *out) {
    people_subject_t subject = {people_state(view), refused->person, 0, {0}};
    reply_t reply = {PEOPLE_REPLY_ROWS, 1, 0, 0, fill_no_person, &subject};
    (void)reply_emit(out, refused->ticket, &reply);
}
```

`on_people_refused` grows a switch on `reason` with the other refusal texts of `peopletool_text.c` (`FULL`,
`EMAIL_TAKEN` with the email from the tail, `REMOVED`, `BAD_NAME`, `BAD_EMAIL`, the rest) when update and add are
ported; each is a `fill_*` function of the same shape. The view sees state as of the event before the one it handles
(design section 5), and `people.remove_answered` comes after `people.removed` in the same step, so `put_person`
already reads the person as removed.

### 5.3 The reply, byte for byte

State: person 1 `Ana Example`, `ana@example.com`, active; person 2 `Old Example`, `old@example.com`, active. The old
texts are the ones `systems/club/people/peopletool/tests/peopletool_remove_test.c` and `peopletool_list_test.c` pin.

| Call (inside family `people`) | Old text (`is_error`) | Rows the view emits | Rendered |
|---|---|---|---|
| `{"action":"remove","person":2}` | `Removed.\nperson 2: Old Example; email old@example.com; removed\n` (false) | `ROW 3`, `LITERAL "Removed.\n"`, `ROW 2`, `LITERAL "person "`, `UNSIGNED 2`, `LITERAL ": "`, `TEXT "Old Example"`, `LITERAL "; email "`, `TEXT "old@example.com"`, `LITERAL "; removed\n"` | identical |
| the same again | `Already removed.\nperson 2: Old Example; email old@example.com; removed\n` (false) | as above with `"Already removed.\n"` | identical |
| `{"action":"remove","person":3}` | `Refused: there is no person 3.\n` (true) | `ROW 3`, `LITERAL "Refused: there is no person "`, `UNSIGNED 3`, `LITERAL ".\n"`, `is_error` 1 | identical |
| `{"action":"remove"}` | `person is required` (true) | emitted by `mcpcall` from the field table: one `LITERAL` | identical |
| `{"action":"remove","person":"2"}` | `person must be an integer from 1 to 4294967295` (true) | same, `wrong_type` | identical |
| `{"action":"remove","person":2,"note":"x"}` | `unknown argument; the argument is person` (true) | same, `unknown_text` | identical |
| `{"action":"list"}` after the remove | `Active people: 1.\nperson 1: Ana Example; email ana@example.com; active\n` (false) | head row, one person row | identical |
| `{"action":"list","include_removed":true}` | `People: 2 (1 active, 1 removed).\nperson 1: ...; active\nperson 2: Old Example; email old@example.com; removed\n` (false) | head row, two person rows | identical |

The JSON-RPC result around the text is written by the same function as today (`mcpi_write_text_result` in
`lib/fmt/mcp/src/call.c`, reached through `mcp_answer_text`), with the same id and era, so the whole HTTP body is
byte-identical.

### 5.4 The test

```c
static void test_remove_answer_reads_as_the_old_tool(ctest_t *test) {
    people_slice_t people;
    viewfx_seed(&people, "Ana Example", "ana@example.com");
    viewfx_seed(&people, "Old Example", "old@example.com");
    viewfx_remove(&people, 2);
    CHECK(test, viewfx_answer_removed(&people, 7, 2, true));
    CHECK_EQ_U64(test, viewfx_reply_ticket(), 7);
    CHECK(test, !viewfx_reply_is_error());
    CHECK_EQ_STR(test, viewfx_reply_text(), "Removed.\nperson 2: Old Example; email old@example.com; removed\n");
}

static void test_unknown_person_is_refused_as_the_old_tool(ctest_t *test) {
    people_slice_t people;
    viewfx_seed(&people, "Ana Example", "ana@example.com");
    CHECK(test, viewfx_refuse_no_person(&people, 7, 3));
    CHECK(test, viewfx_reply_is_error());
    CHECK_EQ_STR(test, viewfx_reply_text(), "Refused: there is no person 3.\n");
}

static void test_list_hides_removed_people_as_the_old_tool(ctest_t *test) {
    people_slice_t people;
    viewfx_seed(&people, "Ana Example", "ana@example.com");
    viewfx_seed(&people, "Old Example", "old@example.com");
    viewfx_remove(&people, 2);
    CHECK(test, viewfx_ask_list(&people, 7, false));
    CHECK_EQ_STR(test, viewfx_reply_text(), "Active people: 1.\nperson 1: Ana Example; email ana@example.com; active\n");
}
```

`viewfx` is the view's test fixture: it builds the state, calls the view's entry point with a recording `ev_out`
(runtime.md's test kit), takes the one `reply.rows` it emitted and renders it with `render_text`. Further tests of the
same view: the longest list (`PEOPLE_CAP` = 128 people with 64-byte names and emails) fits `ROWS_TAIL_MAX`, which
`reply_emit` would otherwise refuse; each field table passes `declare_table_check`, and its offsets and sizes match the
struct. The conformance test (phase 3) runs the old `peopletool` through `ptfx` and the new path through `hostsim`
on the same seeded state and compares whole HTTP response bodies.

## 6. The request path and the reply path

### 6.1 A tool call (`people` / `remove`, known caller)

1. A client connects; the socket driver accepts it into a free slot and reads.
2. After each read the driver calls the edge. The edge frames with `httpsrv_parse` in the driver's buffer. On a whole
   request it runs `tokencheck` on `Cf-Access-Jwt-Assertion` against the `access` key store (read-only, through the
   core) with the issuer, audience, reader client id and mode from the secrets driver; writes `caller_block_t`;
   writes the canonical request (allowlisted headers, `Content-Length`, decoded body); and zeroes the token.
3. The driver pushes **`sock.received`** into Front. The core returns its sequence number S: `conn` = S.
4. Front step. The core stamps the time, appends and runs the handlers. `access` emits **`console.line`** (the
   access line, within its limiter). `http` parses the canonical bytes: time 0 is 503; a forged token in enforce
   mode is 403; then origin (403), path (404), method (405, `Allow: POST`), each as `sock.send` with no body. Here it
   is `POST /mcp`: **`mcp.received`** {conn S, headers, body, caller block}.
5. `mcpserve` builds an `mcp_server_t` view of the endpoint table in its scratch and calls `mcp_route`. Family
   `people`, action `remove`: the result is a call of tool `remove_person` with the arguments without `action`. It
   emits **`mcp.call`** {conn S, slots, id, era, args, caller block}, folded into the pending table, and
   **`timer.after`** {token S, 10,000 ms}.
6. `mcpcall` on `mcp.call`: `caller_admit` gives an email; its caller directory has person 1 for it. `argtab_build`
   writes `people_remove_asked_t` {ticket S, caller 1, tool row, given bit 0, person 2}. It emits **`call.request`**
   {scope `people`, kind `PEOPLE_REMOVE_ASKED`}. The step is synced.
7. Venue step, later (design section 7). `people`'s `unwrap` checks kind and length against its declaration table and
   emits **`people.remove_asked`**. The people module emits **`people.removed`** {2} (folded) and
   **`people.remove_answered`** {S, 2, changed}. The view emits **`reply.rows`** {S, rows}. Synced.
8. Front step. `mcpserve` finds S pending, renders the rows to text in its scratch, writes the JSON-RPC result with
   `mcp_answer_text`, emits **`mcp.answer`** {S, 200, offset 0, total, last} (several parts if the body is above
   65,480 bytes) and **`timer.cancel`** {S}. `http` writes the status line and headers (`Content-Type:
   application/json`, `Content-Length`, `Connection: close`, as `route_write` does) and emits **`sock.send`** parts.
   Synced.
9. The loop hands `sock.send` to the socket driver, which sends, closes, and pushes **`sock.closed`** {S, SENT}; the
   pending fold drops S.

With an unknown caller, step 6 emits **`mcp.parked`** {S} and **`caller.ask`** {S, email, local part as name}
instead. `people` adds the person (today's `people.add` path) and emits **`caller.known`** {S, person, email}.
`mcpcall` folds it, finds S parked, re-parses the arguments kept in the pending table and continues at step 6.
`caller.refused` gives today's refusal text as `reply.rows` with `is_error`. The order is today's: the caller is
resolved, and an unknown one added, before any argument is checked.

### 6.2 A tool list

Steps 1 to 4 as above. `mcpserve` routes `tools/list`, renders the families from the endpoint table through the same
`famlist.c` and `famschema.c` code (legacy: `tools`; modern: plus `resultType`, `ttlMs`, `cacheScope`) and emits
**`mcp.answer`** in two parts (today 61,272 bytes of body). `http` emits **`sock.send`** parts; the driver sends and
closes. One Front step; nothing crosses a system. `initialize`, `ping`, `server/discover`, notifications (202) and
every JSON-RPC error are answered the same way, in the step of `mcp.received`.

### 6.3 An outgoing call that fails and is retried

Invented service `rates`, operation `fetch` (an idempotent `GET https://rates.example.net/v1/today`), declared by its
sync module with `attempts_max` 3.

1. The sync module emits **`outcall.want`** {call 41, service 1, op 1, budget 0, attempts 3, idempotent}.
2. `outcall`: service 1 is idle. Budget 0 becomes 10,000. It emits **`outcall.go`** {41, attempt 1} (seq G1) and
   **`timer.after`** {G1, 15,000} (budget plus 5 s).
3. The codec module builds **`https.request`** {call G1, budget 10,000, method `GET`, host `rates.example.net`, path,
   authorization template `Bearer ` + secret `RATES_TOKEN`, no capture}. The step is synced.
4. The loop hands it to the HTTPS driver. On its turn the driver fills the template (the token exists only in the
   driver's work memory), exchanges, and the transport times out. It zeroes the work memory and pushes
   **`https.answered`** {G1, `HTTPS_TIMEOUT`}.
5. The codec maps it (today's table in `app/README.md`, "The executor") and emits **`outcall.result`** {G1, `TIMEOUT`}.
6. `outcall`: attempt 1 of 3, idempotent, a transport failure: it emits **`timer.cancel`** {G1} and
   **`timer.after`** {G1, 1,000} (back-off 1 s, doubling, at most 30 s, at least `Retry-After` when given).
7. **`timer.fired`** {G1}: `outcall` emits **`outcall.go`** {41, attempt 2} (seq G2). Steps 3 and 4 repeat with
   `call` G2; the service answers 200.
8. The codec parses the body (or the blob, when `in_blob`), emits its commands to Money (later step) and
   **`outcall.result`** {G2, `OK`, 200, commands}.
9. `outcall` emits **`outcall.done`** {41, `OK`, attempts 2, 200} to the sync module, which plans the next call.

Crash variants (proved in section 8.4): a crash after step 3 is synced and before step 4 pushes leaves G1 in flight
with no answer; at restart (`host.started`) `outcall` re-sends it as a new attempt because the operation is
idempotent, or answers `outcall.done` {`UNKNOWN`} for one that is not. A duplicate `https.answered` {G1} is ignored
because G1 is no longer in flight; a late answer after `LOST` is stored and ignored.

## 7. The composition root

### 7.1 What `main` does

The new binary is `systems/club/root/simple` (phase 3, port.md; the sample's is `systems/sample/root/sampled`, T557).
Its `main`, with all memory in one `static` struct:

1. Parse the command line with today's parser (`clubd_parse_args`, moved), same usage line and exit codes (0, 1, 2, 3).
2. `secrets_load` the `--credentials` file (today's texts, exit 1). Initialise the clock (`posix_clock`), the blob
   directory (`<dir>/blobs`, `posix_fs`), the console (fd 1 and 2), the HTTPS driver (production transport over
   `httpsx_init` as today) and the socket driver (`posix_listen`, edge `edge_access_frame` with its context: the key
   store accessor, the secrets driver, the header name, the four access key names).
3. Open the core (runtime.md): the four systems with their subsystems, modules, constant declaration tables and
   catalogs, the raw event file in `<dir>`, replay. No driver runs during replay.
4. Initialise the driver loop with the bindings table (below) and give the core `drvloop_outlet`.
5. Start: the core emits `host.started` into every system (A5); the root pushes `setting.values` into Front (the
   `--origin` values). The core runs every system until no step is left: declarations reach Front, timers re-arm,
   `outcall` settles calls left in flight. The access subsystem asks for keys (today's start fetch); the loop turns
   the HTTPS driver until no request is pending, at most four turns, as `clubd_start` does today.
6. Read `mcp.checked` from Front's state: not ok prints `clubd: the tool table is invalid: <problem>` and exits 1
   (today's `APP_E_TOOLS`). The access configuration problems of today (`app_access_problem_text`) are checked here
   from the secrets driver before listening, with the same texts.
7. Listen on 127.0.0.1, print `serving http://127.0.0.1:P/mcp, events replayed N, torn bytes cut T`.
8. Loop: `drvloop_turn`, then the core runs pending steps; the core calls the outlet after each sync. An append
   failure stops the core: print today's line and exit 3.

Bindings (the composition root's one table besides the systems):

| Kind | Scope | Driver |
|---|---|---|
| `sock.send` | Front/http | socket |
| `https.request` | every subsystem with a codec | HTTPS |
| `clock.wake` | every subsystem with a timer | clock |
| `blob.part`, `blob.close`, `blob.want` | every subsystem that uses blobs | blobs |
| `console.line` | Front/access, others that report | console |

### 7.2 What is left of `app_t`: nothing

| Fields of `app_t` (`systems/club/root/app/app.h`) | New home |
|---|---|
| `hub_`, `hub_report_`, `sink_`, `pending_`, `slices_`, `dlog_`, `batch_io_`, `io_`, `wrote_`, `dead_`, `open_`, `faults_` | The core (runtime.md): sequencer, raw event file, selector state |
| `call_`, `env_`, `toolsets_`, `n_toolsets_`, `server_`, `toolctx_`, `toolset_`, `tool_`, `in_call_`, `written_`, `corr_` | Gone: the endpoint table (state), `mcpserve`, `mcpcall`, `call.request` |
| `req_`, `inbox_`, `outbox_` | Socket driver buffers |
| `arena_`, `arena_mem_`, `text_`, `body_` | Module scratch (A2) |
| `origins_`, `n_origins_` | `setting.values`, folded by `http` |
| `now_utc_` | `time_us` of the head |
| `email_`, `n_email_`, `has_email_`, `caller_is_reader_`, `result_`, `check_`, `access_refusal_` | Edge scratch and the caller block in `sock.received`; `lib/view/caller` |
| `access_config_`, `access_issuer_`, `access_audience_`, `access_reader_`, `access_reader_len_`, `access_mode_`, `access_problem_`, `access_keys_`, `access_started_` | Secrets driver (values), `access` (key store, start fetch), start check (problem texts) |
| `access_window_ms_`, `access_lines_`, `access_suppressed_`, `access_line_`, `log_` | `access` limiter fold, `console.line`, console driver |
| `https_`, `net_queue_`, `n_net_`, `refusals_`, `n_refusals_`, `notes_`, `n_notes_`, `net_busy_`, `net_busy_adapter_` | `outcall` fold; HTTPS driver queue |
| `net_request_`, `net_body_` | HTTPS driver work memory and body buffer |
| `session_at_`, `sessions_` | Codec state (non-secret part) and secrets driver (captured part), D7 |
| `credentials_`, `credentials_at_`, `n_credentials_` | Secrets driver |
| `mono_`, `wall_` | Clock driver and the core's time stamp |
| `fs_` | Core (raw file) and blob driver |
| `import_`, `import_request_`, `import_line_` | Not in this phase: the import path is phase 5 (port.md) |

## 8. Tests and simulation

### 8.1 Each driver against a fake

| Driver | Fake | Behaviours tested (one test each) |
|---|---|---|
| socket | A scripted `plis_sys_t` (the pattern of `clubd/tests/lisfx.c`) and a scripted edge | A framed request is pushed once, whole; `conn` is the pushed sequence number; a refused frame pushes its status and no bytes; the buffer is zero after the push; parts are sent in order and the connection closes after `last`; a `sock.send` for an unknown conn gives `sock.closed` `UNKNOWN`; 10 s read timeout closes with no event; 2 s drain after a refusal; 30 s hold timeout; four connections at once; a fifth waits in the backlog |
| HTTPS | A scripted transport (the pattern of `app/tests/netfx_https.c`), simfs blobs, a secrets fixture with invented values | The deadline handed to the transport is monotonic now plus the clamped budget; templates are filled; no pushed byte contains a secret value (every pushed payload is scanned for every invented secret); a captured value is stored and masked; a body above `HTTPS_INLINE_MAX` becomes a blob and `blob.stored` precedes `https.answered`; a body above `answer_max` is `TOO_LARGE`; a missing secret makes no exchange; a ninth queued request is `BUSY`; every transport outcome maps one to one |
| clock | simclock | A wake fires once at its due time; a replacement for the same scope cancels the earlier; an unsynced wall clock delays firing |
| blobs | simfs with a crash at every write point | After any crash a hash names either the whole blob or nothing; parts assemble in order; an unknown stream's staging file is removed at start; `blob.want` answers present or missing; the window shows exactly the stored bytes |
| secrets | simfs | Every text of today's `app_credentials_test`; `take`, `drop`, `forget`; a value is never written to any port |
| console | a capture sink | One line per event, the stream as asked, a line cut at 1,024 bytes |

### 8.2 Pure modules and libraries

Every module is tested in the one shape: feed events with a given state, compare the emitted bytes. Every fold is
tested by folding a recorded sequence twice and comparing states. The libraries have their own unit tests; `argtab`,
`render`, `cred` and `edge/access` have conformance tests against the code they replace (`peopletool_args.c`, the
tool texts, `icash_sign`, `app_check_caller`).

### 8.3 The whole path in simulation

`lib/sim/hostsim` composes the real core, the real drivers and the generic modules with fakes at the seams:
`simclock`, `simfs` for the raw event file and the blob directory, an in-memory `plis_sys_t` whose connections are
driven by scripted MCP clients, and a scripted HTTPS transport. `simhost` schedules the clients and the host loop
with a seed; `simrng` chooses partial reads, resets and delays from the seed. A run records the raw event file and
every byte each client received, so a failing seed replays exactly.

Fuzz targets (`c_fuzz`), one per parser or input boundary:

| Target | Input |
|---|---|
| `edge_access_fuzz` | arbitrary bytes in arbitrary read sizes; asserts the token never appears in the kept bytes or the block, and that re-parsing the kept bytes gives the same method, target and allowlisted values |
| `http_module_fuzz` | arbitrary `sock.received` payloads |
| `mcp_route_fuzz` | arbitrary bodies and header values over a fixed table |
| `argtab_fuzz` | arbitrary argument JSON against arbitrary valid field tables, and arbitrary wire bytes to `argtab_wire_check` |
| `render_fuzz` | arbitrary rows tails |
| `cred_fill_fuzz`, `cred_take_fuzz` | arbitrary templates; arbitrary bodies with capture rules (no captured value remains in the body) |
| `endpoints_fold_fuzz` | arbitrary `declare.row` payloads |
| `caller_admit_fuzz` | arbitrary caller blocks |
| `credfile_fuzz` | arbitrary credentials files (refusal texts never contain value bytes) |

### 8.4 Crash and duplicate simulation of an outgoing call

The scripted HTTPS transport counts every exchange by its `call` (the `outcall.go` sequence number). Scenarios, each
over many seeds:

| Scenario | Check |
|---|---|
| Crash at every write point of the raw event file during a whole call, restart, run to quiescence | Each `call` value reached the transport at most once; a non-idempotent call in flight at the crash ends `UNKNOWN` and is never sent again; an idempotent one is sent again only as a new attempt with a new `call` value |
| The driver's result pushed twice | The second is stored and changes nothing: no second `outcall.result`, no second set of commands |
| The result dropped | `LOST` after budget plus 5 s; a late answer is stored and ignored |
| Crash between the result's push and its sync | After restart the call is in flight with no stored result: as the first row |
| Replay of the whole file | Folds give the same state; no driver runs; the transport count does not change |

## 9. The phase 2 exit check

Exit check of `plan/wave5.md` section 4: "the sample application serves a declared tool over MCP in simulation, end
to end, with no hand-written tool code". The sample application is runtime.md's two-system sample; T557 adds a
Front system made only of the generic modules of this file, and gives the sample's counter subsystem a declaration
table with two tools (`add_count`, a write, and `show_count`, a read) in one family `counter`, a field table each, and
a view, plus a minimal directory (every well-formed email gets the next person number). The tests, all in
`systems/sample/front/tests`, run on `lib/sim/hostsim`:

| Test | Passes when |
|---|---|
| `sample_lists_the_declared_tool` | `tools/list` in both eras answers 200 with exactly one tool `counter`, whose description, merged schema and annotations equal what `lib/fmt/mcp` renders from the same rows through `mcp_handle` (a golden file) |
| `sample_calls_the_declared_tool` | `tools/call counter {"action":"add","amount":3}` answers 200 with the view's text; a following `show` answers the new total |
| `sample_argument_errors_come_from_the_field_table` | a missing, a wrongly typed and an unknown argument each answer the table's text with `isError` true, and no request reaches the counter |
| `sample_stores_the_whole_chain` | the raw event file holds, in order and linked by `cause` within each system, `sock.received`, `mcp.received`, `mcp.call`, `call.request`, the typed request, the answer, `reply.rows`, `mcp.answer`, `sock.send`, `sock.closed`; no event contains the invented token |
| `sample_restart_does_not_redeclare` | a second start writes `host.started` and `setting.values` and no `declare.row`; a changed description writes exactly one |
| `sample_replay_rebuilds_the_table` | after restart every Front and counter selector equals the state before |
| `sample_crash_at_every_write_point` | for every write point of one call: after restart the client got either the full answer or none, the counter changed at most once, and the next call works |
| `sample_unknown_caller_is_added_then_served` | a first call with a new email parks, the directory adds the caller, and the call is answered |
| `sample_has_no_tool_code` | the sample's subsystem targets depend only on the contract header, `lib/view/declare`, `lib/view/rows` and their own catalog: no `lib/fmt/mcp`, `jdom`, `jsonrpc`, `httpsrv` or `argtab` (checked on the build graph) |

## 10. Tasks

Each task is one module, in its own worktree, with the tests named. "Opus" marks the tasks that need the stronger
model. Runtime tasks are named by what they deliver, since runtime.md numbers them.

| Id | Paths | Depends on | Tests by behaviour | Done when | Model |
|---|---|---|---|---|---|
| T530 | `lib/view/render` | none | renders each tag; a malformed tail renders nothing; length equals bytes written; fuzz | all pass in both modes | Sonnet |
| T531 | `lib/view/rows` | contract header (runtime), T530 | each builder call encodes as specified; counting and writing give the same bytes; `reply_emit` reserves exactly and refuses an overflow | as above, with a recording `ev_out` | Sonnet |
| T532 | `lib/fmt/argtab` | none | the check order of section 4.9; every `peopletool_args_test` case reproduced from tables; `UTF8_LINE` and `EMAIL` equal `people_name_ok` and `people_email_ok` on fuzz input; wire check; fuzz | the people tables reproduce every argument text | Opus |
| T533 | `lib/view/declare`, `lib/fmt/hmac` (adds `sha256_bytes`) | T532 | `declare_table_check` finds each problem; wire round trip through `argtab`; equal rows give equal hashes, any change a different one | as above | Sonnet |
| T534 | `lib/fmt/mcp` | none | `mcp_route` answers every non-call exactly as `mcp_handle` (the existing tests run through both); a call returns the tool indices, stripped arguments, id and era; `mcp_answer_text` equals today's result bytes; fuzz | old tests unchanged and passing | Opus |
| T535 | `lib/edge/tokencheck`, `lib/fmt/keywire`, `lib/fmt/tokenverdict`, the BUCK files of their old dependents | none | the moved modules' existing tests, unchanged; old dependents build | the old app's tests pass unchanged | Sonnet |
| T536 | `lib/view/caller` | T535 | every row of the access table in `app/README.md` (enforce and log) gives today's decision and text; reserved email; fuzz | as above | Sonnet |
| T537 | `lib/edge/access` | T535, T536, T540 (secrets API only) | framing equals `httpsrv_parse`'s; the token and every non-allowlisted header are gone; canonical re-parse equals; the block for each token in `app/tests/accessfx.c`; the token bytes are zero after the call; 413 and 431 at the new limits; fuzz | as above | Opus |
| T538 | `lib/fmt/cred` | none | each segment kind; `icash_sign` reproduced from a template; a missing secret; capture masks every captured value and stores it; fuzz | as above | Opus |
| T539 | `lib/fmt/credfile`, `systems/club/root/app/src/credentials.c` | none | every text of `app_credentials_test`; the app's tests unchanged | the app calls the library; no test changed | Sonnet |
| T540 | `lib/drv/secrets` | T539 | section 8.1 row | as above | Sonnet |
| T541 | `lib/drv/loop` | contract header (runtime) | bindings dispatch; unbound counted; wait is the least idle time; turn order | as above | Sonnet |
| T542 | `lib/drv/socket` | T541 | section 8.1 row | as above | Opus |
| T543 | `lib/drv/https` | T541, T538, T540, T545 | section 8.1 row | as above | Opus |
| T544 | `lib/drv/clock` | T541 | section 8.1 row | as above | Sonnet |
| T545 | `lib/drv/blobs` | T541 | section 8.1 row, with simfs crash points | as above | Sonnet |
| T546 | `lib/drv/console` | T541 | section 8.1 row | as above | Sonnet |
| T547 | `lib/mod/timer` | core (runtime) | earliest armed; fired once; cancel; re-arm on start; overdue on start fires at once; fold replay | as above | Sonnet |
| T548 | `lib/mod/declare` | core, constant selectors (runtime), T533 | first start declares all; unchanged start declares none; one change declares one; a removed row is withdrawn | as above | Sonnet |
| T549 | `lib/mod/unwrap` | core, T533 | addressed and valid gives the typed event; another scope gives nothing; wrong kind or length gives an error `reply.rows` | as above | Sonnet |
| T550 | `lib/mod/endpoints` | core, T533 | folds every row kind; withdraw; generation counts changes; the structural check finds each problem of `famvalid.c`; fuzz | as above | Sonnet |
| T551 | `lib/mod/http` | core, T536, T542 (the `sock_*` structs) | every rule of `route/README.md` in order, byte for byte; 503 on time 0; 403 on forged; parts written with correct `Content-Length`; fuzz | `route_test` cases reproduced | Sonnet |
| T552 | `lib/mod/mcpserve` | core, T534, T550, T547, T530, T531 | every `lib/fmt/mcp` test case through events; pending fold; reply rendering; 10 s timeout; dropped on `sock.closed`; `mcp.checked` | the app's `tools/list` bytes reproduced from declaration rows of all 15 families | Opus |
| T553 | `lib/mod/mcpcall` | core, T532, T536, T531, T550 | every `admit` text of `app/README.md` "The caller"; known caller; parked and resumed; refused; argument errors from tables; `call.request` bytes | as above | Opus |
| T554 | `lib/mod/access` | core, T536 | the line forms and the limiter of `app_access_log_test`; no token, email or claim byte in any line; trigger on `NO_KEYS` and `KID_UNKNOWN`; key store fold | as above | Sonnet |
| T555 | `lib/mod/outcall` | core, T547 | one in flight per service; `LIMITED`; budgets 0 / 1,234 / 15,000 / 15,001; retry only when idempotent; back-off and `Retry-After`; `LOST`; `UNKNOWN` after start; duplicate result ignored | as above | Opus |
| T556 | `lib/sim/hostsim` | T541 to T546, core | its own tests: a scripted client gets a scripted answer through a stub module; crash points enumerate; seeds repeat | as above | Opus |
| T557 | `systems/sample/front`, `systems/sample/root/sampled` | every task above, the phase 1 sample | section 9 and section 8.4 | phase 2 exit check passes on the integration branch | Opus |

Order with at most four at once and no shared paths: T530, T532, T534, T538 first (no runtime dependency); then
T535, T539, T533, T531; then T536, T540, T541 and the drivers; the modules as the core lands; T556 and T557 last.

## 11. Open questions for the lead

| # | Question | Recommendation |
|---|---|---|
| Q1 | May a handler get scratch memory (A2)? HTTP, MCP and argument parsing need an arena for `jdom`; the contract gives a module no writable memory and the frame limit is 512 bytes | Yes: `ev_scratch(out, &bytes)` in the contract header, sized by a per-module declared budget, zeroed after each call, never stored. One host-wide area of the largest budget (about 1.5 MB). Without it, the MCP and argument modules must be rewritten on pull parsing with spans (about 800 more lines and new parser code) |
| Q2 | May one library-defined entry (driver events, `call.request`, `reply.rows`, declarations, timer and outcall events) appear in many subsystems' catalogs (A7)? | Yes: identity is the layout hash, so the same entry is the same everywhere; each catalog lists it at its own index |
| Q3 | How does `call.request` reach the declaring system? | Put it on every Front-to-system link and let each `unwrap` ignore envelopes for other scopes; addressed delivery can come with links between machines |
| Q4 | Constant selectors (A8) for declaration tables? | Yes. The fallback is a ten-line wrapper module per subsystem that calls a declare library with its table, which the gate would see as hand-written code |
| Q5 | Does `push` return the input's sequence number (A3), and is an unsynced input stamped 0 (A6)? | Yes to both; the first names connections, the second keeps the 503 decision in pure code |
| Q6 | How does a module read a blob (A9)? | Through the view, for blobs the module was told are ready (`blob.ready` or `https.answered` with `in_blob`), backed by `blobs_window` |
| Q7 | Edge libraries are a new kind: pure code that only drivers call and that may depend on `lib/io` (`rs256`). Does G2's scope file get a row for `lib/edge/**`? | Yes: imports like a library plus the `lib/io` modules it names; callable only from drivers |
| Q8 | Are the client-visible differences of section 1.1 acceptable (60 KiB body, 256-byte call id, 500 after 10 s)? | Yes; none is reached by today's clients and each keeps one request in one event |

What this file could not settle: the module scratch (Q1) and blob reads (Q6) are runtime contract changes, and the
exact rules of argument types beyond text, integers and booleans wait for inventory.md's measured list of argument
formats.
