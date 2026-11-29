# clubd: the club server

The binary of the club system, and the pure parser of its command line (`clubd.h`, library `:args`). It binds the
real ports (`lib/io/posix_fs`, `lib/io/posix_clock`, `lib/io/posix_listen`) to `systems/club/root/app` and runs
the loop. All memory is one `static` struct in `src/main.c` (the `app_t` plus the ports and the parsed
arguments).

## Command line

```
clubd serve --dir D --port P [--origin O]...
clubd import --dir D FILE
```

- Options come in any order, each with one value; `FILE` is the one argument that does not start with `-`.
- `--dir` is required and given once. `--port` is required for `serve` and given once, decimal `1..65535`
  (leading zeros allowed, no sign). `--origin` may be given up to 8 times (`CLUBD_ORIGINS_MAX`), only for
  `serve`. `import` takes exactly one `FILE` and neither `--port` nor `--origin`.
- Every value is 1 to `CLUBD_ARG_MAX` (4096) bytes. Anything else (an unknown command or option, a missing,
  repeated or empty value, a ninth origin, a port out of range) prints
  `usage: clubd serve --dir D --port P [--origin O]... | clubd import --dir D FILE` to standard error and exits 2.

`clubd_parse_args` fills the caller's `clubd_args_t` and returns its mode; on any error the struct is zeroed and
the mode is `CLUBD_USAGE`. It keeps views into `argv`; it neither allocates nor copies.

## import

Opens the directory `D` (created when missing, mode 0700, only the last path component), opens and replays the
log, then imports `FILE`, a name inside `D` read through the same `ports_kfs_t`. On success it prints
`imported: commands N, facts appended M, rejected K` and exits 0. Any failure prints one line starting with
`clubd:` to standard error (an import stopped midway also says what was done before it) and exits 1, or 3 when
appending to the log failed. It must not run while a `serve` holds the same directory: nothing locks the log.

## serve

Opens and replays like `import`, binds `127.0.0.1:P` (never another address), prints
`serving http://127.0.0.1:P/mcp, events replayed N, torn bytes cut T` and serves one connection at a time:

1. `plis_wait` (while no connection is open: at most 60 s, then again) and `plis_accept`.
2. Read into the app's request buffer until `app_serve` has a reply, with a total deadline of 10 s from the
   accept, waiting with `plis_wait_conn` for that connection to be readable (the listener is not part of the
   wait) and the monotonic clock. A client that sends nothing or too slowly, or a connection error, is closed
   at the deadline with no reply.
3. Send the whole reply (at most 10 s), waiting with `plis_wait_conn` for the connection to be writable
   whenever the send buffer is full. Every reply says `Connection: close`.
4. After a refusal (a request not read to its end, for example `413` for an oversized body) read and discard
   what the client still sends for up to 2 s or until it closes, so the close does not reset the connection
   before the client has read the reply.
5. Close the connection.

A bad request or a client error never ends the process. It ends (exit 1, one line) when the listener itself
fails, and with exit 3 when appending to the event log failed: `app_serve` answers `APP_STOP`, `clubd` sends the
`500`, closes the connection, prints
`clubd: appending to the event log failed; stopping so that a restart replays the log` and exits, so that the
service manager restarts it and the replay decides what reached the disk. After a connection on which a module
emitted more than it declared (`app_take_fault`) it prints `clubd: a module emitted more than it declared` and keeps
running. Stop it with a signal (`SIGTERM`); the log is consistent after every append, so there is nothing to flush.

## Exit codes

0 done, 1 failure, 2 usage, 3 an append to the event log failed (`EXIT_LOG`).

When `app_open` refuses the modules (`APP_E_HUB`), the line names the hub's code and the module:
`clubd: cannot open the event log: the modules do not compose into one runtime: hub code N in module M`.

## Limits that come from `lib/io/posix_listen`

- `plis_wait` always waits on the listener together with the open connections, so `clubd` uses it only when no
  connection is open. While a connection is served it waits with `plis_wait_conn` on that connection alone, so a
  second client queued on the listener does not wake it: the process sleeps (the connection waits in the OS
  backlog until the first one is closed). Before this, such a hold cost about 9.6 s of CPU in 10 s.
- There is no half-close; step 4 drains instead.

## Output

Only `write` on file descriptors 1 and 2.

## Layout

- `clubd.h`, `src/args.c`: the argument parser (pure). `src/main.c`: the ports, `import`, `serve` and the loop.
- `tests/args_test.c`: valid and invalid command lines, eight and nine origins, ports at and beyond the range,
  overlong values.
