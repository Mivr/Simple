# Second review of `plan/wave5/runtime.md` (revision 2)

*2026-12-02 · independent adversarial review · reviewed at 2e17210 (wave5 merged into `task/R502-runtime`)*

## Verdict

**No. Phase 1 implementation should not start from this text yet.** The revision fixes all 23 earlier findings.
Four of those fixes bring a new problem, and the new mechanisms add three blockers. The text must change in four
places first:

1. **COMMIT check.** A COMMIT frame that a client writes into a payload must not count as a commit when the
   reader decides whether a tail is torn (finding 1).
2. **Redelivery flag.** A redelivered outlet must be marked as such, and section 12.1 must say that an effect
   request seen again after a restart is never performed blindly (finding 2).
3. **Ranges.** Folds and handlers must stop relying on ranges for memory safety on stored, routed and imported
   records. Alternatively, tightening a range must be made a lock-file change (finding 3).
4. **Crash simulation.** The simulated crash must model a process that dies. As written, every simulated crash is
   followed by `rawfile`'s own truncate, so the 8.9 and 11 crash tests expect results that cannot occur, and the
   cut at open is never exercised (finding 4).

Findings 5 to 8 are local fixes and can be made in the same pass. All hashes, locks, sizes, bounds and the
parameter rule check out (see the end).

## The 23 earlier findings

| # | Finding | Status | Note |
|---|---|---|---|
| 1 | sealed record changed after commit | fixed | Sealing happens at handler return (3.8). The bench re-parses its outputs. A raw write into an *earlier* record is still possible, see finding 11. |
| 2 | roles and ranges not hashed | fixed with a new problem | Roles are hashed and `validate` is split. A legal range tightening now feeds folds values they assume impossible: finding 3. |
| 3 | lost outlets of a durable group | fixed with a new problem | Redelivery, `deliver` returning `bool`, and a rewritten exit test. But redelivery repeats effects: finding 2. Imported records are redelivered too: finding 5. |
| 4 | header against host.md | fixed | `ev_scratch`, `ev_view_blob`, `rt.started`, slots, library entries and constant selectors are in place. Push carries no seq, per ruling G1. |
| 5 | non-prefix tears | fixed with a new problem | The second sync works, but the tail scan can be forged: finding 1. |
| 6 | group above the file's `group_max` | fixed | `EVHOST_GROUP` and the `min(group_bytes, group_max)` rule. |
| 7 | reopen after a failed sync | fixed | Truncate back, and a guard that refuses reopen. What remains is limited to one process: finding 10. |
| 8 | exactly-once proof | fixed | Model cursor in replay mode (3.9, 10.2 step 3) and the exit test `cross_system_delivery_is_exactly_once`. |
| 9 | route-set changes | fixed | Positions and `since` are kept in OPEN. A backfill route is allowed only into a new system. |
| 10 | wrap in `validate` | fixed | Parts and counts are at most 32 bits, each part is checked against what remains, and arithmetic is 64-bit. |
| 11 | kind numbers from another system | fixed | Every row names its entry. Entries of another system are named by slot. |
| 12 | refusals silent and costly | fixed | Outlet, route back, refold before delivery, and a limit. The cost is left unbounded by ruling E3; that reason holds. |
| 13 | typed access to bytes | fixed | No typed pointer into byte storage remains (checked below). Not requesting `-fno-strict-aliasing` is a sound decline. |
| 14 | stale area bytes | fixed | The area is zeroed. Dropping ASan poisoning is a sound decline: the call does not link without ASan. |
| 15 | test frames too large | fixed | Benches, hosts and areas are `static`. |
| 16 | clean-end ambiguity | fixed | 8.4. |
| 17 | budget for routed kinds | fixed | 7.2 start kinds. |
| 18 | single writer | fixed | Lock, one attempt (`EVHOST_LOCK_DEADLINE` 1 is always past, so exactly one try). |
| 19 | refusal seq, OPEN in replay, decision wording | fixed | |
| 20 | time overflow, `used > cap`, unsigned compare, `NONE` collision, capacities | fixed | The `sec` limit of 9,223,372,036,853 is exact. |
| 21 | raw-call bypass, state hashing, `grows`, order | fixed | |
| 22 | breadth first, free-space reserve, accessors after close, outcomes, cursor failure | fixed with a new problem | The reserve does not guarantee room for a restart: finding 6. The new outcome-5 prefix contradicts the exit assertions: finding 8. |
| 23 | not-checked list | fixed | Only the 10-second limit is still unverified. |

**Rulings applied only in part, or contradicted elsewhere in the file:**

- **C7** (restart always has room) is applied only in part: finding 6.
- **C1** is applied in a stronger form, "any CRC-valid COMMIT frame in the tail", and that form is forgeable:
  finding 1.
- **C3**'s "consumers drop duplicates by system and sequence number" cannot be met across a process restart by a
  consumer without durable memory, and nothing tells it which outlets are repeats: finding 2.
- **B2**'s "a range may be tightened" contradicts 4.2's "the handler needs no checks" (lines 2255-2257):
  finding 3.
- **A9**'s "an event on a subsystem's bus reaches only that subsystem's instance" is not enforced once a bind
  names another subsystem's kind: finding 9.

Every other ruling of A to F and H that touches the runtime is applied as written. A5's host-owned area became
an application-declared union, and H2 became a flag; ruling L accepts both.

## New findings

### 1. blocker: the tail scan can be forged with a COMMIT frame in a payload, so an ordinary crash stops the host

Section 8.4, line 3099: "some 8-aligned offset in `[C, end)` holds a COMMIT frame whose CRC is valid (whether or
not it matches)" gives `RAWFILE_CORRUPT`. Also decision 26.

A COMMIT frame is 32 bytes and contains nothing secret. A client chooses every field and computes the CRC-32C.

1. A client sends asks whose 32-byte label is exactly such a frame. Every payload starts 8-aligned, and the
   `desk.ask` tail is at payload + 16, so the frame lands 8-aligned. In production, host.md stores request bodies
   of up to 60 KiB, room for about 1,900 frames per request.
2. A group holding one of these asks has its records appended and synced. The process dies before the COMMIT is
   synced: power loss, an OOM kill, or a SIGKILL during a deploy. Under load most of the host's time is spent in
   these syncs.
3. At open, the tail `[C, end)` has no real COMMIT, but the scan finds the forged frame. The verdict is
   `RAWFILE_CORRUPT`, and the host refuses to start until an operator acts. Nothing in the file tells the
   operator that the tail is safe to cut.

`evreplay` and the lake reader report the same false corruption while the host is between its two syncs.

**Change.** Make a COMMIT unforgeable from inside a payload:

- write a 64-bit random file nonce into the header at creation; this adds a `ports_random_t` to
  `rawfile_open_args`;
- carry the nonce in every COMMIT, which grows the COMMIT to 40 bytes, or mix it into the COMMIT's CRC;
- let the scan count only frames that carry the file's nonce.

The nonce never appears in an event. Add the test `forged_commit_in_payload_of_torn_group_is_cut` to 8.9.

### 2. blocker: a redelivered effect request is performed again after a restart

Sections: decision 27, 9.3 lines 3271-3272, 9.5 step 8, 12.1 line 3460. `evhost_deliver_fn` at line 1499.

1. Group G holds an outgoing-call request outlet. G is committed, and the HTTPS driver receives it and sends the
   call.
2. The process dies before the driver pushes the result.
3. The new process opens. Step 8 delivers G's outlets again, before `rt.started` (step 9), the step at which
   host.md's `outcall` would declare the call UNKNOWN.
4. The driver is a fresh process with no memory of `(system, seq)`, and `deliver` carries nothing that marks a
   repeat. It sends the call a second time. That is a second payment, a second printed receipt, or a second
   booking.

`evhost_next_seq` and `evhost_starts` read 0 while the host is not yet open, so the driver cannot compare against
them either. Ruling C3 says consumers drop duplicates, but the only consumer that sees duplicates is one that
lost its memory in the restart.

**Change.**

- Make the outlet callback `deliver(context, system, head, payload)` plus a flag. Either add a field
  `bool again` to an outlet argument struct, which keeps the call at 4 parameters, or add a second callback
  `redeliver` in `evhost_outlet`.
- State in 9.3 and 12.1: a redelivered outlet that requests an effect is never performed. Its driver pushes the
  effect's unknown-outcome result (ruling J10). Only replies and other harmless outlets may be acted on again.
- Add an exit test in which a counting fake driver sees no effect twice across a crash after delivery.

### 3. blocker: values that the range check never saw reach folds and handlers written to trust ranges

Sections: decision 23 (line 75), 3.3 table (lines 826-832), 4.2 lines 2255-2257 ("The handler needs no checks
of `counter >= 1` …"), 10.1 line 3324, 10.3 line 3368. Ruling B2.

The value check never runs on stored, routed or imported records. Folds and handlers are taught to index state
with values only a range makes safe; the sample fold is
`state->total[event->counter - 1u] = event->total;`. Three legal paths deliver an out-of-range value to such
code.

- **A tightened range.** `counts.added.counter` is `1..1000` in build N. Build N+1 tightens it to `1..64`,
  which B2 allows without a new entry, and shrinks `total[]` to 64. At the next start, recovery folds a stored
  `counts.added` with counter 500 through `evcat_layout` only. The fold writes outside `counter_totals`: a crash
  under ASan, silent corruption of the next static object in release.
- **A record in flight across an upgrade.** A routed `counts.add` committed by build N is delivered by build
  N+1's cursor with `stored` set, so no value check runs, and N+1's handler indexes with it.
- **The imported range.** The converter writes records that pass `evcat_layout` only (10.3). Old production data
  that today's ranges would refuse (counter 0, for example) is folded by code that assumes `counter >= 1`.

Verification replay runs the same handlers and folds on these records and crashes instead of reporting
`DIFFERENT`.

**Change.** Use both of these:

- **(a)** Write the rule into 5.4 and the 4.2 text: a value used as an index, a size or a count in a fold or a
  handler is bounds-checked in code. Ranges protect new input, not memory. The fuzz targets feed out-of-range
  fixed parts to folds as well as handlers.
- **(b)** Put each field's range in its lock line as a column outside the hash, and make `evlock.py grows` allow
  only widening. Tightening then needs a new entry, and the "range may be tightened" sentence of decision 23
  goes. The converter (10.3) runs `evcat_values` on every record it writes.

### 4. major: a simulated crash is not a dead process, so the crash tests contradict the commit contract

Sections: 3.4 `rawfile_commit` (line 981: on any failure it truncates back to `synced_end`), 8.9 lines 3173-3177,
11 lines 3398-3399. Source: `lib/sim/simfs/simfs.h` line 99 ("the call returns E_IO … Afterwards the visible
state is the durable state"; later calls work normally).

A simfs CRASH returns `E_IO` to a caller that keeps running. `rawfile_commit` then does exactly what its contract
says: it calls `truncate(synced_end)`, which succeeds. So:

- `crash_at_commit_fsync_keeps_the_group` expects the group visited whole. The truncate removed it, so the test
  fails.
- `crash_at_records_fsync_cuts_the_group`, `torn_records_at_every_byte_are_cut` and
  `torn_commit_at_every_byte_is_cut` expect the reopen to cut `j` bytes or the group. The file is already back
  at the synced end, and `torn_bytes` is 0.
- The exit tests `crash_at_every_write_point_recovers` and `torn_group_at_every_byte_recovers` therefore never
  produce a torn tail. The cut at open, which is what a real power loss exercises, is tested only by the hand-made
  files of 8.9. The same holds for redelivery after a durable COMMIT.

T513 would find the contradiction and stop, as section 13 tells it to. If an implementer instead "fixes" the test
by skipping the truncate, R7 comes back.

**Change.** Add a fault to `lib/sim/simfs`, a change that needs a task of its own: `SIMFS_FAULT_DIE`. After the
k-th step it applies the crash, and then every later call returns `E_IO` with no effect until a new
`simfs_revive(fs)`. Rewrite the 8.9 and 11 crash tests on DIE: crash, then revive, then reopen. Keep CRASH for the
"failure reported, process continues" cases, whose expected outcome is "file back at the synced end".

### 5. major: an imported range is redelivered, and a half-finished conversion opens silently

Sections: 10.1 line 3322 ("the record's group becomes the last step group"), 9.5 step 8, 10.3 lines 3361-3375.

- **Redelivery.** The converter's last group before the IMPORT group holds EVENT records, so it is "the last
  step group". At the first open of a converted file, step 8 delivers its outlets again: old `desk.answer`
  records and old outgoing-call requests go to live drivers. Rule 10.3 stops links from delivering the range, but
  not redelivery.
- **Interrupted conversion.** The converter commits group by group. If it dies after N groups, the file is valid,
  has no IMPORT, and a host opens it: recovery folds a partial history and serves from it. Replay would report
  `ORPHAN` on the arbitrary causes, but nothing makes a host run replay first.

**Change.**

- The last step group must lie after `import_end`.
- The converter writes an IMPORT-pending mark first: a flag in the header's zero bytes, or an IMPORT record with
  a "begun" body. Any open of a file with a pending import and no closing IMPORT is `EVHOST_LINKS`.

### 6. major: the free-space reserve does not keep room for a restart (ruling C7 applied in part)

Sections: decision 31, 3.10 floor (lines 1612-1613), 8.7 line 3147.

The reserve blocks pushes only, and it is checked only at the start of `evhost_run`. These paths still write
below it:

- steps from links, including a whole backfill history;
- inputs already in the inbox, up to `inbox_bytes` of them, each with a cascade of up to `step_bytes`;
- one group of up to `group_bytes + 32` written after a check that just passed;
- block allocation rounding: a 32-byte COMMIT append can take a whole new block.

The demo's floor is 18,576 bytes. Its inbox alone can hold 146 asks, about 150 KB of steps. The disk fills, the
host stops with `NO_SPACE`, and the restart needs the very room the reserve was meant to keep.

**Change.**

- No step starts, from any source, while free space is below `floor + group_bytes + 32 + slack`. The open
  sequence is exempt.
- Pushes are refused at a higher mark, so queued inputs drain first.
- State the block slack (one block per append, so 2 per group).

### 7. major: taking the link before the inbox starves driver inputs

Section 9.1 step 3 (line 3220) and the order table (line 3237): "inbox inputs wait while the link has records".

A system with a steady supply of routed records takes no inbox input at all. Three cases supply one:

- a backfill route into a new system, which first receives the whole history;
- a Front fed many-to-one by four systems;
- any target that falls behind after a restart.

Clock ticks (ruling G10) and client requests sit in the inbox. The inbox fills, pushes return `FULL`, and by
ruling J4 the socket driver stops accepting connections. The server goes deaf while it works through internal
traffic. Revision 1 alternated, and any fixed rule is equally deterministic.

**Change.** Alternate link and inbox, or take at most `k` link steps per inbox step with `k` declared per system.
State the rule in the 9.1 table, which is part of the replay contract.

### 8. major: the exit assertions contradict the new scenario

Section 11, lines 3383-3386, 3394 and 3398.

The prefix asks requests 0, 1 and 2 a second time to reach outcome 5. Each of those requests then has two
`desk.answer` records: its first outcome and outcome 5. Yet `demo_run_answers_every_ask` and
`crash_at_every_write_point_recovers` both require "exactly one `desk.answer` record per request". T529 cannot
pass as written.

**Change.** Write "one `desk.answer` record per ask", matching each answer to its ask by `cause` through the
`desk.ask` seq. Write "at least one delivered answer per ask".

### 9. minor: cross-subsystem binds break ruling A9, and nothing checks it

Sections: 6.1 lines 2768-2769, decision 35, 6.2 lines 2783-2784.

A bind may name "a kind of another subsystem of S (then external)" for a handled slot. Example:

1. Generic module `unwrap` has instances in B1 and B2.
2. B2's instance binds B1's envelope kind.
3. Both instances now handle every envelope routed into B1, and both may answer.

The 6.7 checks pass. host.md's J1 address filter would mask this for `unwrap`, but nothing enforces it in
general. A generic module that hard-codes an absolute kind, instead of using a slot, also passes whenever the
entry at that index happens to match.

**Change.** Either:

- allow binds to another subsystem's kind only in fold rows;
- or add a wiring finding "one kind handled by two instances of one module".

Also add an `evborders` rule: non-runtime absolute kinds in `lib/mod` glue.

### 10. minor: the poisoned guard lasts only for the process

Section 8.6, lines 3133-3137.

After an fsync failure followed by a failed truncate, "the operator restarts the process". The new process reads
the same page cache, which may hold the group as written although its fsync failed. It finds a valid COMMIT and
adopts the group.

**Change.** Write the poison to disk as a `<file>.poisoned` key, written with `replace` if that still works,
checked at every open and cleared by an operator command. State that the restart after a poison must be a reboot,
or must follow a verification of the file.

### 11. minor: a raw write into an earlier sealed record still makes the file fail to open

Section 5.3, line 2719.

A handler that writes into the record it handles, or into an earlier record of the step, sets a CRC wrong. It
needs a const-dropping cast or an integer round trip to do so. The check at return covers only the records the
call committed, and `check_states` covers only states. The next open is `RAWFILE_CORRUPT`.

**Change.** With `check_states` set, re-verify the seal of every record of the step when the step ends, and refuse
the step on a mismatch.

### 12. minor: replay and redelivery use this build's routes and outlets, not the file's

Sections: 3.9 `evlink_apply` (matched to this build's routes), 9.3.

- A route that this build removed makes every older file `EVREPLAY_LINK`, although the OPEN records keep the full
  route tuple.
- A kind that becomes an outlet in this build is redelivered from a group written when it was not one.

**Change.** In replay, build the model routes from the OPEN records. Redeliver only kinds that were outlets in
both builds, or store the outlet set in OPEN.

### 13. minor: smaller gaps

- 7.1 finding 21 does not cover a route into a target kind that has no handler, fold or outlet in the target.
  Such records are stored and never consumed. Add the case.
- `EVCAT_TAIL` (line 727) accepts a text tail with no part field, but `evcat_layout` (lines 817-819) then requires
  `remaining` to be 0, so such an entry can never carry tail bytes. Refuse it, or define the tail as one implicit
  part.
- 9.4 line 3293 ("keys its state by `cause`") is wrong in the origin system. There the routed refusal is a
  RECEIVED record with `cause` 0; the key is `origin_seq`.
- `deliver` returning false, or the refusal limit, closes the host. A supervisor that restarts it straight away
  appends an OPEN group and a start group each time. The behaviour of `evhost_close` called inside `deliver` is not
  stated.

## Verified and found correct

- All ten entry hashes match, recomputed in Python from the 3.3 canonical-text rule with roles: `rt.step_refused`,
  `rt.started`, `roll.present`, `counts.add`, `counts.added`, `counts.refused`, `desk.ask`, `desk.waiting`,
  `desk.answer` and `probe.nested` (nested and `char`).
- All five chain heads match (`rt`, `roll`, `tally.counts`, `kiosk.desk`, `kiosk.foreign`), and so does `h(0)` of
  `tally.counts`. Every lock file in the text is consistent with them.
- Struct sizes: `ev_step_refused` 32 with offsets 16/18/20/22/24/26; `ev_started` 8; `roll_present` 16;
  `desk_state` 72 + 128; `counter_totals` 520.
- `EV_STEP_REFUSAL_BYTES` 80. The kind ceiling is 65,534, below `EV_NO_KIND`. Slot scope 14 is never a catalog
  scope.
- OPEN body maximum: 9,616 bytes.
- The time cut-off of 9,223,372,036,853 s is exact.
- 7.2 bounds: kiosk 328 / 152 / 160 / 152 / 112 / 96 and tally 256 / 152 all match, each within 1,024 with the
  80 for a refusal. The tally routed refusal (96) fits too. The inbox needs 56 bytes.
- Demo plan sizes: 15 kinds, 15 references (4 + 4 kiosk handler and fold, 2 + 1 tally, 4 route targets),
  4 instances.
- Exit scenario: the prefix reaches every outcome 1 to 5; 4,500 then 5,400 against the 5,000 limit.
- Every function declared in section 3, in the glue shapes and in the sample has at most 4 parameters.
- No typed pointer into byte storage remains. Thunks, emits, heads, outlets, states (typed objects plus `offsetof`
  arithmetic), scratch (a union member through a pointer to the union) and the plan tables (typed arrays) all go
  through `memcpy`, `memset` or their own object type. Every buffer, window and area must be 8-aligned.
- The two-sync path: no crash point delivers an outlet or exposes a group to a link before the COMMIT sync. A
  failure of either sync truncates back. Redelivery reads only committed groups. With fail-stop, only the last step
  group can hold undelivered outlets, and I checked a crash at each point of the open sequence for this. Within
  the limits of findings 1 and 4, a restart tells a torn tail from damage.
- Link exactly-once holds across a crash at every point: positions come from OPEN plus RECEIVED origins, `since`
  filters new routes, backfill is only into a new target, and the model cursor checks every RECEIVED.
- Refusals: the record bytes are defined (seq = input + 1); the refold runs before delivery; a refusal routed back
  is not routed again (only EVENT records route).
- Lock, guard and group limit work as stated.
- Task order: dependencies hold in every round, at most three tasks run at once, and no two share a path. Each
  task holds one module plus at most its catalog, as ruling L allows.
- Module estimates are plausible under the 2,000-line cap; `evhost` (1,750) and `evwire` (1,700) are the
  tightest.

## Not checked

- Whether the exit tests fit the 10-second ctest limit.
- Real-filesystem behaviour after an fsync EIO (finding 10 rests on documented Linux behaviour).
- `host.md` has not been revised against this text yet, so findings 2 and 9 are judged against its current form.
