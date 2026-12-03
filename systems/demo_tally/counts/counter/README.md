# counts.counter

The worked example of a system-owned pure module: it keeps 64 counters. Sections 4.2, 4.3, 4.8 and 5 of
`plan/wave5/runtime.md` are the contract.

| Part | Content |
|---|---|
| module name | `counts.counter`; descriptor `counter_module` |
| handles | `counts.add` (the kiosk's request); `counts.ask_add` and `counts.ask_show` (the served tool's typed requests, `plan/wave5/host.md` 5.6) |
| emits | `counts.added` or `counts.refused`, at most one per `counts.add`; `counts.answered`, at most one per typed request |
| selector | `counts.totals` (`counter_totals`: `total[64]` and `changes`, 520 bytes), folds `counts.added` and `counts.answered` |
| reads | `counts.totals` |
| state | `counter_state` |

Behaviour: a counter outside 1..64 is refused `COUNTS_REFUSED_UNKNOWN`; a new total outside -5000..5000 is refused
`COUNTS_REFUSED_FULL`; otherwise `counts.added` carries the new total. The fold sets the total of a counter in 1..64
and counts a change; a stored `counts.added` for any other counter changes nothing. Ranges protect new input only:
the handler and the fold check the index themselves.

Arithmetic on stored values (ruling T1): a state value may be anything a stored record put there, because a stored
record is checked for layout only. A handler or fold that computes with a value read from state or from an event
checks the operands first, so that no signed operation can overflow and no unsigned one can wrap unnoticed. The
handler checks the held total with `total_fits` before it adds and refuses as full when the held total is outside
the limit, even if the sum would come back inside; a held total within the limit plus any `int32_t` amount cannot
overflow. Copy that order, and fold stored records with extreme values before delivering in every fuzz target.

## The served path (ruling AO, `host.md` 5.6)

`counts.ask_add` and `counts.ask_show` are answered by one `counts.answered` that copies the request's `call` whole and has
`text_bytes` 0. `counts.add` and `counts.added` are untouched: the kiosk's path is exactly as merged.

| Request | Answer |
|---|---|
| `ask_add`, counter outside 1..64, or the held total outside -5,000..5,000 | `BROKEN`, counter, total and amount 0 |
| `ask_add`, held plus `amount` outside -5,000..5,000 | `FULL`, the counter, the held total, the amount |
| `ask_add` otherwise | `ADDED`, the counter, held plus amount, the amount |
| `ask_show`, counter outside 1..64, or the held total outside the range | `BROKEN`, all zero |
| `ask_show` otherwise | `SHOWN`, the counter, the held total, amount 0 |

The fold of `counts.answered` (AE1: the module's own record) sets `total[counter - 1]` and counts a change only for
`outcome` `ADDED` with `counter` 1..64 and `total` within -5,000..5,000; every other record changes nothing, so a refused
step leaves the total as it was. T1: the held total is checked before the sum, as in `counter_on_add`.

Additional to the design text, both as the T1 rule asks and both pinned by tests: an `amount` outside -1,000..1,000 (only a
stored record carries one) answers `BROKEN`, because the answer's own range could not hold it; and a request whose `call`
is outside the ranges of the catalog (`call.ticket.tool` above 159, a caller outside 1..3, a non-zero reserved byte, a
system outside 1..16, a slot outside 1..5, `args_bytes` above 65,472) is dropped without an answer, as `counts.ask` and
`call.unwrap` drop it (ruling AF2).

The module is pure: no writable data, no I/O, no calls to other modules, no scratch.

## Files

| File | Content |
|---|---|
| `counter.h` | the state types and the descriptor |
| `src/counter_on.c` | `counter_on_add` |
| `src/counter_ask.c` | `counter_on_ask_add`, `counter_on_ask_show` |
| `src/counter_fold.c` | `counter_totals_on_added`, `counter_totals_on_answered` |
| `src/counter_glue.h`, `src/counter_glue.c` | the glue of section 5.2 |
| `tests/counter_test.c` | the cases of section 4.3 |
| `tests/counter_edges_test.c` | every counter, amount and total edge, refusals, `stored`, adds to a stored total past the limit |
| `tests/counter_output_test.c` | output bytes pinned, head fields, tails, unhandled kinds, no state change |
| `tests/counter_fold_test.c` | the fold from an empty and from a full state, limits, `stored` |
| `tests/counter_ask_test.c` | `ask_add` and `ask_show` answers: added, full, broken, shown, out-of-range counters and amounts |
| `tests/counter_answered_test.c` | the fold of `counts.answered`: only an added answer changes a total; the kiosk's add unchanged; dropped envelopes |
| `tests/counter_bench.c`, `.h` | the bench shared by the extra tests (a test kit) |
| `tests/counter_fuzz.c` | first folds up to 8 stored `counts.added` (or, by a flag, `counts.answered`) with arbitrary counters and 64-bit totals, then arbitrary `counts.add` and `counts.added` payloads, or structured `counts.ask_add`, `counts.ask_show` and `counts.answered` records, `stored` on and off; the model uses 128-bit sums for the kiosk's add |
