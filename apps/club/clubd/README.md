# clubd: the club server binary

`clubd` is the club's new binary (`plan/wave5/port.md` 4.8 and H12, task T605g), in the form of the demo binary
(`apps/demo/root`): `main.c` is one call, `root_main(&clubd_root_config, count, words)`. `clubd_root.h` declares the
configuration and `clubd_root.c` defines it with the club application (`apps/club/app`, T605f): the template
`club_host`, the bindings `club_bindings`, the start check `club_check`, program `clubd`, front system `CLUB_FRONT`,
issuer kind `MCP_SIGNIN_ISSUER`, the selectors `signin.keys` and `endpoints.table`, and the venue settings
`club_settings` (`apps/club/venue`, T679a: the iCash map, Viva tills and D1 brands from the credentials file). Targets: `root` (the
configuration), `clubd` (the binary), `kit` (the test kit).

```
clubd serve --dir D --port P [--origin O]... [--credentials PATH]
```

The command line, the start-up refusals, the exit codes and the lines are those of today's `clubd`
(`systems/club/root/clubd`) minus `import` (H12): the host's root (`lib/drv/root`) gives them. Exit codes: 0 a signal,
1 a start failure, 2 usage, 3 an append to the event log failed. The signin access line keeps its prefix `clubd:`
(AW3); the club application has no `ROOT_DRIVER_DROP` binding, so the exit line `dropped <n>` (AX7) never appears.

## Tests

All but `main_test` run the real `root_run` over `lib/sim/hostsim`'s world (simulated clock, files, listener and HTTPS
transport; `tests/kit.c` stops the process on its first turn after it listens) and read the lines it said.

| Target | Tests |
|---|---|
| `usage_test` | exit 2 and the usage line for each odd command line: no command, an unknown command, `import`, no `--dir`, no `--port`, a port of 0, above 65535, with a non-digit, of six digits, each of `--port`, `--dir` and `--credentials` twice, an unknown option, a value missing, a positional word, an empty value, a value of 4,097 bytes, a ninth origin |
| `accepted_test` | the command lines that are not refused: any order, a port with leading zeros, eight origins, a value of 4,096 bytes |
| `credentials_test` | exit 1 and the line for a missing credentials file, a path without a name, a missing directory, a file over 16,384 bytes, an invalid line (named by number, never a value), a file or a start without `ACCESS_ISSUER`, without `ACCESS_AUDIENCE` |
| `access_test` | the `ACCESS_*` refusals (mode, issuer without https or host, audience too long or with a space, reader with a space) and the starts with `log` or no mode |
| `start_test` | data directory, blob directory, held lock, poisoned file, port in use (all exit 1 and no serving line), the serving line, a restart, a torn end cut and said |
| `exit_test` | exit 0 and replay `SAME`, exit 3 on a failed append, a restart after it, the low-space line and its recovery |
| `people_test` | `serves_people_over_mcp_in_simulation`: a fixture token of `hostsim` (`tools/parity/keys`, S2) signs `caller01` in; `people list`, `people add` and `people list` are answered over MCP and the file replays `SAME` |
| `main_test` | the production `root_main` with this configuration: `import` is usage (exit 2); an unreadable credentials directory exits 1 and makes no directory |

## Refusals of today's `clubd` that this binary does not carry

- `clubd import --dir D FILE` and its usage form: `import` is H12's cut (exit 2 here).
- `the access adapter is not registered` (ACCESS_E): there are no adapters; the root checks the values itself.
- `cannot start: the clock, the listener or the HTTPS client did not initialise` has the root's text,
  `root: cannot start: ...`; `cannot open the event log: ...` has the root's `cannot open the event file: <code>`.
- The usage line has no `| clubd import ...` half.
- Added by the root: `ACCESS_READER_CLIENT_ID must be 1 to 128 printable ASCII characters`.
