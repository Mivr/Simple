# reservations.ask

The argument module of Venue's `reservations` tool group (`plan/wave5/port.md` 4.4, `plan/wave5/host.md` 5.1 its
shape, 5.4 its order). It reads the raw arguments of a `call.asked` with `lib/view/args`, `lib/view/argtext` and
`lib/view/argday` in the order and with the texts of the old `resvtool` (`systems/club/reservations/resvtool`), looks
up what the old tool looked up before it submitted (the reservation, the event, the night's events, the list bound),
and turns the call into one typed request or the closing `reservations.answered`.

| Part | Content |
|---|---|
| module name | `reservations.ask`; descriptor `reservations_ask_module` (`src/reservations_ask_glue.c`) |
| handles | `call.asked` (`RESERVATIONS_CALL_ASKED`, with its tail: the arguments object) |
| emits | `reservations.book`, `.update`, `.cancel`, `.reinstate`, `reservations.answered` (each at most 1, one record per call) |
| reads | `reservations.book` (`resv_book`: `resv_view`, `resv_list_event`), `venue.calendar` (`venue_calendar_event`, `venue_calendar_events_on_night`) |
| state | none; scratch `reservations_ask_scratch` (arena 262,144 and text 4,096 bytes, 266,240) |
| tool index | `call.ticket.tool`: 0 list, 1 get, 2 update, 3 cancel, 4 reinstate, 5 book (`RESERVATIONS_TOOL_*`) |

## Order of checks

1. A `call.asked` whose fixed part is outside the ranges `reservations.answered` accepts is dropped without an answer
   (ruling AQ1, as `people.ask`). Only a stored record can carry one.
2. No book or calendar selector, no scratch or a smaller one, a tool of 6 or more, a tail not as long as `args_bytes`,
   or arguments that are not a JSON object: `reservations.answered {REFUSED, reason 0}` with the internal-failure text
   `the reservations are not available` as its tail (host 5.1). The view reads no field of it and answers its own
   broken text (`the reservations are not available` for list and get, `the change could not be recorded` else).
3. The unknown-key check, the first unknown key echoed as `unknown argument <key>` (`ARGS_ECHO_SPACE_DASH`).
4. The arguments in `resvtool`'s order. The first failure is `reservations.answered {BAD_ARGUMENTS}` with the text in
   its tail and no newline: the view adds it (host 5.4).

| Tool | Order |
|---|---|
| list | keys; `event_id` (UUID), `date` (YYYY-MM-DD); both or neither; `include_cancelled`; `offset` (0 or more); then the bound `offset: expected an integer from 0 to <n>` over the matching reservations (all known events among the night's first 8) |
| get | keys; `reservation_id` (UUID); `reservation_id: no reservation with this id` |
| update | keys; `reservation_id` and its lookup; `table` (1 to 16), `party_size`, `arrival` (HH:MM), `notes` (at most 1024); `give at least one of table, party_size, arrival, notes` |
| cancel | keys; `reservation_id` and its lookup; `reason` (1 to 128, required) |
| reinstate | keys; `reservation_id` and its lookup |
| book | keys; `event_id` and `date` formats; both or neither; the event lookup (`event_id: no event with this id`, or the night's known events: `date: no event on <day>`, `date: <day> has <n> events; give event_id`); `table`, `party_size`, `arrival` (required); `guest_name` (1 to 128), `phone` (32), `email` (128), `notes` (1024); `language` (two lowercase letters, default `en`) |

5. The late rules, after every other field, as `resvtool` checked them before it submitted: a given party outside 2
   to 6, then a given arrival past 23:59, are `reservations.answered {REFUSED, reason 5 or 6}` with no tail. An
   update's carries `reservation` (the view prints the record block); a booking's carries only the reason (and
   `event`, which the view does not read).

## Outputs

- list: `reservations.answered {READ, target 1 with event or 2 with night (local day), include_cancelled, offset}`.
- get: `reservations.answered {READ, reservation}`.
- update, cancel, reinstate, book: the request, the `call.asked` fixed part copied whole; texts in the tail in the
  catalog's order (book: name, phone, email, notes; update: notes; cancel: reason). The answer is the handler's.

Each field the view reads (`reservations_view/README.md`) is pinned by `tests/reservations_ask_view_test.c`.

## Files

| File | Content |
|---|---|
| `reservations_ask.h` | the scratch type and the descriptor |
| `src/reservations_ask_on.c` | the handler: envelope, scratch, tool and tail checks, the reader, the answers |
| `src/reservations_ask_shared.c` | shared fields, the reservation lookup, the target, the late rules |
| `src/reservations_ask_events.c` | the event and night lookups, the list count |
| `src/reservations_ask_reads.c`, `_changes.c`, `_book.c` | the six tools |
| `src/reservations_ask_glue.h`, `src/reservations_ask_glue.c` | the glue of `runtime.md` 5.2 |
| `tests/reservations_ask_bench.c`, `_seed.c`, `.h` | the bench: the reservations module and a stand-in of the shared `venue.calendar` selector on the kit, seeding by folding records, and a direct harness for what the kit cannot deliver |
| `tests/reservations_ask_args_test.c` | every case of the old `resvtool_args_test.c` with its text |
| `tests/reservations_ask_list_test.c`, `_book_test.c`, `_change_test.c` | the argument and request cases of the old list, get, book, update, cancel and reinstate tests |
| `tests/reservations_ask_call_test.c` | broken calls, dropped envelopes, the call prefix, one record per call |
| `tests/reservations_ask_view_test.c` | the fields `reservations.view` reads |
| `tests/reservations_ask_model*.c`, `.h`, `tests/reservations_ask_fuzz.c` | arbitrary fixed parts and tails, and structured arguments over an extreme book and calendar against a model; a quarter of the inputs go through the kit, the rest straight to the handler over the same states (the kit hashes 554 KB of state per turn) |

## Old cases not ported here

The reply texts of the old list, get, update, cancel, reinstate, book, table and submit tests are the view's and the
handler's (T604b, T604d). `arguments_that_are_not_an_object_are_refused` keeps its name and now takes the broken path,
not `arguments must be an object` (host 4.9, as `people.ask`). Calls the old tests made with no arguments send `{}`.
Of the texts of `arguments.md` 6.3 listed for this task only 20 (`<name>: 1 to <max> bytes`) is an argument text;
480, 481, 496 and 527 are the handler's and the view's refusals.
