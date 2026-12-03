# reservations.change

The request handler of Venue's reservations subsystem: it decides the four writing tools' typed requests (book, update,
cancel, reinstate) and either records the change for the website or refuses it (`plan/wave5/port.md` 4.4, T604b row;
rules 4.2, D10, D11, D38, D41; rulings T1, AE1, AE2). It replaces the request half of the old reactor
(`resv_react_request`, `systems/club/reservations/resv`) and the submit step of `resvtool`. The state it decides on is
`reservations.resv` (T604a); the answer is read by `reservations.view` (T604d).

| Part | Content |
|---|---|
| module name | `reservations.change`; descriptor `resv_change_module` (`src/resv_change_glue.c`) |
| handles | `reservations.book`, `update`, `cancel`, `reinstate` |
| emits | `change_forgotten` (at most one), `requested` (with its texts as the tail), `rejected`, `answered` |
| reads | `reservations.book` (`resv_book`) and the system-scope `venue.calendar` (`venue_calendar_calendar`) |
| state | none (`state_bytes` 0); every conversation is the `resv` module's, opened by the fold of `requested` |

A request whose `call` lies outside its catalog ranges (tool, caller, reserved byte, system, slot, arguments) is dropped
with no answer (ruling AF2). Every other request ends in exactly one `reservations.answered`, emitted last, which copies
the request's `call` whole. The admission time is the head's `time_us` in whole seconds; an unknown time counts as 0.

## Rules, in the order of the old reactor

| Step | Refusal (`reason`) |
|---|---|
| shape: time at most 0 (`BAD_FIELD`), update without fields or with a field other than table, party, arrival, notes, a value without its field, notes without the notes field, a cancel without a reason, a booking without a name or with a language other than two lower-case letters, a zero reservation, a tail unlike the lengths | `BAD_FIELD` |
| the reservation: not held or a booking the website refused `UNKNOWN`; reinstate of a reservation not cancelled `NOT_CANCELLED`; others of one not active `NOT_ACTIVE` | |
| values: party outside 2 to 6 `BAD_PARTY`, arrival above 1439 `BAD_ARRIVAL`, table not one valid text `BAD_TABLE` (the late ranges of disagreement 12) | |
| the event, of the booking or of the reservation: unknown or a draft `NO_EVENT`; a booking when the event ends at or before the admission second `EVENT_ENDED` | |
| table: a booking, a move or a reinstate whose table another active reservation (or waiting booking) of the event holds `TABLE_TAKEN`, the table in `answered.table` | |
| room: a booking when records plus waiting bookings fill the book `FULL`; no free change entry and no closed one to forget, or no change number left `CHANGES_FULL` | |
| texts (new: texts come whole in the tail, D10): a text over its limit or not UTF-8 `BAD_TEXT`; a text that does not fit the pool, counted with the forgotten change's texts freed, `TEXTS_FULL`; `field` 1 to 5 names the first | |

A refusal emits `rejected` (command `REQUEST`, the reservation asked about, the reason, the field) and `answered`
`REFUSED` with `reason`, `reservation` (zero for a booking), `event` when known, `table` (only `TABLE_TAKEN`), `field`
(only the two text reasons). An accepted request emits, in this order, `change_forgotten` when the entry table is full
(the oldest `APPLIED` change, else the oldest `FAILED`), `requested` and `answered` `REQUESTED` with `change` and
`reservation` (a booking's own id), `event`. The change number is `last_change + 1`, checked before the addition.

A booking's id is the old one: version 8 bits over two FNV-1a runs of the 72-byte request (id zero, change, event,
admission second, person), so the same request gives the same id.

## Deviations from the old reactor

- A text that cannot be stored is refused before any change (`BAD_TEXT` or `TEXTS_FULL` with `field`), where the old
  tool sent the texts after the request and a lost text left a change for the tick to fail.
- A stored `last_change` of the top of its type refuses `CHANGES_FULL`; the old code wrapped to 0.
- A closed change with number 0 is never forgotten.
- Old cases with no counterpart: `a_command_with_a_wrong_version_or_null_slices_yields_nothing` (no version in the head;
  the null state is the handler's silent return, tested), the mask cases that need a field the typed request does not
  carry (a cancel with a table, a book with a reservation id).

## Files

| File | Content |
|---|---|
| `resv_change.h` | the descriptor |
| `src/resv_change_glue.*` | the glue of runtime 5.2, the internal types |
| `src/resv_change_on.c`, `resv_change_ask.c` | the four handlers, the typed request as one internal shape |
| `src/resv_change_shape.c`, `_state.c`, `_text.c` | the checks in order |
| `src/resv_change_run.c`, `_emit.c`, `_call.c` | the decision, the emits and the booking id, the call ranges |
| `tests/resv_change_bench.*`, `_direct.*` | the bench on the kit (the resv module, a stand-in `venue.calendar` set by preset because the kit has one subsystem) and a direct harness |
| `tests/resv_change_*_test.c` | shape, state, taken, requested, capacity, text, open (refused step, call ranges, time) |
| `tests/resv_change_fuzz*.c`, `resv_change_model.c` | stored records with extreme fields, then up to 4 requests compared with a model in standard C |
