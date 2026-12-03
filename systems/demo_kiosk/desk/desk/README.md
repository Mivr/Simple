# desk.desk

The kiosk's desk: a system-owned pure module that talks to another system through routed events. Sections 4.6, 4.8
and 5 of `plan/wave5/runtime.md` and rulings T1 to T5, AE1, AE5, AE6 and AG1 are the contract.

| Part | Content |
|---|---|
| module name | `desk.desk`; descriptor `desk_module` |
| handles | `desk.ask`; `counts.added` and `counts.refused` by slots 1 and 2, and the routed `rt.step_refused` (kind 0, `least` 32) (these three only for an open request: forwarded and not answered) |
| emits | for `desk.ask`: `counts.add` (slot 0) and `desk.waiting`, or one `desk.answer`; for the others at most one `desk.answer` |
| selectors | `desk.book` (`desk_book`, 2,120 bytes), `desk.roster` (`desk_roster`, 128 bytes) |
| reads | `desk.book` (declared once per module; used by all four handlers) |
| slots | `counts.add`, `counts.added`, `counts.refused`, the entries of `tally.counts` by pointer |
| state | `desk_state` |

**A module that waits for another system's reply always completes the conversation** (ruling T2, T3): every reply
the desk receives for a request up to 255 is answered, whatever it says.

Outcomes of `desk.answer`: 1 added (the total), 2 full, 3 unknown counter, 4 rejected, 5 duplicate, 6 other
(`DESK_OUTCOME_OTHER`: refused for a reason this desk does not know).

Behaviour: a request already taken (forwarded or answered) is answered outcome 5; a counter outside 1..1000 or an amount
outside -1000..1000 outcome 4 (the taken test comes first); otherwise `counts.add` (ticket = request, label copied) and
`desk.waiting`.
`counts.added` answers outcome 1 with the total; `counts.refused` answers 2 (reason full), 3 (reason unknown counter)
and 6 for every other reason value. A request above 255 (the ticket for the foreign kinds) emits nothing and folds
nothing; a system outside 1..16 is not counted.

**A conversation changes only in folds of the desk's own records** (ruling AE1): `desk.ask` is not folded at all. A
request is taken once the desk stored its forward (`desk.waiting` marks it `forwarded`) or its answer (`desk.answer`
marks it `answered`), and open while forwarded and not answered. After a refused step the ask is stored and folded but
the desk's own records of that step are gone, so the request is exactly as before and the asker's retry is forwarded
(`tests/desk_refused_test.c`, `a_refused_step_leaves_the_conversation_open`).

Fold rules of `desk.book` (rulings T2, T5, AE1, AE6):

| Folded kind | `forwarded` | `answered` | `waiting` | `sent` |
|---|---|---|---|---|
| `counts.add` (slot 0, the desk's own forward) | unchanged | unchanged | unchanged | `sent[ticket]` = the record's `seq`, for a ticket up to 255 |
| `desk.waiting` | request marked | unchanged | up by one, only below `UINT32_MAX` (saturates) | unchanged |
| `desk.answer`, outcome 1, 2, 3 or 6 | unchanged | request marked | down by one, only when above zero | unchanged |
| `desk.answer`, outcome 4 | unchanged | request marked | unchanged | unchanged |
| `desk.answer`, outcome 5 | unchanged | unchanged | unchanged | unchanged |

**A refusal routed back is answered** (rulings AE5, AE6, T3, T4): when tally refuses the step of a forwarded
`counts.add`, the runtime routes tally's `rt.step_refused` back to kiosk as a RECEIVED record of kind 0. Its
`origin_seq` is the `seq` of the desk's own `counts.add`, which the fold of that record stored in `sent[ticket]`. The
handler answers nothing unless the book is there, `origin_system` equals `ev_view_system` and `origin_seq` is not 0; it
then looks for the one open request whose `sent` equals `origin_seq` (at most 256 comparisons) and answers it once:
`desk.answer` with that request, outcome 6, total 0 and counter 0 (the desk does not keep the counter asked). A refusal
for a request never forwarded, already answered, from another system number, or repeated answers nothing; no number is
derived from a neighbouring record's position.

**A duplicate answers the repeated ask, not the conversation** (ruling T5): the fold of a `desk.answer` with outcome 5
changes nothing, so a repeated ask taken before tally's reply to the first leaves the first request open, and the reply
is answered once, outcome 1, 2, 3 or 6, with `waiting` back where it was. A request above 255 changes nothing in any row.
A stored answer with nothing waiting leaves `waiting` at 0. The bench cannot preset state, so the saturation tests call
the fold functions directly (`tests/desk_fold_test.c`). `presents[...]++` is a 64-bit count that needs 2^64 folds; it is
left unchecked.

**A reply is answered once** (ruling T4): the handlers of `counts.added`, `counts.refused` and `rt.step_refused` read
`desk.book` and emit nothing unless the request is marked forwarded and not marked answered. A reply for a request never asked, a repeated
reply, and a reply after a stored answer emit nothing; the bound (request up to 255) is checked before the bitmaps
are indexed, and a missing state view emits nothing. The fold of `desk.answer` does not look at the bitmaps (a stored
answer is folded as given, with the floor at 0).

The desk module does not use `kiosk.foreign`: it names the three `tally.counts` entries by slot, and the plan
relocates each slot to the kind of the foreign catalog. The bench kit `tests/desk_bench.c` holds a stand-in
`kiosk.foreign` (`desk_bench_foreign`, scope 15, the three entries by pointer) for T527 to replace.

## Files

| File | Content |
|---|---|
| `desk.h` | the state types and the descriptor |
| `src/desk_on.c` | `desk_on_ask`, `desk_on_added`, `desk_on_refused`, `desk_on_step_refused` |
| `src/desk_fold.c` | `desk_book_on_waiting`, `desk_book_on_counts_add`, `desk_book_on_answer`, `desk_roster_on_present` |
| `src/desk_glue.h`, `src/desk_glue.c` | the glue of section 5.2 |
| `tests/desk_test.c` | the cases of the T525 row: outcomes 1 to 5, the label, duplicates |
| `tests/desk_edges_test.c` | every counter, amount, request, label and ticket edge and one past |
| `tests/desk_output_test.c` | output bytes pinned, head fields, no state change, unhandled kinds |
| `tests/desk_fold_test.c` | both selectors from an empty and from a full state, edges |
| `tests/desk_conversation_test.c` | every sequence of ask, repeated ask and reply for one request, the book pinned after each step (a host's folds of the input and the outputs) |
| `tests/desk_stored_test.c` | stored records with extreme fields folded before the delivery, unknown refusal reasons |
| `tests/desk_refused_test.c` | on a kit with a test-only instance that refuses on `desk.waiting`: a refused step leaves the conversation open; the routed refusal is answered once, matched by the `seq` of the desk's own `counts.add` in either order of the records, and never for another system number, a request never forwarded or one already answered |
| `tests/desk_bench.c`, `.h` | the bench shared by the tests (a test kit) and the stand-in foreign catalog |
| `tests/desk_fuzz.c` | folds up to 12 stored records of the five folded kinds (`desk.ask`, `desk.waiting`, `desk.answer`, `roll.present`, `counts.add`) with extreme fields, then delivers one payload of the four handled kinds (`rt.step_refused` with out-of-range fields, or naming a held `sent`) or folds one of the five, stored or not; the model marks `forwarded` from `desk.waiting` and `sent` from `counts.add` and uses plain 64-bit and 32-bit arithmetic; then, from a fresh bench, up to 48 unstored asks, replies and routed refusals (right and wrong `seq`) over 8 requests with every output folded, checking after each step the bitmaps, `sent` and that `waiting` equals the number of requests forwarded and not yet answered with outcome 1, 2, 3 or 6 |
