# Review R507, second round: `perf-ticks.md` revision 2 (mechanism W), under rulings BI and BJ

*2026-12-05 · read-only on `wave5` 79a6e93 · checked against the code. I judge W as a new design: AE2, port D39,
host D18 and 6.7 (deadlines are seconds counted by ticks) give way to "a wait ends on the tick that names its
wake".*

**Verdict: reject in this form; accept with changes once N-B1 and N-B2 are fixed.** Both are failures that BJ1
and C9 were written to prevent:
- a refused tick whose refusal arrives after the binding's next tick is lost for good (N-B1);
- a caller can make the driver's table overflow, and C9 then stops the server (N-B2).

I(m), the invariant of section 6, is a check on state, and state cannot see the driver's table. The section 8 figures
recompute exactly.

## 1. Earlier findings

| # | Status | Reason |
|---|---|---|
| B1 refused tick | **closed wrongly** | C6 repeats `last_answered[b]` only "before `b`'s next tick". A tick refused after a later tick was pushed loses its answers (N-B1) |
| B2 openings elsewhere | closed, with a ruling missing | Handlers plus one exception to evwire finding 10. The design is right that `fetch_now` is `mcp`'s own kind (`mcp_catalog.h:45`) and needs no exception. But finding 10 enforces host D36 and port D42 ("no handler binds across subsystems"), so the exception amends those decisions too and needs their ruling, not only an evwire change |
| B3 restart | closed | M5 and C8. The input is folded before the outputs (`runtime.md` "handles a record ... only then folds it"), so the start fold clears `wake_seq` and the wake folds then set it. One gap remains (N-m3) |
| M1 base second | closed | `from_s` anchors chains; a non-tick opening is at most 1 s late, D18's tolerance |
| M2 missing openings | mostly closed | The design is right that the refused-call wake must live in `mcpserve`, because `reply_glue.c` declares no selector of its own (reads only, lines 39–40). Still missing: closing by `http.closed` (N-B2), and the cancel duty of `mcpserve.reply` when it sends the last part (N-M4) |
| M3 ages without `fresh` | closed by construction | No counts remain |
| M4 wall unknown or jumping | closed | M4 with BJ6 |
| M5 forgotten wake | partly closed | `clockcheck`, the whole-application fuzz and the held-timeout count are right. I(m) proves "the module asked", not "a wake is pending" (N-M2) |
| M6 replay | closed, with an inconsistency | `clockcheck` demands that "every wake `seq` appears in exactly one tick tail", but C6 puts a seq in two tails |
| M7 migration | closed | Section 12's list checks out. The `dense` mode until step 6 is within BJ9 |
| m1, m2, m3, m6 | closed | C4, C5, C2, C1 |
| m4, m5 | closed | The folded wake replaces `fresh`; W needs no `least_s` |
| m7 (N5) | closed only if the limiter narrowing is accepted | See N-M5: otherwise W adds a 60 s window tick after an isolated call |
| m8, m9 | closed | m9 counted as two tick steps a poll (the third is cancelled). Right under W |

## 2. New findings

### BLOCKER

**N-B1. C6 loses the answers of a refused tick whenever the binding's next tick was pushed before the refusal
arrived.**
- Rests on: C6; `lib/drv/loop/README.md` (a tick sits in its inbox until the run steps it; `inbox_inputs` 4, port
  D37); `runtime.md` (the refusal is an outlet delivered after the group's COMMIT and refold).
- Sequence:
  1. Front is busy. Tick T1 (answers wake X of call c) is pushed at s; X leaves the table.
  2. Wake Y of another call is due at s+1. The clock driver's turn comes first and pushes T2 (answers Y), and
     `last_answered[b]` becomes {Y}.
  3. Round-robin stepping (32-step fairness) reaches T1 only now. A handler breaks its contract and the step is
     refused.
  4. The refusal is delivered after T2 was pushed. C6's condition "before `b`'s next tick" fails, and `last_answered`
     holds {Y} anyway.
  5. M7's fold of the refusal clears `answered_by` on c, so c keeps `wake_seq` X with `answered_by` 0.
  6. I(m) holds, X is in no table, and M6 re-posts only `wake_seq` 0.
  7. Call c is never answered and stays open in state until a restart, past the socket's 110 s `TIMEOUT`.
  8. `clock.keep`'s tick does not list X. BJ8 says no test may pass because of it, and it does not help here
     anyway.
- Two refusals in one second: if T2 is refused as well, C6 repeats only {Y}. A repeat that is refused in its turn
  is handled by C6 again (repeating last answers), which is harmless. The loss is only of older ticks.
- Repeated answers never end a wait twice: seqs are never reused, and a re-armed wait holds a new seq. The design is
  right on that.
- Fix, either of:
  - The driver learns which input was refused. The refusal's `cause` is the refused input's `seq`, and the driver
    reads that stored record's payload through an `evhost` query (`at_s` is unique per binding and process).
  - Amend G1 for the clock driver only, so the push returns the seq.

  Then repeat exactly that tick's tail. Until then, keep the answers of every tick of the system that may not have
  been stepped yet, and repeat all of them on any local refusal. Duplicates are harmless.
- Test: `a_refusal_of_an_older_tick_after_a_newer_was_pushed_repeats_the_older_answers`, in the driver fuzz with
  inbox residency.

**N-B2. Calls closed by `http.closed` leave stale wakes in the driver's table. A caller can fill the table, and C9
then stops the server.**
- Rests on: `mcpserve_fold.c:26` (the fold of the driver input `http.closed` closes the call); `mcpserve_glue.c`
  (handlers of received, known, refused and tick only; no handler of `http.closed`); M3 (the cancel comes from
  "a step that closes"); C9 (full table stops the server).
- `pending(m) ≤ most(m)` (`MCPSERVE_CALLS_MAX` 4, plus 1) is proved over state. A closed call frees its slot at
  once, but its wake stays in the table for 100 s.
- Sequence:
  1. A client opens a call. `mcpserve_on_received` posts the 100 s wake.
  2. The client resets. The socket pushes `http.closed` `PEER_GONE` (`socket/README.md` step 5).
  3. The fold frees the slot, and no module of the step posts a cancel.
  4. Repeated at about 45 to 100 calls a second (`perf.md` real-file rate), the table gains 4,500 to 10,000 live
     entries within 100 s.
  5. `wakes_per_binding`, sized from Σ most(m) (about 400 for Front), is full within seconds.
  6. The server stops with an operator line.
- A flaky network or a misbehaving client does the same. Every re-arm that posts a new wake without cancelling the
  old one leaks the same way: `run_wanted`'s handler (B2) zeroing the periods while their 600 s and 3,600 s wakes
  stay, and the `outcall` hold re-armed by `outcall.result`. `sync.run` called in a loop fills the Outside
  bindings.
- Fix:
  - (i) Every step that closes or replaces a wait cancels its old wake. M3 is extended to re-arms, and every closing
    path gets a handler: `mcpserve` gains a handler of `http.closed` that posts the cancel.
  - (ii) The bound is proved over the driver's table: a whole-application fuzz with a client that resets, and a
    `sync.run` loop.
  - (iii) A full table does not stop the server. The driver drops the table and pushes one tick per binding
    flagged `reset`, and every module re-posts all its open waits. That is fail-safe, as a dense tick is today.
  - (iv) `wakes_per_binding` is checked at root start against Σ most(m) of the binding's instances.

### MAJOR

**N-M1. `ref u32` cannot name every wait stably, and `outcall` compacts its slots within a step.**
- Rests on: 2.1 (`ref` "module-private: which wait"); `outcall_fold.c:12` (`remove_slot` moves later slots down);
  `outcall_on.c:57` (in a tick step `end_lost` emits `done` records, then `send_ready` emits `go`).
- Sequence:
  1. The tick step emits `done` for slot 2, then `go` for slot 5 and its wake with `ref` 5.
  2. The folds run in file order: the fold of `done` moves slot 5 to 4.
  3. The fold of the wake attaches `wake_seq` to the wait that is now in slot 5, which is a different want.
- The natural keys do not fit 32 bits: `outcall` uses (service u16, call u32), and `mcpserve` uses `conn` u64.
- Also: the wake must be emitted after the record whose fold opens the wait (`mcpserve.pending` before the wake),
  or the wake's fold finds no wait.
- Fix: `ref` u64 holding a stable key, emitted after the opening record. A test per module:
  `a_wake_attaches_to_its_wait_when_slots_move_in_the_same_step`.

**N-M2. I(m) is a check on state alone, so it cannot see the driver's table and does not prove that a wake is
pending.**
- `wake_seq ≠ 0 ∧ answered_by = 0` holds in N-B1 after the wake is lost, and in N-B2's overflow before the stop.
- `due(w) ≤ end(w)` cannot be checked:
  - state holds no clock, and a wake with `from_s` 0 has its base fixed at delivery, which state never sees;
  - `end(w)` ("open + 100") is not in state either, so the check reduces to "`after_s` ≤ the module's own
    constant".
- Several rows of section 6 are not functions of state as written:
  - `signin.fetch`'s "least of period, back-off, gap" needs ages that W deletes. Under W these are three waits, so
    most is 3 or more, not 1.
  - `signin`'s limiter row depends on N-M5.
- Fix:
  - Name I(m) for what it is: "every open wait has asked and is not answered".
  - Add a whole-application check after every host step in the `hostsim` fuzz: every `wake_seq` held in any state
    is in the clock driver's table or in an unstepped tick's tail.
  - Make `clockcheck` the proof for production logs.

**N-M3. C7's single empty tick after a refused start step is the right choice over stopping, but it is not closed
if that tick is refused too.**
- A start step is refused by a deterministic defect in a start handler, so stopping the server becomes a crash loop
  at every restart. Today the dense ticks keep such a server working. C7 keeps that property, so it is better than
  stopping.
- Sequence:
  1. The start step is refused, so every `wake_seq` is 0. C7 pushes one empty tick per binding at the next second.
  2. Its step is refused too, because the M6 re-post hits the same defect.
  3. C6 has nothing to repeat (the tail was empty) and C7 applies only "because the binding has no tick yet".
  4. The system is left with no time for the life of the process, with nothing to say so.
- Fix: C7's empty tick counts as an answer set for C6. It repeats each second until it is accepted, or until the
  host's `refusal_limit` stops the server with a line. That fails closed, and the line names the defect.

**N-M4. Section 4 does not give every cancel to a module that can emit it.**
- `mcpserve.reply` emits the last `http.send` (`reply_on.c`), whose fold closes `mcpserve`'s call. The reply module
  must cancel `mcpserve`'s wake, reading `wake_seq` from `mcpserve.calls`. C3 allows a cancel from any module of the
  binding, but section 4 says `mcpserve.reply` has "none".
- Without the cancel, every answered call leaves a stale wake for 100 s. Under load (k calls a second) that is about
  100k live entries: the same overflow as N-B2.
- Fix: a cancel row for every closing record of every module, in section 4 and in the per-module tests.

**N-M5. Narrowing the limiter changes what the access log shows. Keeping today's window costs at most one tick a
minute.**
- Narrowed (11.1): lines are counted with no window until the tenth. After 10 lines spread over a day, the tenth
  starts 60 s of suppression, so a short burst then loses its access lines (`io.line`, which watchers read,
  `perf.md` 6).
- Today's window costs one wake per window, not per call: at most 1,440 ticks and 2,880 syncs a day. The isolated-
  call cost is +1 group and +2 syncs only when calls are more than 60 s apart.
- Recommend keeping today's semantics and stating the cost. The headline "+0 syncs per call" holds under load,
  where the window is shared by many calls.

**N-M6. The rewrite is larger than section 0 says, and it throws away fuzzed code. A hybrid is not sounder.**
- What is rewritten:
  - the count arithmetic and its rules in seven merged, fuzzed modules: `outcall_rules.c`, `declare_send.c`
    `owed`, `mcpserve_calls.c` and `reply_calls.c:20`, `signin_rules.c:34` and 72, `signin_fetch_pace.c` (all
    ages and `signin_pace_due`), and `d1_sync_count.c` and `icash_sync_count.c` (9 counts each, `fresh` bits);
  - the merged tests that pin counts: 53 files by section 12.2's own count (`mcpserve` 3, reply 5, `declare` 7,
    `outcall` 6, `signin` 5, fetch 4, `d1_sync` 11, `icash_sync` 12);
  - every fuzz model that tracks `left_s` or ages;
  - the tests that V1, AE2 and AF1 require under their names: "deadline counted in `clock.tick`", key age by ticks.
- No line estimate is given; revision 1 had one. AE2, AF1, D39, host D18 and 6.7 need rewording, which the
  design does not list.
- A hybrid (keep counts in `d1_sync` and `icash_sync`, whose waits are re-armed after `outcall.done` outside tick
  steps) would need K's synchronising tick. A binding with both forms carries two failure models. It is not sounder.
- What does favour K: its driver state is O(1) per binding and can never be "full". Under W that guarantee must be
  bought back with N-B2's fixes (i), (iii) and (iv).
- With those fixes W is acceptable. Without them, K is the sounder of the two.

### MINOR

- **N-m1. Reading A of 7.3 contradicts itself.** "Module-visible time only from the clock driver" is false while
  `evhost_wall_stamp` stays: every step's `time_us` is module-visible (watchers, `outcall.go`, the `signin` fetch
  time), and so is the socket's wall reading, which decides token `exp`/`nbf` before the push. State A as
  "monotonic module time only from the clock driver; wall time only from the host stamp and the edge's reading at
  receipt". The list of readers matches mine. `tls_stream.c:34` (the mbedTLS time callback) is correct; my
  `:273` was the config check.
- **N-m2. `clockcheck`'s "exactly one tick tail" fails on every C6 repeat.** Use "at least one accepted tail, the
  others repeats of a refused tick".
- **N-m3. `at_s` restarts from 0 in each process.** A start handler that posts with a `from_s` kept from the old
  process can match a new tick second, so C1 then uses the wrong base. Rule: start folds clear the stored `at_s`,
  and every wake posted in a start step has `from_s` 0.
- **N-m4. C1 makes a wake from a non-tick step count from its delivery.** A re-arm in an `outcall.done` step (the
  `d1` period after a poll) therefore drifts by up to 1 s per poll. Section 9 says "exact in a chain", which holds
  only for chains of tick steps. State it.
- **N-m5. `declare` posts one wake per row: up to 385 wakes and 385 cancels per declaration cycle per binding.**
  The idle figures assume all rows accepted. One wake for the least row wait would do. State the choice and the
  start-day cost.
- **N-m6. The `outcall` wake count.** Section 11 counts one "lost" wake per poll, but `outcall` has start-by 5 s,
  lost 15 s and wait 35 s. State whether they share one wake. If they do not, a poll costs two wakes and two
  cancels more.

## 3. Figures recomputed (72 bytes a tick or wake, 40 a COMMIT)

| Row | Recomputed | Design |
|---|---|---|
| W, whole application | ticks 1,728 + 2,740 + 816 + 24 + 120 + 2,160 = 7,588; wakes 10,960 + 816 + 120 + 2,160 = 14,056; groups 7,588 − 2,160 + 144 = 5,572; 21,644 × 72 + 5,572 × 40 = 1,558,368 + 222,880 = 1,781,248 bytes, 11,144 syncs | agrees |
| Phase 3, W | ticks 432 + 24 + 24 = 480; wakes 432 + 96 = 528; groups 192; 1,008 × 72 + 192 × 40 = 80,256 bytes, 384 syncs | agrees |
| Per call | 2,154 + 2 × 72 = 2,298 bytes | agrees, but without the limiter's window tick (N-M5) and with the cancel duty unassigned (N-M4) |

## 4. Questions for the lead

1. N-B1: may the clock driver read the refused input record (an `evhost` query), or does G1 change for it?
2. N-B2 (iii): may a full table be answered by a `reset` tick (one unasked tick, as C7 is) instead of a stop?
3. B2: the finding-10 exception amends host D36 and port D42. Are both reworded?
4. N-M3: does C7 repeat until accepted or until `refusal_limit`, and does the owner accept that amendment to BI3?
5. N-M5: today's limiter window (at most 1,440 ticks a day) or the narrowing?
6. N-M6: W with N-B2's fixes, or K with its synchronising tick, given the size of the W rewrite of seven merged
   modules?
