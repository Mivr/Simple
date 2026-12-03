# staff.ask_shifts

The argument module of Venue's shift tools (`plan/wave5/port.md` 4.5, row T612c; `plan/wave5/host.md` 5.1 its shape,
5.4 its order). It reads the raw arguments of a `call.asked` with `lib/view/args`, `lib/view/argtext` and
`lib/view/argday` in the order and with the texts of the old `shifttool` (`systems/club/staff/shifttool`), looks up
what the old tool looked up before it submitted (the event, the night's events, the position, the person by email,
the event's shifts for a default slot, the series defaults, the note store), and turns the call into one typed
request or the closing `staff.answered_shifts`.

| Part | Content |
|---|---|
| module name | `staff.ask_shifts`; descriptor `ask_shifts_module` (`src/ask_shifts_glue.c`) |
| handles | `call.asked` (`STAFF_CALL_ASKED`, with its tail: the arguments object) |
| emits | `staff.shifts_put_position`, `_put_defaults`, `_assign`, `_unassign`, `_add`, `_remove`, `staff.answered_shifts` (each at most 1, one record per call) |
| reads | `staff.roster` (`shifts_event_of`, `shifts_events_between`, `shifts_view`, `shifts_position_of`, `shifts_position_by_name`, `shifts_defaults_of`, `shifts_note_of`), `venue.calendar` (through the shifts selectors), `venue.people` (`venue_people_by_email`, `venue_people_name`) |
| state | none; scratch `ask_shifts_scratch` (arena 253,440, text 4,096, 128 events, 16 shifts: 266,240 bytes) |
| tool index | `call.ticket.tool`: 0 list_shifts, 1 my_shifts, 2 assign_shift, 3 unassign_shift, 4 add_shift, 5 remove_shift, 6 list_default_shifts, 7 set_default_shifts, 8 list_positions, 9 set_position (`STAFF_TOOL_*`) |

## Order of checks

1. A `call.asked` whose fixed part is outside the ranges `staff.answered_shifts` accepts is dropped without an answer
   (ruling AQ1, as `people.ask`). Only a stored record can carry one.
2. Tools 10 to 16 are the labour tools of the same `call.asked` kind: this module emits nothing for them and leaves
   them to `ask_labour` (T613c).
3. No roster, calendar or people selector, no scratch or a smaller one, a tool of 17 or more, a tail not as long as
   `args_bytes`, or arguments that are not a JSON object (duplicate keys and bad JSON included):
   `staff.answered_shifts {REFUSED, reason 0}` with the internal-failure text `the staff data is not available` as
   its tail. `arguments must be an object` is not answered any more (host 4.9, as `people.ask`).
4. The unknown-key check, the first unknown key echoed as `shifttool` echoed it (`ARGS_ECHO_QUESTION`: cut to 64 bytes
   at a UTF-8 boundary, control bytes and 0x7F as `?`): `unknown argument <key>; the arguments are <names>` or
   `unknown argument <key>; the tool takes no arguments`.
5. The arguments in `shifttool`'s order (`plan/wave5/arguments.md` 2, shifts). The first failure is
   `staff.answered_shifts {BAD_ARGUMENTS}` with the text in its tail and no newline: the view adds it. The
   tool-side refusals `Refused: <who> is already on <position> <slot> of this event.` (default slot, TWICE) and
   `Refused: the note store is full (512 notes); clear notes with an empty note.` are such texts too.

| Tool | Order |
|---|---|
| list_shifts | `date`, `from_date`, `to_date` formats; `person` (id, or email looked up); `offset`; the combination; `event_id` (UUID, then known) |
| my_shifts | `offset`; then `you are not signed in as a person` when the ticket has no person |
| assign_shift | event (`event_id` or `date`, never both); `position` (required); `slot`; `person` (required); `start_time`, `end_time`, `pay_cents`, `note`; the default slot; the times as offsets; the note store |
| unassign_shift | event; `person`; `position`; `slot`; then person alone (the person's shift), else position and slot |
| add_shift | event; `position` (required); `person`; the extras; the series defaults' times of the position; the times; the note store |
| remove_shift | event; `position` (required); `slot`, else the highest open slot of the position |
| list_default_shifts | one of `series_id`, `event_id`, `date` (count before formats; an event's series); `offset` |
| set_default_shifts | the selector; `give series_id, event_id or date`; `shifts` (at most 12 lines, each record in order, at most 12 shifts in all) |
| list_positions | no arguments |
| set_position | `id` (1 to 32, then known); `name`; `pay_cents`; `give name, or id`; `give name or pay_cents to change` |

A time is placed on the event's night from 12:00 and on the next day before it; its offset from the event's start
(or end) is computed with checked arithmetic (ruling T1: an event's stored times may be anything) and must lie
within 1,440 minutes, else `<name> must lie within a day of the event`. An orphan event (gone from the calendar)
keeps the shift's current offsets, as `shifttool` did.

## Outputs

The fields `staff.view_shifts` (T612d) reads:

- list_shifts: `staff.answered_shifts {READ, target, from_night, to_night, person, event, offset}`: target 1 (EVENT)
  with `event`; 2 (NIGHT) with `from_night` = `to_night` = the date; 3 (RANGE) with both; 0 (NONE) when no date was
  given: the default week, or a person's upcoming shifts when `person` is set. The ask computes no "now"; the view
  takes it from the step. `offset` is capped at 4,294,967,295 as before.
- my_shifts: `{READ, target 0, person = ticket.person, offset}`.
- list_default_shifts: `{READ, target 0, offset}` for every series, or `{READ, target 1, series, event}` for one
  (`event` set when the series was chosen through `event_id` or `date`; `offset` as given, which the view ignores).
- list_positions: `{READ}`.
- set_position with nothing to change (a known name without `id` and without `pay_cents`): `{UNCHANGED, position}`,
  nothing sent, as `shifttool` sent nothing.
- set_position: `staff.shifts_put_position {position (0 for a new one), pay_cents, name}`: a new position takes
  `pay_cents` or -1; a known one copies its record and changes the name (only with `id`) and the pay (only when
  given).
- set_default_shifts: `staff.shifts_put_defaults {series, line_count}` with the lines as its tail.
- assign_shift, add_shift: `staff.shifts_assign` / `_add` `{event, person, position, slot (0 for add), fix, note_given,
  start_offset, end_offset (0 unless times are fixed), pay_cents (0 unless pay is fixed; -1 for null), note_bytes}`
  with the note as its tail.
- unassign_shift, remove_shift: `staff.shifts_unassign` / `_remove` `{event, position, slot}`.

Every request carries the `call.asked` fixed part whole. The answer to a request is the handler's (T612a for
positions and defaults, the assign module T612b for the rest).

## Files

| File | Content |
|---|---|
| `ask_shifts.h` | the scratch type and the descriptor |
| `src/ask_shifts_on.c` | the handler: envelope, scratch, tool and tail checks, the reader, the answers |
| `src/ask_shifts_args.c`, `_event.c`, `_text.c` | shared fields, the event and night lookups, the texts |
| `src/ask_shifts_slots.c`, `_shift.c` | the event's shifts, the default slot, the extras, the offsets, the note store, the shift requests |
| `src/ask_shifts_list.c`, `_assign.c`, `_add.c`, `_defaults.c`, `_lines.c`, `_position.c` | the ten tools |
| `src/ask_shifts_glue.h`, `src/ask_shifts_glue.c` | the glue of `runtime.md` 5.2 |
| `tests/ask_shifts_bench.c`, `_seed.c`, `.h` | the bench: the shifts module and stand-ins of the shared `venue.calendar` and `venue.people` selectors on the kit, the old scene seeded by folding records, and a direct harness |
| `tests/ask_shifts_args_test.c` | every case of the old `shifttool_args_test.c` with its text |
| `tests/ask_shifts_assign_test.c`, `_time_test.c`, `_change_test.c` | the argument and request cases of the old assign, repeat, time, add, defaults and position tests |
| `tests/ask_shifts_view_test.c` | the fields `staff.view_shifts` reads (the old list, person and defaults tests' calls) |
| `tests/ask_shifts_call_test.c` | broken calls, dropped envelopes, the labour tools, the call prefix, one record per call |
| `tests/ask_shifts_stored_test.c` | stored extremes (T1) and the full note store |
| `tests/ask_shifts_model*.c`, `.h`, `tests/ask_shifts_fuzz*.c`, `.h` | up to 12 stored records with extreme fields folded first, then arbitrary fixed parts and tails, and structured arguments against a model of the old order; a quarter through the kit, the rest straight to the handler |

## Old cases not ported here

The reply texts of the old list, person, assign, add, defaults, position, freeze, budget, table and replay tests are
the view's and the handlers' (T612a, T612b, T612d); where such a test makes a call, its arguments are ported as the
request or the READ answer they now give. Steps that needed a handler's fact (an assignment before the next call)
fold the fact instead. `arguments_that_are_not_an_object_are_refused` takes the broken path (above).
`an_unbound_context_has_no_staff_data` keeps its name and calls each tool with no state.
Of the texts of `arguments.md` 6.3 listed for shifts only 570 (`start_time must lie within a day of the event`) is
an argument text: `a_start_time_past_a_day_from_the_start_is_refused` (an event at noon before the autumn change).
45, 389, 408 and 636 are the handler's refusals and 338 the view's.

## Differences

- `N events on <day>; give event_id: ...` lists whole entries within the 4,095-byte text; the old tool cut the line at
  its buffer. A night needs some 30 events to reach it.
- Times and offsets of a stored event are computed with checked arithmetic; the old tool subtracted unchecked.
