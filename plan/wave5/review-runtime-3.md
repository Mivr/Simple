# Third review of `plan/wave5/runtime.md` (revision 3)

*2026-12-02 · independent adversarial review · reviewed at 2448422 (wave5 merged into `task/R502-runtime`) ·
against `rulings.md` sections M, N and O*

## Verdict

**Yes, for named tasks only.** No blocker is left. Three major findings remain, and each one sits in the
contract of a task that has not started yet.

**May start now:**

- T510 (`evcontract`);
- T522 (tools).

**May start once the change named here is in the text:**

| Task | Change needed first |
|---|---|
| T513 (`simfs`) | The lead picks how a tear is aimed at a later append (finding 2), and the four DIE details of finding 8 are written in. With the test shim of finding 2, `simfs` needs nothing more. |
| T514 (`rawfile`) | Findings 2, 3 and 10a. Finding 3 changes the header or the creation call, which T514 freezes. |
| T518 (`evlink`) | Finding 3. |
| T519 (`evhost`) | Findings 1 and 7. |
| T529 (exit) | Findings 1, 2, 6 and 9. |

Every other task may start in its round as written. Its dependencies are what hold it back, not this review.

## The 13 second-round findings

| # | Finding | Status | Note |
|---|---|---|---|
| 1 | forged COMMIT in a payload | fixed | Every COMMIT carries the 64-bit file value at 32, and the tail scan counts only frames that carry it (8.1, 8.2, 8.4). The two-sync crash points are checked below. The function that parses one record cannot check the value as declared: see 10a. |
| 2 | redelivered effect performed again | fixed with a new problem | `again` is in `evhost_delivery`, and 9.3, 12.1 and an exit test cover it. But redelivery runs inside `evhost_open`, where a push is `EVHOST_NOT_OPEN`, so the driver cannot push the unknown-outcome result that M2 requires: finding 1. |
| 3 | ranges trusted for memory | fixed | Decision 47; bounds checks in the 4.2 handler and fold; 4.6 and 4.7 checks; fuzzing over stored payloads; range lines outside the hash with a widen-only `grows`; the converter checks values. 10.3 still lets the converter change data, against ruling O5 (leftover 1). |
| 4 | simulated crash is not a dead process | fixed with a new problem | DIE and revive are specified, and the DIE rows of 8.9 produce the states they expect. The tests of a torn COMMIT and of a torn start group cannot be armed with `TORN_APPEND`: finding 2. |
| 5 | imports redelivered, half conversion opens | fixed with a new problem | Begun and ended marks, and the last step group is searched only after `import_end`. A converter that dies before its begun mark is durable leaves an empty file that a host opens: finding 3. |
| 6 | free space only for pushes | fixed | The `F`, `S` and `P` marks check out (see the end). No path loses acknowledged data. Repeated restarts below `S` still consume space; 9.3 states this. |
| 7 | link starves the inbox | fixed | Alternation per system, starting with the inbox after every open. It is deterministic and starves neither source. |
| 8 | exit assertions against the scenario | fixed | Asks are matched to answers by `cause`, with at least one delivered answer per ask. The order in which asks are pushed again is unstated: 10c. |
| 9 | cross-subsystem binds | fixed | A bind to another subsystem's kind is allowed only on fold-only slots (7.1 finding 10). Absolute kinds in generic glue are caught by `generic-absolute-kind`. |
| 10 | poison only in memory | fixed | The `<file>.poisoned` mark, `rawfile_unpoison`, read-only opens that pass the mark, and the operator rule. `55 + 9 = 64` equals `PORTS_KFS_NAME_MAX`. |
| 11 | raw write into an earlier record | fixed | At the end of a step, every seal of the step is verified again. A write into an earlier step of the same group is still possible: finding 5. |
| 12 | routes and outlets from the build | fixed | Model routes and outlet sets come from the OPEN records. I checked `latest`, `prior` and `stepped_since_open` for three cases: one OPEN after the step group, two OPENs with no step group between, and an OPEN written by this open. Each gives the OPEN that was in force. |
| 13 | smaller gaps | fixed | All four: finding 21 now covers routed kinds; `EVCAT_TAIL` refuses a text tail with no part field; 9.4 keys by `origin_seq`; close inside `deliver` and supervisor back-off are stated. |

**Rulings.**

- **M1 to M9 and N1** are applied as written, with the three deviations ruling O accepts: `rt.started` is
  stamped from the clock, each bounded field has its own `range` line, and the step mark uses `+40`.
- **M5** "is marked in the file" has a gap before the mark is durable: finding 3.
- **M2** has no working push path at redelivery time: finding 1.
- **O5** is contradicted by 10.3: leftover 1.

## New findings

### 1. major: during the open sequence a driver cannot push the unknown-outcome result that M2 requires

Where:

- 9.5 steps 8 to 10, lines 3559-3566: the host becomes open only at step 10;
- 3.10 `evhost_push`, lines 1714-1718: `EVHOST_NOT_OPEN`, and "A push from inside `deliver` is allowed";
- 9.3 lines 3520 and 3523;
- 12.1 line 3743.

Scenario:

1. Group G holds an outgoing-call request. G is committed and the call is delivered.
2. The process dies.
3. At the next open, step 8 delivers G's request again with `again` true.
4. As 9.3 and 12.1 tell it to, the driver calls `evhost_push` with the call's unknown-outcome result from inside
   `deliver`.
5. The host is not open until step 10, so the push returns `EVHOST_NOT_OPEN`. The free-space reading that the push
   mark uses is also only taken at step 10.
6. The result is lost. The module that asked waits for an outcome that never comes: a payment stays "pending"
   forever.

The same holds for every accessor a driver might call during steps 8 and 9. `evhost_synced_end`,
`evhost_next_seq` and `evhost_starts` all read 0 while the host is not open. So
`answers_leave_only_after_their_commit_sync` would fail for a redelivered answer.

The exit harness only records the unknown outcome and never pushes it, and T519 tests a push inside `deliver`
only from `evhost_run`. Nothing would catch this.

Change:

- Make the inbox, the push mark and the accessors live from step 8: take the free-space reading before the
  OPEN group, and accept pushes during steps 8 and 9.
- Say in 9.5 that the inputs pushed then run after the start group, because `rt.started` stays first.
- Add a T519 test: a push inside `deliver` during redelivery returns OK, and its step follows `rt.started`.
- Alternatively, state that a driver queues the result itself and pushes it once `evhost_open` returns. Then
  12.1 must say so, and `deliver` during open must be documented as "push refused".

### 2. major: the torn-COMMIT tests and the torn start-group test cannot be armed

Where:

- 8.9 `torn_commit_at_every_byte_is_cut`, line 3414;
- 11 `torn_group_at_every_byte_recovers`, line 3674;
- `lib/sim/simfs/simfs.h`, the `TORN_APPEND` paragraph: "Fires on the next append_sync with n > j".

The problem:

- `TORN_APPEND` has no count. It fires on the first later `append_sync` whose size is above `j`.
- **Torn COMMIT.** The records' append comes first and is at least 48 bytes. For every `j` from 0 to 39 the tear
  hits the records and never the COMMIT. The COMMIT tear that M4 asked to exercise is never produced.
- **Torn start group.** The first step group of the clean run is the start group. Arming before `evhost_open`
  tears the OPEN record (432 bytes in the demo) for every `j` below 432, and the start group's records are about
  264 bytes. So that group is never torn either.
- As written, T514 and T529 must stop and report.

Change, decided before T513 starts:

- **(a) A test shim (preferred; `simfs` unchanged).** A `ports_kfs_t` wrapper in each test forwards to `simfs`
  and arms `TORN_APPEND j` (and DIE) just before the n-th `append_sync`. State it in 8.9 and 11.
- **(b) A change to `simfs` in T513.** A tear that waits for a count of appends, for example a new kind
  `SIMFS_FAULT_TORN_NTH` with `j` and `n` packed into `arg`, with its own tests.

### 3. major: a converter that dies before its begun mark is durable leaves an empty file that a host opens

Where:

- 8.3 lines 3272-3274;
- 8.8 lines 3391 and 3394;
- 10.3 line 3621;
- decision 43.

A converter creates the file with `rawfile_open`: one `replace` with the header. It then commits a group holding
the begun mark, with two syncs.

1. A crash between that `replace` and the COMMIT sync of the begun group leaves either a bare header, or a header
   plus a torn group that the next open cuts.
2. Either way, the next `evhost_open` finds a valid empty file with no IMPORT mark. Row 3391 says it "opens an
   empty file".
3. The host appends an OPEN group and starts serving from empty history: every counter is 0, every request is
   new, and every recorded effect can be asked again.

This is the state M5 exists to prevent ("a file with an unfinished import cannot be opened by a host"). The gap
is only at its start.

Change: make the mark part of the creating `replace`.

- Either a header field, for example byte 32 = 1 for "converted file", set at creation. Then a host refuses a
  converted file that has no ended mark, and the begun record is no longer needed.
- Or `rawfile_open_args` gains a `bool import`, and the creating `replace` writes the header, the begun group and
  its COMMIT together.

Either way the window disappears, because `replace` is all or nothing. Decide before T514, because both change
what T514 freezes. Add a test to 8.9: DIE at each step of creating a converted file, then a host open is
`EVHOST_LINKS` or the file is absent.

### 4. minor: a reader in another process can see a group whose COMMIT is not yet durable

Where:

- decision 33, line 94;
- 3.4 `rawfile_open`, lines 1012 and 1026-1028;
- 12.2 R6, line 3764.

Scenario:

1. A read-only reader, such as the lake writer, a dump or `evreplay` on a live file, reads the page cache. It
   visits a group as soon as the COMMIT has been appended, which is before the COMMIT's fsync.
2. A power loss in that window removes the COMMIT. The next open cuts the group, and its `seq` numbers are reused
   by different records.
3. The lake now holds records that the file contradicts. A process crash cannot cause this, because the page cache
   survives it; only a power loss or a kernel crash can.

Change: state in 12.2 R6 and in decision 33 that a reader in another process may see the last group before it
is durable. The lake writer must check again, at its next run, that the last group it copied still ends with the
same COMMIT (same offset, `group_number` and CRC), and drop it if not.

### 5. minor: a stray write into an earlier step of the same group still makes the file fail to open

Where: 3.8 step 4 (lines 1342-1346), 7.5.

The re-verification covers the records of the current step only, and only when `check_states` is set.

1. A handler with a stray write moves backwards from the tail pointer, which points into the area. This is the
   memory bug that decision 47 is meant to prevent.
2. The write changes a record of an earlier step of the same group. The group is committed with a bad CRC under a
   valid COMMIT.
3. The next open is `RAWFILE_CORRUPT`, and every system of the host stays down until an operator acts.
   Production runs with `check_states` off, so it is exposed in this case too.

Change: `rawfile_commit` verifies the CRC of every record in `group[0, used)` before the first append, always.
At about 1 GB/s that costs roughly 130 µs per 128 KiB group, small next to two fsyncs. On a mismatch it writes
nothing and returns a new `RAWFILE_DAMAGED`; the host closes. The unacknowledged group is lost and the file stays
valid.

### 6. minor: the N1 exit test asserts a backwards stamp in a stream that cannot have one

Where: 11 `routed_steps_carry_the_origin_stamp`, line 3668: "tally's stream holds a stamp lower than an earlier
one at least once".

Why it cannot hold:

- Tally's only inputs are `rt.started` (the clock at open) and routed `counts.add` records.
- `counts.add` is emitted only in kiosk's `desk.ask` steps, whose clock stamps never go back. Tally receives them
  in kiosk's file order.
- The clean run goes to idle, so nothing is pending across a reopen.
- So tally's stamps never decrease, and the assertion fails.

Kiosk's stream does go back, but only when asks are still queued while routed `counts.added` records arrive. That
depends on how the harness pushes, which 11 does not say ("pushes asks, runs the host until idle").

Change:

- Assert the backwards stamp on kiosk.
- State that the harness pushes the 64 asks before its first `evhost_run`.
- Optionally assert it on tally after a close with routed records still pending.

### 7. minor: `evhost` at 1,900 lines should be split before T519 starts

Where: 2.1 line 128, 13 line 3796.

- The module is 100 lines under the 2,000-line cap.
- It grew by 150 lines in this revision, and finding 1 adds more.
- The inbox is self-contained and needs no file I/O: the FIFO, the push checks and the alternation state.

Change: split the inbox into `lib/rt/evinbox` (about 350 lines) as T519a, and leave `evhost` (about 1,550) as
T519b. Ruling N2 allows the letters. This adds no round, because T519a depends only on T516 and `evcat`.

The other estimates are plausible under the cap:

| Module | Lines |
|---|---|
| `evwire` | 1,750 |
| `rawfile` | 1,650 |
| `evplan` with the bound | 1,650 |

### 8. minor: the DIE specification leaves four points open

Where: 2.3 line 161, 8.9 lines 3398-3403, 13 T513 line 3790.

1. **No prototype for `simfs_revive`.** Give it as `bool simfs_revive(simfs_t *fs)`, false for NULL or
   uninitialised.
2. **The dead state against the other calls is unstated.** Say:
   - whether `simfs_fault(NONE)` or `simfs_init` clears the dead state (`init` should; `NONE` should not);
   - whether `simfs_fault` arms anything while dead;
   - that DIE needs `arg >= 1`, like CRASH;
   - that a call failing before its first step (ARG, NAME, NOT_FOUND, NO_SPACE) does not fire DIE, as for every
     other fault.
3. **Documentation against the house rule.** "The header documents DIE and revive in the style of its other faults"
   means comment blocks, which `plan/wave5.md` line 34 forbids. Either exempt `simfs.h` explicitly, or put the
   documentation in `lib/sim/simfs/README.md`.
4. **Missing T513 tests:** DIE `arg` 0 refused; DIE across two calls; a call that fails before its first step
   leaves DIE armed; `simfs_revive` on NULL.

What is implementable as specified:

- `fs_t` is 96 of its 256 bytes, so a counter and a flag fit.
- A new enum value 6 breaks no existing test; the unknown-kind test uses 99 (`simfs_init_test.c` line 251).
- Calls on a dead file system, reads and `free_bytes` included, may return `E_IO` under the kfs contract.

### 9. minor: the exit crash tests probably do not fit the 10-second limit under the sanitizers

Where: 11, lines 3663, 3672-3674.

The work per test, estimated:

- `torn_group_at_every_byte_recovers`: about 5,800 iterations. That is roughly 264 bytes for the start group plus
  3 × about 1,800 for groups of eight asks plus 4 × 40 COMMIT bytes. Each iteration is a fresh simfs, an open, a
  run to the target group, a tear, a revive, a reopen, a replay, and a run of the rest of the 64 asks to idle.
- `crash_at_every_write_point_recovers` and `redelivered_effect_is_not_performed`: K each, with K about 150 to 200
  file steps.

The cost per iteration is an estimate, not a measurement: about 0.3 to 1 ms in release, 3 to 10 times that under
ASan and UBSan. That makes the torn test alone about 5 to 60 s.

Change: either split per group (one c_test per group and per region) or test `j` only at record boundaries ±8 and
at every byte of the COMMIT. Say which before T529 starts.

### 10. minor: smaller gaps

- **(a) Parsing one record cannot check the file value.** 8.2 line 3239 makes a COMMIT valid only when its
  `file_value` equals the header's. `rawfile_parse` (3.4 line 1022) is given no file, and `rawfile_record` has no
  field for the COMMIT's four values.
  - Change: `rawfile_parse` checks the structure only.
  - The walk and `rawfile_next` compare the value.
  - `rawfile_record.body` and `body_bytes` point at COMMIT bytes 16 to 40.
- **(b) A long file name is reported as a group problem.** 9.5 step 4 (lines 3553-3554) reports any `RAWFILE_ARG`
  from `rawfile_open` as `EVHOST_GROUP`. But `rawfile_open` also returns `RAWFILE_ARG` for a name above 55 bytes
  (line 1012).
  - Change: check the name length in `evhost_open` and return `EVHOST_ARG`.
  - Alternatively, give `rawfile` its own `RAWFILE_GROUP` result.
- **(c) The order of re-pushed asks is unstated.** `crash_at_every_write_point_recovers` (line 3672) pushes lost
  asks again without saying in what order.
  - Counter 3 is near the 5,000 limit. If a lost prefix ask is pushed again after a later ask on counter 3, a
    different ask is refused "full" and the totals differ from the clean run.
  - Change: state that the lost asks are pushed again in their original order, before any ask not yet pushed.
    The inbox is FIFO, so the lost asks are then a suffix and the order is kept.

## Leftovers (an earlier line that a later revision contradicts)

| # | Earlier text | Later text | Fix |
|---|---|---|---|
| 1 | 10.3, lines 3623-3624: a value that today's ranges refuse "is converted by a rule in port.md or reported" | 14 question 5, lines 3865-3868, and ruling O5: widen the range, never change the data | delete "converted by a rule in port.md" |
| 2 | 3.2, line 607: `backfill` starts "at the file's first record" | 6.4 line 3002, 9.2 line 3505, 3.9 line 1493: the first record after the imported range, `max(64, import_end)` | align 607 |
| 3 | decision 42, line 103: `rt.started` "before any pushed input" | 9.1 line 3485 and 12.1 line 3731: before any link or inbox input | add "or routed" |
| 4 | 3.10, line 1711: `report.free_bytes` is "the free space found at open" | 9.5 line 3565: read at step 10, after the start group | pick one (finding 1 suggests before the OPEN group) |
| 5 | lines 5 and 15-17: binds sections "A to I, K, L and M"; revision 3 "applies sections L and M" | line 3900: ruling N1 applied | add N (and O) |
| 6 | 8.2 line 3239: COMMIT validity includes the file value | 3.4 line 1022: `rawfile_parse` has no file value | see 10a |

## Recomputed and verified

**Hashes and locks:**

- All ten entry hashes, the five chain heads and `h(0)` of `tally.counts` were recomputed in Python from the 3.3
  canonical text. They are equal to revision 2's, as expected, since ranges are not hashed.
- Every lock block agrees with them: `rt`, `tally.counts`, `kiosk.desk`, `kiosk.foreign` and `roll`.
- The range lines match the entry tables of 3.2, 4.1, 4.6 and 4.7, in field order. Unbounded fields have none,
  including `counts.refused.counter`.
- `roll.present` carries the same two range lines in all three locks that list it, and `kiosk.foreign` carries
  `tally.counts`'s ranges.
- `rt`'s reason range 1..9 includes `EV_REFUSED_SEAL_BROKEN` = 9.

**Sizes:**

| Item | Computation | Result |
|---|---|---|
| COMMIT | `16 + 4 + 4 + 8 + 8` | 40 |
| largest OPEN body | `16 + 16 × (64 + 7 × 40 + 512) + 256 × 16` | 17,808, under 32,768 |
| demo OPEN body | `16 + 192 + 144 + 64` | 416, a record of 432 |
| poison mark name | `55 + 9` | 64 |

**Free-space marks:**

| Mark | Result |
|---|---|
| `F` | 59,528 |
| `S` | 198,832 |
| drain bound | `341 × 1,024 = 349,184` |
| `P` | 548,016 |

The invariant holds: at least `S` free before a group, and at most `group_bytes + 40 + 2` blocks written, leaves at
least `F`. No path writes acknowledged data below `F`. Only the restart path, which 9.3 states, and other writers
on the same filesystem consume it.

**Two-sync path.** At every crash point of 8.8 the next open does what the table says:

- **The 40-byte COMMIT:** a torn or bit-flipped COMMIT fails its CRC and is cut with its group.
- **Payloads:** a payload cannot hold a counted frame without the 64-bit value, so no payload can make a restart
  refuse or wrongly cut. The only exception is the reader case of finding 4.
- **Between the two syncs:** `evreplay` and read-only readers report a torn tail without cutting it. The tail bound
  `group_max + 40` holds for a reader that races the writer.

**Redelivery and `again`.** Every delivery path of the open sequence sets `again`, and the `evhost_run` path never
does. Nothing of an imported range is redelivered. The outlet set used is that of the OPEN in force.

The only first deliveries marked `again` are outlets that were never delivered before a crash, or after a
`deliver` that returned false. Those cannot be told apart from delivered ones, and reporting them as an unknown
outcome is the conservative choice that M2 intends.

**Ranges:**

- `grows` refuses both narrowing a range and bounding a field that had no bound.
- The C lock check refuses any range line that differs from the build.
- Every worked handler and fold checks its bounds: the 4.2 handler and fold, the stated `desk` rules, and `roll`'s
  label length.

**Alternation.** It depends only on the steps taken since open. Replay needs no copy of it. Within a system
neither source waits more than one step. Round robin keeps systems fair.

**N1 (time follows the chain).** Recovery, replay, the model cursor and `evlink` compare no stamps of different
records; the only exception is finding 6. Each stamp follows the ruling:

| Record | Stamp |
|---|---|
| `rt.started` | the clock (ruling O) |
| refusal of a routed input, and the refusal routed back | the origin's stamp |
| redelivered outlet | its stored stamp |
| imported record | the old stamp |

**Imports.** A converter that dies at any point after its begun group commits gives `EVHOST_LINKS`, and an ended
mark closes the range. The gap is the window before that commit: finding 3.

**`simfs` DIE.** The DIE rows of 8.9 produce the stated states under the simfs step model:

- create at k = 1 to 4;
- the records' append and fsync;
- the COMMIT's append and fsync;
- the cut.

`torn_records_at_every_byte_are_cut` works: TORN counts 1 step, so DIE 2 lands on the truncate and the torn bytes
stay durable. `failed_truncate_poisons_guard_and_disk` also arms correctly: TORN has no fsync, so `FSYNC_IO` 1 hits
the truncate's.

**Parameters.** 121 functions and function types in the design were scanned by script; none has more than 4
parameters.

**Task order:**

- every dependency merges in an earlier round;
- T513 runs in round 1 with no dependencies;
- at most three tasks run at once;
- no round shares a path;
- each task's tests match the section it claims, except where findings 2, 6 and 9 say otherwise.

## Not checked

- The run time of the exit tests: finding 9 is an estimate, not a measurement.
- Filesystem metadata blocks beyond the two blocks of slack per group.
- `host.md` and `port.md` have not been read against this revision.
- 3.1, 3.5 to 3.7 and 3.12 were spot-checked only where revision 3 changed them.
