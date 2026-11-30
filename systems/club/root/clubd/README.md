# clubd: the club server

The binary of the club system and its library `:server` (`clubd.h`): the pure parser of the command line, the loop
of `clubd serve` over a listener, clocks and the app, and the client of `clubd import`. `src/main.c` binds the real
ports (`lib/io/posix_fs`, `lib/io/posix_clock`, `lib/io/posix_listen`, `lib/io/osal`, and `lib/io/httpsx` behind the
app's HTTPS port) and holds all memory in one `static` struct. Everything else is tested through the ports with
fakes. The contract is `plan/wave2/platform.md` sections 4.5 and 5 with the rulings of `plan/wave2.md` section 11.

## Command line

```
clubd serve --dir D --port P [--origin O]... [--credentials PATH]
clubd import --dir D FILE
```

- Options come in any order, each with one value; `FILE` is the one argument that does not start with `-`.
- `--dir` is required and given once. `--port` is required for `serve` and given once, decimal `1..65535`
  (leading zeros allowed, no sign). `--origin` may be given up to 8 times (`CLUBD_ORIGINS_MAX`), only for
  `serve`. `--credentials` is optional, once, only for `serve`. `import` takes exactly one `FILE` and none of the
  `serve` options.
- Every value is 1 to `CLUBD_ARG_MAX` (4096) bytes. Anything else prints
  `usage: clubd serve --dir D --port P [--origin O]... [--credentials PATH] | clubd import --dir D FILE` to standard
  error and exits 2.

`clubd_parse_args` fills the caller's `clubd_args_t` and returns its mode; on any error the struct is zeroed and
the mode is `CLUBD_USAGE`. It keeps views into `argv`; it neither allocates nor copies.

## serve

1. Clock, listener and HTTPS client (`httpsx_init` with the vendored roots, `User-Agent: simple-club/0.2`); a
   failure prints one line and exits 1.
2. The data directory `D` (created when missing, mode 0700). With `--credentials PATH`, `PATH` is split at its last
   `/` (no `/`: the current directory), the directory is opened with a second `posix_fs_t` whose `mkdir` always fails
   (a missing directory is never created), the file is read by `app_load_credentials` and the directory closed. A
   refusal prints `clubd: ` and the app's text (`cannot read the credentials file`, `the credentials file is larger
   than 16384 bytes`, `the credentials file is invalid at line N: ...`; never a value) and exits 1.
3. `app_use_clocks` with the real clocks, `app_open` (replay; it pushes the start key fetch when the wall clock is
   synced), bind `127.0.0.1:P` (never another address), print
   `serving http://127.0.0.1:P/mcp, events replayed N, torn bytes cut T`, then the loop.
4. `APP_E_ACCESS` prints `clubd: ` and `app_access_problem_text` (exit 1), one of: `the credentials file lacks
   ACCESS_ISSUER`, `the credentials file lacks ACCESS_AUDIENCE`, `ACCESS_MODE must be log or enforce`,
   `ACCESS_ISSUER must be https:// followed by a host name`, `ACCESS_AUDIENCE must be 1 to 128 printable ASCII
   characters`, `the access adapter is not registered`. Without `--credentials` (or with a file that lacks the
   access keys) `clubd serve` therefore prints `clubd: the credentials file lacks ACCESS_ISSUER` and exits 1 before
   it listens: it fails closed (`plan/wave2/access.md` 4.1 and departure 4). A deployment adds `ACCESS_MODE=log`,
   `ACCESS_ISSUER` and `ACCESS_AUDIENCE` first.

The app registers three adapters, in this order (the app's README, Registry): `pos` (`icash`, keys `ICASH_*`),
`access` (the proxy's signing keys, `ACCESS_*`) and `website` (`d1`, keys `D1_ACCOUNT`, `D1_DATABASE`, `D1_TOKEN`,
`D1_MANAGE_KEY` and the optional `D1_BRAND_1..8`). Only the access keys are needed to start: without its keys `pos`
refuses its build every 900 s and `website` once after the start, neither makes a network call, and `get_sync_status`
shows both as `not configured`.

### The loop (`clubd_start`, `clubd_turn`, `clubd_serve`)

`clubd_loop_init` also binds the app's log port to the loop's `say` (standard error), so the access lines
(`clubd: access ...`, see the app's README) are printed. `clubd_serve` first runs `clubd_start`: `app_net_turn` while
`app_net_pending`, at most `APP_ADAPTERS_MAX` times, before the first `plis_wait`; at start that is only the key fetch
(budget 10 s), so the first request normally finds the keys loaded (access.md 4.6, departure 5). A failed fetch is
one line and the loop goes on. Requests are served only between exchanges, so the RSA check of a token never runs
while a TLS connection is open.

One thread. Per turn:

1. `plis_wait` for 0 ms when an exchange or a refusal is pending, for 1,000 ms while the wall clock is unsynced,
   else until the next tick, at most 1,000 ms.
2. A ready connection is accepted and served: read into the app's request buffer until `app_serve` has a reply
   (10 s from the accept, waiting with `plis_wait_conn` on that connection alone), send the whole reply (at most
   10 s), after a refusal drain what the client still sends for up to 2 s, close. `APP_STOP` (a failed append) prints
   `clubd: appending to the event log failed; stopping so that a restart replays the log` after the reply and ends
   the loop with exit 3. After a request for which `app_wrote` is true, one extra tick (when the wall clock is synced);
   it does not move the schedule.
3. A due tick: the first turn after open, then 1,000 ms after the last periodic tick (no catch-up after a long
   exchange), never while the wall clock is unsynced.
4. `app_import_poll` with the monotonic now. A request that is not `<nonce> <FILE>` prints `clubd: ignored an import
   request that is not "<nonce> <FILE>"`; a stale one `clubd: ignored an import request older than 300 s`; a disk
   failure `clubd: an import request could not be handled: a disk read or write failed`. A failed append exits 3
   after the result was written.
5. One `app_net_turn` when `app_net_pending`. A failed append exits 3.

After steps 2, 4 and 5 every `app_take_second_call` prints `clubd: adapter N asked for a second call` and a hub fault
prints `clubd: a module emitted more than it declared`; both keep running. A broken listener prints
`clubd: waiting for connections failed: the listener is broken` (exit 1). Stop the service with a signal; the log is
consistent after every append.

The HTTPS shim copies the six views of `club_request_t` into `httpsx_request_t`, maps `httpsx_rc_t` one to one onto
`app_https_rc_t` (`HTTPSX_E_REQUEST` is `APP_HTTPS_REFUSED`) and hands status, body length and `retry_after_s` of
`httpsx_response_t` to the app. The deadline the app computes is on the same
`posix_clock_t` the client was given.

## import

`clubd import --dir D FILE` hands the import to the `clubd serve` running on `D` and never touches the log:

1. A `FILE` that cannot be sent (empty, over 64 bytes, or with a control byte) prints the line the service would
   print, `clubd: import stopped: not a valid file name in the data directory after commands 0, facts appended 0,
   rejected 0`, and exits 1 without writing anything.
2. It removes a stale `import.result`, then writes `import.request` with `replace` (mode 0600): `<nonce> <FILE>\n`,
   the nonce being its monotonic milliseconds.
3. Every 200 ms (a timed wait on an `osal` condition nobody signals) for up to 300 s from the nonce it reads
   `import.result`. Only a result that starts with its own nonce and a space and ends with LF is taken: the rest of
   the line goes to standard output when it starts with `imported:` (exit 0), else to standard error (exit 1), and
   the result file is removed. A result of another client is ignored.
4. With no answer in time it removes `import.request` and prints `clubd: the running service did not answer within
   300 s; is clubd serve running on this directory?` (exit 1). A request left by a client that died is ignored by the
   service once it is older than 300 s.

## Exit codes

0 done, 1 failure, 2 usage, 3 an append to the event log failed (`CLUBD_EXIT_LOG`).

## Memory

`g_clubd` is about 38,426,000 bytes (20,586,112 measured with `nm` before the tool contexts grew to 1 MiB, the access
check was added and the slices grew to 32 MiB in wave 3): the `app_t` (37,586,944 measured with wave 3), the TLS arena
of `httpsx` (`HTTPSX_HEAP_BYTES` 786,448), its request head and read buffers (16,384 each), `httpsx_t`
(`HTTPSX_STATE_BYTES` 15,360), the credentials directory path (4,097), and the ports.

## Layout

- `clubd.h`, `src/args.c` (the parser), `src/loop.c` (the turn), `src/conn.c` (one connection), `src/client.c`
  (`clubd import`), `src/main.c` (the real ports, `serve`, `import`).
- `tests/lisfx.c`: a scripted `plis_sys_t` whose waits advance the fake clock and whose connections arrive at given
  monotonic times, and a capture of the printed lines. `tests/loopreg.c`: the invented registry of the app's tests.
- `args_test`; `loop_test` (an hour of ticks (no line but the access keys lines), the extra tick after a write, none while unsynced, exit 3 on
  `APP_STOP`, a broken listener, import requests); `loop_net_test` (one exchange per turn with requests between,
  one tick after a 15 s exchange, the second-call line, exit 3 on a failed append inside `parse`, the start fetch
before the first wait and its line, a failed start fetch that does not stop the loop); `client_test`
  (with the service polled from the fake wait: the line and exit code, a failure line, a result of another client,
  the 300 s give-up, names that cannot be sent, the request bytes).
