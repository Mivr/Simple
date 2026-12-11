# tools/parity/old: the old runner (T600b)

The old side of the parity proof of `plan/wave5/port.md` section 6.1: it runs one case of `tools/parity/case` on the
old application (`systems/club/root/app`, read-only, through `app.h`) in simulated time and writes the case's
transcript; it keeps the old log it wrote, may start from a seed log, writes the golden files of
`tools/parity/golden` and the phase 3 seed of section 4.9. Contract: the T600b row of port.md 11.1, sections 4.9 and
6, decisions D18 and D23, rulings AI4 and AJ1. The package links old code and goes with it in phase 6.

No case touches the network, a deployed server, its log or its credentials. The only outside exchange the old app
makes is the key fetch, answered by the scripted transport below.

## Interface

| Declaration | What it does |
|---|---|
| `parity_old_prepare(runner, files, bodies)` | Binds a runner (caller storage, over 50 MB) to the directory of the old log (`files`, any `ports_kfs_t`: `simfs` or a real directory) and to the reader of scripted answer bodies; resets the counts and the clock |
| `parity_old_run(runner, file, transcript)` | Runs a case read by `case_read` and appends its transcript; `PARITY_OLD_OK` or the first failure (below), the transcript then holding the lines written so far |
| `parity_old_golden(runner, golden, rows)` | Opens the app on `runner->files` and writes `tools_list.json`, `initialize.json` into `golden` and the rows into `rows` |
| `parity_old_seed(runner)` | Writes the phase 3 seed into `runner->files` (which must hold no log) |
| `parity_old_reply(response, tool_call, arena, text)` | The transcript text of one HTTP answer (below); true when it is an error |
| `parity_old_rc_text(result)` | The words of a result |
| `parity_old_program(count, arguments, report)` | The program `parity_old` (`parity_old_program.h`) |

Results: `E_ARG` (a NULL or empty argument), `E_OPEN` (the app did not open: credentials, replay of a damaged log),
`E_TOKEN` (a `token:` name the key fixture does not hold), `E_BODY` (an answer body that cannot be read), `E_LOG` (the
app could not append to its log), `E_SETTLE` (outside calls still pending after 256 turns), `E_FULL` (a request, a
reply or the transcript did not fit), `E_WRITE` (a golden file), `E_SEED` (the old app refused a seed command).

## How a case runs

- **Start.** The simulated wall clock is set to the time of the first step and the app is opened in enforce mode with
  credentials made from `tools/parity/keys/config.txt` (`ACCESS_MODE=enforce`, issuer, audience, reader client id;
  no connector keys), the scripted transport, the simulated clocks and a log port that drops every line. As `clubd`
  does: the start fetch runs to quiescence, then one tick.
- **Clock.** Before each step the clock moves to the step's time: forward by advancing the monotonic and wall clocks
  together, back by setting the wall clock. `at` alone ticks nothing; `ticks n` advances one second and runs one
  `app_tick` n times. As `clubd` does, a call after which `app_wrote` is true is followed by one tick at the same time.
- **Quiescence.** After every step every pending outside call is run (`app_net_turn`) until none is pending.
- **Requests.** `POST /mcp` with `Host: localhost`, `Content-Type: application/json`, `Accept: application/json,
  text/event-stream`, `MCP-Protocol-Version: 2025-11-25` (the legacy era, as the conformance script), JSON-RPC id 1.
  `tools/list` has `params` `{}`; `initialize` asks for version `2025-11-25` with client `parity` `1`. A credential is
  the header `Cf-Access-Jwt-Assertion`: none for `-`, the fixture token for `token:<name>` (a token name of
  `tokens.txt`, or an email of `emails.txt`), the decoded text for `raw:`. A request larger than the app's inbox is
  handed in cut at `APP_INBOX_CAP`, as a client that keeps sending would (the app answers 413).
- **Forms.** `family.action` is `tools/call` of the family with `action` added as the conformance script's
  `with_action` adds it: `{}` becomes `{"action":"a"}`, other text starting with `{` gets `"action":"a",` after the
  brace, anything else is sent as it is. An old tool name is resolved to its family and action through the old
  registry's families; a name no action runs is sent as given.
- **Transcript texts.** A call: `isError` and `result.content[0].text` of an HTTP 200 JSON-RPC result. `tools/list`
  and `initialize`: `0` and the whole response body when it is a 200 JSON-RPC result. Anything else (an HTTP status
  other than 200, a JSON-RPC error, a body that is not JSON): `1` and `http <status>`, then a space and the body when
  there is one (`http 403` for a forged token). `ticks`, `answer`, `crash`: `0` and nothing; `capture`: as
  `tools/parity/case` says, over the text of the last reply step.
- **Crash.** The app is opened again on the same directory: the log is replayed, the key fetch runs again, one tick.
  Every write of the old app is synced before its answer, so nothing stored is lost.
- **Scripted answers.** The transport serves the issuer's keys path (`/cdn-cgi/access/certs` on the issuer's host)
  with `tools/parity/keys/jwks.json`. An `answer signin keys <status> <body>` step queues one answer that replaces it
  for the next key fetch (oldest first); the body is read when served, through `bodies`, relative to the case file's
  directory in the program (`-` is an empty body). Every other request is `UNREACHABLE`. Answers for other services
  stay queued: the runner gives the old app no connector credentials, so in phase 3 it makes no other exchange.
- **Outside services.** With `parity_old_outside` (a `parity_outside_setup`, `tools/parity/outside`) the old app
  gets the canary credentials of the chosen services and the venue text, and every request to those services takes
  the first queued `answer` of its service and operation; one with none is `UNREACHABLE`. Each is a line of the
  exchange log.

## The program

```
parity_old run <case file> <directory> <transcript file>
parity_old sim <case file> <seed log or -> <transcript file> <log file>
parity_old golden <directory>
parity_old seed <directory>
parity_old outside <services 1-7> <venue file or -> <case file> <seed log or -> <transcript file> <log file> <exchanges file>
```

`run` uses a real directory (`lib/io/posix_fs`, as `clubd`) for the log, with its syncs: a log already there is the
seed, and the log stays there. `sim` runs on `simfs` (64 MiB), loads the seed log first and writes the log it ends
with to `<log file>`. `golden` writes the golden files into `<directory>` and `<directory>/rows`
(`parity_old golden tools/parity/golden` made the committed ones). `seed` writes `club.dlog` into a directory that
holds none. `outside` is `sim` with the outside services of `tools/parity/outside` (1 iCash, 2 D1, 4 Viva, added) and
writes the exchange log to `<exchanges file>`. Exit 0, 1 when a case stopped (the transcript so far is written), 2 for usage or a file that cannot be
read or written; messages go to standard error.

## The phase 3 seed

Written through `app_import` at 1,750,000,000, so every fact is the old app's own: one brand; 20 events, one a night
from 1,800,000,000 (6 hours each, `Night 01` ..); 128 people (`PEOPLE_CAP`): `Caller 01` .. `Caller 16` with the
fixture emails `caller01@example.org` .., then `Person 017` .. `Person 128`; 2,000 mirrored reservations (`RESV_PUT`
and a name part each, `Guest 0001` ..), 100 per event on tables `T001` .. `T100`, party 2 to 6, active, so no change
waits. Any rejection stops it with `E_SEED`.

## Limits

Steps and captures as `tools/parity/case`; a request or substituted arguments 2 MiB; a reply text 262,208 bytes; JSON
of a reply parsed in an 8 MiB arena; 256 outside-call turns a step; a transcript 8 MiB in the program.

## Proof

- `old_run_test`: `a_case_runs_on_the_old_app_with_simulated_time` (the `CLUB_CALLED` times are the case's, forward and set back, ticks,
  the hourly key refresh), `same_case_twice_same_transcript` (and the same log size), `keeps_the_old_log`,
  `an_unknown_token_stops_the_case`.
- `old_access_test`: `a_fixture_token_signs_a_caller_in` (by name and by email; an expired token; no token),
  `a_token_of_another_key_is_refused` (unknown kid, a forged signature, a wrong issuer),
  `scripted_answers_reach_the_adapter` (the second key's JWKS served to the key fetch lets its token in and locks the
  first key out), `an_unread_body_stops_the_case`, `an_answer_for_another_service_is_kept` (the key fetch still gets
  the fixture).
- `old_golden_test`: `writes_golden_tools_list_and_initialize` (byte-equal to the committed files); `old_rows_test`:
  `writes_the_golden_rows` (16 files byte-equal; 15 families and toolsets, 99 actions and tools, the server row).
- `old_seed_test`: `writes_the_phase3_seed` (through `tools/dump/old`: 20 events, 128 people, 2,000 records, no change,
  `waiting=0`), `starts_from_a_seed_log`.
- `old_program_test`: `takes_a_real_directory` (two runs on one directory, the log kept and replayed, a body read
  beside the case file, `seed` refuses a directory with a log), the simulated mode with its log file, golden, usage.
- `old_reply_test` and `old_reply_fuzz` (`parity_old_reply` on any bytes, alone and after an HTTP 200 head).

## Layout

`parity_old.h`, `parity_old_program.h`: the interfaces. `src/old_open.c`: start, crash, clock, ticks, quiescence.
`src/old_fixture.c`: the key fixture's files. `src/old_transport.c`: the scripted HTTPS port.
`src/old_request.c`: requests and forms. `src/old_reply.c`: transcript texts. `src/old_run.c`: the steps.
`src/old_golden.c`, `src/old_rows.c`: golden files. `src/old_seed.c`: the seed. `src/old_program.c`,
`src/old_files.c`, `src/parity_old_main.c`: the program. `tests/oldkit.*`: the test kit (a runner on `simfs`).
