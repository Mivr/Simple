# tools/parity/new: the new runner (T600c)

The new side of the parity proof of `plan/wave5/port.md` section 6.1: it runs one case of `tools/parity/case` on the
club application (`apps/club/app`, through `clubd`'s root configuration) in `lib/sim/hostsim`, with the real host, the
real drivers and simulated surroundings, and writes the case's transcript in the form `tools/parity/old` writes it. It
keeps the raw event file it wrote, may start from an old seed log converted by `tools/convert` (frame and Venue
mapping), and runs on `simfs` or on a real directory. Contract: the T600c row of port.md 11.1, section 6.1, decisions
D18, D23 and D39, rulings S2, AR1, AR2, AS1, AW4, AZ1 and AI4. It never links the old code: the two runners are two
programs.

No case touches the network, a deployed server, its file or its credentials. The only outside exchange the club
application makes in phase 3 is the key fetch of `signin.fetch`, answered by `hostsim`'s scripted transport.

## Interface

| Declaration | What it does |
|---|---|
| `parity_new_prepare(runner, files, bodies)` | Binds a runner (caller storage, over 80 MB) to the data directory of the host (`files`, any `ports_kfs_t`: `simfs` or a real directory) and to the reader of scripted answer bodies; resets the counts |
| `parity_new_run(runner, file, transcript)` | Runs a case read by `case_read` and appends its transcript; `PARITY_NEW_OK` or the first failure (below), the transcript then holding the lines written so far |
| `parity_new_drop_listed(runner, old_files, old_name)` | Writes `seed.dlog` (`parity_new_seed_name()`) into `runner->files`: the old log without the records of the list of ruling BA1, renumbered (below); false when a file could not be read or written |
| `parity_new_seed(runner, old_files, old_name)` | Converts the old log `old_name` of `old_files` into `events.raw` of `runner->files`, which must hold none, after dropping the old records of the list of ruling BA1 (below); the frame's report stays in `runner->seeder.report`, the count of dropped records in `runner->seeder.filter.dropped` |
| `parity_new_reply(response, tool_call, arena, text)` | The transcript text of one HTTP answer (below); true when it is an error |
| `parity_new_crash_place(runner, place)`, `parity_new_crash_watch(runner, service, operation)`, `parity_new_crash_arm(runner, die_at)` | The crash hook (T677a): `place` is the `simfs` behind `files`; `die_at` arms a `DIE` at that step of it (counted from its `simfs_init`) at the start, and a crash it makes is a restart of the host, run on: a crash inside a `ticks` step restarts and then runs the seconds of the step still to come (P751), so a crash at any point of a step leaves the rest of the case its time. The runner counts in `runner->crash` the crashes, the requests sent again byte for byte (`repeats`, every service; `watched_repeats`, the watched operation only, for a service whose reads repeat byte for byte after a restart, as D1's do), the times the watched operation was sent and the step of its first sending (`served`, `served_at`), and the calls still open in the watched service's queue at the stop (`open_calls`) |
| `parity_new_rc_text(result)` | The words of a result |
| `parity_new_file_name()` | `events.raw`, the name the host gives its file |
| `parity_new_program(count, arguments, report)` | The program `parity_new` (`parity_new_program.h`) |

Results: `E_ARG` (a NULL argument, a runner without files, a case without steps), `E_OPEN` (the host did not start:
`hostsim_init` or the root's start refused, a damaged file), `E_TOKEN` (a `token:` name the key fixture does not hold),
`E_BODY` (a scripted answer's body that cannot be read), `E_HOST` (the host ended during a step or did not stop at the
end), `E_SETTLE` (the host did not come to rest: `hostsim_quiesce` found it busy for 600 s, Front's declarations were
not complete 30 ticks after a start, a request was not answered,
or no client slot was free), `E_FULL` (a request, a reply, the transcript or the scripted answers did not fit), `E_SEED`
(the converter refused the seed log).

## How a case runs

- **Start.** `hostsim_init` with `clubd_root_config` (the club application's template, bindings and check) and the
  runner's files as the data directory; the default credentials of `hostsim` (the key fixture's issuer, audience and
  reader, enforce mode). The wall clock is set to the time of the first step, a rule serves the fixture's JWKS for the
  issuer's host at the literal path `/cdn-cgi/access/certs` (rulings AR1, AR2), the host starts and runs to rest, so
  the start's key fetch is done before the first step. Then the runner rests until Front's declarations are
  complete: `endpoints_complete` over Front's `endpoints.table` and `declare.table`, read with `hostsim_state`
  (ruling BN2; until then Front answers every request 503 with `Retry-After: 1`), checked after every turn of the host
  (`hostsim_run_for` of 1 ms: a turn, the clock moving to the next tick when the host waits), so the rest ends at the
  step whose verdict completes the table and adds no quiet period. The bound is 30 ticks (30 simulated seconds): past
  it the case stops with `E_SETTLE` ("Front's declarations were not complete 30 ticks after a start"), never runs its
  steps. Today a new log is complete at Front's sixth tick, three ticks after the first rest; with Money's and
  Outside's families about twelve. A `crash` step's restart rests the same way (a full log is complete at once). The
  rest moves the simulated clocks, not the case's own time: a step's `at` sets the wall clock as before. A 503 inside a case is not waited out: it stays in the transcript as a failure.
- **Clock.** Before each step the wall clock is set to the step's time, so every input of the step carries the case's
  time in its head. A step later than the case clock first stalls the host by the difference (`hostsim_advance`: time
  passes while the process does not run), so the next tick carries the skipped seconds in `missed` as the loop
  computes them; a step earlier than the case clock only sets the wall clock back. `ticks n` runs the host `n` seconds
  (`hostsim_run_for`), one tick a second, and moves the case clock `n` seconds.
- **Clock under the asked clock (P751, ruling CU4).** The modules never see time run backwards. A fresh start boots 60
  seconds before the first step (`NEW_START_LEAD_S`); its rest must end before the step, or the case stops with
  `E_SETTLE`; then the clock moves forward to the step. From then on the runner never sets the wall clock back itself:
  a step later than the wall moves both clocks forward to it, a step at or before the wall (after a restart's rest)
  runs at the wall, where that rest ended. Under CU5 only `ticks`, a forward `at` and a start's or restart's rest move
  the wall: a forward `at` stalls the host to the step and settles calm there; a start's rest chases the wakes the start
  asks (`hostsim_settle`). Only an explicit backward `at` sets the
  wall back. The runner records each step's case second and the second it ran at (`runner->settle`), and
  `parity_new_settles_text` writes them as one line, `settles <case> <case second>:<landed second> ...` (equal
  neighbours once), then one `boot:<case second>:<boot second>:<rest end>` word per fresh start that booted early
  (CU6), and one `restart:<second>` word per restart of the run (CU7), and, when a start booted early, one `zone:<seconds east of UTC>` word, the venue offset at the first boot (CU11, for formatted minutes); every kit harness prints that line before a failing comparison's report, for `tools/parity/settle`. The dense clock keeps the rule above: it still sets the wall back after its 2 s rest.
- **Rest.** After every step, the start and every restart the host runs to rest (`hostsim_quiesce`): every queued
  input, routed record and driver request is handled, and the host stayed calm for 2 seconds of simulated time. The
  seconds spent coming to rest are counted by ticks like any others, as the loop counts them; the wall clock is set
  back to the case's time at the next step. The runner replays nothing: replay checks every state after every step
  (ruling AW4) and stays off the step path.
- **Requests.** Byte for byte the requests of the old runner: `POST /mcp` with `Host: localhost`, `Content-Type:
  application/json`, `Accept: application/json, text/event-stream`, `MCP-Protocol-Version: 2025-11-25`, JSON-RPC id 1;
  `tools/list` with `params` `{}`; `initialize` asking for `2025-11-25` as client `parity` `1`. A credential is the
  header `Cf-Access-Jwt-Assertion`: none for `-`, the fixture token for `token:<name>` (a token name of `tokens.txt`, or
  an email of `emails.txt`), the decoded text for `raw:`. The reserved reader email of the fixture is a token like any
  other (ruling AS1). Each request is one client of `hostsim` arriving at the current time; a request longer than a
  client's 81,920 bytes is cut there and the client's stream ends.
- **Forms.** `family.action` is `tools/call` of the family with `action` added as the old runner adds it. An old tool
  name is resolved to its family and action through the actions of the club's tables (`club_tables`); a name no
  action runs is sent as given.
- **Transcript texts.** As the old runner: a call gives `isError` and `result.content[0].text` of an HTTP 200 JSON-RPC
  result; `tools/list` and `initialize` give `0` and the whole body; anything else `1` and `http <status>`, then a space
  and the body when there is one. `ticks`, `answer`, `crash`: `0` and nothing; `capture` as `tools/parity/case` says.
- **Crash.** The process dies (`hostsim_crash`: no exit path, open connections dropped) and a new one starts on the same
  files, fetches the keys again and runs to rest.
- **Scripted answers.** `answer signin keys <status> <body>` queues one answer that replaces the fixture's JWKS for
  the next key fetch, oldest first (at most 8 waiting); the body is read when the step runs, through `bodies`, relative
  to the case file's directory in the program (`-` is an empty body). An answer for any other service is counted in
  `counts.kept` and never served: in phase 3 the club application calls no other service.
- **Outside services.** With `parity_new_outside` the host gets the canary credentials of the chosen services (with
  their `_HOSTS` lines) and the venue text; requests to them reach hostsim's `serve` hook, take the first queued
  `answer` of their service and operation, or are `UNREACHABLE` and counted in `counts.unanswered`; each is a line
  of the exchange log. Answer lines of an outside service that directly follow a step that calls the server, at the
  same case time (no `at` line between), are queued before that call runs (ruling CU2): they are the outside system's
  state, ready when the call's push asks, so a push that leaves inside the call's own settle finds its answer. Answers
  after `ticks` or `crash` steps, or after an `at` line, are queued when their own step runs. Every step but a start's rest settles with `hostsim_settle_calm`
  (ruling CU5): it ends when the host is calm, before the clock reaches a wake the step left, so a call costs no
  simulated second and a `crash` step after a call lands after the call's change is durable and before its push
  leaves (CU2). A call still unanswered when the host is calm (a parked call waiting for a tick) settles on with
  `hostsim_settle` until its answer. In dense mode every settle is the quiescence. The caller gives a blob store of `PARITY_NEW_BLOB_STORE_BYTES` with `parity_new_outside_blobs`; the blob place is then the push mark and `PARITY_NEW_FILE_ROOM` (`hostsim` `blobs`), since the 8 MiB default is below the push mark the blobs driver keeps free.
- **End.** A case that ran to its end stops the host (`hostsim_stop`, the root's exit path), so the file is closed as a
  process that ended would leave it. Under the asked clock the host first settles once more with `hostsim_settle` (ruling CU6): a
  host that keeps running does the work already due before its state is read, bounded like a start's settle, and a case
  that does not settle within that bound stops with `E_SETTLE`.

## Choices where the contract is silent

- `hostsim` keeps 16 clients a run and its rules in a fixed order. The runner reuses the client table once every
  client in it is settled (`client_count` back to 0, counted in `counts.recycled`), so a case may make any number of
  requests; and it rebuilds the rule list at every scripted answer (`rule_count` back to 0, the waiting answers once
  each, then the fixture's JWKS for every other fetch), since the first matching rule answers. Both are fields of
  `hostsim`'s public structure; `hostsim` has no call for either.
- The seconds a step spends coming to rest are not in the case's clock. They make the new side count about two more
  seconds per step than the old side's wall clock shows; only timing can differ by it (accepted differences 4 and 7 of
  6.4), never a text, as long as a case does not place a step within two seconds of a deadline counted in seconds.
- The seed log is filtered first (ruling BA1): the phase 3 seed begins with an old notify record (kind `0x0B40`) of a
  system not yet ported, which the Venue mapping rightly refuses. The runner copies the old log to `seed.dlog` in the
  data directory without the records whose kind is in a fixed list (today `0x0B40` alone), renumbers the records after
  each dropped one (`seq`, the trailer, and the `corr` of a call run, which is its `club.called`'s `seq`) and converts
  the copy; `seed.dlog` is removed afterwards, whatever the result. Every other unmapped kind still stops the conversion
  (`CONVERT_UNMAPPED`). From the first record whose trailer or `seq` is not as the old log's layout says, the rest is
  copied unchanged, so the converter judges a damaged or torn log exactly as it would the original. `tools/convert` is
  not changed; phase 4 removes the list when Front's mapping (T635a) merges.
- The seed log is converted with the frame's own checks and a verification replay before the move; the mover copies the
  temporary file in 64 KiB pieces with `append_sync` and removes it (`ports_kfs_t` has no rename). The converter's
  random source is `simrng` with a fixed seed, so a seed converts to the same bytes every time.

## The program

```
parity_new run <case file> <directory> <transcript file>
parity_new sim <case file> <seed log or -> <transcript file> <event file>
parity_new outside <services 1-7> <venue file or -> <case file> <seed log or -> <transcript file> <event file> <exchanges file>
parity_new recorded <credentials file> <case file> <converted event file> <transcript file> <event file> <exchanges file>
```

`run` uses a real directory (`lib/io/posix_fs`, as `clubd`): an `events.raw` already there is opened, and when there is
none but an old log `club.dlog`, the log is converted first; the file stays there. `sim` runs on `simfs` (64 MiB),
converts the seed log first unless it is `-`, and writes the event file it ends with to `<event file>`. Exit 0, 1 when
a case stopped (the transcript so far is written), 2 for usage or a file that cannot be read or written; messages go
to standard error. `outside` is `sim` with the outside services of `tools/parity/outside` and writes the exchange
log to `<exchanges file>`.

`recorded` (CW7, the recorded-answer step of the cutover rehearsal) is `outside` with all three services, started on a
converted event file instead of a seed log, and with the given credentials file in place of the invented one: its lines
other than comments and `ACCESS_*` follow the simulator's own access lines (at most 32 KiB). Its exchanges file holds
only the step, service, route and status of each exchange (never a request, which carries secrets). It reports the
driver's `https:` lines and `recorded: answers left N, requests unanswered N, ...` on standard error, and exits 1 when
an answer was refused (`answer refused`), a template could not be filled, or a scripted answer was never asked for.

## Limits

Steps and captures as `tools/parity/case`; a request or substituted arguments 2 MiB, of which a client sends at most
81,920 bytes; an answer 331,776 bytes (`hostsim`); JSON of a reply parsed in an 8 MiB arena; 8 scripted answers
waiting, 128 KiB each; a transcript 8 MiB in the program.

The `simfs` data area of the test kits (`tests/newkit.c`, the case kits under `tools/parity/cases/`) and of `parity_new sim` is
`parity_new_disk_bytes()`: the club application's push mark `P` as `hostsim_push_mark(&clubd_root_config)` computes it from the
configuration (76,636,504 bytes with Money and Outside; with less free space the host takes no request, host 7.3) plus
`PARITY_NEW_FILE_ROOM`, 16 MiB for the files of a case: its event file (the largest, `changes_full` on the full seed, 4,129,648
bytes), one cut side file (at most a group and its head, 4,194,392 bytes) and the converter's temporary and moved copies of the
seed (2 × 481,240 bytes), 9,286,520 bytes in all. The storage behind it is `PARITY_NEW_KIT_DATA` (128 MiB), the most a kit
holds; a disk that would pass it is refused at the kit's `simfs_init`. `the_disk_is_the_push_mark_and_the_file_room` pins the rule.

## Proof

- `new_run_test`: `a_case_runs_on_the_new_app` (the texts of the old runner's case, the `http.received` times are the
  case's, forward and set back), `same_case_twice_same_transcript` (and the same file, byte for byte),
  `keeps_the_new_file`, `an_unknown_token_stops_the_case`, `a_runner_without_files_refuses_the_case`.
- `new_clock_test`: `runs_to_quiescence_between_steps` (a `tools/list` right after the start and after a crash lists both
  families; a call right after a crash is signed in; one key fetch per start; every client settled),
  `ticks_carry_missed_seconds_as_the_case_moves_the_clock` (after the stall, one Front and one `people` tick carry at
  least the 100 skipped seconds: under the asked clock each counts from its own last tick (P751), every other Front tick
  none; the call times are the case's).
- `new_access_test`: `a_fixture_token_signs_a_caller_in` (by name and by email; an expired token; no token; the reserved
  reader email; a raw header), `a_token_of_another_key_is_refused`, `scripted_answers_reach_the_key_fetch` (the second
  key's JWKS served to the key fetch lets its token in and locks the first key out), `an_unread_body_stops_the_case`,
  `an_answer_for_another_service_is_kept`.
- `new_seed_test`: `starts_from_a_converted_seed` (an old log of two people, converted, then listed and extended),
  `a_seed_is_converted_once`, `a_damaged_seed_is_refused`, `drops_the_old_notify_record_before_converting` (one at
  the head, one before a call run), `another_unmapped_kind_still_stops` (`0x0B41`),
  `a_damaged_record_after_a_notice_still_stops` (`CONVERT_OLD_CORRUPT`).
- `new_seed_fuzz`: `parity_new_drop_listed` on old logs shaped from fuzz bytes (notify records, people records, calls,
  damaged records, other unmapped kinds) or on the raw bytes: the old log is never changed; the copy has the same
  header; a model walk of the sealed records finds every listed record dropped and counted, every other one kept in
  order with its bytes, sealed under its new `seq` and, at the head of a call run, its new `corr`; from the first record
  that is not sealed the copy equals the old log byte for byte.
- `new_golden_test`: `the_first_tools_list_after_complete_equals_the_golden` (the first `tools/list` of a case, with
  no `ticks` step: the seven present families in the golden order, each equal to its golden entry as `jdom` writes
  it, with and without a caller, the two answers byte for byte the same; ruling BN2 removed the `ticks 2` the
  T616b batch had added),
  `initialize_equals_golden` (byte for byte).
- `new_program_test`: `takes_a_real_directory` (`hostsim` on the real-file port, R5: two runs on one directory, the file
  kept and opened again, a body read beside the case file), `converts_the_old_log_of_a_directory`,
  `runs_on_the_simulated_files_and_keeps_the_file`, `a_bad_command_line_is_refused`,
  `recorded_answers_meet_the_given_credentials` (a Viva answer carrying the merchant id is taken; the routes file holds
  no path), `a_recorded_answer_the_driver_refuses_fails` (an answer echoing the API key; the report names no value),
  `recorded_needs_a_readable_credentials_file`.
- `new_reply_test` and `new_reply_fuzz` (`parity_new_reply` on any bytes, alone and after an HTTP 200 head).

## Layout

`parity_new.h`, `parity_new_program.h`: the interfaces. `src/new_open.c`: start, crash, stop, clock, ticks, rest.
`src/new_fixture.c`: the key fixture's files. `src/new_answers.c`: scripted answers as `hostsim` rules.
`src/new_request.c`: requests, clients and forms. `src/new_reply.c`: transcript texts. `src/new_run.c`: the steps.
`src/new_seed.c`: the seed conversion. `src/new_filter.c`: the list of ruling BA1. `src/new_program.c`, `src/new_files.c`, `src/parity_new_main.c`: the program.
`tests/newkit.*`: the test kit (a runner on `simfs`); `tests/seedlog.*`: old logs written by hand for the seed tests.
