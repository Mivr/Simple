# Review of `plan/wave5/runtime.md` (phase 1 event runtime)

*2026-12-02 · independent adversarial review · reviewed at 9fb678c*

## Verdict

**Not safe to implement as written.** Four changes must land in `runtime.md` before any task starts:

1. Validate and seal an emitted record when its handler returns, not at `ev_commit` (finding 1).
2. Put roles and tail-part order into the entry hash. Split `validate` into a layout check, which runs on stored
   events, and a value check, which runs only at push and at commit (finding 2).
3. Say what happens to outlets of a group that is durable although its commit failed, and make the phase 1
   crash test consistent with that (finding 3).
4. Reconcile the frozen contract header and the host core API with what `plan/wave5/host.md` assumes, before
   T510 freezes `evcontract.h` (finding 4).

The format arithmetic, the hashes and the lock vectors are correct (see the end). Most other findings are
local fixes.

## Findings

### 1. blocker: a handler can change a record after it was sealed, and the file then fails to open

Sections: decision 22 (line 61), 3.1 lines 206-207, 3.7 lines 997-999, 7.3 line 2172.

`ev_commit` validates the record, sets `seq` and computes the CRC (lines 997-999). The handler keeps a writable
pointer to the payload. Nothing stops it from writing after the commit, or past `len` into the zero padding.

1. A handler runs `added = counter_emit_added(out); ...; ev_commit(out); added->total = x;`. This is one line
   in the wrong place, and it needs no cast.
2. The record now holds bytes that no `validate` saw and that do not match its CRC. Its fold later reads the
   new value, because folds run when the record is processed.
3. The group is committed and its outlets are delivered. The live host carries on.
4. At the next start, `rawfile_open` finds a bad record inside a group that ends in a valid COMMIT, or inside a
   group that is not the last one. Both are `RAWFILE_CORRUPT` (7.3), so the host refuses to start. A link
   cursor that reads the record closes the live host with `EVHOST_CORRUPT` (line 1164).

No check catches this. The bench (`evstep_call`, `evtest_output`) never re-parses or re-checks a sealed record.
The sanitizers do not report writes inside the static area. Only a restart finds it, and in production a
restart means downtime.

**Change.** Treat `ev_commit` as "close the reservation" only. When the handler call returns, `evstep` runs
`evcat_validate`, checks that padding and reserved bytes are zero, and seals every record the call committed. A
failure refuses the step (`EV_REFUSED_INVALID_EMIT`). A handler can no longer write to its outputs after it
returns, because it keeps no pointers between calls. `evtest` re-parses every output with `rawfile_parse`, so
module tests catch the bug. Add a test that writes after commit.

### 2. blocker: catalog edits that pass every lock check change how stored events are read

Sections: 3.3 lines 559-561 ("Roles, ranges, border and use are not part of the hash"), decision 20 (line 59),
8.1 lines 2249-2250, 7.4, 6.2.

`validate` runs on every stored event at recovery and replay. Roles and ranges drive `validate`, and roles drive
how a tail is divided. None of them is in the identity. Two failures follow.

- **The host refuses to start.** An author narrows a range in a descriptor row, for example `counter`
  `.high = 1000` becomes `64`, or turns a plain field into `EV_RESERVED`. The lock test, `evlock.py check`,
  `grows` and the OPEN identity check (7.4) all pass, because the hash is unchanged. At the next start, a stored
  `counts.add` with counter 500 fails `evcat_validate` and recovery returns `EVHOST_SEQUENCE` (line 1130). The
  production host cannot start on its own data.
- **Replay diverges.** An author turns a `u16` field into `EV_TAIL_PART`, or swaps the order of two text
  parts. Stored tails are now split differently. Recovered selector state differs from the state the live
  handlers decided on, and replay reports `EVREPLAY_DIFFERENT` for a file the code never changed.

**Change.** Roles are layout: add `role <field> part|count|reserved` lines to the canonical text, in field order.
For ranges, choose one of two options:

- hash them too;
- or split `validate`. Layout validity (lengths, tail sums, reserved zero) runs everywhere. Value ranges run only
  at `evhost_push` and `ev_commit`, never on stored or routed records.

The second option keeps the rule that catalogs only grow, and lets a range be tightened for new input without
bricking old data.

### 3. blocker: replies in a durable group can be lost forever, and the exit test cannot pass as written

Sections: 3.8 lines 1052-1055 and 1157-1159, 7.5 line 2205, 7.6 line 2213, 9 line 2295.
Source: `lib/sim/simfs/simfs.h` line 99.

A simfs CRASH at the last step of `append_sync` (the fsync) applies the data durably and still returns `E_IO`.
The design's own test `commit_crash_at_fsync_keeps_whole_group` relies on this.

1. A group G holds `desk.answer` for request 17. `append_sync` crashes at its fsync step.
2. `rawfile_commit` returns `RAWFILE_IO`, the host closes, and nothing is delivered.
3. Reopen keeps G. `desk.book` marks 17 seen and answered. Nothing in the runtime ever delivers G's outlets
   again.
4. `crash_at_every_write_point_recovers` pushes again only "every request not marked seen", so 17 is never
   pushed again. The test then requires "every request is then answered exactly once over both runs":
   - if "answered" means "an answer was delivered", the test fails for this `k`;
   - if it means "a `desk.answer` record is in the file", it cannot see a lost reply.

The same gap exists on a real process crash between the sync and the end of delivery. Also,
`evhost_outlet.deliver` returns `void`, so a driver that cannot take an outlet can only drop it silently;
host.md's `drvloop_outlet` returns `bool`.

**Change.** Fail-stop means only the last step group can have undelivered outlets: delivery of a group ends
before the next commit. So `evhost_open`:

1. commits its OPEN group;
2. delivers again every outlet of the last committed step group, skipping OPEN groups.

This is at-least-once, bounded to one group. The outlet contract states that consumers drop duplicates by
`(system, seq)`. Make `deliver` return `bool`; a false return is fail-stop, never a drop. Rewrite the T524
clause: every request gets at least one delivered `desk.answer`, and exactly one `desk.answer` record per
request in the file.

### 4. blocker: the frozen contract header and the host API do not match host.md's needs

Sections: 3.1 (frozen once merged), task T510 in round 1, decision 7, check 1 of 6.1, the naming rule at
line 411. Compared with `plan/wave5/host.md` section 0.2, A1 to A8.

| host.md assumption | Conflict with runtime.md |
|---|---|
| A2: `ev_scratch(ev_out *, uint32_t *)` | It is not in `evcontract.h`. Adding it later changes `ev_out`, which is frozen. |
| A3: push returns the `seq` the input will carry | `seq` is assigned when the step starts (decision 7). It depends on round-robin order and on routed inputs that arrive in between, so it cannot be known at push. |
| A5: a `host.started` event into each system at every start | The runtime writes only an OPEN record and emits no event. |
| A7: one entry listed in several subsystems' catalogs | An entry must be named `<catalog last part>.<word>` and the name is hashed, so the same entry cannot appear in two catalogs. |
| A8: constant selectors with no fold | Check 1 refuses a NULL `fold`. |
| A1: path `lib/rt/contract/contract.h` | The path is `lib/rt/evcontract/evcontract.h`. |

**Change.** Settle A2, A3, A5, A7 and A8 in `runtime.md` before T510 runs. A2 needs a field in `ev_out` now.
A3 needs either assignment at push, or a push token that the step result maps to a `seq`. A5 and A8 need
evstep/evwire support. A7 needs a naming rule for shared library entries.

### 5. major: the torn-tail rule assumes the disk keeps a prefix; the port does not promise one

Sections: decision 23 (line 62), 7.3 lines 2170-2178.
Sources: `ports.h` line 181 ("a torn tail may remain"), `simfs.h` line 56 (only prefix tears are modelled).

On ext4 or xfs, an unsynced multi-page append can persist later pages before earlier ones. With delayed
allocation, the gap reads as zeros.

1. Group G (3 pages, COMMIT on page 3) is being written when the power fails.
2. Pages 1 and 3 and the new size reach the disk; page 2 does not.
3. At reopen the walk stops at page 2. The tail ends in a valid COMMIT whose `group_bytes` matches, so the
   verdict is `RAWFILE_CORRUPT` and the host refuses to start.

No step of G was ever acknowledged, so cutting it would be safe. The rule turns an ordinary power loss into an
outage that needs an operator, and the design gives the operator no tool.

There is also a two-fault case: bit rot in the last committed group plus a torn next group. If both together
are at most `group_max + 32` bytes, the rule cuts the committed group, whose outlets were already delivered.

**Change.** Let the verdict use the COMMIT's `group_number`:

- if the damaged group's COMMIT is the last valid COMMIT and its number is `last + 1`, it is the last group:
  cut it and report `torn_bytes`;
- any valid COMMIT with a higher number later in the tail means the file is corrupt.

Add a simfs fault that keeps a non-prefix subset of the pages, and add crash tests for it. Alternatively, write
the COMMIT with its own `append_sync`; that costs a second fsync per group, and a valid COMMIT then proves the
group was durable first.

### 6. major: a group can be larger than the file's `group_max`, and the host has no defined path for it

Sections: 3.4 line 753, 3.8 lines 1113-1117, 1126 and 1157-1158.

`evhost_open` accepts `group_bytes` at or above the file's `group_max`, which was fixed when the file was
created. `rawfile_commit` returns `RAWFILE_ARG` when `used > group_max`.

Example: a file created with a 128 KiB `group_max` is opened by a build configured with 1 MiB. The host fills
its group area past 128 KiB, and `rawfile_commit` returns `RAWFILE_ARG`. `evhost_run` step 4 handles only
`NO_SPACE` and `IO`. Whether outlets are delivered, whether the host closes, and what happens to the built group
are all undefined.

**Change.** `evhost` fills a group only up to `min(group_bytes, file group_max)`. Any `rawfile_commit` result
other than OK closes the host. The wiring check, or the open, refuses a system whose `step_bytes` is above the
file's `group_max`.

### 7. major: reopening in the same process after a failed sync can adopt a group that is not durable

Sections: decision 24 (line 63), 7.3 lines 2175-2178.
Source: `posix_fs.h` lines 91-100: rollback is an `ftruncate` with no fsync, best effort.

1. `append_sync` of G: the write succeeds and fsync returns EIO. On Linux the dirty pages may now be marked
   clean without having reached the disk.
2. The rollback `ftruncate(prev)` fails, so the status is `E_IO` and G stays in the page cache.
3. The host closes and is reopened in the same process, as decision 24 says. `rawfile_open` reads G from the
   page cache, finds a valid COMMIT, and folds G. G's outlets are never delivered (finding 3).
4. Later groups sync fine. After the next reboot the disk may hold zeros where G was, so the file is corrupt in
   the middle, and states built on G were served meanwhile.

**Change.** `rawfile` remembers `synced_end`. After any failed commit it calls the port's `truncate(synced_end)`,
which fsyncs. If that also fails, the `rawfile` object refuses every reopen in this process and the host must
exit. State that a whole group past the last OK `append_sync` is never trusted within one process.

### 8. major: nothing proves that cross-system delivery is exactly once

Sections: decision 12, 8.1 lines 2251-2253, 8.2, test `cross_system_events_arrive_in_a_later_group`.

Recovery remembers only the origin offset of the last RECEIVED, and checks only that one. Replay runs each
RECEIVED step from its stored input. Nothing checks:

- that a RECEIVED payload equals its origin record;
- that origin offsets per target strictly increase;
- that no routed record between two RECEIVED records was skipped.

A cursor bug can duplicate a delivery, skip one, or copy the wrong bytes. Recovery and replay both pass it, and
replay reports `EVREPLAY_SAME`.

**Change.** In `evreplay`, and in a check test of T524, walk the file with a model cursor per target and require:

- each RECEIVED names the next routed record, by system, `seq` and offset;
- its kind maps through the route;
- its payload is byte-equal to the origin's;
- no routed record before the synced end is left undelivered at the end.

### 9. major: changing the route set floods or skips history

Sections: 8.1 step 3 (line 2252), decision 29.

Routes are not part of the stored identity. A new build adds the route tally → kiosk for some kind k, or a
new system that receives events. That system's cursor starts after its last RECEIVED origin, or at byte 64 if
it never received anything.

- With no earlier RECEIVED, every historical k record is delivered into the system as new input. For a
  system that drives effects, that means acting on years of old events.
- With an earlier RECEIVED, only k records after that position are delivered. Which history arrives depends
  on an accident.

Every start also scans the whole file for each system that never received anything.

**Change.** Store each target's link position in the OPEN record, as the offset its cursor resumes from. A route
that is new to a file starts at the file's end, unless it is declared as a backfill route.

### 10. major: `validate` can be passed with lengths that wrap around

Sections: 3.3 lines 538-540 and 608-614.

- Tail parts are unsigned and may be `u64`. A `u64` part of `2^64 - 8` plus a part of `8 + t` sums to `t`
  modulo `2^64`. With `t = len - fixed_bytes`, the payload is `EVCAT_VALID`, and a handler that slices the
  first part reads far outside the event.
- A `u64` `EV_TAIL_COUNT` times `tail_record_bytes` wraps the same way.
- `EVCAT_TOO_LARGE` adds `fixed_bytes + tail_max_bytes` in `uint32`, and the sum can wrap.

Driver input, routed records and file records all go through this check, and handlers are told they may rely
on it (line 1677).

**Change.** `EVCAT_ROLE` refuses `u64` for `EV_TAIL_PART` and `EV_TAIL_COUNT`. `validate` checks each part
against the bytes that remain instead of summing. All size sums are computed in `uint64_t`. Add fuzz seeds for
the wrap cases.

### 11. major: kind numbers from another system's header compile and pass every check

Sections: decision 4, 4.6 (kiosk must include tally's catalog header for `counts_add`), 5.3 line 1994, 6.3
`crosses-system`.

In kiosk, `COUNTS_ADD` (tally's 4096) is numerically equal to `DESK_ASK`, and `COUNTS_ADDED` to `DESK_WAITING`.
Suppose a kiosk glue row reads `{.kind = COUNTS_ADDED}` where `KIOSK_FOREIGN_COUNTS_ADDED` was meant:

- it compiles;
- `glue-emit-undeclared` passes, because it matches text;
- `evwire_check` sees kind 4097 = `desk.waiting` and accepts it.

The module then emits, folds or handles `desk.waiting` while it believes the record is a `counts_added`. In the
demo, check 18 happens to catch one variant as a cycle; that is luck.

**Change.** Every `ev_emit`, `ev_handler` and selector-kind row also names its entry, either by the entry name
string or by a `const ev_entry *`. `evwire` requires that the kind's entry in the module's system is that
entry.

### 12. major: a refusal is silent, and it is costly to recover

Sections: decision 15, 3.8 lines 1155-1161, 8.1 lines 2256-2258.

- **Nobody hears about it.** `rt.step_refused` is recorded only. It is neither an outlet nor routed, so the
  requester (a driver, or the origin system of a routed input) waits forever. Architecture §4.4 requires a
  timeout path, and none exists.
- **The input still counts.** The input of a refused step is folded, so `desk.book` marks the request seen.
  A retry is answered "duplicate" and the original never gets an answer.
- **Refolding is expensive.** Each refusal refolds the system from byte 64. If one malformed outside input
  triggers a module bug, every repetition costs a full-file scan, which is quadratic over time and an outside
  party can trigger it.
- **`deliver` reads a half-folded state.** Step 5 (deliver) runs before step 6 (refold). An outlet consumer
  that reads `evhost_state` during `deliver` sees the half-folded state of the refused system.

**Change.**

- Make `rt.step_refused` an implicit outlet of every system, with its `cause`. For a routed input, also route a
  refusal back to the origin system.
- Refold before delivering.
- Bound the refold: keep a copy of each system's states as of the last commit and refold only the current group,
  or at least measure the cost and record it as a decision.

### 13. major: typed access to `unsigned char` storage is undefined C, and nothing detects it

Sections: decision 28 (line 67), 3.4 `rawfile_record.head` (line 685), 3.7, the opaque handle structs of
3.6-3.10, 4.3 line 1732.

Where it happens:

- **Handlers** read `const counts_add *` fields, and **folds** write `counter_totals` fields. Both are objects
  whose declared type is the caller's `_Alignas(64) unsigned char[]`. C17 6.5p7 allows character access to
  any object, not the reverse.
- **The runtime itself**, despite decision 28. `rawfile_record` hands out `const ev_head *`, and evstep, evhost
  and evreplay will read `head->kind` and `head->len` through it.
- **The opaque handles** `evplan`, `evhost`, `evreplay` and `evtest`. The implementer will cast their
  `unsigned char opaque[]` to an internal struct, as `simfs.c` line 358 already does.

What catches it: nothing. The pinned LLVM 19.1.7 has no type sanitizer (`-fsanitize=type` arrived in clang
20), and ASan, UBSan and LSan do not check effective types. The sealed flags have no `-fno-strict-aliasing`.

Practical miscompile risk is low today. Release is `-O2` without LTO, handlers are reached through function
pointers, and the runtime's `memset` and `memcpy` are character accesses. The risk is in `static inline`
header code and in any future LTO build.

Alignment is a separate gap. `rawfile_cursor_init` and `rawfile_open_args.buffer` do not require 8-alignment,
so `head` and `payload` can be misaligned for folds at recovery. UBSan's alignment check would catch this in the
sanitizer mode.

**Change.**

1. Require 8-alignment, or 64, of every window and buffer.
2. Inside the runtime, copy the head out with `memcpy` into a local `ev_head` and never read through `head`.
3. Ask the gate owner for `-fno-strict-aliasing` in the sealed flags, as the Linux kernel does. If that is
   refused, record the residual risk as a lead decision. If LTO is ever enabled, forbid it for `lib/rt` and for
   modules.

### 14. major: stale bytes in the areas are a source of divergence that no sanitizer sees

Sections: 3.8 step 7 ("The area is reset"), decision 9.

The group area is reset, not zeroed. A handler that reads past its payload's `len`, for example by trusting a
tail part beyond the bytes present in some unforeseen path, reads:

- live: records of an earlier group;
- in replay: whatever replay's own area holds.

Live and replay then differ, and the live decision was made on garbage. ASan does not see reads inside a static
array, and there is no MSan mode for uninitialised stack data.

**Change.** In the sanitizer build, poison the unused part of each area and the bytes past each record with
`__asan_poison_memory_region`, which is a function, not a macro. In release, zero the used prefix of the area
at reset. That costs one `memset` of the used bytes per group, and it makes such a read deterministic.

### 15. major: the template test does not compile under the sealed flags

Sections: 4.3 lines 1767, 1775 and so on (`evtest bench;` as a local).
Source: `gate/docs/toolchain.md` lines 78-79.

`evtest` is 4,096 bytes. The sealed flags include `-Wframe-larger-than=512 -Werror` for `c_test` too, so every
test function in 4.3 fails to build. Every module copies this template, and T524 will hit the same limit with
`evhost` and `evreplay`.

**Change.** Declare benches, hosts and replays `static` in tests, and show that in 4.3.

### 16. major: the end-of-file rule is ambiguous in a way that can make the file unopenable

Sections: 7.3 lines 2165-2170.

The table's first row, "`p` equals the file size: clean end", also matches a tail of whole valid records with no
COMMIT. A tear at a record boundary produces exactly that.

1. Read literally, the uncommitted records are neither visited nor cut.
2. The host appends its OPEN group after them.
3. The next open finds a COMMIT whose `group_bytes` does not match the bytes since `C`.
4. That case is unspecified. It is probably corrupt, so the host never starts again.

**Change.** "Clean end" means `p == size == C`. Specify the verdict for a valid COMMIT whose `group_bytes`,
`records` or `group_number` does not match: it is an invalid record at `p`.

### 17. major: the step budget check reads as covering driver inputs only

Sections: 6.1 check 19 (line 2045), lines 2048-2053.

"for some input of S" reads as `ev_system.inputs`. Tally has no inputs, so its routed `counts.add` steps are
never bounded statically. A tally module could then exceed the budget only at run time (`EV_REFUSED_OVER_BUDGET`).

**Change.** Write "every kind in `inputs`, and every kind a route delivers into S (`+16`)".

### 18. major: nothing enforces a single writer of the file

Sections: 3.8; `ports.h` lines 127 and 205-208 (one writer per file is assumed).

Two host processes on the same file, for example an overlapping restart or a second instance started by
mistake, both append. Their groups interleave and their group numbers collide. The next open is
`RAWFILE_CORRUPT`.

**Change.** Add `ports_lock_t lock` to `evhost_config`. Acquire `<file>.lock` before `rawfile_open` and hold it
for the life of the host. Without the lock, `evhost_open` fails.

### 19. minor: gaps that make the bytes ambiguous

- 3.7 lines 999-1001: the `seq` of the `rt.step_refused` record is not stated. Recovery's contiguity check and
  replay's byte comparison both need it; say `input seq + 1`.
- 8.2 step 1: read literally, an OPEN record "where a step must start" is `EVREPLAY_ORPHAN`, so every real file
  fails. Say that OPEN records are checked as in 7.4 and skipped.
- Decision 7 says "an abandoned reservation uses no number", but decision 27 refuses every abandoned
  reservation. Reword.

### 20. minor: smaller C and arithmetic issues

- Decision 8: `sec × 1,000,000` overflows `int64_t` for `|sec|` above about 9.2e12, which the port allows.
  Treat that as unsynced. Also, `time_us` 0 is a real instant; consider `INT64_MIN` for "unknown".
- 3.7: `evstep_run` does not refuse `area->used > area->cap`, so `cap - used` wraps and passes the room check.
- 3.2 line 412: a `u64` value above `INT64_MAX` read into `int64_t` is implementation-defined. Compare unsigned
  fields as unsigned.
- `EVWIRE_NONE` and `EVPLAN_NONE` (0xFFFF) are also a valid kind, scope 15 index 4095. Either cap catalogs at
  4,095 entries or use a separate "applies" flag.
- `rawfile_put_event` has no capacity parameter, and `rawfile_seal` trusts the size stored in the record.

### 21. minor: holes in the border and lock checks

- `raw-contract-call` matches `ev_reserve(` and `ev_view_state(` as text. `out->reserve(...)` and
  `view->states[k]` bypass it. Add those patterns.
- Writing selector state through the view needs a const-dropping cast, which `-Wcast-qual` catches; a
  `uintptr_t` round trip is not caught. In the sanitizer build, hash each system's states before and after
  every handler call and refuse the step on a change.
- Lock growth (`grows`) is enforced only when the lead runs `wave5-check.sh` by hand with a base revision chosen
  by hand. Inside its own task an agent can regenerate a lock and pass every test. This is acceptable for phase
  1 if the merge checklist says so.
- Module order and selector order are not locked. Reordering modules in a system declaration changes the `seq`
  of emitted events and the meaning of `ev_step_refused.module`, so replaying an old file in the new build is
  `DIFFERENT`. State that these orders are part of the replay contract.

### 22. minor: behaviour that is defined but surprising

- The cascade is breadth-first (FIFO). If R emits X then Y, Y's handler sees X folded but none of X's children.
  For example, X reserves the last seat and X's handler would emit "full"; Y's handler sees the reservation
  but not "full". This follows decision 1. Say it in section 5 for module authors.
- A full disk stops the host. A restart also needs space for the OPEN group, so the host stays down until
  space is freed, and a crash loop grows the file by one OPEN group per start. Consider a `free_bytes` reserve
  below which `evhost_push` returns `EVHOST_FULL`.
- `evhost_state` and `evhost_next_seq` should return NULL and 0 once the host has closed after a failed commit.
  Otherwise state from the group that did not sync can leak out.
- The exit scenario (requests 0 to 63, counters 1 to 70, amounts ±900) never reaches outcomes 2, 4 or 5, so
  `COUNTS_REFUSED_FULL`, rejection and duplicates are not exercised end to end.
- A link cursor read failure inside `evhost_run` has no stated result. It should close the host with
  `EVHOST_IO`.

## Verified and found correct

- All seven entry hashes (`counts.add`, `counts.added`, `counts.refused`, `desk.ask`, `desk.waiting`,
  `desk.answer`, `rt.step_refused`): independent Python from the canonical-text rule of 3.3. All match.
- Chain heads of `tally.counts`, `kiosk.desk`, `kiosk.foreign` and `rt`, and `h(0)` of `tally.counts`: all
  match.
- CRC-32C of `"123456789"` is `0xE3069283`.
- `ev_head` is 32 bytes with no implicit padding, and the static asserts are correct. `ev_step_refused` is 16
  bytes.
- Demo structs: `counts_add` 24 (reserved at 18), `counts_added` 24, `counts_refused` 16, `desk.ask` 16,
  `desk.waiting` 8, `desk.answer` 24, `counter_totals` 520, `desk.book` 72.
- File header layout sums to 64. Frame 16, COMMIT 32, EVENT `48 + round8`, RECEIVED `64 + round8`.
- `RAWFILE_MAX_RECORD_BYTES` 65,568 equals the largest RECEIVED; the largest EVENT is 65,552.
- The OPEN body is at most 5,384 bytes (16 systems × 7 catalogs), under 16,384.
- Every payload is 8-aligned in a 64-aligned group area.
- The kind space tops out at 15 × 4,096 + 4,095 = 65,535.
- `EV_STEP_REFUSAL_BYTES` is 48 + 16.
- Demo step bounds: kiosk `desk.ask` 392, routed `counts.added` 224, routed `counts.refused` 216, tally routed
  `counts.add` 320. All are within 1,024, and the 8,192-byte inbox is at least 56.
- The exit configuration (128 KiB group, 72 KiB window) is inside the rawfile bounds.
- Every function in the section 3 headers has at most 4 parameters.
- simfs semantics match what 7.5 and 7.7 expect: a crash at append, at fsync and at truncate; FSYNC_IO rolls
  back; TORN_APPEND keeps a prefix. The 7.7 rawfile tests are consistent with simfs.
- Outlets are delivered only after `append_sync` returns OK. Link cursors read only below `synced_end`, so a
  crossing event is always in a later group.
- With a correct cursor, link delivery is exactly once across a crash at any point. The resume position comes
  from the last synced RECEIVED, and cursor order equals file order.
- Running handlers before the fold gives "state as of seq − 1" consistently for sibling handlers and through a
  cascade. Recovery folds in the same order as live.
- Every byte the runtime writes (frame zero fields, head, padding, OPEN zero fields, COMMIT) is defined. No
  uninitialised memory reaches the file from the runtime itself.
- `group_number` and per-system `seq` checks detect duplicated or reordered groups and records.

## Not checked

- Real ext4 or xfs behaviour under power loss: finding 5 relies on documented delayed-allocation behaviour, not
  a test.
- Whether the torn and crash exit tests fit the 10-second ctest limit.
- Whether `EVHOST_OPAQUE_BYTES` (4,096) and `EVPLAN_OPAQUE_BYTES` (2,048) are enough.
- The module line estimates were judged, not derived. evhost at 1,500 lines looks tight but possible.
