# hostsim: a whole host in simulation

`lib/sim/hostsim` runs any application the composition root runs (`lib/drv/root`, T551) with its real drivers, the
real host core and simulated surroundings: a simulated clock (`simclock`), the data, blob and credentials directories
on `simfs`, an in-memory listener (`plis_sys_t`) driven by scripted clients, a scripted HTTPS transport, crash points
and restarts. Contract: the T561 row of `plan/wave5/host.md` section 10, section 8 (port H11), 4.2 "T549b" and 4.12.
The phase 2 exit tests (`apps/demo/root`, T565) and the phase 3 parity runner (`tools/parity/new`, T600c) run on it.

## How it runs the root

`root_main` is one call that returns only at the process's end. `hostsim` drives the same functions step by step, so a
test can act between turns: `hostsim_start` runs the root's start (`root_args_parse`, `root_load`,
`root_access_check`, `root_start_check`, `root_start`) and `root_serve` up to its first turn, which the world's
`stopping` answers "stop" once, so the root has listened and said its serving line; `hostsim_turn` is one
`root_turn`; a process that ends runs the root's exit path (`secrets_forget`, the wipes, `evhost_close`,
`plis_close`, the lock). Two pieces of `root_run` are static and are mirrored here line for line: the start before
`root_start` and the exit path. `a_stepped_process_writes_what_root_run_writes` runs one process stepped and the same
one through the real `root_run`, and compares the event file byte for byte and the lines said.

| Call | What it does |
|---|---|
| `hostsim_init(sim, config)` | `config->root` is the application's `root_config`; `credentials` the credentials file's text (NULL: the key fixture's values, enforce mode); `origin` one `--origin` (NULL: none); `data` the data directory's port (`ops` NULL: hostsim's `simfs`, so the parity runner can pass a real-file port, port.md R5); `wall_start` the wall clock in seconds (0: 1,800,000,000) |
| `hostsim_start` | a new process: `HOSTSIM_RUNNING`, or the root's exit code (1 a start failure, 2 usage), or `HOSTSIM_CRASHED` |
| `hostsim_turn` | one turn: `HOSTSIM_RUNNING`, the exit code of a process that ended (3 a host failure), or `HOSTSIM_CRASHED` |
| `hostsim_run_for(sim, ms)` | turns until the simulated clock moved `ms`; `HOSTSIM_STUCK` after 100,000 turns that did not move it |
| `hostsim_quiesce` | turns until nothing moves (below); `HOSTSIM_NOT_QUIET` after 600 s of simulated time |
| `hostsim_settle` | the quiescence of an asked clock (below); `hostsim_quiesce` in dense mode |
| `hostsim_settle_calm` | `hostsim_settle` that ends when the host is calm, leaving clock dues for later (below) |
| `hostsim_second`, `hostsim_clock_gap` | the clock's whole second; the first module need the asked clock does not cover (below) |
| `hostsim_stop` | a signal: the next turn exits 0 through the root's exit path |
| `hostsim_crash` | the process dies: no exit path; its open connections are dropped, clients waiting at the listener are refused, the lock is free |
| `hostsim_advance(sim, ms)` | a stall: time passes while the process does not run (the next tick carries `missed`) |
| `hostsim_wall_set` | the wall clock jumps; the monotonic clock does not |
| `hostsim_wall_ms` | the wall clock in milliseconds since 1970 |
| `hostsim_asked` | the root runs the asked clock (`DRVCLOCK_ASKED`) |

## Time

The clock moves only inside the listener's waits (and a scripted exchange's delay): a wait with nothing ready moves it
to the first arrival, chunk, end or reset of what it watches, or by the whole timeout. A `wait_readable` with `n` 0,
which `plis_wait_some` makes when the socket driver watches nothing, is a sleep of the whole timeout (4.2 "T549b").
`hostsim_idle_waits` counts the waits that returned before their timeout although nothing moved on the network since
the previous wait and nothing came due: a server that spins shows up there.

## Quiescence

After a turn the host is calm when no driver has work now (`idle_ms` above 0 and not busy; for the clock in slot 0
in dense mode, see below), the loop left no work,
the issuer is not held and no client that has arrived is still open. `hostsim_quiesce` returns when the host stayed
calm for 2,000 ms of simulated time, so at least one `clock.tick` step ran with nothing else to do: a want of
`outcall.queue` that waits for its tick is not taken for quiet. Ticks keep coming while it runs; a client scripted for a
later time is not waited for.

The clock driver (`lib/drv/clock`, slot 0 since P723) is due at every whole second in dense mode, so its `idle_ms` is
0 at each second; the loop's own ticks, which it replaces, were never a driver and never counted. In dense mode
quiescence therefore does not read the clock's `idle_ms` and ignores its dues: the clock keeps the host from being calm
only while it holds a tick. A `clock.wake` or a refusal to the clock sets a due (`drvclock_due`), but dues count only on
the asked clock (P751 ruling: modules post wakes of 1 after count-based steps, and counting them in dense mode moved the
parity timelines; this rule goes with the removal of dense mode). Any other mode reads `idle_ms` as for every driver.
`hostsim_quiet_test` proves the quiescence points (code, simulated time, turns) of four fixture, three J1 and three club
quiescences (the times of the fixture and J1 equal those measured before the clock driver, P723 step 1), that wakes and refusals leave a dense quiescence
unchanged, and, on the asked clock with `hostsim_settle`, that a wake due every second keeps the host from being quiet
(`HOSTSIM_NOT_QUIET`), a wake an hour away does not, and a refusal to the clock delays the quiet. The club runs on a disk sized from its configuration (the push
mark plus 16 MiB, `apps/club/app/tests/club_disk.h`); on the 48 MiB default it is below the push mark, the start holds
its input and never comes to rest. Since the club holds Money and Outside (T650c) its first quiescence is at 10,000 ms
after 15 turns, not 7,000 after 5: Outside's start sessions (iCash twice, D1, Viva) run their outcalls until 4 s after
the start, and the two later points move by the same 3 s and 10 turns. Since CU3 (P751) the loop does not sleep while
a host inbox holds input (`drvloop_wait_ms` is 0, `evhost_has_input`), so a pushed tick is stepped in its own turn: every
second takes about two turns, the tick's turn and one that waits for the next second, still one sleep a second, and the
club's points come a second sooner (9,000 after 18 turns, then 21,000 and 29,000). `hostsim_serve_test`'s idle server
takes at most 121 turns in 60 s for the same reason; `hostsim_idle_waits` stays 0.

A root whose `root_config.clock_mode` is `DRVCLOCK_ASKED` (P725) has its clock tick only the seconds a module asked
for. `hostsim_settle` is the quiescence of that mode: it turns until the host is calm, and while a binding of the clock
has a second due at or before the next whole second it moves the simulated clock to that second and turns again, so
work owed a second at a time runs one second per link and no further. It never waits the 2,000 ms window, and while
the host is calm a client wait with nothing scripted does not move time; while it is not calm (a driver that is not
idle, a held issuer input) the wait moves time as a real host would, so a held tick goes in at its next second
(ruling CT2). A wake two seconds or more away ends it. `hostsim_settle_calm` is the same settle without moving the clock to a
second due: it ends as soon as the host is calm, so a wake one second away is left for later (ruling CU2: a scripted
crash that follows a call lands before the call's push leaves); in dense mode it is `hostsim_quiesce` too. In dense
mode it is `hostsim_quiesce`. `hostsim_second` is the clock's whole second now. `hostsim_clock_gap` takes one
`clockwake_probe` per module (`lib/mod/clock/catalog/clockwake.h`) and, in asked mode only, reports the first
instance whose need is not covered: a need of `seconds` is covered when its binding (same system, the scope of its
tick kind) holds a tick, ticked this second, or is due within `seconds`; the need reads the wall clock in microseconds
(`INT64_MIN` when unsynced). The gap names the system, instance, binding, need, the module's `wake_s`, due and now.

## Clients

`hostsim_client_at(sim, at_ms, bytes, len)` scripts a connection that arrives at `at_ms` with those bytes;
`hostsim_client_more` adds bytes that come at a later time, `hostsim_client_end` the client's end of stream (a
half-close), `hostsim_client_reset` a reset. `hostsim_post` builds a `POST` (path `/mcp` unless given, the token as
`Cf-Access-Jwt-Assertion`, extra header lines, `Content-Length`, the body). Connections are accepted in arrival order;
what the server sends is kept per client (`hostsim_answer_of`, `hostsim_body_of`); `hostsim_settled` is true once the
server closed the connection or the client was refused. 16 clients per run, 81,920 request bytes and 331,776 answer
bytes each (five `http.send` parts fit).

## The HTTPS transport

Rules answer by host and path (`hostsim_rule_add`): the first rule whose host and path equal the request's and that
has uses left (`times`, 0 for every exchange) answers with its outcome, status, `Retry-After`, body and `exchanged`;
a `delay_ms` moves the clock, and one past the exchange's deadline is `TIMEOUT` with `exchanged` 1. A body longer than
the driver's room is `TOO_LARGE`, `exchanged` 1, as `httpsx` answers. A request no rule takes goes to the
configuration's `serve` (with `serve_context`) when one is set: it fills the reply and the answer room as a driver
would and returns the outcome; the parity runner answers the outside services this way, from the request's whole
wire. Without `serve`, a request no rule takes is `UNREACHABLE` with `exchanged` 0 and counted in
`hostsim_unmatched`. Each rule counts its exchanges (`hostsim_rule_used`, a count per logical request), and the first 64
exchanges are logged with their time and rule (`hostsim_exchange_at`).

## The key fixture

The key fixture is `tools/parity/keys` (T600e), read through its `c_embed` targets: `hostsim_jwks` (the JWKS),
`hostsim_token(name)` (a pre-signed token of `tokens.txt` by name), `hostsim_setting(name)` (`config.txt`),
`hostsim_issuer_host`, and `hostsim_serve_keys(sim)`, a rule that serves the JWKS for the issuer's
`/cdn-cgi/access/certs`. The default credentials name its issuer, audience and reader in enforce mode, and the wall
clock starts at 1,800,000,000, inside the fixture's case clock (1,700,000,000 to 1,900,000,000).

## Files, faults and the event file

`hostsim_files(sim, place)` gives the data, blob or credentials directory. The blob directory is a `simfs` of 8 MiB unless the configuration's `blobs` gives storage, its size and the data size (a place the storage cannot hold keeps the 8 MiB one): the blobs driver keeps the push mark free, so an application whose push mark is above 8 MiB (the club's is about 76 MB) stores no answer as a blob without it; the parity runner gives the push mark and 16 MiB. A configuration's `data_place` names the `simfs` behind its `data` port when the caller owns one: `hostsim_fault` arms it, its death is a crash and the next start revives it. `hostsim_fault` arms a `simfs` fault; a
`DIE` that fires makes the process crash at the end of that turn (it never runs the exit path, as a power loss), and
the next `hostsim_start` revives the directory (which also disarms its other faults). `hostsim_room(sim, free)` leaves
`free` bytes free in the data directory, `hostsim_room_back` gives the room back. `hostsim_push_mark(root)` is the
free space the root's host will need to take requests, known before any start: `root_push_mark` over the root's host
with the space reserve `evhost_drain_bytes`, as `root_start` computes it (`the_push_mark_is_known_before_the_start`
compares it with the running host's); `perf_bench sim` sizes its simulated data directory from it. `hostsim_state` reads a selector of
the running host. With no process running, `hostsim_records` visits the event file read-only and `hostsim_replay`
runs `evreplay` over it; both use the template's memory and tables, which only a running host uses.

## Choices where the contract is silent

- Section 8 names the fixture `lib/sim/hostsim/tests/fixtures/keys` (copies of `tk_tokens_*.c` and a JWKS of
  `tk_moduli.c`). Those tokens are valid for 600 s only, so exit item 8 (keys a day old) could not run on them;
  hostsim serves the parity fixture instead, whose tokens cover the whole case clock (the brief names it as the key
  fixture).
- "Service and operation" of section 8 are the request's host and path: the transport sees only the wire.
- A crash refuses the clients waiting at the listener, as a closed listening socket resets its queue; the next process
  accepts only clients that arrive after it.

## Tests

On a fixture application of their own (`tests/fixture_app.c`): Front with `outcall.queue`, `signin.check`,
`signin.fetch` and a desk module that answers every request with its token verdict and email. `hostsim_serve_test`,
`hostsim_listener_test` (the wait with nothing to watch, readiness, refused clients, no spin), `hostsim_https_test` (rules,
the `serve` hook for a request no rule takes, a blob place of the caller's size), `hostsim_keys_test`,
`hostsim_life_test` (quiescence, lock, port, stop, crash and restart, a real-file port, a stall,
the comparison with `root_run`), `hostsim_crash_test` (a `DIE` at every write point of a call: one answer or none,
replay `SAME`), `hostsim_space_test` (low space holds requests; they are served in order when room returns),
`hostsim_quiet_test` (quiescence under the dense clock lands on pinned points, on this fixture, J1 and one club
start, section Quiescence; a pending wake, a far wake and a refusal to the clock, on `tests/wake.c`: one system that posts `clock.wake`),
`hostsim_asked_test` (on `tests/wake.c` with `tests/asked.c`, a desk module that asks for its own ticks: the simulated
clock drives the asked clock; a settle runs three owed seconds in two seconds after the first tick (which takes the
first, ruling CT1) and stops; a settle stops short of a wake two seconds away; a calm settle leaves a wake one
second away (CU2); a dense settle; no gap while every need is asked, a gap when the module forgets its wake, none in
dense mode; a client
reset as a step of `hostsim_asked_fuzz`, which runs runs, settles, resets, restarts and turns and fails on any gap),
`hostsim_cadence_test` (the club's root with the dense clock, the fallback of P751 while it lasts, on its configured
disk, after a quiescence at a whole second `W`: ten seconds of `hostsim_run_for` give each of the fifteen clock bindings
ten ticks stamped `W` to `W + 9` (`W + 1` to `W + 10` before CU3, when the loop slept with the tick queued), `at_s` one apart,
`missed` and `asked_s` 0; it needs every system's inbox to take all its ticks of a second: Venue's and Money's five inputs, rulings
CG1 and CI1).

The key fetch of section 8 (ruling AR2), on the same fixture and the fixture's keys:

| File | What it proves |
|---|---|
| `hostsim_fetch_test` | `a_fetch_follows_every_start` (a stop, a crash and a restart each fetch again, reason `START`), `the_keys_are_empty_after_a_start_until_its_fetch` (J5), `tokens_are_no_keys_until_a_fetch_succeeds` (verdict 5 after a failed fetch, signed in after the next one), `a_fixture_token_signs_a_caller_in`, `a_fetch_answered_from_a_blob_fills_the_keys` (a document of 65,450 bytes, above the driver's inline limit), `a_keys_answer_stored_as_a_blob_reaches_the_demo_front` (the same answer counted in `outcall.blobs`) |
| `hostsim_storm_test` | `keysync_storm_test.c`'s token cases: a burst of 16 unknown-key calls starts one fetch, unknown keys every 30 seconds fetch once a minute and then, since the fetch marks (P737), every 90 seconds (a call exactly 60 seconds after a marked start finds its age at 59), an unknown key at 59 seconds waits and one at 60 fetches, a start is never paced |
| `hostsim_echo_test` | `an_answer_refused_by_the_echo_check_is_said_once` (a secret held for the issuer host echoed in the keys answer: one line `hostsim: https: <host>: answer refused (<n> bytes): ...` captured through `say`, the secret itself in no line) |
| `hostsim_backoff_test` | its back-off cases: 60, 120, 240, 480, 900, 900; the hourly fetch after a success that follows failures (3,601 seconds after its end since the success mark, P737); `Retry-After` 1800, 7200 (capped at 3600), 0 and 30 (60) |

`tests/storm.c` steps the host turn by turn and notes each fetch's start and end in seconds counted by Front's ticks
(the book's seconds less the pace's age), so the gaps are exact whole seconds as in `keysync_storm_test.c`. A call
meant to be handled at a given age arrives half a second after the tick that brings the age before it: a turn pushes
its tick before the socket driver reads, so a call that arrives exactly at a tick's time is handled after that tick.
Two differences from today's test, both of the host and not of the pacing: a burst is 16 calls (`HOSTSIM_CLIENTS`),
not 100; the hourly fetch counts its hour from the end of the successful fetch (`ok_age_s` is set by the ended
status), which here is two ticks after its start, so the test measures the hour from the end. `keysync`'s
`wanted_without_a_clock_or_with_a_bad_reason_does_nothing` needs a hand-made `signin.keys_wanted`, which no client
can cause; `signin.fetch`'s own tests cover it.

The J1 test (`hostsim_j1_test`, `tests/j1_*.c`) runs its own application: two tool systems, `alpha` (system 1) and
`beta` (system 2), each with one subsystem in slot 1 holding `call.unwrap_<n>`, `declare.rows` with one tool, and an
echo module that answers every `call.asked` with its system, slot and tool; and a Front (system 3) of the real
generic modules, as the demo's Front composes them (`http`, `mcpserve.serve`, `mcpserve.reply`, `caller.directory`,
`endpoints.table`, `declare.rows`, `signin.check`, `signin.fetch`, `outcall.queue`), declaring the families `alpha`
and `beta` with one action each and no people list. A reader signs in with the fixture's `service_reader` token. It
proves that both tools are accepted at addresses `{1, 1}` and `{2, 1}`, that each call is answered by its own system
only, that no envelope or `call.asked` reaches the other system, and that the file replays `SAME`.

## Key fetches answered from a blob

A key fetch whose answer goes to a blob needs Front to take `io.blob_stored` as an input; ruling AV1 has every system
that binds `outcall.request` to the HTTPS driver declare it, and `outcall.queue` folds it into `outcall.blobs`. The
fixture declares it, gives its `outcall.queue` the system number as `initial`, and
`a_keys_answer_stored_as_a_blob_reaches_the_demo_front` (`hostsim_fetch_test`) proves a 65,450-byte keys answer is
counted as one stored blob of the fixture's Front, fills the keys, and replays `SAME`.
