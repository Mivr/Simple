# staff.assign

The row and note commands of the `staff` subsystem of the `venue` system (`plan/wave5/port.md` section 4.5, the staff row,
and the T612b row of section 11.2). It decides the four requests that change the rows of an event: put a person on a shift
(`staff.shifts_assign`), take a person off it (`staff.shifts_unassign`), add a shift by hand (`staff.shifts_add`) and remove
a shift (`staff.shifts_remove`), and the note that `assign` and `add` carry. It replaces the row and note commands of
`systems/club/staff/shifts` (`shifts_react_rows.c`, `shifts_react_keys.c`, `shifts_react_help.c`); the state and the
default and position commands are `shifts` (T612a).

| Part | Content |
|---|---|
| module name | `staff.assign`; descriptor `assign_module` (`src/assign_glue.c`) |
| handles | `staff.shifts_assign`, `staff.shifts_unassign`, `staff.shifts_add`, `staff.shifts_remove` |
| emits | `staff.shifts_row_set`, `staff.shifts_row_dropped`, `staff.shifts_note_set`, `staff.shifts_rejected`, `staff.answered_shifts` |
| folds | none: the seven facts are folded by `shifts` into `staff.roster` |
| reads | `staff.roster` (of `shifts`), `venue.calendar` and `venue.people` |

The module is pure and holds no state and no conversation: every request is one step (shape A of `port.md` 4.1), so a
refused step drops every output and the request is answered by Front's refusal. It counts no seconds, so ruling AE2 has
nothing to count. All time arithmetic saturates, so no stored start or end of an event overflows (T1).

## Requests

Every request starts with the 32-byte `call_request`; a request whose call is outside its catalog ranges is dropped with
no answer (ruling AF2). Every other request ends with exactly one `staff.answered_shifts`, emitted last, which copies the
request's `call` whole. The module answers no reply of another system, so rulings T3 and T4 do not apply. The old reactor's
checks run in the old order; the first failing one decides.

| Request | Rules, in order |
|---|---|
| `assign` (event, position, slot, person, fix, times, pay, note) | `MALFORMED` (reserved bytes, position 0, slot 0, person 0, fix above 3, offsets without fixed times, pay without fixed pay, a note that is not its tail or has bytes without being given); `NO_EVENT` (the event is not known with a core, or is an orphan); `NO_POSITION`; `NO_PERSON` (not in `venue.people` or not active); `NO_SHIFT`; `TAKEN` (another person holds it; the refusal names the holder); `TWICE` (the person holds another shift of the event; the refusal names that shift); `BAD_TIME` (an offset beyond 1,440 minutes, or the shift would not end after it starts); `BAD_PAY`; `FULL_EVENTS` or `FULL_EVENT` when the shift has no row yet and no entry or no row is free. The same row again: `UNCHANGED`, no fact |
| `unassign` (event, position, slot) | `MALFORMED` (reserved bytes, position 0, slot 0), `NO_EVENT` (an orphan is known), `NO_SHIFT`. A shift already open: `UNCHANGED`; else `row_set` with the person 0 and `CHANGED` |
| `add` (event, position, person, fix, times, pay, note) | the checks of `assign` up to `NO_PERSON` (the slot must be 0), `TWICE`, `BAD_TIME`, `BAD_PAY`, then `FULL_EVENT` (16 shifts shown, or 16 rows), `FULL_EVENTS`, `FULL_EVENT` (slot 255 reached). The new shift takes the slot after the highest of its position, the times of the first default line of the position, and `ADDED` |
| `remove` (event, position, slot) | `MALFORMED`, `NO_EVENT`, `NO_SHIFT`, `TAKEN` (someone holds it), `FULL_EVENTS` or `FULL_EVENT` when a default shift needs a tombstone row and none is free. A default shift of a planned event gets a `row_set` with `REMOVED` (and not `ADDED`); any other shift gets `row_dropped` |

A refusal emits `staff.shifts_rejected` (the event in `subject`, the command 3 to 6, the reason, the position and slot of the
shift, and the person it names) and then `answered_shifts` with outcome `REFUSED`.

### The note

`assign` and `add` carry the note of the old `put_note` command that the tool sent after the change (decision D9). The
note is handled after the row, and a refused note never undoes the row, as before: the answer says `CHANGED` or `UNCHANGED`
for the row and `note_outcome` for the note.

| `note_outcome` | Meaning | Facts |
|---|---|---|
| `NONE` (0) | `note_given` is 0 | none |
| `SET` (1) | a text that differs from the held note | `note_set` with the text as its tail |
| `CLEARED` (2) | the text is empty and a note was held | `note_set` with 0 bytes |
| `UNCHANGED` (3) | the same text, or an empty one where there is none | none |
| `REFUSED` (4) | `note_reason` is `BAD_TEXT` (a control byte or bytes that are not UTF-8) or `FULL_NOTES` (512 held, none for this shift) | `staff.shifts_rejected` with command 7 (`PUT_NOTE`) and the shift's position and slot |

The note belongs to the shift (position and slot) that the answer names; for `add` the slot is the new one. The check that
the old tool ran before it submitted (`shifttool_note_room`, a full store refuses the whole call) is `ask_shifts` (T612c).

### What `answered_shifts` carries (for `view_shifts`)

| Field | assign | unassign | add | remove |
|---|---|---|---|---|
| `call`, `event` | the request's | the same | the same | the same |
| `outcome` | `CHANGED`, `UNCHANGED`, `REFUSED` | the same | `CHANGED`, `REFUSED` | the same |
| `reason` | the refusal's, else 0 | the same | the same | the same |
| `position`, `slot` | the shift asked for; for `TWICE` the shift already held | the same | the new shift; when refused, the position asked for and slot 0 | the same as `assign` |
| `person` | the person asked for; for `TAKEN` the holder | the person taken off, else 0 | the person asked for | the holder for `TAKEN`, else 0 |
| `note_outcome`, `note_reason` | the note's | 0 | the note's | 0 |
| every other field | 0 | 0 | 0 | 0 |

## Values from state (T1)

A stored row, default line or count can lie outside the ranges of the fact that would carry it back. A handler that would
emit such a row (an `unassign` of a shift whose stored row has an offset of 2,000, a `remove` of a shift at position 200,
a default line with an offset beyond a day copied into a new row) refuses with `MALFORMED` instead of emitting a record
the catalog refuses, which would end the step as refused. Counts read from state are bounded by the arrays they index.

## Decisions and deviations from the old module

- The old `put_note` command is no request: a note is part of `assign` and `add` (catalog, D9). The old cases of
  `shifts_react_keys_test.c` that sent a note alone (`put_note_on_a_default_shift_writes_its_row_first`,
  `put_note_rejects_in_check_order`) have no counterpart; their rules are in `assign_note_test.c`.
- The reserved bytes and the request's own shape are still checked in code (D41) although the catalog checks layout.
- The old reactor answered an unchanged request with no fact; the new module answers it with `UNCHANGED`.
- The old `shifts_replay` and `rx` cases are covered by `refold_gives_the_same_state` and the kit.

## Files

| File | Content |
|---|---|
| `assign.h` | the descriptor |
| `src/assign_glue.h`, `src/assign_glue.c` | the glue of runtime 5.2, the emit helpers and the internal declarations |
| `src/assign_check.c`, `src/assign_put.c` | the call, shape and value checks of the four requests |
| `src/assign_assign.c`, `assign_add.c`, `assign_unassign.c`, `assign_remove.c` | the four handlers |
| `src/assign_note.c`, `src/assign_answer.c` | the note stage, the refusal and the answer |
| `tests/assign_bench.*`, `assign_direct.*` | the bench on the kit (`shifts`, a refusing instance, stand-ins of `venue.calendar` and `venue.people`) and a direct harness |
| `tests/assign_*_test.c` | assign, add, keys (unassign and remove), note, cases (started, orphan, frozen), capacity, stored, module |
| `tests/assign_fuzz*.c` | the fuzz target: stored records with extreme fields first, then requests, each checked against a model |
