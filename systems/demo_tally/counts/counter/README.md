# counts.counter

The worked example of a system-owned pure module: it keeps 64 counters. Sections 4.2, 4.3, 4.8 and 5 of
`plan/wave5/runtime.md` are the contract.

| Part | Content |
|---|---|
| module name | `counts.counter`; descriptor `counter_module` |
| handles | `counts.add` |
| emits | `counts.added` or `counts.refused`, at most one per call |
| selector | `counts.totals` (`counter_totals`: `total[64]` and `changes`, 520 bytes), folds `counts.added` |
| reads | `counts.totals` |
| state | `counter_state` |

Behaviour: a counter outside 1..64 is refused `COUNTS_REFUSED_UNKNOWN`; a new total outside -5000..5000 is refused
`COUNTS_REFUSED_FULL`; otherwise `counts.added` carries the new total. The fold sets the total of a counter in 1..64
and counts a change; a stored `counts.added` for any other counter changes nothing. Ranges protect new input only:
the handler and the fold check the index themselves.

The module is pure: no writable data, no I/O, no calls to other modules, no scratch.

## Files

| File | Content |
|---|---|
| `counter.h` | the state types and the descriptor |
| `src/counter_on.c` | `counter_on_add` |
| `src/counter_fold.c` | `counter_totals_on_added` |
| `src/counter_glue.h`, `src/counter_glue.c` | the glue of section 5.2 |
| `tests/counter_test.c` | the cases of section 4.3 |
| `tests/counter_edges_test.c` | every counter, amount and total edge, refusals, `stored` |
| `tests/counter_output_test.c` | output bytes pinned, head fields, tails, unhandled kinds, no state change |
| `tests/counter_fold_test.c` | the fold from an empty and from a full state, limits, `stored` |
| `tests/counter_bench.c`, `.h` | the bench shared by the extra tests (a test kit) |
| `tests/counter_fuzz.c` | arbitrary `counts.add` and `counts.added` payloads, `stored` on and off, preset totals at the limits |
