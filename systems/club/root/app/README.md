# app: the club application over ports

The composition of the club calendar: the event wiring, the runtime (`lib/rt/rx`), the durable log
(`lib/rt/dlog`), the calendar fold and import reactor (`systems/club/calendar/cal`), the MCP tool
(`systems/club/calendar/caltool`) and the HTTP rules (`systems/club/root/route`). Everything but real I/O: the
directory is a `ports_kfs_t` and the wall clock a `ports_wall_t`, so the tests run on `lib/sim/simfs` and
`lib/sim/simclock`.

## Memory

`app_t` holds all the memory of the application: 1,974,016 bytes on LP64. No allocation; the struct holds
pointers into itself, so it must not be moved after `app_open`. Only the binary's main file declares one
(`static`); tests declare their own.

| Part | Bytes |
|---|---|
| MCP scratch arena (`APP_ARENA_CAP`: the parsed request, schemas) | 1,048,576 |
| response buffer (`APP_OUTBOX_CAP`) and response body (`APP_BODY_CAP`) | 263,168 + 262,144 |
| three calendar slices: the live one, the undo copy, the runtime's scratch | 3 x about 81 KiB |
| request buffer (`APP_INBOX_CAP` = 2 x 8 KiB + 64 KiB) | 81,920 |
| tool text (`APP_TEXT_CAP`) | 32,768 |
| file and log I/O (`APP_IO_BYTES`, whole 96- and 104-byte records) | 24,960 |
| runtime, log ring of 64 events, request view, rest | the remainder |

## Event wiring

Types `cal_types`; fold `cal_fold` on slice 0 over the six facts; reactor `cal_import_react`, rank 1, over the
five commands, reading slice 0, emitting the six facts, `max_emit` 1. `rxwire_validate` checks it on every
`app_open` (`APP_E_WIRING` otherwise). Queue capacity 1 (one input per step), log ring 64 (the runtime's own
in-memory log; the durable log is the `dlog`).

## app_open

Validates the wiring, starts the runtime with an empty calendar, then opens the log `club.dlog`
(`app_log_name`) in the directory with `dlog_open` (first sequence number 1; created when missing). Every stored
event is pushed through the runtime, so the fold rebuilds the slice. A stored event that makes the runtime emit
anything (a command in the log) or report a fault stops the replay: `APP_E_REPLAY`. `replayed` gets the number
of events replayed and the bytes of a torn tail that `dlog_open` cut. The origin views (at most
`APP_ORIGINS_MAX`, each non-empty) are kept and must outlive the app.

| Result | When |
|---|---|
| `APP_OK` | open; imports and requests are accepted |
| `APP_E_ARG` | NULL `a` or `replayed`, a port without ops, more than 8 origins, a NULL or empty origin |
| `APP_E_WIRING`, `APP_E_RUNTIME` | the wiring or the runtime refused (a build defect) |
| `APP_E_IO` | the directory failed (`dlog` `DLOG_IO`) |
| `APP_E_CORRUPT` | the log is damaged other than at its tail (`DLOG_CORRUPT`) |
| `APP_E_REPLAY` | a stored event does not replay (above) |

After a failure the app is closed: `app_import` and `app_import_file` return `APP_E_ARG`, `app_serve` answers
`500`. Opening again is allowed at any time and starts from the log.

## Import

`app_import(a, records, len, counts)` takes whole 96-byte `ev_t` records. All of them are checked first: `len`
a multiple of 96 and every type a command (`CAL_PUT_EVENT` .. `CAL_DROP_EVENT`); otherwise `APP_E_FORMAT` and
nothing is imported. Then each command, in order, is pushed and stepped through the runtime; the event it
produces (the calendar emits at most one per command, and only when something changes) is stamped with the
durable sequence number `dlog_next_seq` and appended with `dlog_append`. The runtime numbers its events from 1
on every start, so the root owns the durable sequence. `counts`: `commands` stepped, `facts` appended (every
appended event, `cal.rejected` included), `rejected` the `cal.rejected` among them. Importing the same valid data
again appends nothing; an invalid command is rejected again each time (see `cal`).

`app_import_file(a, name, counts)` does the same for the file `name` in the app's directory, read with
`read_at` in chunks of `APP_IO_BYTES`: the whole file is checked in a first pass, then imported in a second.
`APP_E_NOT_FOUND` for a missing file, `APP_E_NAME` for an invalid kfs name or the log's own name, `APP_E_IO`
for a read failure or a file that changed size, `APP_E_FORMAT` as above.

### A failed append

The slice is copied before each command. If the runtime faults, a command produces more than one event
(`APP_E_RUNTIME`), or the append fails (`APP_E_LOG`), the slice is put back to that copy and the import stops at
that command; `counts` holds what was done before it. So the slice always equals a fold of the events that
`dlog_append` confirmed, which is what a restart replays:

| `dlog` after the failure | Log | Next |
|---|---|---|
| undo succeeded (log stays open) | without the event | a later import retries the command safely |
| undo failed (log closed) | the event, a prefix of it, or nothing after the valid end | every later append is `APP_E_LOG`; the next `app_open` decides: a whole record is replayed, a prefix is cut and reported in `torn_bytes` |

Only in the second row can a restart know one event more than the running app did (the record reached the disk
although the append was reported failed); it never knows less.

## Serve

`app_inbox(a)` is the request buffer, `APP_INBOX_CAP` bytes. The caller appends received bytes to it and calls
`app_serve(a, len, peer_done, wall, reply)` after every read (`peer_done`: the peer finished sending). The
request is parsed with `httpsrv_parse` (body cap `APP_REQUEST_BODY_MAX`, 64 KiB), answered through `route`, and
written to the app's response buffer; `*reply` views it until the next call.

| Result | When | Reply |
|---|---|---|
| `APP_NEED_MORE` | a valid prefix, room left, peer not done | none |
| `APP_ANSWER` | a whole request | the route's reply; the wall clock is read once and its seconds become `caltool_ctx_t.now_utc`; an unsynced wall clock answers `503` |
| `APP_REFUSE` | the parser refused (its status), the buffer is full (`413`), the peer finished mid-request (`400`), the app is not open (`500`) | the status, no body |

Every reply says `Connection: close`. `APP_REFUSE` tells the caller the request was not read to its end, so
unread bytes may still be arriving. The inbox holds the largest request `httpsrv` accepts (8 KiB head, 64 KiB
body, 8 KiB chunk framing), so a full inbox can only be a request at its limits; it is answered like one over
them.

## Layout

- `app.h`: the struct, the limits and the four operations. `src/open.c`: wiring, runtime, replay, server
  identity. `src/import.c`: record checks, the import with undo. `src/serve.c`: parse, route, write.
  `src/internal.h`: `app_step`, shared by replay and import.
- The MCP identity: name `simple-club`, version `0.1.0`, and one sentence of instructions saying it lists the
  upcoming public events of one venue and that every time is in UTC.
- `tests/appfx.c`: simfs, simclock, invented command records and a reader of the tool result.
  `tests/app_import_test.c`: open, import, replay, faults. `tests/app_serve_test.c`: requests over the app.
