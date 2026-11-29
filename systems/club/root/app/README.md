# app: the club application over ports

The composition root of `clubd`: the registry of state modules and tool modules, one runtime over all of them
(`systems/club/base/hub`), the durable log (`lib/rt/dlog`), the caller's identity (`lib/fmt/claims`), the MCP
server with one toolset per tool module (`lib/fmt/mcp`) and the HTTP rules (`systems/club/root/route`). Everything
but real I/O: the directory is a `ports_kfs_t` and the wall clock a `ports_wall_t`, so the tests run on
`lib/sim/simfs` and `lib/sim/simclock`. The contract is `plan/wave2/platform.md` section 4 with the rulings of
`plan/wave2.md` section 11. Ticks, outside calls and import into the running service are the next task.

## Registry (`src/registry.c`)

| Order | State modules | Toolsets |
|---|---|---|
| 0 | `cal_module` | `caltool_toolset` |
| 1 | `people_module` | `peopletool_toolset` |
| 2 | `requests_module` | `synctool_toolset` |
| 3 | `sales_module` | |
| 4 | `forecast_module` | |
| 5 | `catalog_module` | |

No adapters yet: `synctool` is bound with an empty list. Both lists are append-only: the index of a toolset and of
a tool in its table are written into `CLUB_CALLED`, so a new row goes at the end and a retired toolset keeps its row
with `n_tools` 0. A row is one line in `src/registry.c` and one dep in `BUCK`.

## Memory

`app_t` holds all the memory of the application, about 18.6 MB on LP64; no allocation. It holds pointers into
itself, so it must not be moved after `app_open`. Only the binary's main file declares one (`static`).

| Part | Bytes |
|---|---|
| slices (`APP_SLICE_BYTES`; the registered modules use about 10 MB of it, 9 MB of that for feedback) | 16,777,216 |
| MCP scratch arena (`APP_ARENA_CAP`) | 1,048,576 |
| response buffer and response body | 263,168 + 262,144 |
| request buffer (`APP_INBOX_CAP`) | 81,920 |
| tool text (`APP_TEXT_CAP`) | 32,768 |
| pending facts of one input (`APP_BATCH_MAX` = 256 events) and their framing (`APP_BATCH_BYTES`) | 24,576 + 26,624 |
| file and log I/O (`APP_IO_BYTES`) | 24,960 |
| `hub_t` | about 24 KiB |
| tool contexts (`APP_TOOLCTX_BYTES`) | 16,384 |
| JWT scratch (`CLAIMS_SCRATCH_BYTES`) and email (`APP_EMAIL_MAX` + 1) | 12,288 + 255 |

## app_open

1. `hub_open` over the registry into `slices_`; a refusal is `APP_E_HUB`, and `app_hub_refusal` gives the hub's code
   and the name of the module at fault (`none` when no module is).
2. Replay of `club.dlog` (`app_log_name`, created when missing): every record goes to `hub_replay`; anything but
   `HUB_OK` (a command or an unknown type in the log) stops with `APP_E_REPLAY`. Nothing else runs meanwhile.
3. Bind: for each toolset in registry order, `ctx_bytes` rounded up to 64 is carved from `toolctx_` and zeroed, and
   `bind` is called once with the app's environment (the hub's slices, the app's sink, the call record). A NULL
   row, a missing `bind`, a context that does not fit or a `bind` that returns false is `APP_E_BIND`; more than
   `APP_TOOLSETS_MAX` (16) toolsets or `APP_TOOLS_MAX` (64) tools is `APP_E_TOOLS`. `synctool_use_adapters` is
   called for the row that is `&synctool_toolset`.
4. Server `simple-club` `0.2.0`, with instructions that say times are the venue's local time unless a tool says
   otherwise.
5. Self-test: one legacy `tools/list` through `mcp_handle` with the app's buffers must answer 200 (a bad schema, a
   duplicate tool name or a list larger than `APP_BODY_CAP` is `APP_E_TOOLS`).

| Result | When |
|---|---|
| `APP_OK` | open |
| `APP_E_ARG` | NULL `a` or `replayed`, a port without ops, more than 8 origins, a NULL or empty origin |
| `APP_E_HUB`, `APP_E_BIND`, `APP_E_TOOLS` | above |
| `APP_E_IO`, `APP_E_CORRUPT`, `APP_E_REPLAY` | the directory failed, the log is damaged other than at its tail, a record does not replay |

After a failure the app is closed: imports return `APP_E_ARG`, `app_serve` answers `500`. Opening again starts from
the log.

## The caller

Per request the header `Cf-Access-Jwt-Assertion` is read and its payload member `email` taken with `claims_string`;
the email is kept only on `CLAIMS_OK` (at most `APP_EMAIL_MAX` bytes). The signature is not checked yet. For every
`tools/call` (and nothing else) `mcp` calls the app's `admit`:

| Case | Answer (a tool error, HTTP 200, nothing written) |
|---|---|
| no email kept | `Refused: no signed-in caller. This server answers tool calls only for requests that pass its sign-in proxy.` |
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
imports) are one batch per input with `corr` 0. Signals are counted and dropped in this task.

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

## Other functions

`app_slice(a, slice, &bytes)` reads a registered slice by its `CLUB_SLICE_*` id (NULL and 0 when none, or the app is
not open). `app_take_fault(a)` is true once after a hub fault.

## Layout

- `app.h`: the struct, the limits and the operations. `src/registry.c`: the rows. `src/open.c`: hub, replay,
  server, open. `src/bind.c`: toolsets and self-test. `src/caller.c`: the email and `admit`. `src/write.c`:
  pending facts, `CLUB_CALLED`, the sink, the batch append. `src/import.c`, `src/serve.c`.
- Tests: `tests/appfx.c` (simfs, simclock, records, requests, tool results, the log read back), `tests/appjwt.c`
  (unsigned tokens with an invented signature). `app_import_test`, `app_serve_test`, `app_caller_test`,
  `app_write_test`, `app_wave1_log_test` (a log of wave 1 facts replays unchanged and `list_upcoming_events` answers
  byte for byte as the wave 1 tool did) run on the real registry. `app_registry_test` links `tests/appreg.c`, an
  invented registry (people and a tally module, two toolsets) whose rows the tests change to reach every open error,
  a module fault and a call larger than one batch.
