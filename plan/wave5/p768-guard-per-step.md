# P768: the state guard checks states once per step (sint2, after the cutover)

Approved by the lead on 2026-12-12 after P765 (`plan/wave5/p751-wake-clock.md`, "P765"): the verifying replay's state
guard re-tallied every module state after every fold and every handler call, testing each 4 KB page for zero, and
that was nearly all the time of a verifying replay, at a real club start as in the tests. Approved shape:

- check states once per step, keeping per-fold sums of each fold's own state, so a fold writing into another fold's
  state is still caught at the fold;
- a test that a cross-fold write is still refused and names the fold;
- a test that a stray write outside every fold's state is refused at the step, naming the step;
- measure a real-size club start replay before and after;
- look at whether the tally can skip pages that were never written, and propose it if cheap and safe.

## What changed

`lib/rt/evstep`, opt-in by memory: `evstep_engine` gains `evstep_watching *watching` (caller memory, as `pages`).
With `check_states` and `watching` set, `evstep_run` checks states as below; without `watching` (every host and
test kit today) the engine checks around every call as before, byte for byte. `evreplay` gives its handle's
`watching`, so every verifying replay takes the new path.

1. When the step opens, the lifted sum of every state is the expected total (one whole tally), unless
   `watching->known` says the previous step ended clean; `known` is set when a step completes and cleared by any
   refusal. `evreplay` clears it in every fold and refold outside `evstep_run` and at the start of a run; a caller
   that forgets gets a refusal at the next step, never a pass.
2. Before the first fold of each record, every fold target of the record is watched: the lifted sum of the whole
   words covering its selector (at most `EVSTEP_WATCHES`, 128, per step).
3. Around each fold: the bytes of its edge words outside the selector must be unchanged, and every watched target
   not overlapping it must keep its sum, else `EV_REFUSED_STATE_CHANGED` naming the fold's instance, the kind and
   its `seq`. The fold's change (its cover sum after less before) is added to the expected total; overlapping
   targets are summed again.
4. After each handler call every watched target must keep its sum (naming the handler); plan, step bytes, guard
   window and scratch are checked around every call as before.
5. When the last record is done, the whole tally must equal the expected total, else `EV_REFUSED_STATE_CHANGED`
   naming no instance, with the input's kind and `seq`.

The lifted sum is additive over words (zero words count 0), so the step-end equation catches every byte that changed
outside the covers of the step's folds, and the edge check catches the covers' bytes outside the selectors.

## What the guard now names differently (the price)

| Defect | Before | Watching |
|---|---|---|
| a fold writes a target of its own record or of an earlier record of the step | refused at the fold | the same |
| a fold writes its edge words outside its selector | refused at the fold | the same |
| a fold writes anything else (another system's state, its own state away from the selector, a target of a later record) | refused at the fold | refused at the step |
| a handler writes a target already watched in the step | refused at the handler | the same |
| a handler writes any other state | refused at the handler | refused at the step |
| a write that the same step undoes before it ends (two handlers) | refused at the first | not seen (no state differs when the step ends, so replay and refold agree) |
| a state changed between steps by the caller without clearing `known` | (not a guard case) | refused at the next step |

## Tests

`lib/rt/evstep/tests/evstep_watch_test.c` (the bulk lab with the kit's `watch` on): a fold writing another fold's
state is refused naming that fold; a fold writing beside its own bytes names it; a stray write outside every fold's
state, by a fold or a handler, is refused at the step; a handler writing a later fold's state is refused at the step;
every byte of the small layout's states is caught (stride 1 and 7); a fold writing its own bytes passes; deep writes
in the 8 MB layout; a change between two clean steps is refused at the next step and clears `known`. The existing
guard suites keep the kit's `watch` off and pass unchanged (the old path). The replay suites (`evreplay`,
`phase3_replay`, `club_start`, `people`, `club_crash_start`) pass on the new path.

## Measured

`phase3_new replay <file> verify 1`, release, alone under nice 19, interleaved runs on 514cdf8e. The files were made
by `parity_new sim` from the seed of `parity_old seed`: W1 (`tools/bench/phase3/cases.py`, 250 calls) and the first
three quarters of W2's first run (W2 whole is past the runner's 16 MiB file cap).

| File | Fold only | Per call (before) | Per step, opening tally each step | Per step, carried total (as committed) |
|---|---|---|---|---|
| W1, 1.9 MB, 9,735 records | 0.09 s | 3.0 to 3.4 s | 1.6 to 2.0 s | 1.2 to 1.3 s |
| W2 three quarters, 14.5 MB, 13,722 records | 0.2 s | 5.7 to 6.6 s | 3.2 to 3.6 s | 2.45 to 2.55 s |

What is left per step: one whole tally (the club's states are about 16 MB, almost all zero pages: counted on W1,
4,750 tallies scanned 76 GB before the carry), the two passes over the free area (`[used, cap)` on entry and
`[end, cap)` at the end, 19 GB on W1) and the zeroing of a refused step.

## Skipping pages never written (proposal, not done)

Not cheap and safe in portable C. Module code writes states with plain stores, so nothing in the runtime sees a
write; a high-water mark or dirty bitmap kept by the arena only knows the writes it is told of, and the guard exists
for the writes nobody tells it of, so skipping on such a mark would turn a caught stray into a silent one. A safe
skip needs the hardware to record writes: Linux soft-dirty bits (`/proc/self/clear_refs` and `pagemap`, a walk of the
process's page tables per check), `userfaultfd` write-protection, or `mprotect` on states outside the running fold
(page-granular, while states and selectors share pages, plus two system calls per fold). All are Linux-only, none
exists in the wasm build, and a per-step page-table walk costs about what the scan it replaces costs. Cheaper next
steps, in software and exact: carry the free area's zero state across steps the way the total is carried (the area
past `end` was checked zero when the previous step ended), which would remove most of the 19 GB on W1.
