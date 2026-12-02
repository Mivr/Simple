# Review of lib/rt/evhost (T519b), branch wave5

Scope: every file in `src/` and `tests/`, plus the parts of evstep, evlink, evinbox, rawfile and evplan the host relies on. The branch moved during the review: ruling V1 and the edits to 9.3 and 9.5 landed. No evhost code changed. I did not build anything.

## Blockers

None in the code.

## Major

**M1. A driver's answer can be lost (design level, now ruling V1).** The implementer's analysis is right. It is incomplete in two ways: the input can be lost without any crash, and the input is not only lost after a crash.

Losses that need no crash:
- (a) The start group commits. Then `deliver` returns false, or the refusal limit is hit, on a start-group outlet (`evhost_start.c:220/232` → `evhost_finish.c:244-247`). The inbox is cleared (`evhost_query.c:299`), and the next open redelivers only the start group.
- (b) Any `evhost_close`, for example after `LOW_SPACE`, before the first `evhost_run` commits.
- (c) A restart after a `LOW_SPACE` stop. Free space is then below S, which is below P, so the push during redelivery is always `FULL` (`evhost_push.c:280`).

In steady state, an answer pushed even inside `deliver` is lost if the next group closes before that system's turn (a refusal, `group_steps`, or full) and commits.

Smallest change that closes the open-sequence cases, in two parts:
1. Make start groups transparent to redelivery: redeliver from the last group with an input other than `rt.started` up to the end. evlink would then need each OPEN's outlet set.
2. Run the inputs pushed in step 9 inside the start group, after every `rt.started`.

A commit rule ("inputs pushed inside `deliver` go first in the next group") would close the synchronous answers. Asynchronous answers cannot be closed by the host. Recommendation: keep V1, add cases (a) to (c) to 9.3, and pin case (a) with a test.

## Minor

- **m1.** `EVHOST_GROUP` for a step budget above the file's group, and `EVHOST_LINKS` from `evlink_begin`, are reported after `rawfile_open` has already cut a torn tail (`rawfile_walk.c:78`). So "file unchanged" in 3.10 is false for a file with a torn tail. This is harmless, because those bytes were never acknowledged. Fix: reword 3.10.
- **m2.** The README crash table says "nothing is redelivered" after the start group. That is wrong: the start group's own outlets are redelivered.
- **m3. Test gaps.**
  - `accessors_answer_during_redelivery` checks only `is_open`, `starts` and `synced_end`, not `state`, `selector` or `next_seq`.
  - "Pushed inputs dropped when the open fails" is tested only before the start group commits, which is the case that loses nothing.
  - `effects_twice` is a total count (`effects > 3`); `doubled` is the real check.
  - The fuzz target checks result codes and states only. It has no check of delivery: nothing checks that an outlet was delivered only after its group was synced, that every outlet was delivered, or that nothing was delivered twice. Those properties are checked only by the fixed crash scenario.
  - The die test cannot see a lost answer.

## Areas found clean

1. **Loss, duplication, state.** I walked every write, sync and death point: the OPEN group, redelivery, the start group and its flushes, commit, refold, delivery, and link reads. Outlets are delivered only after `rawfile_commit` returns OK. Redelivery reads committed groups only and always sets `again`. Inbox and link inputs are taken only after their step succeeds, and links are recomputed from the file at open. The refold runs before delivery. Every failure shuts the host before anything is delivered. Apart from M1, I found nothing.
2. **Fail-stop.** Every failure goes through `evhost_shut`. rawfile closes itself on failure and writes the poison mark in `commit_failed`. The guard and the mark are both honoured at open, and both are tested.
3. **Untrusted bytes and arithmetic.** The frame walk is bounded (`evhost_trail`). Records are read through `rawfile_parse`, and kinds through bounds-checked `evplan` rows. Inbox entries are checked by `evinbox_front`. The largest wall time is 9,223,372,036,853,999,000, below `INT64_MAX`. The free-space marks saturate. evhost has no `memcpy` whose length comes from stored data.
4. **Order and determinism.** The code matches 9.1: it starts after `last_system`, takes the inbox first after open, and has all four close rules. I found no read of uninitialised memory. The byte-identical test reuses dirty static memory, so it is meaningful.
5. **Memory checks.** `mix` is injective in each argument, so any change confined to one record always changes the chain. A change spread over two records goes unnoticed with probability about 2^-32, the same as one running CRC. The CRC sits at the front of the record, so a resealed record's whole-record CRC is not a constant; I checked numerically that every resealed 1-bit and 2-bit change was detected. Moving bytes between records is detected because the walk and the chain depend on position. The area is zeroed at open, after every commit and at shut.
6. **Tests.** The fold the tests compare against really is independent: its own fold over a read-only rawfile walk, sharing only rawfile parsing and the struct layouts. The remaining cases of the T519b row have real tests, which assert fsync counts, file sizes and states.
7. Style was not reviewed.
