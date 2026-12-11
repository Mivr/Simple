# evhost: the host core

`evhost` runs one application over one raw event file. It opens the file, folds every stored record into the
systems' states, writes an OPEN group, delivers the last step group's outlets again, writes a start group, and then
runs groups of steps, one per `evhost_run`, from the driver's inputs (the inboxes) and from routed records (the link
cursors). It allocates nothing: every byte it uses is the caller's `memory`, tables and scratch, and the host value
itself, which users declare `static`. `evhost.h` is section 3.10 of
`plan/wave5/runtime.md` with the marked block of "The space figures" appended and the additive diff of section 8.4b
applied (`EVHOST_UNSAVED`, `report.saved`, `report.saved_at`).

Source files, by concern:

| File | Concern |
|---|---|
| `src/evhost_memory.c` | `evhost_memory_bytes`, the size rules, the free-space marks, the memory layout |
| `src/evhost_config.c` | the argument, alignment and memory checks of step 1 |
| `src/evhost_recover.c` | the recovery visit (section 10.1) and the mapping of rawfile and evlink results |
| `src/evhost_open.c` | `evhost_open`: the open sequence |
| `src/evhost_start.c` | the OPEN group, redelivery, the start group |
| `src/evhost_group.c` | one group: wall stamp, budget check, one step, the `check_states` digest |
| `src/evhost_finish.c` | commit, refold, delivery, refusal count |
| `src/evhost_run.c` | `evhost_run`: free space, readiness, the order rule |
| `src/evhost_push.c` | `evhost_push` |
| `src/evhost_wait.c` | inputs that may wait: the mark list, the pushed-time bookkeeping, the one-second bound |
| `src/evhost_query.c` | close, fail, `evhost_set_blobs`, the accessors, `evhost_space_read` |

System numbers: `evhost_input.system`, `evhost_delivery.system` and `report.system` are system indices, 0-based, in
the order of `application->systems`. The file stores numbers (index + 1).

## Memory

`evhost_memory_bytes(config)` is `group_bytes + 40` (the group area) `+ (systems + 1) × window_bytes` (one link
window per system and one spare window for refolds and redelivery) `+ Σ round8(inbox_bytes)`. It is 0 when the
application fails the `EVWIRE_ARG` rules or `evplan_need`, or when a size is out of range: `group_bytes` outside
`RAWFILE_MIN_GROUP_BYTES .. RAWFILE_MAX_GROUP_BYTES` or below some system's `step_bytes`; `window_bytes` below
`RAWFILE_MIN_WINDOW_BYTES` or not a multiple of 8; `block_bytes` not a power of two in `512 .. 65536`;
`group_steps` outside `1 .. EVHOST_MAX_GROUP_STEPS`; `refusal_limit` 0; `reserve_bytes` below the drain bound
`D = evhost_drain_bytes(config) = Σ (inbox_inputs + 1 if the system has a kind that may wait) × step_bytes`.
Layout, from `memory.bytes`: the system windows, the spare window, the inboxes, the group area last.

## Free-space marks

`slack = 2 × block_bytes`, one block for each of a group's two appends. Sums saturate at `UINT64_MAX`.

| Mark | Value | Use |
|---|---|---|
| one saved cut `cut` | `48 + group_bytes + 40 + slack` | room for the side record of the largest cut an open can make (section 8.4b, ruling AA2) |
| floor `F` | `cut + (16 + RAWFILE_MAX_BODY_BYTES + 40 + slack) + Σ (step_bytes + 40 + slack)` | room for one saved cut, the OPEN group and a start group; not checked, the open sequence is exempt |
| step mark `S` | `F + group_bytes + 40 + slack` | `evhost_run` returns `EVHOST_LOW_SPACE` when a source is ready and free space is below it |
| push mark `P` | `S + reserve_bytes` | `evhost_push` returns `EVHOST_FULL` while the last reading is below it |

Free space is read with `files.free_bytes` at open (step 7 below) and at the start of every `evhost_run`; a push
compares with the last reading.

Why `cut` is in the floor: after a crash the open starts with the cut of section 8.4b, which needs room before it
frees any. It appends a 48-byte head and then the cut bytes to `<file>.cut` with two `append_sync` calls (one block
of slack each) and only then truncates the event file. The cut bytes are at most `group_max + 40`, and the open
refuses a file whose `group_max` is above `group_bytes` (`EVHOST_GROUP`), so one saved cut needs at most `cut`. A host
that stopped at `S`, or died in a group it began at or above `S`, leaves at least `F` free, so the next open can save
its cut, write its OPEN group and run its start group; only space taken by others makes the save fail, and that is
`EVHOST_UNSAVED` (`the_floor_leaves_room_for_one_saved_cut`, `a_disk_filled_by_others_gives_unsaved`).

| Figures | `cut` | `F` | `S` | `P` |
|---|---|---|---|---|
| the demo (group 131,072, block 4,096, both `step_bytes` 1,024, reserve 65,536) | 139,352 | 198,880 | 338,184 | 403,720 |
| the test pair (group 65,568, block 512, two `step_bytes` 1,024, reserve 12,288) | 66,680 | 104,704 | 171,336 | 183,624 |

`space_marks_reproduce_the_demo_figures` and `space_marks_follow_the_formula_for_the_pair` pin them;
`space_read_marks_equal_the_section_8_7_figures` recomputes them from the formula. Before T514b, without `cut`, they
were F 59,528, S 198,832, P 264,368 (demo) and F 38,024, S 104,656, P 116,944 (pair).

## The space figures: `evhost_space_read`

`bool evhost_space_read(const evhost *host, evhost_space *space)` copies `free_bytes` (the last reading), `step_mark`
(`S`) and `push_mark` (`P`) into `*space`. It reads no port and changes nothing: a failing `files.free_bytes` cannot
reach it. The reading it copies is the one of open step 7, then the one taken at the start of every `evhost_run`,
idle runs and runs that answer `EVHOST_LOW_SPACE` included (a run inside `deliver` is `EVHOST_ARG` and takes none).

It answers true on an open host, from the OPEN group on: during redelivery, where the reading is the one of step 7,
and inside `deliver`, where it is the reading of the run that is delivering. It is false, with `*space` zeroed, for a
NULL host or `space` (nothing is written through a NULL pointer), before `evhost_open`, after a failed open (also one
that fails in redelivery or the start group), after `evhost_close` and after any run that closes the host.

The figures are those the host compares: `evhost_push` answers `EVHOST_FULL` for space exactly when
`free_bytes < push_mark` (after its argument, kind and payload checks), and `evhost_run` answers `EVHOST_LOW_SPACE`
exactly when something is ready and `free_bytes < step_mark`; with nothing ready it is `EVHOST_IDLE` whatever the
space. This is how the driver loop reports low space: it reads `free_bytes < push_mark` here in the same turn,
without a push or a port call.

## The open sequence

1. Checks: NULL host or config, a host already open or inside `deliver`, NULL `deliver` or guard, a port table with
   a NULL entry, a bad file name (empty, above `RAWFILE_MAX_NAME_BYTES`, or failing the kfs name rules), a bad size,
   memory, tables or scratch not 8-aligned, scratch below the largest module scratch, a mark list (`wait_kinds`) of
   more than `EVHOST_MAX_WAIT_KINDS` (16) entries, or NULL with a count: `EVHOST_ARG`. Memory below
   `evhost_memory_bytes` or a table below `evplan_need`: `EVHOST_MEMORY`. The host is reset; a blob window set
   before is kept.
2. The lock: one `acquire(lock_key, EVHOST_LOCK_DEADLINE)`; anything but OK is `EVHOST_LOCKED`, with nothing else
   touched. From here every failure releases the lock.
3. `evplan_build` in strict mode (`EVHOST_WIRING`, `EVHOST_MEMORY`, `EVHOST_ARG`); a marked kind that is not an
   input of its system (or names a system outside the application), or `rt.started`, is `EVHOST_ARG` (the lock is
   released); marks; layout; inboxes initialised empty, the inbox first.
4. `rawfile_open` with `group_max = group_bytes`, the group area as buffer and the recovery visit: for EVENT and
   RECEIVED records the system must be in the build (`EVHOST_SYSTEMS`), the kind must have an entry and pass
   `evcat_layout`, and `seq` must be the system's next number (`EVHOST_SEQUENCE`); then `evlink_apply` and
   `evstep_fold`. OPEN and IMPORT records go to `evlink_apply` (`EVHOST_CATALOG`, `EVHOST_SYSTEMS`,
   `EVHOST_LINKS`). A torn tail is cut only after `rawfile_open` saved it in `<file>.cut` (section 8.4b and
   `lib/rt/rawfile/README.md`); `report.torn_bytes`, `report.saved` and `report.saved_at` (the side record's offset
   in `<file>.cut`) say what was cut and where it is kept. A file in which no COMMIT verifies and more than
   `RAWFILE_FIRST_GROUP_MAX` (32,824) bytes follow the header is refused, not cut. File results map to
   `EVHOST_GROUP` (`RAWFILE_ARG`), `EVHOST_POISONED`, `EVHOST_CORRUPT`, `EVHOST_DAMAGED`, `EVHOST_NO_SPACE`,
   `EVHOST_UNSAVED` (`RAWFILE_UNSAVED`: the side record could not be written; nothing was cut, nothing poisoned, the
   lock is released, `report.torn_bytes` says what would have been cut), else `EVHOST_IO`. The area is zeroed after
   the walk.
5. The group limit: the file's `group_max` above `group_bytes`, or a `step_bytes` above `group_max`:
   `EVHOST_GROUP`.
6. `evlink_begin` (`EVHOST_LINKS` for an unfinished import, a bad backfill, or a removed route with an undelivered record: `report.links` is `EVLINK_DROPPED`, nothing is written and the host is not open).
7. `free_bytes`, kept for the push mark and copied to `report.free_bytes` (`EVHOST_IO` on failure).
8. The OPEN group: `evlink_body` into the spare window, one OPEN record, `rawfile_commit`. The host is open from
   here: pushes and accessors work; inside `deliver`, `evhost_run` is `EVHOST_ARG` and `evhost_close` does
   nothing.
9. Redelivery: a cursor from the last step group, in file order, while the records belong to that group; each
   record that is an outlet in this build and passes `evlink_prior_outlet` is delivered with `again` true.
   `deliver` false is `EVHOST_OUTLET`.
10. The start group: one `rt.started` step per system in index order, stamped from the wall clock. A group closes
    when the next step's reservation (the bound of `rt.started` plus 80) would not fit, after a refusal, or at `group_steps`; each is committed, refolded, delivered
    (`again` false) and its refusals counted, as in a run.
11. `EVHOST_OK`; the round robin starts again at system 0, and every system's next source is its inbox.

A failure at step 8 or later closes the host: the file, the inboxes (inputs pushed in step 9 are lost) and the lock.
A failure after a group of step 10 committed loses those inputs for good: that group is now the last step group, so
the next open redelivers it and nothing before it (the stated limit V1 below).

## The run loop

`evhost_run` checks, in order: NULL host (`EVHOST_ARG`); not open (`EVHOST_NOT_OPEN`); inside `deliver` or the open
(`EVHOST_ARG`); the free-space reading (`EVHOST_IO`, the host closes); whether any system has an inbox entry or a
routed record ready (a failing cursor read is `EVHOST_CORRUPT` or `EVHOST_IO` and closes); none ready is
`EVHOST_IDLE` with nothing written; free space below `S` is `EVHOST_LOW_SPACE` with nothing written and the host
open. Before it reads a system's inbox count, here and at the system's turn in the group, the host asks
`evinbox_sound`; false is `EVHOST_DAMAGED`: the host closes, nothing of the group is written and the inboxes are
dropped. Then one group:

- **Readiness.** A system is ready when its link has a routed record or its inbox holds an entry that makes a group
  by itself; an entry of a kind marked "may wait" does not, until it is due (next section).
- **Order.** Systems take turns in index order, starting after the system that took the last step (system 0 after
  open). A system with nothing ready is skipped. A system with both an inbox entry and a routed record ready
  alternates through `evinbox_first`: the inbox first after open, then whichever was not taken last.
- **Close rules.** The group closes when the reservation of the next ready system's step does not fit in what is
  left of the group, after a step is refused, at `group_steps` steps, or after a whole round in which no system took
  a step. The reservation is `evstep_reservation`, the same function `evstep_run` checks with
  (`lib/rt/evstep/README.md`, "The reservation of a step"):
  the plan's bound of the kind the step starts with (the inbox's first input, or the routed record, which counts as
  RECEIVED) plus `EV_STEP_REFUSAL_BYTES`; `step_bytes` when the kind is not a start or the bound does not fit it. The
  host first picks the source the system would take (the alternation above), then checks that source's
  reservation; a step that does not fit closes the group and is the first of the next.
- **Time.** A driver input and `rt.started` carry the wall clock in microseconds, or unknown (`INT64_MIN`) when the
  wall clock is not synced, the seconds are outside ±9,223,372,036,853, or the milliseconds are above 999. A routed
  input carries its origin's `time_us`.
- **Numbering.** A step takes its system's next `seq` when it starts; a push carries no number.

## Inputs that may wait (P703, ruling BS)

`evhost_config.wait_kinds` lists, per system, input kinds that may wait (`{system, kind}`, at most 16;
`wait_kind_count` 0 by default, and then everything below is off: no extra wall reading, no extra pass, the same
groups as before, `an_empty_mark_list_groups_as_before`). The list stays the caller's, like the application. The
club marks Front's `http.closed`: the connection is gone when it is pushed, nothing waits on it, and before P703 it
cost a group of its own (two syncs) after every call.

An input of a marked kind makes its system ready only when
1. another input of that system or of any system makes a group anyway (it then joins that group, below), or
2. its push is at least `EVHOST_WAIT_MS` (1,000 ms) old by the host's stamp source, `config.wall`, the same port
   every record's `time_us` is read from (`evhost_wall_stamp`; no other clock is read), or
3. that source was unknown at its push, is unknown now, or reads earlier than at its push.

One more condition makes it ready at once, earlier, never later (confirmed with ruling BS2): 4. any later input of
its system, including another entry of a marked kind; both then make the group, in order
(`a_second_waiting_close_makes_both_ready`). So at most one entry per system is ever held.

Where it waits (ruling BS2 (a)). A held entry is not in the inbox: it sits in the system's own slot, `waits[system]`
in host memory (payload copy of at most `EVHOST_WAIT_BYTES`, 64; kind; stamp), so the inbox keeps all
`inbox_inputs` for ready inputs and a waiting close never makes a request refused
(`a_waiting_close_never_refuses_a_ready_request`; the socket's test of the same name: four requests right after a
close, none refused, one group). A marked input goes to the slot only when the slot is free, the inbox is empty and
its payload fits; otherwise it goes into the inbox and is ready like any input. Inputs pushed after it go into the
inbox, so the slot is always the oldest entry of its system: a step from the system takes the slot first, then the
inbox, in order, with the alternation of `evinbox_first` (a slot step counts as an inbox step). The stamp is read
from `config.wall` at the push. `evhost_open` and every close or failure clear the slots; nothing of them is stored
or recovered. The extra entry is counted in the space reserve: `evhost_drain_bytes(config)`, the one function for
`D`, adds one `step_bytes` for every system that has a marked kind, and `lib/drv/root` calls it.

Measured on the perf drive (`tools/bench/perf`, the real-file drive of `perf.py`, 250 calls, the club with the
mark against the wave5 tip without it): one call at a time 8.00 to 6.00 syncs a call; four together 2.04 to 2.03 (both
group sizes). With the close in the inbox instead (before BS2) four together cost 3.01: four requests right after a
held close did not fit Front's 4 inputs and every batch split 3 + 1. With 16 MiB groups `P` (67,207,512 bytes) passed
the in-memory `perf_bench sim`'s fixed 64 MiB disk and the bench did not start; since P703b the bench sizes its
simulated disk as `hostsim_push_mark` of the configuration it runs (this `P`, from `evhost_drain_bytes` and
`root_push_mark`) plus the loaded file plus 16 MiB for what the run writes, and fails a run that left less than `P`
free. P703b, the same 250 calls: one call alone 6.00 syncs a call in `sim` and on real files; four together 2.03 in
both, with 4 and with 16 MiB groups.

Inside a group, a held slot alone takes no step in the first pass (its system may still take its routed record,
which counts for the alternation as before); when that pass ends because a whole round took no step, and only then,
a second pass lets held slots take steps while room and `group_steps` last. The due test reads `config.wall` once
per `evhost_run`, and only while some system holds a slot alone. So a waiting input never takes the
room or the step of an input that would have made the group without it: a reply routed into Front is taken before
the close that waits in Front's inbox (`a_close_never_delays_a_reply`), and a close that finds the group full waits
for the next one.

What bounds the wait. Rule 1 covers every group: the next request, a routed record, the next second's ticks
(dense today: Front's `mcp` tick every second). Rule 2 covers a close with nothing after it; it needs an
`evhost_run` at or after the second, which the driver loop gives at least every `DRVLOOP_WAIT_MAX_MS` (1,000 ms):
the close is written at the first loop turn at or after 1,000 ms by the stamp source, so at most about 2 s after
its push if the loop was woken just before the second, about 1 s in the simulations (`socket_wait_test`). After
P751, when ticks come only on wakes, rule 2 is the bound for a close that comes after the isolated call's
synchronising tick.

Closing. `evhost_close` on an open host that holds a slot first runs groups (at most 64, each with every slot
ready) until nothing is ready, so a clean stop stores the closes that wait. Outlets
of those groups are delivered as in any run. A run that fails here closes the host as any run does; below the step
mark nothing is written (the stated limit V1). Without marks `evhost_close` is unchanged.

A crash. A waiting input is in memory like every pushed input that has not run (V1 below): a crash loses it, and
nothing in the file refers to it. For the club's close this changes no state: the close of a connection whose reply
was sent changes nothing (`mcpserve_calls_on_send` frees the call at the reply's last part,
`lib/mod/mcpserve/src/mcpserve_fold.c`), every open connection is treated as closed at the next start (Front's
`mcpserve_calls_on_started` clears every call, and `rt.started` is each system's first step after every open), and
the socket driver closes every socket of the old start without a notice (`sock_restart`,
`lib/drv/socket/src/socket_slots.c`). Pinned: `a_crash_before_the_close_is_written_loses_only_the_close`,
`a_crash_between_the_reply_and_the_close_reopens_whole` (a dying disk at every file step),
`a_crash_point_between_the_reply_and_the_close_reopens_whole` (a crash point at every step), and the socket's
`a_crash_before_the_close_recovers_the_connection_as_closed`.

Replay. Grouping is the host's policy; a file records whatever groups were written and verification replay
accepts any grouping (`a_file_with_waiting_inputs_replays_same`). The order rule of 9.1 gains the waiting rule and
stays deterministic: the same file, pushes, runs and wall readings give the same bytes.

## A routed record in the group that wrote it (P762)

`evhost_config.links_in_group` (false by default, and then nothing below changes) lets a system take a record routed to
it by an earlier step of the same group. Before each turn of the fill the host hands the links its area
(`evlink_area`, `lib/rt/evlink/README.md`), and clears it when the fill stops; readiness, the order rule, the
alternation and the reservation are unchanged, so a routed record from the area is taken like one from the file. The
club sets it: a call (Front's request, the target's routed step, Front's routed reply) commits in one group, two syncs,
instead of three groups. Measured on a converted log, 746 reads one at a time on a real disk: 6.02 to 2.04
syncs a call, p50 15.8 to 6.1 ms, p95 20.4 to 8.0 ms, 3,758 to 3,669 stored bytes a call; with syncs made free the
CPU p50 went from 1.1 to 0.7 ms. A crash before that one COMMIT loses the whole call (the request record too), where
before the request survived in the first group; the client sees a reset either way (perf-review.md 5.2). Recovery
and replay take an origin earlier in the same group (P762, amending C9 and BY1).

## The write path of one group

1. Each step runs through `evstep_run` on the group area; the step's records end at `area.used`. With
   `check_states`, a CRC-32C chain over the records (each record's CRC-32C mixed into the digest) is extended after
   every step.
2. With `check_states`, the chain is recomputed over `[0, used)` in one pass; a difference is `EVHOST_DAMAGED` and
   nothing is written.
3. `rawfile_commit`: it checks every record's CRC (`RAWFILE_DAMAGED`, nothing written), appends the records with
   one sync, then appends the 40-byte COMMIT with a second sync.
4. If a step was refused, the refused system's states are cleared and refolded from the file through the spare
   window.
5. Outlets are delivered in file order, `again` false.
6. `[0, used + 40)` of the area is zeroed, whatever happened.
7. Refusals are counted; reaching `refusal_limit` since open is `EVHOST_REFUSALS`, after delivery.

Any failure in steps 2 to 7 closes the host.

## What is delivered when

| When | Delivered | `again` |
|---|---|---|
| after a group's COMMIT is synced, before `evhost_run` or `evhost_open` returns | that group's outlets, in file order | false |
| open step 9 | the outlets of the last committed step group that were outlets in the OPEN before it and still are | true |
| after `deliver` returns false | nothing more of that group; the host closes with `EVHOST_OUTLET` | |

A refused step's `rt.step_refused` is an outlet. Inside `deliver` the states are already those of the file (refold
before delivery), `evhost_push` works, `evhost_run` is `EVHOST_ARG` and `evhost_close` does nothing.

## Result codes

| Code | From | When |
|---|---|---|
| `EVHOST_OK` | all | done; for open, the host is open and holds the lock |
| `EVHOST_ARG` | open, run, push | step 1 of the open; an open host; NULL host; run inside `deliver`; push with an unknown system or a NULL payload with `len > 0` |
| `EVHOST_MEMORY` | open | memory or a table too small |
| `EVHOST_LOCKED` | open | the lock was not acquired |
| `EVHOST_WIRING` | open | `evplan_build` found a wiring or shared-state finding |
| `EVHOST_POISONED` | open | this guard or the poison mark on disk |
| `EVHOST_GROUP` | open | the file's group or a step budget does not fit `group_bytes` |
| `EVHOST_IO` | open, run | a file, sync, cursor or `free_bytes` failure |
| `EVHOST_NO_SPACE` | open, run | a commit found no room |
| `EVHOST_CORRUPT` | open, run | a bad record in the file, a file with no verifying COMMIT and more than 32,824 bytes after its header, a bad routed record, or a routed input the step engine cannot take |
| `EVHOST_DAMAGED` | open, run, push | `RAWFILE_DAMAGED`; the `check_states` digest differs; an inbox entry is unreadable or its step cannot be written; an inbox whose `evinbox_sound` is false (below) |
| `EVHOST_CATALOG`, `EVHOST_SYSTEMS` | open | the file's catalogs or systems are not this build's |
| `EVHOST_LINKS` | open | IMPORT marks out of order, an unfinished import, a backfill into a listed target, a route the last OPEN listed and this build lacks while a record of it is undelivered (`report.links` `EVLINK_DROPPED`, the file unchanged) |
| `EVHOST_SEQUENCE` | open | a stored record out of sequence, of an unknown kind, or failing its layout |
| `EVHOST_OUTLET` | open, run | `deliver` returned false |
| `EVHOST_REFUSALS` | open, run | `refusal_limit` refusals since open |
| `EVHOST_NOT_OPEN` | run, push | the host is closed |
| `EVHOST_IDLE` | run | nothing ready; nothing written |
| `EVHOST_LOW_SPACE` | run | something ready, free space below `S`; host open |
| `EVHOST_FULL` | push | the inbox count or bytes are full, or free space below `P` (after the kind and layout checks) |
| `EVHOST_NOT_INPUT`, `EVHOST_INVALID` | push | not an input of the system; layout or value check failed |
| `EVHOST_UNSAVED` | open | the open found a torn tail and could not save it in `<file>.cut` (I/O, no space, a name the port refuses, or the side file at its limit of 64 cuts' worth): nothing cut, nothing written, nothing poisoned, the host not open, the lock released |

Every code from run other than `OK`, `IDLE` and `LOW_SPACE` closes the host.

**Damaged inbox storage.** The inboxes are memory, so damage is a stray write of the process. `evinbox_sound` checks
every field (`first`, `end` aligned and not past `cap`; `cap` and `max_entries` those of the plan; `entries` not
above `max_entries`; `entries` 0 only with `first` and `end` at 0) and the oldest entry (kind not 0, reserved field
0, `len` not past `end`). `evhost_run` asks it for each system before reading `evinbox_count` (while it looks for a
ready system and at each system's turn); `evhost_push` asks it for the target system before `evinbox_push`, after
the argument checks and before the push mark. False is `EVHOST_DAMAGED`: the host closes, nothing is taken, nothing
of the group is written (`simfs_steps` and the file's bytes unchanged), and a reopen gives `EVHOST_OK`; the inputs
that waited are lost, none of them was stored. A push from inside `deliver` that finds the damage returns
`EVHOST_DAMAGED` without closing, since nothing closes the host inside `deliver`; the next `evhost_run` stops. A
change that leaves a consistent inbox (an `entries` lowered within range, a `first` moved onto a later entry) is not
damage the check can see; `lib/rt/evinbox/README.md` says what such a change does. After a close the accessors answer
closed values: `evhost_state` NULL, `evhost_next_seq`, `evhost_starts` and `evhost_synced_end` 0, `evhost_selector`
`EVHOST_NONE`.

## Crash points

| The process dies | After reopen |
|---|---|
| before a group's first append is synced | the group is gone; its inputs were never acknowledged |
| after the records' sync, before the COMMIT's | the records are cut as torn bytes; the group is gone |
| after the COMMIT's sync, before or during delivery | the group is stored; its outlets are delivered at the next open with `again` true |
| after delivery | the group is stored; if it is still the last step group, its outlets come again with `again` true |
| during the OPEN group or redelivery | the next open redelivers the same group |
| during the cut of a torn tail at open (saving it to `<file>.cut`, or the truncate) | every byte the open found is in the event file or in a whole side record; the next open saves and cuts again (a second, identical side record when the first was whole) or finds the file cut (`lib/rt/rawfile/README.md`) |
| after the start group's commit, before the next group's | the start group is now the last step group: its own outlets are redelivered with `again` true, nothing before it is, and inputs pushed during redelivery are lost (V1 below) |

`evhost_crash_die_test` kills the file system at every step of a two-open scenario and checks that the states equal
an independent fold of the file, that no outlet was delivered before its group was synced, that every outlet in the
file was delivered, that no outlet was delivered twice with `again` false, that every routed record was received
exactly once, and that every unknown-outcome input ran after its open's `rt.started`.
`evhost_crash_point_test` does the same with a crash point and with a failed sync at every step, the same process
going on. Both also check that no effect request was delivered twice with `again` false.

The die test cannot see a lost answer. Its checks look at the outlets and at the unknown-outcome inputs that are in
the file (run too early, or twice); an answer that was pushed and lost leaves nothing in the file and the checks
have no list of the answers pushed to compare with. And a loss it can cause (the disk dies after the second open's
start group committed, before the answer's group) is the stated limit, an allowed outcome, which a check could only
tell from a forbidden loss by knowing which group committed when. The loss is covered by the pinned tests of the
stated limit instead: `crash_after_the_start_group_loses_a_pushed_unknown_outcome` (the crash form) and the four
`a_pushed_answer_is_lost_when_*` tests of `evhost_limit_test` (the forms without a crash).

## The stated limit V1: a driver's answer can be lost

Redelivery covers outlets, not the answers drivers push for them (ruling V1, runtime.md 9.3 "answers to effects").
An answer (the result of an effect, the unknown-outcome input for a request delivered again, `io.blob_stored`,
`http.closed`) is in memory until the group holding its step commits. Once a later group is durable, the request is
never delivered again, so an answer lost then is lost for good. Besides a crash, it is lost without any crash in
three forms, each pinned by a test of `evhost_limit_test` that asserts exactly what happens (the answer is not in
the file after the next open, the request is not delivered again, the file reopens and the states equal an
independent fold):

| Form | What happens | Test |
|---|---|---|
| (a) the open's start group commits, then `deliver` returns false on one of its outlets, or its refusals reach `refusal_limit` | the open fails (`EVHOST_OUTLET`, `EVHOST_REFUSALS`) and drops the inbox; the next open redelivers only the start group | `a_pushed_answer_is_lost_when_a_start_group_outlet_is_refused`, `a_pushed_answer_is_lost_when_start_group_refusals_hit_the_limit` |
| (b) `evhost_close` (after `LOW_SPACE`, for example) before the first `evhost_run` commits | the inbox is dropped; the start group is the last step group | `a_pushed_answer_is_lost_when_closed_before_the_first_run_commits` |
| (c) a restart after a `LOW_SPACE` stop | free space is below `S`, so below `P`: the push during redelivery is `EVHOST_FULL` and the answer never enters | `a_pushed_answer_is_lost_when_a_low_space_restart_finds_push_full` |

In steady state the same holds for an answer pushed (even inside `deliver`) when the next group closes before that
system's turn and commits. The host cannot close this: it does not know which outlet is a request or which input
answers it. **The rule for module authors:** a module that waits for a driver's answer ends every wait still open
when it handles `rt.started` as "outcome unknown", gives every wait a due time compared on `clock.tick` steps after
which it ends as "no answer", never repeats an effect whose outcome is unknown on its own (asking again is the owning
subsystem's rule, and only where the outside operation is safe to repeat), and treats a late or duplicate answer as
changing nothing.

## What a driver may assume

- An outlet it receives is stored and synced; its group will never be cut.
- Every stored outlet reaches `deliver` at least once, in file order within a group; a second delivery has `again`
  true. Consumers drop duplicates by system and `seq`.
- A refused step is stored with its input; inside `deliver` the states already reflect the file.
- `evhost_push` returning OK means the input is in memory, not on disk. An input of a marked kind may stay there
  until the next group, at most until the first run a second after its push by `config.wall`, or until
  `evhost_close`.

## What a driver may not assume

- That a pushed input survives a crash: it is durable only when the group that holds its step is committed, which
  the driver learns from an outlet or from the state.
- That an answer it pushes runs: if the process dies, or the host stops or is closed, after a later group (a start
  group included) committed and before the answer's group does, the next open does not redeliver the request (test
  `crash_after_the_start_group_loses_a_pushed_unknown_outcome` and the stated limit V1 above). A push during the
  redelivery after a `LOW_SPACE` stop is `EVHOST_FULL`.
- That a delivery with `again` true was not acted on before: it may have been. It must never perform an effect
  delivered again.
- That `evhost_run` or `evhost_close` work inside `deliver`.

## Tests

`evhost_open_test`, `evhost_sequence_test`, `evhost_order_test`, `evhost_time_test`, `evhost_push_test`,
`evhost_space_test`, `evhost_fail_test`, `evhost_refusal_test`, `evhost_damage_test`, `evhost_outlet_test`,
`evhost_link_test`, `evhost_removed_test`, `evhost_same_test` (for every system, every kind and both forms of the `wide`, `pair` and `pair_roomy` plans, the group's fit threshold and the engine's room check are the same byte), `evhost_reserve_test` (the reservation by start kind on the fixture
`tests/wide.c`: ticks sharing a group, a step cut at one byte past the room, a step at exactly its bound, the start
group), `evhost_replay_test` (a committed file `tests/data/wide_before.raw` written by the host before P714 replays
`SAME`, alone and continued after it), `evhost_crash_wide_test` (groups holding steps of both systems cut at every
file step, by a dying disk and by a crash), `evhost_inbox_test` (damaged inbox storage), `evhost_stray_state_test` (P752: with `check_states`, Front's
clerk flips a byte of Back's state in the first or the last of three asks of a group, `pair_knob.stray_cheat`
`CHEAT_STATE`: the step is refused `EV_REFUSED_STATE_CHANGED` naming the clerk, the ask's kind and `seq`, the refused
step closes its group, the other asks are answered; it passes unchanged on the engine before P752), `evhost_limit_test` (the
stated limit V1), `evhost_crash_die_test`, `evhost_crash_point_test`, `evhost_wait_test` and `evhost_wait_crash_test` (inputs that may wait, on the `wide`
and `pair` fixtures: Venue's `hall.bulk` and Front's `desk.ask` or Back's `work.job` stand for the close),
`evhost_cut_test` (the saved cut:
`open_reports_the_saved_cut`, `open_fails_unsaved_and_releases_the_lock`, `a_disk_filled_by_others_gives_unsaved`,
`the_floor_leaves_room_for_one_saved_cut`, `replay_never_reads_the_side_file`; it reads `<file>.cut` with its own
reader), the fuzz kit `group_fuzz_kit` (`tests/group_fuzz.c`, for the apps' group-size fuzzers: the `pair_demo` application
with a given group size, rounds of up to 64 pushed asks (65 in all, enough for 65 ready at once) and one to three runs; in each round's runs no
group has more steps than the bound, and no group under the bound with room left is followed by one that takes an
input or a routed record older than it; one reopen at most and the end check the states against the fold; its cost
and bounds are in "The group-size fuzz kit (P753b)" below), and the fuzz target
`evhost_fuzz`, which picks the `pair` or the roomier `pair_roomy` application and 1 to 16
steps a group per input (so steps of different bounds share groups), and
mixes pushes of valid and random inputs, runs, reopens, wall-clock changes, a dying disk, cheating steps and a
refusing driver, and checks every result code and, at each reopen, the states against an independent fold. It also
checks delivery after every fourth run, whenever the host is stopped, whenever 64 deliveries are unchecked, at every reopen and at the end of an input, against a walk of the file: every delivery is an outlet of a
stored record whose group's COMMIT ends at or before the file size the simulated file system reported at the moment
of delivery; no outlet is delivered twice with `again` false; a first delivery carries `again` only in the
redelivery of an open that follows a stop (the stopped group was committed but not, or not wholly, delivered); and
every outlet in the file has been delivered, except, while the host is stopped, outlets of the last step group (the
stops that leave one: `EVHOST_OUTLET`, and `EVHOST_IO` or `EVHOST_CORRUPT` after the commit, from the dying disk at
the commit's last step or in a refold); the next open delivers them. At every reopen it also checks that every byte
the event file held before the open is afterwards in the event file or in a whole, CRC-valid record of `<file>.cut`. The
fuzz also picks no mark, Front's `desk.ask`, Back's `work.job` or both as inputs that may wait, checks after every
idle run that each inbox holding entries holds only marked entries whose stamp is under a second old, and at the
end advances the wall to exactly a second after the youngest held stamp and checks that every slot and inbox
drains (and that no idle inbox holds an entry); a reopen whose close may write groups counts as
a stop for the redelivery check. The cost is bounded so that 200,000 runs take about 4 minutes instead of 17 (the open of a host costs about 16 million
instructions, and the per-step state checks of a host with `check_states` most of the rest): an input is at most 24
operations, with one explicit reopen (a second reopen operation is a run), no reopen at the end unless the host is
stopped (the end still folds the file and compares the live states), and `check_states` on one input in four (the
first byte of the input chooses; a cheating step is armed only where it is on). The whole-state checks stay on every
input: the states against the fold at every reopen and at the end, every byte kept at every reopen that changes the
file.
The
fixture systems (`front`, `back`, `audit`) are in `tests/pair_*.c`; the kit in `tests/kit*.c`.

### The fuzz's model of grouping (P703b)

The fuzz checks every group the host writes against a plain-C model, `tests/fuzz_model.c` and `tests/fuzz_fill.c`
(the test kit `fuzz_kit`), which predicts the exact group and place of every pushed input from rulings BS and BS2 and
nothing of the host's own code:
- **The push.** An accepted input of a marked kind goes to its system's slot, outside the inbox, only when the slot
  is free, the inbox is empty and the payload is at most 64 bytes (at most one held per system); otherwise to the
  inbox, whose ring of `inbox_bytes` and `inbox_inputs` the model keeps byte for byte, so `EVHOST_FULL` is predicted
  exactly. The slot keeps the stamp read from the replaceable wall port at the push.
- **The run.** A run makes a group when a routed record waits, an inbox holds an entry, or a held slot is due: 1,000
  ms or more old by the wall port, or the stamp or the wall now unknown, or the wall gone back (the due flag of the
  previous run counts first, as the host reads it). The model then fills the group as the host's order rule does
  (round robin after the last system that took a step, routed record against inbox by the alternation, the slot
  first in its queue, each step's room from `evstep_reservation` against the group's room, the step count, a refusal
  closing the group) and, when that pass ends idle, a second pass in which every held slot is ready. Each step is
  compared with the file: system, kind, routed or not, the value, the size and the origin of a routed record. A run
  that the model says writes nothing must return `EVHOST_IDLE` with nothing written.
- **The close.** `evhost_close` with a held slot writes groups with every slot ready until nothing is ready (at most
  64); the model predicts each of them, and a close without a held slot writes nothing. Only an armed fault may end
  the groups early.
- **The open.** A mark list the host cannot keep (an outlet, `rt.started`, a system the application lacks, a missing
  list) refuses the open with `EVHOST_ARG`; `evhost_drain_bytes` equals the model's sum (`inbox_inputs`, plus one for
  a system with a mark, times `step_bytes`, over systems with inputs).
- After every operation the model's slots and inbox counts equal the host's (held, kind, length, stamp).

To give the slot a payload too large to hold, `ASK_TAIL_MAX` is 64 (an ask is up to 80 bytes) and the fuzz pushes
asks with tails of 0 to 64 bytes.

**Mutation (P703b).** Ten guard mutants of P703, each applied alone. Every one fails at least one directed test (the
release tests of `//lib/rt/evhost/...`, `//lib/drv/socket/...` and `//apps/club/app/...`) AND the same repeatable fuzz
run `setarch -R <evhost_fuzz__bin> -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048` (before P703b, six survived
it). The unmutated binary passes that run.

| Mutant | Directed test that fails | Fuzz |
|---|---|---|
| due at more than 1,000 ms instead of at least | `a_lone_close_is_written_after_a_second_by_the_stamp_source` and 3 more | killed |
| no slot ever due | `an_unknown_source_makes_the_close_ready` and 6 more | killed |
| no second pass | `a_close_waits_for_the_next_group` and 2 more | killed |
| a mark list's kind need not be an input | `a_mark_list_the_host_cannot_keep_is_refused` | killed |
| `evhost_close` writes no held slot | `a_waiting_close_is_written_when_the_host_closes` and 2 more | killed |
| a slot taken with entries in the inbox | `a_marked_input_behind_a_ready_one_keeps_its_place` | killed |
| a second marked input replaces the held one | `a_second_waiting_close_makes_both_ready` | killed |
| a payload over 64 bytes held | `a_marked_input_too_large_to_hold_is_ready_at_once` | killed |
| no extra step in `evhost_drain_bytes` | `the_reserve_counts_the_held_entry` and 2 more | killed |
| the inbox before the slot | `an_input_behind_a_waiting_close_keeps_order` and 1 more | killed |

### The group-size fuzz kit (P753b)

`club_group_fuzz` and `served_group_fuzz` both run `group_fuzz_one`. Where an input's time went before (flat `perf`,
the release fuzz build): a fresh `evhost_open` per input (12%), an independent read-only open of the whole event file
before and after every batch and at every reopen (27%), the reopens' replays (19%), and the steps themselves (the rest;
`rawfile_crc32c` alone was about a third of all time, one comparison hook per byte). What the kit does now:

- **The open world is built once per process.** The first input resets the kit and opens the host; `kit_keep_world`
  keeps the host, its plan tables and the used prefix of its memory (`evhost_memory_bytes`), the event file's bytes
  (the only file), the clock, the random source, the guard, the lock, the outlet, the tear counters and the pair
  states. Every input starts with `kit_bring_world`: the simulated disk is reset, the kept file written back and the
  rest restored. An open is deterministic (fixed clock, seed and empty disk), so this is the world a fresh open makes:
  20,000 inputs run both ways gave the same event file, states, appends and deliveries. Each input also checks the
  brought states against the fold of the file.
- **Records are read once.** A batch's check reads only the records committed since the last read, with a
  `rawfile_cursor` on the host's own file (`kit_walk_on`: every record CRC-checked, groups from the COMMIT records). A
  reopen checks the states against the fold of what was read. The end of every input still opens the whole file
  read-only with its own reader (`kit_walk`), requires the same record count, and checks the states against its fold.
- **Two bounds.** 65 asks in all instead of 96: a group of 65 steps needs 65 entries ready at once, and an ask is one
  entry at a time (in the inbox, then as Back's routed order, then as Front's routed done), so 65 asks are just enough
  (for example 60 routed orders and five asks, the input that kills the 65 and 4096 mutants below). At most one
  reopen per input: the first round whose reopen byte is odd reopens, the later rounds' bytes are read and ignored; a
  second reopen replays the same kind of file again, only longer (a replay costs about half a millisecond).

Measured with `taskset -c <core> setarch -R <bin> -seed=1 -runs=200000 -reload=0 -artifact_prefix=<scratch>/`, the
release fuzz build, three runs of each binary at once on separate cores of a shared machine, the median:

| Target | Before (`25806a0b`): seconds, runs/s | After: seconds, runs/s | Runs each (seconds) |
|---|---|---|---|
| `club_group_fuzz` | 1,094 s, 182 | 512 s, 390 (2.1 times) | before 729, 1,094, 1,097; after 363, 512, 517 |
| `served_group_fuzz` | 1,095 s, 182 | 529 s, 377 (2.1 times) | before 735, 1,095, 1,095; after 333, 529, 529 |

The load average was 26 to 46 and the spread comes from the cores, not the binaries: each core pair (one before, one
after) gave 2.0 to 2.2 times. The 4 times the task asked for is not reached without losing a check; the rest of the
time is in the steps, below.

Mutants (P753's, each applied to both `CLUB_GROUP_STEPS` and `SERVED_GROUP_STEPS`, then the command above until the
first crash; the unmutated binaries pass every crash input):

| Group size | `club_group_fuzz` | `served_group_fuzz` | Crash input (base64) |
|---|---|---|---|
| 63 | killed at run 1,343 | killed at run 1,343 | `WUCHgw==` |
| 65 | killed at run 1,776 | killed at run 1,776 | `/////1t/` |
| 8 | killed at run 32 | killed at run 32 | `ZIv/ZA==` |
| 4096 | killed at run 1,776 | killed at run 1,776 | `/////1t/` |

What is left is mostly the steps: `rawfile_crc32c` is about 37% of the time (sealing, the commit's check, delivery,
both link cursors and the reads above each pass over every record), record decoding about 15%. A further large cut
needs product code (a CRC loop that does not compare once per byte), not the kit.

## Measured: the reservation by start kind (P714)

Before = `6c0098d1` (groups cut at `step_bytes`), after = P714; both built in release, run on the same machine pinned
to core 11 with `taskset`, times the best of five with the case's base subtracted. The machine was shared: the load
average beside the drive runs was 10 to 100 before and 60 to 144 after, beside the replay runs 22 to 72 and 15 to
34, so the times are rough; the sync and byte counts do not depend on load. Commands (`<w>` =
`/data/simple-cache/P714/work-<side>`, `<b>` its binaries, seed `parity_old seed <w>/seed`):
`python3 -I -B tools/bench/perf/perf.py --work <w> --core 11 --bin <b> --only entries --only bytes --only drive
--only idle --only replay`, with `ACTIONS` cut to the seven changing actions (the `people.list`, `reservations.get`
and `reservations.list` samples stop with "did not come to rest" in `parity_new sim` before and after alike, at
about 26 MB of file), and `perf_bench drive <case> <dir> <1|4>` on four `people.update` or four `reservations.book`
calls and on a case of two ticks, from the base file of the bench.

| Figure | Before | After |
|---|---|---|
| syncs (groups) at start, the club's base file | 58 (29) | 42 (21) |
| syncs (groups) for one second of ticks | 10 (5) | 2 (1) |
| groups an hour of idle ticks (`idle`) | 18,003 | 3,602 |
| stored bytes an hour of idle ticks | 1,731,488 | 1,155,504 |
| syncs a `people.update`, alone / four together | 10.5 / 6.5 | 8 / 3.5 |
| syncs a `reservations.book`, alone / four together | 10.5 / 7 | 8 / 3.5 |
| bytes a call `people.update` / `reservations.book` (`bytes`) | 2,275.0 / 4,497.2 | 2,213.5 / 4,487.5 |
| groups a call `people.update` / `reservations.book` (`bytes`) | 5.5 / 4.0 | 4.0 / 4.0 |
| W1 on a real file, one call at a time: syncs a call, calls a second | 8.04, 49.1 | 8.00, 46.5 |
| W1 on a real file, four together: syncs a call, calls a second | 4.06, 96.5 | 2.04, 181.5 |
| W1 in `hostsim`, four together: calls a second | 4,150 | 4,413 |
| verifying replay of W1 (9,004 records): records a second | 457 | 509 |
| folding replay: records a second | 124,081 | 126,746 |

The single-call drive takes the same eight syncs a call before and after (a call's steps follow each other through
the link, so each is its own group either way); the difference in its calls a second is within the load noise.
Only the byte counts of COMMIT records change (fewer groups); every other part of a record is the same.
