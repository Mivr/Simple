# reservations.view

The view module of Venue's `reservations` tool group (`plan/wave5/port.md` 4.4, `plan/wave5/host.md` 5.2 to 5.4): it
turns the one closing record `reservations.answered` into the bytes a client gets, as one `call.reply` of rows
(`lib/view/rows`), with every text of `resvtool` of the old module `systems/club/reservations/resvtool`.

| Part | Content |
|---|---|
| module name | `reservations.view`; descriptor `reservations_view_module` (`src/reservations_view_glue.c`) |
| handles | `reservations.answered` (`RESERVATIONS_ANSWERED`, with its tail: the argument error text) |
| emits | `call.reply` (`RESERVATIONS_CALL_REPLY`), exactly one per answer, `conn` the answer's `call.ticket.conn` |
| reads | `reservations.book` (`resv_book`, through `resv_view`, `resv_list_event`, `resv_view_text`, `resv_history`), `venue.calendar` (`venue_calendar_event`, `venue_calendar_events_on_night`), `venue.people` (`venue_people_name`) |
| state | none; scratch 223,296 bytes (`reservations_view_scratch`): the views of one listing, the events of one night, the history pointers |

The tool is `call.ticket.tool`: 0 list, 1 get, 2 update, 3 cancel, 4 reinstate, 5 book (`RESERVATIONS_TOOL_*`). What the
module that closes a call must put in `reservations.answered` (the contract of T604b and T604c as this view reads it):

| Tool | Outcome | Fields read | Text |
|---|---|---|---|
| list | `READ` | `target` 1 with `event`, or 2 with `night` (a local day), `include_cancelled`, `offset` | the list of `resvtool_list.c`: header, lines, "more" line, `No events on <date>.` |
| get | `READ` | `reservation` | the record block |
| update, cancel, reinstate, book | `REQUESTED` | `reservation` (a booking's own id) | `Requested; not yet on the website.\n` and the record block |
| update, cancel, reinstate | `REFUSED` | `reason`, `reservation`, `table` (for `TABLE_TAKEN`), `field` (for a text) | `Refused: <line>\n` and the record block (none when the reservation is not held) |
| book | `REFUSED` | as above | the line only |
| any | `BAD_ARGUMENTS` | the tail | the tail and `\n`, an error |
| any other combination | | | `the reservations are not available\n` for list and get, else `the change could not be recorded\n`, an error |

Refusal lines are those of `resvtool_answer.c`: reasons 12, 13, 9, 10, 1, 2, 3, 7, 6 have their words, 8 echoes `table`
(the reservation's current table when `table` is empty), 11 says `the reservation is not booked.` for a booking the
website refused and `no such reservation.` otherwise, 5 `party size must be 2 to 6.`, reasons 3 and 14 with `field` 1
to 5 say `the <guest name|phone|email|notes|reason> could not be stored (code <n>); the change will not be sent.`, and
any other reason `the change is not valid (code <n>).`.

User texts (names, table, notes, reasons, event and person names) are written with `rows_text_spaced` (tag 7, D43):
a byte below 0x20 is a space, every other byte as it is, and an empty text is `-`, as `resvtool_put_value` did. Times
are local (`VENUE_CALENDAR_UTC_OFFSET_S`, `lib/fmt/eutime`) and clamped to the years the library knows (stored times may
be anything, ruling T1).

Paging is `resvtool_list.c`'s: at most 64 lines of one event, a line or a header that would pass 24,000 bytes less 200 is
dropped (`rows_restore`) and the closing line names the offset to use. A stored `offset` past the list is the old
argument error `offset: expected an integer from 0 to <n>`.

What is broken (the last row of the table): a `text_bytes` unlike the tail's length; a tool above 5; an outcome the tool
cannot give (`READ` for a writing tool, anything but `READ` and `BAD_ARGUMENTS` for list and get, a list with no
target, a refusal with reason 0); a read or a request for a reservation the book does not hold; a missing selector or
scratch. These come only from a stored record (ruling T3), and a reply is still given so the call ends. The two texts
are the old tool's "not available" and "could not be recorded" texts (accepted differences 1 and 2 of `port.md` 6.4).

## Not carried over

`a_lost_text_part_stops_the_change_and_the_tick_fails_it` and the text `the <field> could not be stored; the change will
not be sent.` without `Refused: `: texts come whole in the request's tail (D10), so no part can be lost after the change
was recorded. A text that does not fit is a refusal before any change, with `field` set (above).

## Files

| File | Content |
|---|---|
| `reservations_view.h` | shapes, keys, limits, the scratch type, the descriptor |
| `src/reservations_view_on.c` | the handler and the plan (which text, error or not) |
| `src/reservations_view_list.c`, `src/reservations_view_walk.c` | the listing of an event and of a night, the paging |
| `src/reservations_view_block.c`, `src/reservations_view_history.c`, `src/reservations_view_event.c` | the record block, its history, the event and person words |
| `src/reservations_view_say.c` | the argument, broken, requested and refusal texts |
| `src/reservations_view_put.c` | values, ids, times, field words |
| `src/reservations_view_glue.h`, `src/reservations_view_glue.c` | the glue of `runtime.md` 5.2: thunk, handler row, read rows, descriptor, emit function, accessors |
| `tests/reservations_view_bench.c`, `_bench_seed.c`, `.h` | the bench: the reservations module and stand-ins of the two shared selectors on the kit, seeding by folding records, and a direct harness for what the kit cannot deliver |
| `tests/reservations_view_get_test.c` | the cases of the old get tests |
| `tests/reservations_view_list_test.c`, `_page_test.c` | the cases of the old list tests, the paging |
| `tests/reservations_view_update_test.c`, `_cancel_test.c`, `_book_test.c` | the reply cases of the old update, cancel, reinstate and book tests |
| `tests/reservations_view_refusal_test.c`, `_broken_test.c` | every refusal line, stored answers no tool gives |
| `tests/reservations_view_text_test.c` | `user_texts_are_written_as_resvtool_wrote_them` |
| `tests/reservations_view_reply_test.c` | one reply per answer, the descriptor, the budget |
| `tests/reservations_view_fuzz.c` | `reservations.answered` with extreme fields over a book, a calendar and a people list with extreme stored values |
