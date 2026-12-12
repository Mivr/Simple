# signin/fetch

`signin.fetch` is the generic pure module that keeps the sign-in keys fresh. It asks the outgoing call queue
(`outcall.queue`, service 1) to fetch the issuer's key set, paces its fetches by seconds counted from ticks, turns
the queue's `outcall.go` into the `outcall.request` the HTTPS driver performs, reads the driver's
`outcall.answered` with `lib/fmt/keyset`, and gives the keys it read to `signin.check` in `signin.keys_fetched`.
One instance, in Front's `mcp` subsystem beside `signin.check` and `outcall.queue`. The contract is
`plan/wave5/host.md` 4.13, 3.7, 3.8, 3.11, 6.6, 6.7, D18 and the T566 row; rulings T1, T3, T4, U, V, W, AE1, AE2,
AF1. Its logic is a copy of today's `systems/club/access/keysync` (pacing) and the request and answer half of
`keywire` (D28), with times replaced by ages counted by ticks.

| Part | Content |
|---|---|
| module name | `signin.fetch`; descriptor `fetch_module` (`signin_fetch.h`) |
| handlers | `clock.tick`, `signin.issuer`, `signin.keys_wanted`: emit `signin.fetch_status` and `outcall.want` (1 each); `outcall.go`: `outcall.request` (1); `outcall.answered`: `outcall.result` and `signin.keys_fetched` (1 each); `outcall.done`: `signin.fetch_status` (1); `signin.fetch_now`, `rt.started`: nothing but the wake; every handler may add one `clock.wake` |
| folds | `signin.pace` (`signin_pace`, 328 bytes) from `signin.issuer`, `signin.fetch_now`, `signin.fetch_status`, `outcall.go`, `clock.tick`, `clock.wake`, `signin.hold`, `rt.started` |
| reads | `signin.pace` |
| slots | 0 `clock.tick`, 1 `signin.issuer`, 2 `signin.keys_wanted`, 3 `signin.fetch_now`, 4 `signin.fetch_status`, 5 `signin.keys_fetched`, 6 `outcall.want`, 7 `outcall.go`, 8 `outcall.request`, 9 `outcall.answered`, 10 `outcall.result`, 11 `outcall.done`, 12 `clock.wake`, 13 `signin.hold` |
| state | `fetch_state {signin_pace pace;}` |
| scratch | `signin_fetch_scratch {_Alignas(16) unsigned char parse[8192];}`: the `keyset_session_t` at 0 (2,640), the parse arena at 2,640 (4,720), `https://` and the issuer at 7,360 (264), the request's host at 7,624 (568); then `signin_fetch_after` at 8,192 (368): the copy of the pace the step folds its own records into, its head, `begun` and `gave_keys` |

The module is pure: no writable data, no I/O, no call into another module, no allocation, no recursion. Besides the
catalogs it uses `lib/fmt/keyset` (issuer host, request, document) and `lib/base/core` (arena and buffer).

## The fetch, a conversation (ruling AE1)

A fetch is opened by the fold of the module's own `signin.fetch_status {started}` and closed by the fold of its own
`signin.fetch_status {ended}`, which it emits on the queue's `outcall.done` for its call. The queue answers every
want exactly once (`OK` to `NOT_CONFIGURED`, `LIMITED`, `UNKNOWN` for a call in flight at a restart, `LOST` when no
result came in its 30 seconds), so every fetch ends. `rt.started` does not close it: the queue's `UNKNOWN` done in
the start step does. A want still queued at a restart goes after it (W2), and the fetch goes on.

| Record | Condition | Emits | Fold of `signin.pace` |
|---|---|---|---|
| `signin.issuer` | the host is accepted by `keyset_issuer_host` (after `https://`), nothing in flight | start, `START` 2 | issuer replaced when its part is inside the tail (0 bytes clears it) |
| `clock.tick` | issuer known, nothing in flight, due with the ages this tick leaves | start, `MANUAL` 5 when asked, else `SCHEDULE` 1 | every age plus `1 + missed`, saturating |
| `signin.keys_wanted` | reason 3 or 4, issuer known, nothing in flight, may trigger | start with that reason | none |
| `signin.fetch_now` | | nothing | `asked` 1 |
| `outcall.go` | service 1, call in flight | `outcall.request` | `go_seq` = the go's `seq` (same condition) |
| `outcall.answered` | a call in flight, `go_seq` not 0 and equal to the answer's | `outcall.result`; on `OK` also `signin.keys_fetched` | none |
| `outcall.done` | service 1, call in flight | `signin.fetch_status {ended}` | none |
| `signin.fetch_status {started}` | (own record) | | `last_call` = `in_flight` = call, `reason`, `start_age_s` 0, `start_s` the step's wall second (0 unknown), `asked` 0, `go_seq` 0 |
| `signin.hold` | | | `hold_slots` = `slots` (at most 4); nothing else, and `rt.started` keeps it (P767) |
| `signin.fetch_status {ended}` | (own record) call in flight | | `in_flight` 0, `go_seq` 0, `fetches` + 1; `OK`: `ok_age_s` 0, `ok_s` the step's wall second (0 unknown), `failures` 0, `n_keys`, `n_skipped`; else `failure_age_s` 0, `last_outcome`, `last_http_status`, `retry_after_s`, `failures` + 1 (at most 255), `failed_fetches` + 1 |
| `rt.started` | | nothing | `go_seq` 0, `asked` 0 |

"Issuer known" is a held issuer of 1 to 253 bytes that `keyset_issuer_host` accepts. "In flight" is `in_flight`
not 0. A start emits `signin.fetch_status {started, call = last_call + 1 (1 after UINT32_MAX), reason}` and
`outcall.want {call, service 1, operation 1, budget_ms 10000, attempts_max 1, arg 56 zero bytes}`; the queue sends
it at its next tick.

## Pacing, in seconds counted by ticks (ruling AE2)

Copied from `keysync_pace.c`, with ages for times: `backoff(failures)` is 0 for 0, else 60 doubled per failure after
the first, at most 900; `wait` is 0 without failures, else `max(backoff, min(retry_after_s, 3600))`.

- Due at a tick: asked; or without failures, never fetched (`fetches` 0) or `ok_age_s` at least 3,600; or with
  failures, `start_age_s` at least `wait`. The tick handler judges the ages the tick's own fold leaves (the same
  function), so a fetch is due in the tick that brings its age to the mark.
- A token-triggered fetch may start when nothing was ever started (`last_call` 0, today's `started_utc == 0`) or when
  `start_age_s` is at least `max(60, wait)`. That handler runs outside a tick step, where the counted ages stand still between
  the asked clock's ticks, so it judges the ages at the step's time (ruling CT3, M1 amended): an age is the larger of
  the counted age and the wall seconds since `start_s` or `ok_s`, less the one second a mark would not count (`ok`
  always, a start of reason 2, 3 or 4). An unknown time on either side leaves the counted age.

No stamp is compared in a tick step, and a wall clock set back never shortens an age: a tick of unknown time
counts like any other, and the first tick after a long stall carries the missed seconds and makes every wait due.

## The wake (P751, `plan/wave5/perf-ticks.md`)

The pace's `wake_s` is the wake the module last asked for; the folds of `clock.tick` and `rt.started` set it to 0 and
the fold of its own `clock.wake` takes the least nonzero `after_s`. Every handler copies the pace into the scratch,
folds the step's input and each status it emits into that copy (`fetch_send_status`), and asks for the need of the
copy (`src/signin_fetch_need.c`):

| State of the copy | Need |
|---|---|
| a fetch in flight, or no issuer known | none |
| `asked`, or an age set outside a tick step and not yet counted (a mark) | 1 |
| no failures, never fetched | 1 |
| no failures | 3,600 minus the ok age, at least 1 |
| failures | `wait` minus the start age, at least 1 |

The ages are the counted ones in the tick handler and the ages at the step's time in every other handler and in
the probe (`fetch_need_at`; CT3). The tick handler posts the need from the tick's `at_s` and the start handler after the start; the others post under
M9: 1 (or the need when the input's time is known) only when the need is below the held `wake_s` or none is held. A
step that gives keys also asks for 1, so `signin.check` takes them at the next tick. Marks (`start_fresh`, `ok_fresh`,
`failure_fresh`) are set when a start of reason 2, 3 or 4 or an end folds; the next tick clears them and ages the
marked age by its `missed` seconds only, without the tick's own second, so the wake from a step at an unknown time
never comes a second early and a jump of the clock right after a fetch still counts (P767, ruling CW4: before, a
marked age stayed as it was whatever `missed` was, so a 7-day jump just after a good fetch left `ok_age_s` at 0
while `signin.check`'s `age_s` counted the 7 days). Starts in a tick step
(`SCHEDULE`, `MANUAL`) carry no mark, so the back-off and the hourly gap keep their seconds.

## The request and the answer

The request is `keyset_build`'s, the configuration getter answering `ACCESS_ISSUER` with `https://` and the held
host: `GET`, the host, the path `/cdn-cgi/access/certs` as a template of one `LITERAL` segment (the 4-byte
`cred_segment` header and the 21 text bytes, `path_bytes` 25, the form the HTTPS driver's fill needs), no type, authorization, capture or body; `answer_max` 65,536, the
go's `starts`, `start_by_us` and `deadline_us`, the go's budget (at most 15,000 ms), `go_seq` the go's `seq`. A go
whose operation `keyset_build` refuses gets no request; the queue ends that call `LOST`.

The driver's outcome maps as the queue's codecs do: `ANSWERED` 0 to `keyset_parse`'s reading; `UNREACHABLE` and
`TLS` to `UNREACHABLE`, `TIMEOUT` to `TIMEOUT`, `TOO_LARGE` and `NO_ROOM` to `TOO_LARGE`, `BAD_ANSWER`, `NO_SECRET`
to `NOT_CONFIGURED`, `BUSY` to `LIMITED`, `AGAIN` and any value above 9 to `UNKNOWN`. `keyset_parse` reads the body
(inline, or the blob `ev_view_blob` gives for `blob_hash`; an unreadable blob is an empty body) over the session in
the scratch: 401 and 403 `UNAUTHORIZED`, 429 `LIMITED`, any other status but 200 `REFUSED`, 200 with a refused
document `BAD_ANSWER` with `doc_rc`, 200 with a read document `OK`. The result carries the 48-byte `keyset_done_t`,
`retry_after_s` capped at 3,600, the status (0 above 599) and `exchanged` as 0 or 1. On `OK`,
`signin.keys_fetched` carries the held issuer and the session store's `n_keys` records of 656 bytes, nothing more.
A failed fetch emits no keys, so good keys stay until a fetch replaces them.

`signin.fetch_status {ended}` carries the done's outcome (`UNKNOWN` above 10, ruling T3), `keys` (0 when the
done's count is above 4), `skipped`, `dropped`, the status (0 above 599), `retry_after_s` (at most 3,600) and the
started reason (`SCHEDULE` when the held one is out of range). No payload holds a time (S4).

## Waits (6.7) and replies (rulings T4, V1)

| End | What happens |
|---|---|
| the answer | its result reaches the queue in the same step; the queue's done ends the fetch there |
| no answer | the queue's `LOST`, 31 ticks after the go; the back-off then counts from the fetch's start |
| a restart | the queue's `UNKNOWN` for a call in flight; `go_seq` and `asked` fold to 0, and the root's `signin.issuer` starts the next fetch |
| a second answer, an answer after the end, an answer to another go | nothing: `go_seq` is 0 or another |
| a refused step | the step's outputs are dropped and the fetch stays in flight until the queue's done, which the queue owes exactly once |

## Values from records (ruling T1)

Every value from an event or from state is checked before use: the issuer part against 253 and the tail, the held
`issuer_bytes` against 253 before any copy, the store's `n_keys` against 4, the keys part as `n_keys` times 656.
Ages add `1 + missed` in 64 bits and saturate; `fetches` and `failed_fetches` saturate at `UINT32_MAX`, `failures`
at 255; the call number wraps from `UINT32_MAX` to 1; `retry_after_s` is capped at 3,600 before any use. Every
emitted record is inside its catalog ranges whatever the state holds.

## Files

| File | Content |
|---|---|
| `signin_fetch.h` | constants, the scratch and state types, the descriptor |
| `src/signin_fetch_on.c` | starts, the tick, issuer, keys-wanted and go handlers |
| `src/signin_fetch_answer.c` | the answered and done handlers |
| `src/signin_fetch_fold.c` | the folds of `signin.pace` |
| `src/signin_fetch_pace.c` | the pacing (`signin_pace_*`), ages, issuer checks |
| `src/signin_fetch_need.c`, `src/signin_fetch_wake.c` | the need of a pace; the copy, the status sends, the wake posts, the probe |
| `src/signin_fetch_wire.c` | the request, the answer's reading, the driver outcomes, the ended record |
| `src/signin_fetch_rules.h`, `src/fetch_glue.*` | shared declarations; the glue of `runtime.md` 5.2 |

## Tests

The bench (`tests/signin_fetch_bench.*`, `runtime.md` 3.12b) is Front's `mcp` subsystem in small: `outcall.queue`,
`signin.check`, `signin.fetch` and a test instance that refuses a step on `signin.fetch_status` when asked, over the
`clock`, `io`, `http`, `signin` and `outcall` libraries, with a blob window and a ledger of every output. The kit judges every step's `clock.wake` against the least of the
three modules' needs (`posters` 3).
`tests/signin_fetch_doc.*` builds key documents with invented moduli (no network, no real key).

| File | What it proves |
|---|---|
| `signin_fetch_flow_test.c` | `starts_a_fetch_after_every_start`, the request and the want, a document filling `signin.keys`, `no_time_in_any_payload` |
| `signin_fetch_pace_test.c` | every case of `keysync_pace_test.c` on ages: `backoff_doubles_to_900`, `retry_after_capped_at_3600`, due after an hour, asked, the one-minute trigger, `keys_wanted_spaced_one_a_minute`, `a_trigger_counts_the_seconds_that_passed_without_ticks` (CT3), `fetch_now_starts_at_the_next_tick`, no issuer |
| `signin_fetch_react_test.c` | `keysync_react_test.c`'s state and input table, the order of the start's records, call numbers, the ended record, a success |
| `signin_fetch_answer_test.c` | every response row of `keywire`'s `parse_test.c` with its outcome, the driver outcomes, `Retry-After`, a body over 65,536 bytes, `body_from_a_blob`, a blob not held |
| `signin_fetch_keys_test.c` | `refuses_keys_not_whole_records`, only the records read, `a_failed_fetch_keeps_the_keys`, `a_withdrawn_key_is_dropped` |
| `signin_fetch_wait_test.c` | `a_wait_open_at_a_restart_is_settled`, `a_call_in_flight_at_a_restart_ends_on_its_unknown_done`, `a_wait_with_no_answer_ends_at_its_deadline`, `an_answer_after_the_wait_ended_changes_nothing`, T4's two, T3's `an_outcome_it_does_not_know_ends_the_fetch`, `a_refused_step_leaves_the_conversation_open`, a refused start step |
| `signin_fetch_clock_test.c` | the three clock tests of 6.7, `a_tick_of_unknown_time_still_counts`, saturation |
| `signin_fetch_stored_test.c` | ruling T1: stored extreme statuses, issuers, gos, answers and phases; a stored start over an open fetch drops the old go |
| `signin_fetch_ages_test.c` | P767: after a jump of 7 days, 25 hours, 61 s or none, `signin.check`'s `age_s` is `ok_age_s` + 1 (the pace's ages lag one second, as `signin_pace_ages_at` does for `ok_s`), and both cross their marks together |
| `signin_fetch_wake_test.c` | `an_answer_marks_its_ages_and_posts_1`, `fetch_now_posts_1`, `the_need_between_ticks_counts_from_the_answer_time` (CT3), `in_flight_posts_nothing`, `started_posts_need` |
| `signin_fetch_answer_fuzz.c` | stored `signin.fetch_status`, `signin.issuer`, `outcall.go`, `clock.tick` and `signin.fetch_now` records with extreme values folded first; then ticks of any time and `missed`, issuers, tokens, answers (documents good, bad and damaged, any status, driver outcome and go), restarts, dones and gos with out-of-range fixed parts; every step must pass the engine's checks and the kit's wake judge (a raw fold, a delivery and a refused step fold a wake of 1 behind them, D5), and the pace, the fetch's one start and one end per step, every stored status fold (only an own start or end changes the pace, and both clear `go_seq`), the one result per awaited answer and every keys part are checked |

`keysync_pace_test.c`'s `make_wanted` and `status` cases have no counterpart: the command is gone and Outside's
status copy reads the `signin.fetch_status` records (S4). `keysync_storm_test.c`'s hours of scripted answers run in
`lib/sim/hostsim/tests` (4.13).
