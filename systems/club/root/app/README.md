# app: the club application over ports

The composition root of `clubd`: the registry of state modules and tool modules, one runtime over all of them
(`systems/club/base/hub`), the durable log (`lib/rt/dlog`), the caller's identity (`lib/fmt/claims`), the MCP
server with one toolset per tool module (`lib/fmt/mcp`) and the HTTP rules (`systems/club/root/route`). Everything
but real I/O: the directory is a `ports_kfs_t` and the wall clock a `ports_wall_t`, so the tests run on
`lib/sim/simfs` and `lib/sim/simclock`. The contract is `plan/wave2/platform.md` section 4 with the rulings of
`plan/wave2.md` section 11. Part 2 (`platform.md` section 5) adds ticks, the executor of outside calls behind an
HTTPS port, the credentials file, adapter sessions and the import into the running service. Nothing here does I/O
of its own: the HTTPS client is the port `app_https_t`, the clocks are passed in.

## Registry (`src/registry.c`)

| Order | State modules | Toolsets |
|---|---|---|
| 0 | `cal_module` | `caltool_toolset` |
| 1 | `people_module` | `peopletool_toolset` |
| 2 | `requests_module` | `synctool_toolset` |
| 3 | `sales_module` | `reqtool_toolset` |
| 4 | `forecast_module` | `moneytool_toolset` |
| 5 | `catalog_module` | `postool_toolset` |
| 6 | `resv_module` | `resvtool_toolset` |
| 7 | `shifts_module` | `shifttool_toolset` |
| 8 | `icashsync_module` | `ledgertool_toolset` |
| 9 | `keysync_module` | `alerttool_toolset` |
| 10 | `d1sync_module` | `banktool_toolset` |
| 11 | `ledger_module` | `invtool_toolset` |
| 12 | `alerts_module` | `booktool_toolset` |
| 13 | `cardpay_module` | `closetool_toolset` |
| 14 | `wallet_module` | `labourtool_toolset` |
| 15 | `payreq_module` | |
| 16 | `vivasync_module` | |
| 17 | `invoices_module` | |
| 18 | `monthend_module` | |
| 19 | `bankbook_module` | |
| 20 | `recon_module` | |
| 21 | `fiscal_module` | |
| 22 | `monthcheck_module` | |
| 23 | `contracts_module` | |

Wave 3 (`plan/wave3.md` section 9, task 10) appended the six state modules from `alerts_module`, the three toolsets
from `alerttool_toolset` and the adapter `viva_adapter`, in that order: 18 modules, 12 toolsets with 71 tools, 4
adapters (all of `APP_ADAPTERS_MAX`). Opened in the hub, the real `CLUB_TICK` weighs 18 and `CLUB_SYNC_NOW` 10, within
`RX_EFFECTS_CAP` 32 (ruling 7).

Wave 4 registry round 1 (`plan/wave4.md` section 16, row 10.1) appended `monthend_module`, then `bankbook_module`
(its reactor reads `MONTHEND_SLICE`, so `monthend` comes first, as the wiring rule of `hub_meaning.c` requires), and
`booktool_toolset` as the family `books` with its four submit and list actions (`accounts`, `set_account`,
`submit_statement`, `submit_lines`): 20 modules, 13 toolsets and families with 75 tools. `APP_TOOLS_MAX` went from 96
to 128 for the 99 tools of the whole wave. With only these actions `books` is a write family that is neither
destructive nor idempotent; it becomes destructive when `unmatch` and `void` arrive. The tick weight is unchanged (18).
When `booktool` grew its six matching actions (tools 4 to 9), the family took them in the same round: `lines`,
`suggest`, `apply_suggestions`, `match`, `unmatch` and `void`, so `books` has 10 actions, the 13 toolsets hold 81 tools
and `books` is destructive. The family layer refuses a toolset whose tools are not all reached by exactly one action,
so a toolset that adds tools without its family rows makes `app_open` fail with `APP_E_TOOLS`.
The slices of the 20 modules take 21,015,232 bytes (about 20.0 MiB) of `APP_SLICE_BYTES` (32 MiB): `bankbook`
3,736,736 and `monthend` 182,800.

Wave 4 registry round 2 (row 10.2) appended `recon_module` (its reactor reads `bankbook`, `ledger`, `invoices`,
`payreq` and `monthend`), `fiscal_module` (reads `monthend`), then `monthcheck_module` (no slice; its tick watch reads
`recon` and `fiscal` among eleven slices, so it comes after both), and `closetool_toolset` as the family `monthend`
with the eleven actions of `plan/wave4.md` section 11 (`status`, `confirm`, `devices`, `set_device`,
`submit_fiscal_report`, `fiscal`, `set_supplier_class`, `pnl`, `export`, `close`, `reopen`): 23 modules, 14 toolsets
and families with 92 tools. `monthend` is destructive (`reopen`) and not idempotent; its description was 1,827 bytes
and its merged schema 7,040 (both shortened in round 3). Its argument names shared with `books` (`month`, `note`,
`reason`, `kind`, `offset` and others) differ in shape there, which is allowed: each family merges only its own
actions. The monthcheck watch adds 2 to the tick (one raise of weight 1), so `CLUB_TICK` weighs 20. The slices of the
23 modules take 24,335,616 bytes (about 23.2 MiB) of the 32 MiB: `recon` 3,245,984 and `fiscal` 74,320 added. The tool
contexts take 396,992 bytes of `APP_TOOLCTX_BYTES` (`closetool` 4,688). `tools/list` is 60,958 bytes (2025-11-25 era).

Wave 4 registry round 3 (row 10.3) appended `contracts_module` (its reactor reads `contracts`, `shifts` and `people`,
its watch also `cal`, `sales` and `notify`, all registered earlier; it never reads `fiscal`) and `labourtool_toolset`
as the family `labour` with the seven actions of `plan/wave4.md` section 11 (`contracts`, `set_contract`, `set_role`,
`report`, `coverage`, `approve_schedule`, `export`): 24 modules, 15 toolsets and families with 99 tools. `labour` is a
write family, neither destructive nor idempotent. Registered with the round 2 texts, `tools/list` grew to 65,858
bytes, over the 64 KiB of `plan/wave3/families.md` section 4.4 (4); the summaries, action lines and property
descriptions of `books`, `monthend` and `labour` were shortened (`plan/wave4.md` section 11 and the three contracts)
to 61,272 bytes in all: `books` 8,407 bytes, `monthend` 7,241 and `labour` 4,188 in the list (descriptions 1,588,
1,575 and 1,117 bytes). The contracts watch adds 2 to the tick, so `CLUB_TICK` weighs 22. The slices of the 24 modules
take 24,620,480 bytes (about 23.5 MiB) of the 32 MiB (`contracts` 284,848). The tool contexts take 419,264 bytes of
`APP_TOOLCTX_BYTES` (`labourtool` 22,256).

| Order | Adapters |
|---|---|
| 0 | `icash_adapter` (`pos`, id 1, session 304 bytes) |
| 1 | `access_adapter` (`access`, id 3, session 2,640 bytes: the proxy's key store) |
| 2 | `d1_adapter` (`website`, id 2, session 712 bytes: the brand table of `D1_BRAND_*`) |
| 3 | `viva_adapter` (`viva`, id 4, session 4,192 bytes) |

Without its `ICASH_*` keys `icash` makes no call: its `build` refuses, the root answers `REFUSED` with status 0 and no
exchange, `icashsync` reads that as "not configured" and asks again after 900 s, and `get_sync_status` says `not
configured`. Without all four of `D1_ACCOUNT`, `D1_DATABASE`, `D1_TOKEN` and `D1_MANAGE_KEY` (or with one that breaks
its rule) `d1` makes no call either: the first tick asks for the reservation pull, its `build` refuses, `d1sync` marks
itself not configured and asks nothing more until a `sync_now` that names it (`d1.md` 8.5), so it costs one refused
build after each start, not one per period. With them the first exchange is the reservation pull from the start of the
table, followed in the same turn by the event, series and missing-id pulls. Without `VIVA_MERCHANT_ID` and
`VIVA_API_KEY` `viva` makes no call: its `build` refuses, `vivasync` marks itself not configured (not a failure: no
failing streak, no notification) and asks again after 900 s; with them its first exchange reads the wallets. Without
`VIVA_ACCOUNT_CLIENT_ID` and `VIVA_ACCOUNT_CLIENT_SECRET` the wallet's own transactions are never asked for.

All three lists are append-only (ruling 18): the index of a toolset and of a tool in its table are written into
`CLUB_CALLED`, so a new row goes at the end and a retired toolset keeps its row with `n_tools` 0. A row is one line
in `src/registry.c` and one dep in `BUCK`.

`src/registry.c` also declares the families (`app_families`, `app_n_families`; `plan/wave3/families.md` section 5):
the server lists one tool per toolset, `calendar`, `people`, `sync`, `feedback`, `money`, `pos`, `reservations`,
`shifts`, `cash`, `notifications`, `bank`, `invoices`, `books`, `monthend`, `labour`, each taking `action` plus that
action's arguments, and each
action runs one tool of its toolset unchanged. `admit` still gets the indices of that tool, so `CLUB_CALLED` holds the
same toolset and tool as before. The family order is not in the log. Every tool must be the tool of exactly one
action, or the server refuses to start (`APP_E_TOOLS` from the self-test). A test registry declares `app_families`
NULL and `app_n_families` 0: its tools are then listed and called by their own names.

## Memory

`app_t` holds all the memory of the application, 37,588,224 bytes on LP64 (measured after wave 4 round 2;
`APP_SLICE_BYTES` went from 16 to 32 MiB, ruling 8); no allocation. It holds pointers into
itself, so it must not be moved after `app_open`. Only the binary's main file declares one (`static`).

| Part | Bytes |
|---|---|
| slices (`APP_SLICE_BYTES`; the 24 registered modules use 24,620,480 bytes of it, `hub_memory_bytes`) | 33,554,432 |
| MCP scratch arena (`APP_ARENA_CAP`), also the arena of `parse` | 1,048,576 |
| answer body of one outside call (`APP_NET_BODY_BYTES`) | 1,048,576 |
| adapter sessions (`APP_SESSION_BYTES`; the four registered adapters use 320 + 2,688 + 768 + 4,224 = 8,000 of it) | 65,536 |
| credentials (`APP_CREDENTIALS_BYTES`) and their index | 16,384 + 384 |
| request scratch of `build` (`APP_NET_REQUEST_BYTES`) | 16,384 |
| import request and result line | 128 + 320 |
| response buffer and response body | 263,168 + 262,144 |
| request buffer (`APP_INBOX_CAP`) | 81,920 |
| tool text (`APP_TEXT_CAP`) | 32,768 |
| pending facts of one input (`APP_BATCH_MAX` = 256 events) and their framing (`APP_BATCH_BYTES`) | 24,576 + 26,624 |
| file and log I/O (`APP_IO_BYTES`) | 24,960 |
| `hub_t` | about 24 KiB |
| tool contexts (`APP_TOOLCTX_BYTES`, ruling 35) | 1,048,576 |
| token check scratch (`TOKENCHECK_SCRATCH_BYTES`: claims, signature, RSA work; also the claims scratch of log mode) and email (`APP_EMAIL_MAX` + 1) | 37,376 + 255 |
| `tokencheck_result_t`, copies of `ACCESS_ISSUER`, `ACCESS_AUDIENCE` and `ACCESS_READER_CLIENT_ID`, one log line (`APP_ACCESS_LINE_MAX`) | 536 + 261 + 128 + 129 + 768 |

## app_open

1. `hub_open` over the registry into `slices_`; a refusal is `APP_E_HUB`, and `app_hub_refusal` gives the hub's code
   and the name of the module at fault (`none` when no module is). Then the adapters are checked and their sessions
   carved (below); the executor queue starts empty. Then the access configuration (below): `APP_E_ACCESS`.
2. Replay of `club.dlog` (`app_log_name`, created when missing): every record goes to `hub_replay`; anything but
   `HUB_OK` (a command or an unknown type in the log) stops with `APP_E_REPLAY`. Nothing else runs meanwhile.
3. Bind: for each toolset in registry order, `ctx_bytes` rounded up to 64 is carved from `toolctx_` and zeroed, and
   `bind` is called once with the app's environment (the hub's slices, the app's sink, the call record). A NULL
   row, a missing `bind`, a context that does not fit or a `bind` that returns false is `APP_E_BIND`; more than
   `APP_TOOLSETS_MAX` (16) toolsets or families, or `APP_TOOLS_MAX` (128) tools, is `APP_E_TOOLS`. `synctool_use_adapters` is
   called for the row that is `&synctool_toolset`.
4. Server `simple-club` `0.2.0`, with the families of the registry and instructions that name the areas (events,
   people, staff, money, point of sale, bank, supplier invoices, notifications), say each tool takes an action and
   that times are the venue's local time unless a tool says otherwise.
5. Self-test: one legacy `tools/list` through `mcp_handle` with the app's buffers must answer 200 (a bad schema, a
   duplicate tool name or a list larger than `APP_BODY_CAP` is `APP_E_TOOLS`).
6. When the wall clock set with `app_use_clocks` is synced, `KEYSYNC_WANTED {now, START}` is pushed once through the
   hub (access.md 4.6); otherwise it is pushed by the first `app_tick`, before that tick. Never during replay.

| Result | When |
|---|---|
| `APP_OK` | open |
| `APP_E_ARG` | NULL `a` or `replayed`, a port without ops, more than 8 origins, a NULL or empty origin |
| `APP_E_HUB`, `APP_E_BIND`, `APP_E_TOOLS` | above |
| `APP_E_ADAPTERS` | more than `APP_ADAPTERS_MAX` (4) adapters, a NULL row, two with one id, a NULL `name`, `build`, `parse` or `status`, a `sync_slice` no fold writes, or sessions that do not fit `APP_SESSION_BYTES` together |
| `APP_E_ACCESS` | a missing or invalid `ACCESS_*` key, or a registry without `keysync_module` and `access_adapter`; `app_access_problem` says which |
| `APP_E_IO`, `APP_E_CORRUPT`, `APP_E_REPLAY` | the directory failed, the log is damaged other than at its tail, a record does not replay |

After a failure the app is closed: imports return `APP_E_ARG`, `app_serve` answers `500`. Opening again starts from
the log.

## The access check (`plan/wave2/access.md` sections 3 to 5)

Configuration, read from the credentials file at `app_open` and copied into `app_t` (so a later
`app_forget_credentials` does not change the check):

| Key | Value | Absent | `app_access_problem_text` when refused |
|---|---|---|---|
| `ACCESS_ISSUER` | `https://` and a host (`keywire_issuer_host`) | refused | `the credentials file lacks ACCESS_ISSUER` / `ACCESS_ISSUER must be https:// followed by a host name` |
| `ACCESS_AUDIENCE` | 1..128 bytes of 0x21..0x7E | refused | `the credentials file lacks ACCESS_AUDIENCE` / `ACCESS_AUDIENCE must be 1 to 128 printable ASCII characters` |
| `ACCESS_MODE` | exactly `log` or `enforce` | `enforce` | `ACCESS_MODE must be log or enforce` |
| `ACCESS_READER_CLIENT_ID` | 1..128 bytes of 0x21..0x7E: the client id of the invoice reader's service token | no service token is a caller | `ACCESS_READER_CLIENT_ID must be 1 to 128 printable ASCII characters` |

The keys are checked in this order, then the registry (`the access adapter is not registered`). The texts never
hold a value; `clubd` prints them after `clubd: ` and exits 1. Without any credentials file `app_open` is
`APP_E_ACCESS` with `the credentials file lacks ACCESS_ISSUER`: the service fails closed (access.md departure 4).

Per request, before routing, when the header `Cf-Access-Jwt-Assertion` is present: `tokencheck_run` over the access
adapter's key store (`keywire_store` of its session, the one session the root reads), the request's wall seconds,
the configuration and `check_`. The RSA check never runs while an exchange is open: a request served while
`app_net_turn` is inside the port (only a reentrant port could do that) gets the verdict `internal` without a check.
A verdict `no_keys` or `kid_unknown` pushes `KEYSYNC_WANTED {now, NO_KEYS or UNKNOWN_KEY}` through the hub; the
reactor starts at most one fetch a minute (and per back-off while the proxy fails) and nothing reaches the log.
Then one log line (below), then by mode:

| Class of the verdict | `enforce` | `log` |
|---|---|---|
| no header | no caller | as before: no caller |
| `PASS`, email identity | caller = the verified `email`; an email equal to `invoice-reader@service.invalid` (ASCII case ignored): no caller, `admit`: `Refused: this sign-in email is reserved for a service.` | as before: the unchecked `email` claim (`claims_string`) |
| `PASS`, service identity | client id byte-equal to `ACCESS_READER_CLIENT_ID`: caller = `invoice-reader@service.invalid`, added if new as the person `Invoice reader`; any other client id or no key: no caller, `admit`: `Refused: this service token is not allowed here.` | as before: no `email` claim, no caller |
| `FORGED` (shape, algorithm, kid form, signature, issuer, audience, time claims' form) | `403`, no body; routing and MCP are not run, for every method | as before |
| `UNCHECKABLE` (no keys, unknown kid, unsynced clock, internal) | no caller, `admit`: `Refused: the server cannot check sign-ins right now. Try again in a minute.` | as before |
| `STALE` (expired, not yet valid, 60 s allowance) | no caller, `admit`: `Refused: the sign-in has expired or is not valid yet. Sign in again, then retry.` | as before |
| `NO_EMAIL` | no caller, `admit`: `Refused: the sign-in carries no usable email address.` | as before |

`initialize`, `server/discover` and `tools/list` are served to every caller but a forged one. The result of the
check (`result_`) and the claims scratch are zeroed after each request; nothing about a token is kept or stored.

### What is logged

Through the port set with `app_use_log` (kept across opens; `clubd` binds it to standard error):

```
clubd: access <log|enforce> verdict=<word> kid=<kid|-> exp_in=<seconds|-> email=<yes|no>[ service=yes] suppressed=<n>
clubd: access keys <ok|failed: <words>> http=<status> keys=<n> skipped=<s> dropped=<d> kids=<kid>,<kid>|-
```

The first, one per request that carried the header, at most `APP_ACCESS_LOG_LINES` (10) per
`APP_ACCESS_LOG_WINDOW_MS` (60,000) of the monotonic clock set with `app_use_clocks` (none set: time 0); the lines
over that are counted and the next line printed carries the count. `kid` is the token's kid when well formed,
`exp_in` is `exp` minus now when `exp` was read, `email=yes` is a verdict `ok` with an email identity, `email=no service=yes` a verdict `ok` with a service token's
client id, `email=no` anything else. The second after every
call of the access adapter, with the outcome words of `synctool`. Never logged: the token or a segment of it, the
email, the client id, any other claim value, `ACCESS_ISSUER`, `ACCESS_AUDIENCE`, `ACCESS_READER_CLIENT_ID`.

The invoice reader (`plan/wave3.md` sections 4 and 10) is an ordinary person: the same `admit`, rights and
`PEOPLE_CAP` refusal; its calls are recorded in `CLUB_CALLED` under its person id like anyone's. An existing person
with the reader email is the reader whatever its current name.

## The caller

For every `tools/call` (and nothing else) `mcp` calls the app's `admit`:

| Case | Answer (a tool error, HTTP 200, nothing written) |
|---|---|
| no email kept, no access refusal | `Refused: no signed-in caller. This server answers tool calls only for requests that pass its sign-in proxy.` |
| no email kept, an access refusal (above) | its text |
| no people module | `Refused: this server has no people list.` |
| unknown email that `people_email_ok` refuses, or that no `people.add` can hold | `Refused: the sign-in email cannot be used here.` |
| unknown email, people list full (`PEOPLE_CAP`) | `Refused: the caller could not be added to the people list, because it is full.` |
| unknown email, the add did not give a person | `Refused: the caller could not be added to the people list.` |

An unknown usable email is added first with `people.add` (name: the bytes before the last `@`), appended with
`corr` 0 and no `CLUB_CALLED`. Then `call = {person, wall seconds of the request}` and the tool runs.

## Writes

Tools submit through the app's sink, which wraps `hub_sink` and refuses once the app is dead. The facts of one tool
call are collected and appended with one `dlog_append_batch` (one sync) after the tool returns and before the answer
leaves: first `CLUB_CALLED {person, toolset, tool, now_utc}` with `corr` = its own `seq`, then every fact in emission
order with that `corr`. A call that produces no fact writes nothing. A call with more than `APP_BATCH_MAX` records is
written in several batches, all with the one `CLUB_CALLED` and `corr`. Facts outside a tool call (the caller's add,
imports) are one batch per input with `corr` 0. Signals go to the executor (below).

A failed append (or a closed log) marks the app dead: the sink answers `CLUB_SUBMIT_FAILED`, `app_serve` answers
`APP_STOP` with `500`, no body and `Connection: close` (also for every later request), and every import answers
`APP_E_LOG`. The slices may hold facts the log does not, so only a restart (a replay) may continue. A hub fault (a
module emitted more than it declared) is not a log failure: its facts are appended, the tool gets
`CLUB_SUBMIT_FAILED`, and `app_take_fault` is true once afterwards.

## Import

`app_import(a, records, len, counts)` and `app_import_file(a, name, counts)` check every 96-byte record first: a
type that is a hub row of class `EV_EPHEMERAL` outside the root ids `0x0F00..0x0FFF`; anything else is
`APP_E_FORMAT` and nothing is imported. Then each command runs through the hub and its facts are appended as one
batch with `corr` 0. `counts`: `commands` run, `facts` appended, `rejected` the appended facts whose type name ends in
`.rejected`. `APP_E_LOG` when an append failed (the app is dead), `APP_E_RUNTIME` when a module faulted (its facts are
appended). The file is read in chunks of `APP_IO_BYTES`; `APP_E_NOT_FOUND`, `APP_E_NAME` (also the log's own name)
and `APP_E_IO` as before.

## Serve

`app_inbox(a)` is the request buffer, `APP_INBOX_CAP` bytes; `app_serve(a, len, peer_done, wall, reply)` after every
read:

| Result | When | Reply |
|---|---|---|
| `APP_NEED_MORE` | a valid prefix, room left, peer not done | none |
| `APP_ANSWER` | a whole request | the route's reply; an unsynced wall clock answers `503` |
| `APP_REFUSE` | the parser refused (its status), the buffer is full (`413`), the peer finished mid-request (`400`), the app is not open (`500`) | the status, no body |
| `APP_STOP` | the app is dead (above) | `500`, no body |

Every reply says `Connection: close`.

## Ticks

`app_tick(a, now_utc, mono_ms)` runs one `CLUB_TICK {now_utc, mono_ms}` through the hub with the plain output (facts
`corr` 0). `APP_E_LOG` when the app is dead or the append failed, `APP_E_ARG` when not open or inside a tool call
(a tool cannot reach it anyway: ticks run only between requests, ruling 8). The schedule is `clubd`'s: the first
turn after open, then every `APP_TICK_MS` (1,000) from the last periodic tick, one more after a request for which
`app_wrote(a)` is true (a `CLUB_CALLED` was written; it does not move the schedule), and none while the wall clock is
unsynced. One tick fans out to at most 16 events over all reactors: `hub_open` refuses more (`HUB_E_FANOUT`,
ruling 15).

## The executor for `CLUB_NET_WANTED`

The signal callback of every hub output (tool calls, imports, ticks, adapter commands) queues each `CLUB_NET_WANTED`
in a FIFO of `APP_ADAPTERS_MAX` (4). Every other signal is ignored (ruling 26). A call for an adapter id not in the
registry, for an adapter that already has one queued or in flight, or that does not fit, is refused: it is answered
`CLUB_NET_DONE {call, op, adapter, CLUB_NET_LIMITED, status 0, commands 0, now_utc}` at the start of the next
`app_net_turn` (queue of `APP_NET_REFUSALS_MAX` = 8; one beyond that is dropped), and `app_take_second_call` gives its
adapter id once (for the line `clubd: adapter N asked for a second call`; at most `APP_NOTES_MAX` = 8 kept).

`app_net_turn(a, mono, wall)` first answers the refusals queued so far, then makes at most one exchange, for the
oldest entry:

1. The budget is `deadline_ms` of the signal: 0 means `APP_NET_DEADLINE_DEFAULT_MS` (10,000), above
   `APP_NET_DEADLINE_MAX_MS` it is 15,000. The deadline is `mono` now plus the budget.
2. `build(session, config, slices, wanted, scratch, request)` with `scratch` over `APP_NET_REQUEST_BYTES` (16,384).
   False, or an empty host: outcome `CLUB_NET_REFUSED`, status 0, no exchange.
3. The exchange through the port set with `app_use_https` into `APP_NET_BODY_BYTES` (1 MiB). Without a port: `UNREACHABLE`.
   Right after it the whole scratch and the request views are zeroed (they held the authorization and the body).
4. A transport failure maps as below and `parse` is not called. Otherwise `parse(session, wanted, status, body,
   arena, commands, done.arg)` with the MCP arena (marked before; the bytes it used are zeroed and the arena reset
   after). The answer body is zeroed after `parse`.
5. `commands.command(ctx, cmd)` runs `cmd` through the hub at once, one input with its own batch append and sync,
   `corr` 0. It returns true when the hub ran it (a rejection is a fact, so it counts; a module fault counts), and
   false for NULL, a type in the root range `0x0F00..0x0FFF`, `HUB_E_TYPE`, `HUB_E_KIND` or a dead app. A failed
   append kills the app; every later command is false and no `CLUB_NET_DONE` is pushed.
6. `CLUB_NET_DONE {call, op, adapter, outcome, http_status, retry_after_s, commands, now_utc (0 when unsynced),
   arg}` is pushed through the hub; a sync reactor may then ask for its next call.
7. `APP_E_LOG` when the app died, else `APP_OK`. `app_net_pending(a)` is true while a call or a refusal waits.

| Port result | `CLUB_NET_DONE.outcome` |
|---|---|
| `APP_HTTPS_OK` | what `parse` returns |
| `APP_HTTPS_UNREACHABLE`, `APP_HTTPS_TLS` | `CLUB_NET_UNREACHABLE` |
| `APP_HTTPS_TIMEOUT` | `CLUB_NET_TIMEOUT` |
| `APP_HTTPS_TOO_LARGE` | `CLUB_NET_TOO_LARGE` |
| `APP_HTTPS_BAD_ANSWER` (also a port that reports more than `cap` bytes) | `CLUB_NET_BAD_ANSWER` |
| `APP_HTTPS_REFUSED` (`HTTPSX_E_REQUEST`: a request the client will not send, ruling 23) | `CLUB_NET_REFUSED` |

`retry_after_s` (ruling 27) is the port's `answer.retry_after_s`, the delta-seconds of the answer's `Retry-After`
header as `lib/io/httpsx` reads it (0 when there was none, when it was a date or not a plain integer, or above
86,400 s), cut to 65,535 because the field of `club_net_done_t` has 16 bits; it is 0 for every transport failure, a
refused build and a refusal of the executor. A false `build` is reported as `REFUSED` with status 0, never as
`CLUB_NET_NOT_CONFIGURED`; the sync modules read that as "not configured" (ruling 28).

## The HTTPS port

`app_https_t {ctx, exchange(ctx, request, deadline_ms, body, cap, &answer)}` with `app_https_answer_t {status,
body_len, retry_after_s}` (read only when the result is `APP_HTTPS_OK`), set with
`app_use_https(a, port)` (kept across `app_open`). `clubd` binds `lib/io/httpsx`; the tests bind the scripted fake of
`tests/netfx_https.c`. Whatever the port does, the root never waits longer than the port does: the port is given the
absolute deadline.

## The credentials file

`app_load_credentials(a, dir, name, why)` reads `name` from the `ports_kfs_t` `dir` with one `read_all` into
`APP_CREDENTIALS_BYTES` (16,384) inside `app_t` and parses it in place. It is called before `app_open`, which keeps it;
`app_forget_credentials(a)` wipes it. `app_config(a)` is the `club_config_t` the adapters' `build` gets: `get(ctx,
key)` returns a view of the value inside `app_t`, or `{NULL, 0}` for a missing key or when nothing was loaded.

Lines end with LF (the last may lack it); empty lines and lines starting with `#` are skipped; every other line is
`KEY=VALUE` with KEY 1..64 bytes of `A-Z 0-9 _` starting with a letter and VALUE 1..4096 bytes without NUL, CR or LF;
nothing is trimmed; at most 48 keys. On any refusal `APP_E_CREDENTIALS`, the buffer is wiped (no key is kept) and
`why` gets one of these texts, which name at most a line number and a key, never a value or other bytes of the line:

| Case | `why` |
|---|---|
| missing, unreadable, or not a valid kfs name | `cannot read the credentials file` |
| larger than 16,384 bytes | `the credentials file is larger than 16384 bytes` |
| a CR anywhere, a comment included | `the credentials file is invalid at line N: the line holds a carriage return; lines end with LF alone` |
| not `KEY=VALUE`, or a bad key | `the credentials file is invalid at line N: the line is not KEY=VALUE with KEY of A-Z, 0-9 and _ starting with a letter` |
| empty value | `... at line N: the value of KEY is empty` |
| value over 4,096 bytes | `... at line N: the value of KEY is longer than 4096 bytes` |
| a NUL in the value | `... at line N: the value of KEY holds a NUL byte` |
| a repeated key | `... at line N: the key KEY is given twice` |
| a 49th key | `... at line N: it has more than 48 keys` |

## Adapter sessions

`session_bytes` of each adapter, rounded up to 64, carved from `APP_SESSION_BYTES` (65,536) in registry order and
zeroed at every `app_open`; the root never reads or writes them otherwise, never logs or stores them.

## Import into the running service

`app_import_poll(a, now_ms)` is called once per loop turn. It reads `import.request` (`app_import_request_name`) with
one `read_all` of at most `APP_IMPORT_REQUEST_MAX` (128) bytes; NOT_FOUND is `APP_OK` and nothing else happens.
Otherwise it removes the request first (`APP_E_IO` when that fails: nothing is imported), then:

| Request | Result |
|---|---|
| not `<nonce> <FILE>\n` (nonce: 1..20 decimal digits, no leading zero, not 0; one space; exactly one LF, at the end), or too large | `APP_E_FORMAT`, no result written |
| `nonce > now_ms`, or `now_ms - nonce > APP_IMPORT_WAIT_MS` (300,000): its client has given up or died | `APP_E_STALE`, nothing imported, no result |
| fresh | `app_import_file(FILE)`, then `import.result` (`app_import_result_name`) is replaced (mode 0600) with `<nonce> <line>\n`; `APP_E_LOG` after writing it when an append failed, `APP_E_IO` when the result could not be written, else `APP_OK` |

The line is `app_import_line(rc, counts)`, the line the offline import printed: `imported: commands N, facts appended
M, rejected K`, or `clubd: import stopped: <app_rc_text(rc)> after commands N, facts appended M, rejected K`. The
nonce is the client's monotonic milliseconds; the service compares it with its own monotonic clock (the same
`CLOCK_MONOTONIC` on one host), so a request older than the client's wait, or from before a reboot, is never run.

## Other functions

`app_slice(a, slice, &bytes)` reads a registered slice by its `CLUB_SLICE_*` id (NULL and 0 when none, or the app is
not open). `app_take_fault(a)` is true once after a hub fault. `app_rc_text(rc)` is the words of a result code
(`unknown error` beyond the table).

## Layout

- `app.h`: the struct, the limits and the operations. `src/registry.c`: the rows. `src/open.c`: hub, replay,
  server, open. `src/bind.c`: toolsets and self-test. `src/caller.c`: the unchecked email of log mode and `admit`.
  `src/access.c`: the access configuration, the start push, the per-request check and the trigger.
  `src/accesslog.c`: the log port, the limiter, both log lines and the problem texts. `src/write.c`:
  pending facts, `CLUB_CALLED`, the sink, the batch append. `src/import.c`, `src/serve.c`. `src/tick.c`: ticks and
  `app_wrote`. `src/adapters.c`: adapter checks and sessions. `src/netqueue.c`: the signal callback, refusals and
  notes. `src/netturn.c`: one exchange. `src/credentials.c`: the file and `club_config_t`. `src/importpoll.c`: the
  import request, the result line and `app_rc_text`.
- Tests: `tests/appfx.c` (simfs, simclock, records, requests, tool results, the log read back), `tests/appjwt.c`
  (unsigned tokens with an invented signature). `app_import_test`, `app_serve_test`, `app_caller_test`,
  `app_write_test`, `app_wave1_log_test` (a log of wave 1 facts replays unchanged and `list_upcoming_events` answers
  byte for byte as the wave 1 tool did) run on the real registry. `app_registry_test` links `tests/appreg.c`, an
  invented registry (people and a tally module, two toolsets) whose rows the tests change to reach every open error,
  a module fault and a call larger than one batch.
- Part 2: `tests/netreg.c` is a registry of invented modules and adapters (people, a records module, a probe sync
  module that folds its own signals, and the adapters `pull` (21) and `push` (22) of `tests/netfx_wire.c`), composed
  through the same `app_modules` / `app_adapters` mechanism, so a real adapter is one more row. `tests/netfx_https.c`
  is the scripted HTTPS fake (up to 16 answers; it copies the request, bodies up to 4,095 bytes, remembers where the
  authorization and the body were, advances the fake clock and flags a call beyond the script; after
  `fxn_record_authorization_presence_only(true)` it records only that an authorization was sent and whether it is
  `Bearer `, never its value). The library `:netfx` carries the fixtures for
  `clubd`'s tests too. `app_net_test` (one exchange per turn, request fields, outcome, status, commands and
  `done_arg`, every transport mapping, budgets 0 / 1,234 / 15,000 / 15,001 / 20,000, `LIMITED` for a busy or unknown
  adapter, a false build and an empty host, the zeroed scratch, a failed append inside `parse`, commands the hub
  refuses, 429 and 401 with `retry_after_s` 0, the `Retry-After` of a 429 and a 503 seen by the sync module and cut
to 16 bits, none after a transport failure), `app_net_guard_test` (requests answered before, between and after
  exchanges that time out, are refused, are too large, or whose commands are rejected; a pull of 300 records in three
  pages with 300 syncs and requests in between; nothing runs during replay; no port; an oversized body),
  `app_tick_test`, `app_adapters_test` and `app_too_many_adapters_test` (`tests/netreg5.c`, five rows),
  `app_credentials_test` (every rule, with invented keys and fake values) and `app_import_poll_test` (real registry).
- `app_icash_test` (real registry and the HTTPS fake): without credentials an hour of ticks makes no exchange and
  appends nothing, `get_sync_status` says `not configured`, `sync_now` does not change that; with invented `ICASH_*`
  keys the first exchange is the adapter's own login and a refused login shows in the status.
- `app_d1_test` (real registry and the HTTPS fake, invented `D1_*` keys): without the keys, and without
  `D1_MANAGE_KEY` alone, an hour of ticks makes no exchange, the sync slice shows one refused call, and
  `get_sync_status` says `website: ... not configured`; with them the first exchange is the cold-start reservation
  pull (method, host, path, content type, a bearer authorization, the whole body as `d1.md` 5.1 writes it, the 10 s
  budget), then the event, series and missing-id pulls; a page of two reservations and one event, read by the real
  `parse`, is shown by `get_reservation`, `list_reservations` and `list_upcoming_events`; an `update_reservation`
  reaches the fake as the read of its row, then the guarded `UPDATE ... WHERE id = ? AND status = 'active'` (15 s
  budget), and ends applied; a 401 shows as `the credentials were refused` with no key value in the answer.
- Access (access.md 6.4): `tests/accessfx.c` holds the public 2048- and 4096-bit test moduli as two invented key
  documents and eight tokens signed by `systems/club/access/tokencheck/tests` (copied, never a private key: the
  email tokens `ok_2048`, `ok_4096`, `forged_attacker`, `alg_none`, `email_missing`, and `ok_service` (the reader's
  client id), `ok_service_128` (another), `ok_both`); plus `fxa_doc_reserved` and `fxa_token_reserved_email` (email
  `Invoice-Reader@service.invalid`), signed with one throw-away 2048-bit key (kid `3f6b8d20`, OpenSSL 3.5.5) whose
  private half was deleted when the token was made;
  `tests/accessrun.c` opens an app with a log capture and builds requests. The HTTPS fake answers the key fetch
  (`GET https://club-team.example.net/cdn-cgi/access/certs`) on its own, outside its script, so every scripted test
  keeps its order. `app_access_open_test` (each `APP_E_ACCESS` case, the mode default, the start fetch and its line,
  an unsynced start), `app_access_test` (enforce: a full session with a write recorded under the verified email, 403
  without body on `initialize`, `tools/list` and `tools/call`, the three `admit` texts, expiry edges, an unknown kid
  and the one-a-minute trigger, a withdrawn key, a start without network, no check inside an exchange, replay),
  `app_access_log_test` (log mode answers as before for every verdict, the line forms, no token, email or claim
  bytes in any line, the limiter and `suppressed`), `app_access_reader_test` (the reader's token writes as `Invoice
  reader` in `CLUB_CALLED` and reuses the person, another client id and an absent key are refused with no write, email
  tokens unchanged beside it, the reserved email refused, the three line forms without client id or reader email,
  the key's limits at open), `app_no_access_test` (`tests/noaccessreg.c`: no access adapter).
- Adaptations the start-up rule forced on the older tests: every opened app is given `ACCESS_MODE=log` with an
  invented issuer and audience (`fx_access_log`, `fx_credentials_with_access`); the invented registries
  (`appreg.c`, `netreg.c`, `clubd/tests/loopreg.c`) gain `keysync_module` and `access_adapter`; tests that drive the
  executor set the clocks and let the start fetch finish before their script (`fxn_take_keys`, `clubd_start`); the
  key document names the invented kid of `tests/appjwt.c`, so its unsigned tokens are `signature` (no trigger); counts
  that include the access adapter (registry pins, sessions that fit, probe done counts, printed lines, slices compared
  after replay, which leave out the access slice that a restart starts from zero) follow.
- What registering `d1` changed in the older tests, each value derived from the contracts: `get_sync_status` counts
  `3 outside systems.` and ends with the `website` line (registry order); `sync_now` without `system` names `pos,
  access, website`; the replay test compares 14 slices, the 12 that facts build plus the two sync slices (`icash`
  28, `d1` 32), which no tick reached in that test and which are zero before and after the restart (both are folds
  of signals only); `app_icash_test` counts one more turn in each window, the one refused `d1` build after the start
  (`WEBSITE_REFUSED_BUILDS_UNTIL_SYNC_NOW`), and none after it, since a not-configured `d1` waits for a `sync_now`
  that names it.
- `app_full_registry_test` (real registry and the HTTPS fake): the wave 3 rows sit at the end in the contract order
  (18 modules, 12 toolsets and families, 71 tools, `viva_adapter` last); the whole registry opens through `hub_open`
  within `APP_SLICE_BYTES`; the tick weight (the hub's own rule, recomputed from the module tables) is 18 and
  `CLUB_SYNC_NOW` 10; without `VIVA_*` keys a minute of ticks makes no exchange, no fault and no notification, and the
  status says `viva: ... not configured`; with invented keys the first exchange is `GET www.vivapayments.com
  /api/wallets` with a Basic authorization.
- What registering wave 3 changed in the older tests: `get_sync_status` counts `4 outside systems.` and ends with the
  `viva` line; `sync_now` without `system` names `pos, access, website, viva`; the replay test compares 25 slices (the
  22 that facts build plus the three sync slices, `viva` 48 added); `app_icash_test` counts the refused `viva` builds,
  one at the start and one every 900 s (5 in an hour); the families test and `REGISTERED_FAMILIES` count 12; the
  credentials limit is 48 keys.
- What registering wave 4 round 1 changed: `app_full_registry_test` counts 20 modules, 13 toolsets and families and
  81 tools, checks that `monthend_module`, `bankbook_module` and `booktool_toolset` follow the wave 3 rows, that both
  books slices open in the hub, and that an account added with `books` `set_account` is logged and listed by
  `accounts`; the families test holds 13 families (`books`: 10 actions, destructive, not idempotent) and
  points `list_bank_accounts` to `books` `accounts` and `void_bank_entry` to `books` `void`; the replay test compares 27 slices (24 that facts build, `monthend`
  59 and `bankbook` 56 added); `REGISTERED_FAMILIES` counts 13.
- What registering wave 4 round 2 changed: `app_full_registry_test` counts 23 modules, 14 toolsets and families and
  92 tools, checks that `recon_module`, `fiscal_module`, `monthcheck_module` and `closetool_toolset` come last in that
  order, that the `recon` and `fiscal` slices open in the hub, that the tick weighs 20, and that a device added with
  `monthend` `set_device` is logged and listed by `devices`; the families test holds 14 families (`monthend`: 11
  actions, destructive, not idempotent), points `reopen_month` to `monthend` `reopen` and reads `monthend` `devices`;
  the replay test compares 29 slices (26 that facts build, `recon` 57 and `fiscal` 58 added);
  `REGISTERED_FAMILIES` counts 14.
- What registering wave 4 round 3 changed: `app_full_registry_test` counts 24 modules, 15 toolsets and families and
  99 tools, checks that `contracts_module` and `labourtool_toolset` come last, that the `contracts` slice opens in the
  hub, that the tick weighs 22, and that a contract recorded with `labour` `set_contract` is logged and listed by
  `contracts`; the families test holds 15 families (`labour`: 7 actions, write, neither destructive nor idempotent),
  points `get_labour_report` to `labour` `report`, reads `labour` `contracts` and keeps the whole list under 64 KiB;
  the replay test compares 30 slices (27 that facts build, `contracts` 21 added); `REGISTERED_FAMILIES` counts 15.
