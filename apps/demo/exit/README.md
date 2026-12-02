# apps/demo/exit: the phase 1 exit check

The exit check of `plan/wave5/runtime.md` section 11 (task T529): the demo application (kiosk and tally) run on
`lib/sim/simfs` with `simclock` as the wall clock, every guarantee of the runtime shown on the scenario of 64 asks,
plus `demo_perf` and `demo_bench`, which measure production settings (`check_states` off).

## Layout

| Path | Target | What it is |
|---|---|---|
| `load/` | `:load` | the ask load: random asks (`simrng`), the payload, push and drain, a room (tables, memory, fake lock, guard) and a production `evhost_config`. Used by the tests, `demo_perf` and `demo_bench` |
| `variant/` | `:variant` | the test-only variants of section 11: tally counters that add `amount + 1`, emit an undeclared kind for counter 7, write one byte backwards into the previous record (counter 9), or write through a const-dropping cast into the handled `counts.add` (counter 9); a fold-only `counts.seen` module; the application variants built from them |
| `tests/exit_*.c` | `:exit_kit` | the harness: static simfs (1 MiB), rooms, the process-local fake lock, the `tear_port` wrapper (8.9), the driver that records every delivery and stands in for the effect driver, the scenario, the file walk, the model, the checks, the crash harness and the converter |
| `tests/crash_steps.c` | `:crash_kit` | the crash, redelivery and torn-group loops shared by the split targets (compiled into each target, since a library may not depend on ctest) |
| `perf/demo_perf.c` | `demo_perf` (`c_perf`) | the perf driver |
| `bench/` | `:bench`, `demo_bench` (`c_binary`) | the bench on `lib/io/posix_fs` and `lib/io/posix_clock` |

## Independence

No expected value comes from the code under test:

- **The file** is read by the test's own walk (`exit_walk.c`): `rawfile_open` read-only with a visitor, copied into a
  table; answers are matched to asks by following `cause` and RECEIVED origins in that table, never through `evlink`.
- **States** are compared with the test's own fold of the file's records (`exit_model.c`: book, roster, totals,
  labels, next numbers), written from section 4.6 and rulings T2, T4, T5, not with the modules' fold functions.
- **Outcomes and totals** come from the test's own model of the desk and the counter (`exit_model.c`), run over the
  scenario in push order.
- **Routes** are matched by the test from `demo_application.routes` (`exit_links.c`), not by `evlink`.
- **Deliveries and effects** are counted by the driver (`exit_driver.c`) as they happen, with `simfs_fsyncs`,
  `evhost_synced_end` and the `again` flag recorded at each call.
- **Faults** are injected through `simfs` and the test's `tear_port`; nothing in the runtime is edited.

Every central guarantee has a committed negative test, named `..._is_caught`, that breaks the evidence on the
test side (a changed byte, a dropped record, an injected delivery) and shows the check fails.

## Tests

Measured 2026-12-02 by running each target's binary with `--out /dev/null`, machine load average 13 to 18 (other
builds running). Every target is under 5 s in both modes; none had to be split further. The ctest limit is 10 s.

| Target | ctest cases (negatives in italics) | What it proves | Independent of | Release s | San s |
|---|---|---|---|---|---|
| `demo_run_answers_every_ask` | `demo_run_answers_every_ask`, *`demo_run_answer_missing_from_the_file_is_caught`*, *`demo_run_wrong_total_is_caught`* | every `desk.ask` record has exactly one `desk.answer` matched by `cause` and a delivered answer; outcomes and totals equal the model; outcomes 1 to 5 occur, 6 does not; `desk.book` (waiting 0) and `counts.totals` equal the model | desk, counter, evlink, the modules' folds | 0.04 | 0.07 |
| `routed_steps_carry_the_origin_stamp` | `routed_steps_carry_the_origin_stamp`, *`routed_stamp_check_changed_stamp_is_caught`* | RECEIVED and its step carry the origin's `time_us`; answers 1 to 3 carry the ask's stamp; kiosk's stream steps back in time at least once; recovery and replay accept it | evstep stamping | 0.05 | 0.07 |
| `answers_leave_only_after_their_commit_sync` | `answers_leave_only_after_their_commit_sync`, *`commit_sync_check_early_delivery_is_caught`* | at each `deliver`, `simfs_fsyncs` grew by 2 since the group's commit began and the record lies below `evhost_synced_end` | evhost's own bookkeeping | 0.03 | 0.05 |
| `cross_system_delivery_is_exactly_once` | `cross_system_delivery_is_exactly_once`, *`exactly_once_check_repeated_delivery_is_caught`* | every RECEIVED names the next routed record of its target through the right route, equal payload, origin in an earlier group; per-route counts match; nothing pending | evlink (routes matched by the test) | 0.04 | 0.06 |
| `recovery_matches_live_state` | `recovery_matches_live_state`, *`recovery_check_resealed_change_is_caught`* | a reopened host has byte-equal states and equal next numbers | the modules' folds | 0.03 | 0.05 |
| `crash_points_1`, `crash_points_2` | `crash_at_every_write_point_recovers`, *`crash_check_lost_acknowledged_group_is_caught`* (1), *`crash_check_state_with_a_record_dropped_is_caught`* (2) | for every k in 1..K (K = 108): DIE k, revive, reopen `EVHOST_OK`, replay `SAME` with equal states, re-push, run to idle; final states equal the own fold and the model's totals; every distinct request answered once and delivered; no early, doubled or wrongly flagged delivery; links sound | evhost recovery, evreplay | 0.65, 0.97 | 0.95, 1.25 |
| `redelivery_points_1`, `redelivery_points_2` | `redelivered_effect_is_not_performed`, *`redelivery_check_first_delivery_marked_again_is_caught`* (1), *`redelivery_check_effect_performed_twice_is_caught`* (2) | for every k: no answer counted as an effect twice; every answer delivered again has `again` true and is an unknown outcome; the stand-in pushed from inside `deliver` returns `EVHOST_OK`, with `evhost_synced_end` and `evhost_starts` answering, and its step comes after kiosk's `rt.started`; the R2-2 case occurs | evhost redelivery | 0.17, 0.55 | 0.26, 0.66 |
| `torn_group_<g>_head`, `torn_group_<g>_tail`, g = 1..4 | `torn_group_at_every_byte_recovers` | `TORN_APPEND` j at every record boundary ±8 of the group's records (head: first half of the records, tail: the rest and every j of the COMMIT 0..39), `DIE` 2 on the truncate; reopen cuts the torn group (torn bytes equal j or records + j), replay `SAME`, continuation as for crashes | evhost recovery | 1: 0.39, 0.83; 2: 2.24, 2.49; 3: 1.71, 2.19; 4: 1.58, 2.11 | 1: 0.47, 1.10; 2: 2.43, 3.12; 3: 2.18, 2.82; 4: 2.19, 2.56 |
| `sync_failure_stops_host_and_recovers` | same | `FSYNC_IO` on records and on COMMIT: `EVHOST_IO`, push `EVHOST_NOT_OPEN`, `evhost_state` NULL, no outlet of the group delivered, file at the synced end, reopen recovers | | 0.03 | 0.05 |
| `failed_truncate_refuses_reopen` | same | torn records then `FSYNC_IO` on the truncate: `EVHOST_IO`; reopen `EVHOST_POISONED` with the same and a fresh guard; replay verifies; after `rawfile_unpoison` it opens and cuts | | 0.02 | 0.03 |
| `full_disk_stops_host_and_recovers` | same | `NO_SPACE`: `EVHOST_NO_SPACE`, then recovers with a larger limit | | 0.01 | 0.03 |
| `free_space_marks_hold` | same | the 65th push is `EVHOST_FULL`; free space between `S` and `P` refuses pushes while queued work runs; below `S` `EVHOST_LOW_SPACE`, nothing written, host open | | 0.02 | 0.03 |
| `link_and_inbox_alternate` | same | 20 asks queued and 20 routed records pending: kiosk alternates, starting with an ask | | 0.01 | 0.02 |
| `unfinished_import_is_refused` | same | no ended mark: `EVHOST_LINKS` (`EVLINK_IMPORT`), file unchanged; replay `IMPORT`, folds with `fold_only`; DIE k = 1..4 during the creating `replace`: absent or `EVHOST_LINKS` | | 0.00 | 0.02 |
| `stray_write_into_earlier_step_is_not_committed` | same | `check_states` off: `EVHOST_DAMAGED`, nothing of the group written, reopen `EVHOST_OK` | | 0.01 | 0.02 |
| `raw_write_into_handled_record_is_refused` | same | refused with `EV_REFUSED_SEAL_BROKEN`, file valid and reopens | | 0.00 | 0.02 |
| `second_writer_is_refused` | same | `EVHOST_LOCKED`, file unchanged | | 0.02 | 0.03 |
| `replay_of_clean_run_is_same` | `replay_of_clean_run_is_same`, *`replay_check_changed_byte_is_caught`* | `SAME`, steps equal the inputs, states equal the host's | evreplay (steps counted from the walk) | 0.05 | 0.07 |
| `same_inputs_write_the_same_file` | `same_inputs_write_the_same_file`, *`same_inputs_check_changed_input_is_caught`* | two runs of the scenario write byte-equal files | | 0.05 | 0.08 |
| `replay_finds_changed_handler` | same | `amount + 1` variant: `DIFFERENT`, tally, the offset of the first differing `counts.added` | | 0.03 | 0.05 |
| `refused_step_is_stored_routed_back_and_replayed` | same | input and `rt.step_refused` (reason 1, cause, origin kiosk) stored, routed back, both delivered, states equal a refold inside `deliver`, replay `SAME` | | 0.01 | 0.02 |
| `refusal_limit_stops_host` | same | limit 2, three refusing asks: `EVHOST_REFUSALS` after the second refusal's group is delivered | | 0.01 | 0.02 |
| `every_start_is_announced_by_both_instances` | same | roster counts 1, then 3 from each system; payloads differ only in system and label | | 0.02 | 0.03 |
| `outlets_of_last_group_are_delivered_again` | `outlets_of_last_group_are_delivered_again`, *`last_group_check_missing_redelivery_is_caught`* | `report.redelivered` equals the last step group's outlets, same (system, seq, time), `again` true | | 0.03 | 0.05 |
| `outlet_set_of_the_file_limits_redelivery` | same | a build adding `desk.waiting` as an outlet redelivers no `desk.waiting` of an old group | | 0.02 | 0.03 |
| `removed_route_still_replays` | `removed_route_still_replays`, `removed_route_variant_as_stated_fails_the_wiring_check` | see "Finding" below | | 0.05 | 0.06 |
| `converted_prefix_replays` | same | a converted file (begun mark, imported range with arbitrary causes and stamps going back, ended mark): open redelivers nothing, runs the last 16 asks; replay `SAME`, `imported` equals the range; no imported record delivered | | 0.01 | 0.03 |

Totals: 36 test targets, 50 ctest cases, 13 of them negatives (plus the pinned wiring refusal below); all pass in release and san.

## Finding: `removed_route_still_replays` as stated cannot pass

Section 11 asks for a replay by "a variant without the `roll.present` route" to be `EVREPLAY_SAME`. Removing that
route from the demo leaves tally's `roll.call` declaring an input that nothing routes, so evreplay's strict plan
check refuses the application before reading the file: `EVREPLAY_WIRING`, `EVWIRE_NO_SUBSCRIBER` in tally. The
runtime is right (an application with a dangling subscriber is malformed); the section's variant is not a valid
application. Committed:

- `removed_route_variant_as_stated_fails_the_wiring_check` pins the literal variant's `EVREPLAY_WIRING`.
- `removed_route_still_replays` uses the nearest valid variant: tally gets a fold-only `counts.seen` module that
  consumes `roll.present` (so the wiring is complete) and the route is removed. Replay is `EVREPLAY_SAME`,
  `report.unrouted` equals kiosk's `roll.present` records minus one, and states equal the host's.

The lead decides whether the section's wording changes.

## Choices where the section left room

- K, the clean run's `simfs_steps`, is 108 (the section estimated 150 to 200). The crash targets assert
  100 ≤ K ≤ 400 so a changed scenario fails loudly.
- "Every ask answered" after a crash: each distinct request is answered; an ask whose request is already in
  `desk.book` when the second process starts is not pushed again (the section's rule), so a lost repeat of
  requests 0 to 2 may be absent.
- `TORN_APPEND` j equal to the records' size is not a tear (simfs fires only for appends longer than j), so j runs
  to size − 1; the COMMIT j runs 0 to 39.
- `recovery_matches_live_state`: `evhost_open` always appends an OPEN record and a start group, so byte-equality
  with the live states is checked inside the first redelivery `deliver` (before the start group runs); after open
  the states equal the own fold with roster + 1 and each next number + 2.
- "Deliver an outlet early" (negative of `answers_leave_only_after_their_commit_sync`) injects a delivery entry
  with an early fsync count into the driver's record, since the runtime cannot be made to deliver early.
- `again` is checked as "true exactly for deliveries during an open"; the demo's start groups hold no outlets.
- A cause that does not precede its record ends the answer walk (an imported record may carry any cause).

## Stated limits (what the check does not cover)

- One crash per scenario run; no crash during the second process's open or redelivery (the stand-in push inside
  `deliver` is not crashed).
- No damaged (not torn) record or COMMIT in the middle of the file; blob windows are not exercised by the demo.
- The T518b test of a removed route with pending records is not here (T518b is not merged).
- `demo_bench` uses the fake lock (no `ports_lock_t` adapter exists yet).
- The demo has 256 requests (`DESK_REQUEST_MAX` 255). In `demo_perf` and `demo_bench` asks past the 256th reuse a
  request and are answered as duplicates by kiosk alone (two records, no route), so the large sizes mostly measure
  the duplicate path.

## Reading a failure

Each test reports through ctest checks with the line and both values. The crash, redelivery and torn loops check
every iteration's findings field by field (`crash_expect_sound` in `tests/crash_steps.c`): the first failing field
names the broken guarantee (`replayed`, `reopen_states_differ` and so on), and the loop's count of unsound
iterations is checked at the end. State differences are a bitmask: 1 book, 2 roster, 4 kiosk label, 8 totals,
16 tally label, 32 next numbers. A negative test (`..._is_caught`) failing means the positive check next to it can
no longer see the fault it was written for.

## Measurements

Release build, 2026-12-02, load average 12 to 18 (other builds running).

### `demo_perf`

| Asks | Stored records | Instructions | Instructions per record | libc bytes | `wall_ns_median` |
|---|---|---|---|---|---|
| 1,000 | 3,281 | 26,231,817 | 7,995 | 2,537,192 | 5,795,465 |
| 4,000 | 9,281 | 75,097,079 | 8,092 | 6,285,115 | 16,231,089 |

Instructions per stored record differ by 1.2 % between the sizes: linear. The stored records are those written by
the runs (the open's start group excluded), counted by `demo_bench` with the same seed and `group_steps` 8.

### `demo_bench`

Scratch directory `/data/simple-cache/T529/bench` (NVMe, xfs), seed 1.

| Mode | Result |
|---|---|
| `--sync-probe` | median 2,383.0 µs per 4 KiB `append_sync`, 2,351.2 µs per 40-byte one (2,000 calls alternating): the COMMIT's own sync costs about as much as the records' sync |
| 100,000 asks, `group_steps` 64 | 201,281 records, 15,713,568 bytes, 1,572 groups, 3,150 fsyncs; median 11.453 s (runs 9.975, 11.453, 16.105): 56,899 ns per record, 17,575 records per second |
| 100,000 asks, `group_steps` 1 | 201,281 records, 19,671,248 bytes, 100,513 groups, 201,034 fsyncs; median 1,281.425 s (runs 1,260.261, 1,281.425, 1,428.019): 6,366,348 ns per record, 157 records per second |
| `--refold` 10,000 asks | 3,419,629 ns to refold 1,713,248 bytes: 2,092,949 ns per MiB |
| `--refold` 100,000 asks | 32,176,601 ns to refold 16,153,416 bytes: 2,088,698 ns per MiB |

`fsyncs` counts every `fsync` system call through a counting `posix_fs_sys_t` (file and directory syncs alike).
The refold time is taken from the return of the COMMIT's fsync to the first `deliver` of that group, which is
where `evhost_group_finish` refolds; the bytes are `evhost_synced_end` at that delivery. The refold cost per MiB is
the same at both sizes (linear in the file, as ruling E3 states). With `group_steps` 1 every step pays two
fsyncs (records and COMMIT) of about 2.4 ms each, so the run is bound by the disk's sync time; `group_steps` 64
is 112 times faster on the same work.

The section sets no budget for these numbers; they are recorded for the lead.
