# apps/demo/exit: the phase 1 exit check

The exit check of `plan/wave5/runtime.md` section 11 (task T529): the demo application (kiosk and tally) run on
`lib/sim/simfs` with `simclock` as the wall clock, every guarantee of the runtime shown on the scenario of 64 asks,
plus `demo_perf` and `demo_bench`, which measure production settings (`check_states` off). Task T529b widened it:
two crashes in one scenario, crashes during the reopen and during redelivery, damage in the middle of the file, a
damaged inbox and the removed route with pending records (section "T529b" below).

## Layout

| Path | Target | What it is |
|---|---|---|
| `load/` | `:load` | the ask load: random asks (`simrng`), the payload, push and drain, a room (tables, memory, fake lock, guard) and a production `evhost_config`. Used by the tests, `demo_perf` and `demo_bench` |
| `variant/` | `:variant` | the test-only variants of section 11: tally counters that add `amount + 1`, emit an undeclared kind for counter 7, write one byte backwards into the previous record (counter 9), or write through a const-dropping cast into the handled `counts.add` (counter 9); a fold-only `counts.seen` module; the application variants built from them |
| `tests/exit_*.c` | `:exit_kit` | the harness: static simfs (1 MiB), rooms, the process-local fake lock, the `tear_port` wrapper (8.9), the driver that records every delivery and stands in for the effect driver, the scenario, the file walk, the model, the checks, the crash harness and the converter |
| `tests/crash_steps.c` | `:crash_kit` | the crash, redelivery and torn-group loops shared by the split targets (compiled into each target, since a library may not depend on ctest) |
| `tests/exit_twice.c`, `tests/exit_reopen.c` | `:exit_kit` | T529b: the second and third process, a snapshot of the simulated disk after the first process (`exit_snapshot_take`, `exit_snapshot_restore` in `exit_rig.c`), the death inside `deliver`, the stand-in accounting of the stated limit V1 |
| `tests/exit_damage.c`, `tests/exit_damage_cases.c` | `:exit_kit` | T529b: the damaged file (one byte changed, optionally resealed), the run of the replay and the host on it, the judge, and the cases with the answers of sections 8 and 10 |
| `tests/twice_steps.c`, `tests/reopen_steps.c`, `tests/damage_steps.c` | `:crash_kit` | T529b: the loops of the split targets, compiled into each target as `crash_steps.c` is |
| `perf/demo_perf.c` | `demo_perf_is_repeatable` (`c_test`) | the perf driver, compiled into a test that runs it twice; the gate writes the perf row |
| `bench/` | `:bench`, `demo_bench` (`c_binary`) | the bench on `lib/io/posix_fs` and `lib/io/posix_clock` |

## What `demo_perf` measures

`perf/demo_perf.c` is the perf driver of the demo application's load path `:load`. `perf_gen` writes the asks of a
size class from a seed (`simrng`); `perf_run` opens a fresh host on the simulated files (`simfs`) with the simulated
clock as the wall clock, pushes every ask, drains in batches of 64 and returns a digest of the states of the
`desk.book`, `desk.roster`, `counts.totals` and `roll.label` parts. The sizes are 1,000 and 4,000 asks, the seed is 1.
Only `perf_run` is counted. The test `demo_perf_is_repeatable` runs size 1,000 twice and checks the same digest and
that it is not `PERF_ERR`. The product declares no perf target; the gate writes the perf row in its own policy.

## Independence

No expected value comes from the code under test:

- **The file** is read by the test's own walk (`exit_walk.c`): `rawfile_open` read-only with a visitor, copied into a
  table; answers are matched to asks by following `cause` and RECEIVED origins in that table, never through `evlink`.
- **States** are compared with the test's own fold of the file's records (`exit_model.c`: book, roster, totals,
  labels, next numbers), written from section 4.6 and rulings T2, T4, T5, AE1 and AE6, not with the modules' fold
  functions: `desk.waiting` marks the request `forwarded`, kiosk's `counts.add` sets `sent[ticket]` to its `seq`, and
  `desk.ask` is not folded.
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
| `a_refusal_in_tally_is_answered_by_the_desk` | same | T525c: requests 0, 1 and 2 on the variant, request 1 on counter 7: tally stores one refusal, kiosk receives it, the desk answers request 1 once with outcome 6, total 0, counter 0, its `cause` the RECEIVED refusal's `seq`, delivered once; requests 0 and 2 answered outcome 1; the host's states equal `exit_model.c`'s fold, `waiting` 0; replay `SAME` | | 0.01 | 0.02 |
| `every_start_is_announced_by_both_instances` | same | roster counts 1, then 3 from each system; payloads differ only in system and label | | 0.02 | 0.03 |
| `outlets_of_last_group_are_delivered_again` | `outlets_of_last_group_are_delivered_again`, *`last_group_check_missing_redelivery_is_caught`* | `report.redelivered` equals the last step group's outlets, same (system, seq, time), `again` true | | 0.03 | 0.05 |
| `outlet_set_of_the_file_limits_redelivery` | same | a build adding `desk.waiting` as an outlet redelivers no `desk.waiting` of an old group | | 0.02 | 0.03 |
| `removed_route_still_replays` | `removed_route_still_replays`, `removed_route_variant_as_stated_fails_the_wiring_check` | see "Finding" below | | 0.05 | 0.06 |
| `converted_prefix_replays` | same | a converted file (begun mark, imported range with arbitrary causes and stamps going back, ended mark): open redelivers nothing, runs the last 16 asks; replay `SAME`, `imported` equals the range; no imported record delivered | | 0.01 | 0.03 |

Totals of T529: 36 test targets, 50 ctest cases, 13 of them negatives (plus the pinned wiring refusal below); all pass in
release and san.

### T529b

Measured 2026-12-02 the same way (each binary with `--out /dev/null`, release then san, one after the other), load
average 13 to 16 with other builds running. Every target is under 2.1 s in both modes.

| Target | ctest cases (negatives in italics) | What it proves | Independent of | Release s | San s |
|---|---|---|---|---|---|
| `removed_route_with_pending_records_is_refused` | `removed_route_with_pending_records_is_refused`, `removed_route_with_records_delivered_opens`, *`removed_route_check_changed_file_is_caught`*, *`removed_route_check_wrong_offset_is_caught`* | the demo is closed after a reopen whose start group left tally's `roll.present` undelivered; the valid variant without that route (tally's fold-only `counts.seen`, as `removed_route_still_replays`) is refused twice in a row: `EVHOST_LINKS`, `report.links` `EVLINK_DROPPED`, `evlink_dropped_at` the route's index in the demo's table and the offset of the undelivered record, host not open, lock free, nothing delivered, `simfs_steps` and every byte of the file unchanged; replay by the variant `SAME` with `unrouted` the folded kiosk steps of the route and `pending` 1. With the record delivered first (a run of the full build), the variant opens with states equal to the own fold, runs, and replays `SAME` with `unrouted` counted and `pending` 0 | evlink (the undelivered record, the route index and `unrouted` are found by the test's walk and route table) | 0.07 | 0.13 |
| `twice_points_1` .. `twice_points_18` | `crash_twice_at_every_pair_recovers`, *`crash_twice_check_lost_group_of_the_middle_process_is_caught`* (1) | for every `first` in 1..K (K = 108; six per target, by ranges) and every `second` in 1..16: DIE `first` in the first process; revive; DIE `second` counted from the second process's start, which includes its whole open sequence (create 4, or cut 7: the side record 5 and the truncate 2 since T514b; OPEN group 4, start group 4: at most 15 steps, asserted below 16 for every `first`) and its first group; the second process reopens (unless it died there), replays `SAME` with states equal to its host's and the own fold, re-pushes and runs; revive; the third process passes `crash_expect_sound`. 1,728 pairs, 1,716 of them with both crashes (the second process of `first` 104, 105 and 108 ends before step 16 in 12 pairs; before T514b: 1,712, and 103..108 in 16 pairs) | evhost recovery, evreplay | 1.00 to 1.44 | 1.31 to 1.95 |
| `reopen_crash_points` | `crash_during_reopen_recovers`, *`reopen_crash_check_dropped_unknown_outcome_is_caught`* | the first process ends clean, or torn (`TORN_APPEND` 40 on the last group's records, `DIE` 2), so the second process's open includes the cut; the driver pushes a stand-in from inside every `deliver` with `again`; the second process dies at every one of its file steps (20 and 27; 22 before T514b, whose cut adds the 5 steps of the side record); the third process is sound, no stand-in runs before its open's `rt.started`, and every answer delivered again has its stand-in stored, except where the limit below applies | evhost open sequence, redelivery | 0.72 | 1.03 |
| `reopen_limit` | `a_pushed_answer_is_lost_when_dying_after_the_start_group_commit` | the stated limit V1, crash form, with its exact condition: the loss happens exactly when the second process's start group is in the file and the group holding its stand-ins is not (measured: steps 8 to 11 after a clean first process, 15 to 18 after a torn one; 10 to 13 before T514b); then each stand-in of the second process that is not in the file leaves its answer unsettled for good (asserted: unsettled equals pushed minus stored; measured: all 2 or 3 lost), the third open redelivers nothing, and the file is still sound; everywhere else nothing is unsettled | evhost, from the file walk | 0.70 | 1.02 |
| `redelivery_death_1` .. `redelivery_death_5` | `crash_during_redelivery_recovers`, *`redelivery_death_check_delivery_after_death_is_caught`* (1) | for every `first` in 0..K (0: a clean close; by ranges) and every redelivery point of the second open, the second process dies before that delivery or inside it after the stand-in push (the driver stops seeing deliveries and `DIE` 1 fires at the next file step, the start group's records append, with no fsync after the death): its open fails, what it saw is the expected prefix with `again`, the third open redelivers the whole last step group with `again`, the run is sound and every answer delivered again has its stand-in stored. 504 deaths (252 points, two each) | evhost redelivery | 0.22 to 1.53 | 0.31 to 2.00 |
| `damaged_records_are_refused` | `damaged_record_is_refused_and_the_file_left_alone`, *`damage_check_changed_file_is_caught`* | 126 cases: one byte flipped, CRC left wrong, in the first, middle and last record of the first, a middle and the last step group, at the CRC, size, system, type, zero and detail bytes, the head's `len`, `kind`, `reserved`, `seq`, `cause`, `time_us`, the first payload byte and the last byte: open `EVHOST_CORRUPT` twice in a row, file bytes and `simfs_steps` unchanged, no state shown, nothing delivered, guard not poisoned and no poison mark (corruption is not a failed write); replay `EVREPLAY_CORRUPT` | rawfile's reader (the answers come from the 8.4 table) | 0.61 | 0.84 |
| `damaged_commit_and_header_are_refused` | `damaged_commit_is_refused`, `damaged_header_is_refused`, `damaged_last_commit_is_cut_as_a_torn_tail_a_stated_limit` | ten bytes of the COMMIT of the OPEN group, the first and a middle step group: refused as above (30); ten header bytes: refused (10); the stated limit: any of the ten bytes of the last COMMIT, and its file value changed and resealed, cut as a torn tail of the last group plus 40 (`report.torn_bytes`, replay `SAME` with the same `torn_bytes`; since T514b the cut bytes are first saved in `events.cut`), states equal the fold of what remains (11) | | 0.18 | 0.28 |
| `resealed_records_answer_as_stated` | `resealed_output_replays_different_at_its_offset`, `resealed_input_answers_as_sections_8_and_10_state`, `resealed_head_answers_as_sections_8_and_10_state`, `resealed_input_replays_same_as_replay_does_not_prove_inputs`, *`damage_check_wrong_replay_offset_is_caught`*, *`damage_check_state_not_folded_is_caught`* | CRC recomputed after the change. An output's first payload byte, `cause` or `time_us`: opens, states equal the own fold, replay `DIFFERENT` at that record (18). An input's first payload byte or `time_us`: replay `DIFFERENT` at its step's first output; its `cause`: `ORPHAN` at the input; a RECEIVED payload: the host opens (recovery does not compare a RECEIVED with its origin), replay `LINK` at it; a reserved payload byte: `EVHOST_SEQUENCE`, `EVREPLAY_SEQUENCE` (17). A head's `seq` or `kind`: `EVHOST_SEQUENCE`; its system set to 9: `EVHOST_SYSTEMS`; its `reserved`, `len` (size formula), frame zero or detail byte: `EVHOST_CORRUPT`; replay the same, at the record (42). A duplicate ask's `amount`: opens, replay `SAME` (replay does not prove inputs, 10.2) | evreplay, evhost recovery | 0.45 | 0.63 |
| `resealed_commit_and_header_answer_as_stated` | `resealed_commit_is_refused`, `resealed_header_answers_as_section_8_states` | a resealed COMMIT with another `group_bytes`, `records` or `group_number` is still a COMMIT frame, so it is refused also as the last COMMIT; another file value is refused before the last (15). A resealed header: magic, version, sizes, zero bytes: `EVHOST_CORRUPT`; `group_max` raised to 262,144: `EVHOST_GROUP`, replay `EVREPLAY_ARG`; `group_max` 0: corrupt; another file value: no COMMIT verifies, and the 35,576 bytes after the header are more than one first group (`RAWFILE_FIRST_GROUP_MAX`, 32,824), so since T514b the file is refused: `EVHOST_CORRUPT`, replay `EVREPLAY_CORRUPT`, nothing cut, no side file, the file and the steps unchanged (before T514b the whole 35,640-byte file was cut as a torn tail and the host opened empty) (9) | | 0.07 | 0.12 |
| `damaged_inbox_stops_the_host` | `damaged_inbox_fields_stop_the_host_and_reopen_sound`, `damaged_inbox_entry_stops_the_host_and_reopens_sound`, *`damaged_inbox_check_changed_file_is_caught`* | 64 asks pushed, then kiosk's inbox damaged (first unaligned or past cap, end past cap or unaligned, entries above max or 0 with bytes waiting; the oldest entry's kind 0, reserved field, len past end), then `evhost_run` and, separately, a push: `EVHOST_DAMAGED`, host closed, lock free, file bytes and `simfs_steps` unchanged, nothing delivered; the reopen is sound (`exit_second_process`: replay `SAME`, states equal the fold, all 64 re-pushed and answered, `crash_expect_sound`) | evhost | 0.17 | 0.27 |

Totals with T529b: 67 test targets, 98 ctest cases, 22 of them negatives; all pass in release and san.

The expected answer of every damage case is written by `tests/exit_damage_cases.c` from the case alone (sections 8.2,
8.4, 9.5 and 10.2), and the judge compares field by field: the replay result and, where the record is named, its
offset; the host result; no poison; for an open host the states against the own fold of the file after the open and
the torn bytes; for a refusal the file, the steps, the hidden state, no delivery and the same answer again.

The redelivery set of the second and third open is the last step group's outlets as the test's walk finds them
(`exit_expect_redelivery`). A stand-in names the answer it settles (`exit_driver.stand_in_answer`); an answer is
"unsettled" when it was delivered with `again` and no stand-in for it is stored. Final totals count each stored
stand-in as one more change of counter 1 (amount 0), as the model would.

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

- At most two crashes per scenario, and the second only at the second process's steps 1 to 16 (its open sequence
  and its first group), not later in its run; no third crash.
- Crashes during the reopen with stand-ins pushed in `deliver` follow only a clean or a torn first process; after a
  crash at every write point the reopen is crashed without stand-ins (`twice_points_*`).
- A death inside `deliver` is `DIE` 1 armed there: the process goes on until its next file step, which is an append
  that does not survive, and the test checks that no fsync followed; a death at the very instant is not modelled.
- Damage is one byte at the listed positions of three step groups (and the COMMIT of the OPEN group), not every
  byte; no multi-byte damage, no lost page inside a committed group, no damage to an OPEN or IMPORT body, no damage
  combined with a crash.
- The stated limit V1 is pinned here in its crash form only; its three forms without a crash are pinned on the
  fixture systems of `lib/rt/evhost/tests/evhost_limit_test.c`, not on the demo.
- Blob windows are not exercised by the demo.
- `demo_bench` and `second_writer_is_refused` use the fake lock: no `ports_lock_t` adapter exists in `lib/io` or
  `lib/base/ports` (searched 2026-12-02 for T529b).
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

A damage case that fails shows `offset × 1024 + mask` against `offset × 1024`: the offset is the changed byte, the
mask 1 replay result, 2 replay offset, 4 replay torn bytes, 8 host result, 16 poisoned, 32 states differ from the
fold, 64 host torn bytes, 128 file or steps changed by a refusal, 256 state shown, delivery or a different second
answer. The removed-route and inbox checks use masks the same way (`refusal_wrong`, `stop_wrong` in their tests).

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
