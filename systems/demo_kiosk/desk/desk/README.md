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

**A module that waits for another system's reply always completes the conversation** (ruling T2, T3): every reply
the desk receives for a request up to 255 is answered, whatever it says.

Outcomes of `desk.answer`: 1 added (the total), 2 full, 3 unknown counter, 4 rejected, 5 duplicate, 6 other
(`DESK_OUTCOME_OTHER`: refused for a reason this desk does not know).

Behaviour: a request already seen is answered outcome 5; a counter outside 1..1000 or an amount outside -1000..1000
outcome 4 (the seen test comes first); otherwise `counts.add` (ticket = request, label copied) and `desk.waiting`.
`counts.added` answers outcome 1 with the total; `counts.refused` answers 2 (reason full), 3 (reason unknown counter)
and 6 for every other reason value. A request above 255 (the ticket for the foreign kinds) emits nothing and folds
nothing; a system outside 1..16 is not counted.

Fold rules (ruling T2): `waiting` goes down by one for outcomes 1, 2, 3 and 6 only when it is above zero (a stored
answer with nothing waiting leaves it at 0), and not for 4 and 5; it goes up by one only below `UINT32_MAX`
(saturates). The bench cannot preset state, so the saturation tests call the fold functions directly
(`tests/desk_fold_test.c`). `presents[...]++` is a 64-bit count that needs 2^64 folds; it is left unchecked.

Replies are not matched with waiting requests: the handlers of `counts.added` and `counts.refused` answer every
reply for a request up to 255, also one for a request never asked or already answered, and a repeated reply is
answered again. `desk.book` then marks the request answered again (idempotent) and lowers `waiting` again, which
can use up the count of another request's wait; the floor at 0 keeps it from going below.

The desk module does not use `kiosk.foreign`: it names the three `tally.counts` entries by slot, and the plan
relocates each slot to the kind of the foreign catalog. The bench kit `tests/desk_bench.c` holds a stand-in
`kiosk.foreign` (`desk_bench_foreign`, scope 15, the three entries by pointer) for T527 to replace.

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
| `tests/desk_stored_test.c` | stored records with extreme fields folded before the delivery, unknown refusal reasons |
| `tests/desk_bench.c`, `.h` | the bench shared by the tests (a test kit) and the stand-in foreign catalog |
| `tests/desk_fuzz.c` | folds up to 12 stored records of the four folded kinds with extreme fields, then delivers or folds one payload of all five kinds, stored or not; the model uses plain 64-bit and 32-bit arithmetic |
