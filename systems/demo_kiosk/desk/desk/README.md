# desk.desk

The kiosk's desk: a system-owned pure module that talks to another system through routed events. Sections 4.6, 4.8
and 5 of `plan/wave5/runtime.md` and ruling T1 are the contract.

| Part | Content |
|---|---|
| module name | `desk.desk`; descriptor `desk_module` |
| handles | `desk.ask`; `counts.added` and `counts.refused` by slots 1 and 2 |
| emits | for `desk.ask`: `counts.add` (slot 0) and `desk.waiting`, or one `desk.answer`; for the others one `desk.answer` |
| selectors | `desk.book` (`desk_book`, 72 bytes), `desk.roster` (`desk_roster`, 128 bytes) |
| reads | `desk.book` |
| slots | `counts.add`, `counts.added`, `counts.refused`, the entries of `tally.counts` by pointer |
| state | `desk_state` |

Behaviour: a request already seen is answered outcome 5; a counter outside 1..1000 or an amount outside -1000..1000
outcome 4 (the seen test comes first); otherwise `counts.add` (ticket = request, label copied) and `desk.waiting`.
`counts.added` answers outcome 1 with the total; `counts.refused` answers 2 (reason full) or 3 (reason unknown). A
stored `counts.refused` with any other reason answers nothing (the section is silent; no outcome fits). A request
above 255 (ticket for the foreign kinds) emits nothing and folds nothing; a system outside 1..16 is not counted.

The desk module does not use `kiosk.foreign`: it names the three `tally.counts` entries by slot, and the plan
relocates each slot to the kind of the foreign catalog. The bench kit `tests/desk_bench.c` holds a stand-in
`kiosk.foreign` (`desk_bench_foreign`, scope 15, the three entries by pointer) for T527 to replace.

## Known point pending the lead's decision (ruling T1)

`desk.book`'s fold of `desk.answer` does `waiting--` for outcomes 1 to 3 exactly as section 4.6 gives it. A stored
`desk.answer` folded while `waiting` is 0 wraps `waiting` to `UINT32_MAX` (unsigned wrap, defined but unnoticed, and
the san build has no unsigned-overflow check); the test `defect_stored_answer_with_nothing_waiting_wraps_waiting` pins
the as-given behaviour, and the model of `tests/desk_fuzz.c` (`model_waiting_down`) follows it. Proposed correction,
one line in `src/desk_fold.c`: decrement only when `state->waiting > 0u`; then that test, the model and the
section change together. `waiting++` in the fold of `desk.waiting` has the same shape at `UINT32_MAX` (4 billion
folds; not reachable in a test).

## Files

| File | Content |
|---|---|
| `desk.h` | the state types and the descriptor |
| `src/desk_on.c` | `desk_on_ask`, `desk_on_added`, `desk_on_refused` |
| `src/desk_fold.c` | `desk_book_on_ask`, `desk_book_on_waiting`, `desk_book_on_answer`, `desk_roster_on_present` |
| `src/desk_glue.h`, `src/desk_glue.c` | the glue of section 5.2 |
| `tests/desk_test.c` | the cases of the T525 row: outcomes 1 to 5, the label, duplicates |
| `tests/desk_edges_test.c` | every counter, amount, request, label and ticket edge and one past |
| `tests/desk_output_test.c` | output bytes pinned, head fields, no state change, unhandled kinds |
| `tests/desk_fold_test.c` | both selectors from an empty and from a full state, edges |
| `tests/desk_stored_test.c` | stored records with extreme fields folded before the delivery, the pinned defect |
| `tests/desk_bench.c`, `.h` | the bench shared by the tests (a test kit) and the stand-in foreign catalog |
| `tests/desk_fuzz.c` | folds up to 12 stored records of the four folded kinds with extreme fields, then delivers or folds one payload of all five kinds, stored or not; the model uses plain 64-bit and 32-bit arithmetic |
