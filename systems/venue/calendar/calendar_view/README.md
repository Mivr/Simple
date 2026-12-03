# calendar.view

The view module of Venue's `calendar` tool group (`plan/wave5/port.md` 4.1, 4.5 and the T611c row of 11.2;
`plan/wave5/host.md` 5.2 to 5.4 its shape; ruling BD1): it turns the one closing record `calendar.answered` into the
bytes a client gets, as one `call.reply` of rows (`lib/view/rows`), with every reply text of the old `caltool`
(`systems/club/calendar/caltool`). It is built against what `calendar_ask` (T611b) puts in `calendar.answered`.

| Part | Content |
|---|---|
| module name | `calendar.view`; descriptor `calendar_view_module` (`src/calendar_view_glue.c`) |
| handles | `calendar.answered` (`CALENDAR_ANSWERED`, with its tail: the argument error text) |
| emits | `call.reply` (`CALENDAR_CALL_REPLY`), exactly one per answer, `conn` the answer's `call.ticket.conn` |
| reads | `venue.calendar` (`venue_calendar_calendar`: events, brands, series, through `venue_calendar_upcoming`, `_events_between`, `_event_night`, `_series_list`, `_series`, `_series_name`, `_series_upcoming`, `_brand_of`) |
| state, selector | none; the module is pure |
| scratch | 4,608 bytes (`calendar_view_scratch`): the event pointers of one listing (512) and the series pointers (64) |

The tool is `call.ticket.tool`: 0 `list_upcoming_events`, 1 `find_events`, 2 `list_series` (`CALENDAR_VIEW_TOOL_*`, the
rows of `calendar_table`). "Now" is the call's admission time, `head->time_us` of the answer, in whole seconds
(D11, 4.10: the old tool read it from the call): events end at or after it, a series counts its upcoming events with it.
A time that is unknown (`INT64_MIN`) counts as the epoch, as `resv_seconds_of` does.

## Texts, by outcome

| Outcome | Tool | Text | `is_error` |
|---|---|---|---|
| `UPCOMING` (1), `limit` 1..50, `brand` 0 or a slot | 0 | one JSON object, no line end: `{"now_utc":"<ISO>","count":<n>,"events":[{"name":..,"start_utc":..,"end_utc":..,"brand":..,"kind":..,"sold_out":..[,"url":..]},..]}` | 0 |
| `FOUND` (2) (`date`), `first_night` = `last_night` | 1 | `<N> event[s] on the night of <date> (local time)[; showing from offset <K>].\n`, then one line per event | 0 |
| `FOUND_RANGE` (6) (`from_date`, `to_date`, 1 to 62 nights; ruling BD1) | 1 | `<N> event[s] on the nights <from> to <to> (local time)[; ...].\n`, even for one night | 0 |
| `SERIES` (3) | 2 | `<N> series.\n`, then `<name> \| upcoming: <k> \| id: <uuid>\n` for each series | 0 |
| `BAD_ARGUMENTS` (4) | any | the tail as it is, no line end added (`caltool_tool_error`) | 1 |
| `BROKEN` (5), and every combination below | any | `the calendar is not available` | 1 |
| any read whose text holds a byte sequence that is not UTF-8 | | `the calendar holds text that is not valid UTF-8` | 1 |

An event line is `<night> <HH:MM>-<end> <name> | series: <series> | status: <status> | id: <uuid>\n` with the night of the
start (`YYYY-MM-DD`, clamped to 1970-01-01 to 2199-12-31), local clock times (`VENUE_CALENDAR_UTC_OFFSET_S` with summer time,
`lib/fmt/eutime`), `<end>` as `HH:MM` when it falls on the start's local day or the next and else `YYYY-MM-DD HH:MM`, the
series as `none`, the id alone (a series with no name or not in the table) or `<name> (<id>)`, and the status as `draft`,
`published`, `completed`, `cancelled`, `hidden` or `unknown`.

The events of a find are the events with a core (brand not 0) whose nights overlap `first_night` to `last_night`, of the
brand as organizer or co-organizer (`brand` 0 is every brand) and of the series (`series_given` 1 with `series_id`; a zero
id selects the events with no series), by start then id bytes. The shared selector sorts and the module filters with the
old `matches` rule (not `venue_calendar_events_between`'s span test, which fails for nights at the end of 2199).
`offset` at or past the count shows only the head. At most 100 lines are shown, and a line that would bring the text
within 96 bytes of the 24,000-byte budget is dropped (`rows_restore`): the closing line is
`<M> more event[s] not shown; call find_events again with offset <K>.\n`. The series list keeps the first record of each
non-zero id (`venue_calendar_series`), by name bytes then id bytes.

Names are written as `caltool_put_plain` wrote them: a masked text (tag 8, rule `ROWS_MASK_SPACE`, D43) in which each byte
below 0x20 and 0x7F is a space and every other byte is as it is; an empty name is `(no name)`; a name that is not valid
UTF-8 (`json_utf8_seq_len`) makes the whole answer the error text above. A JSON string is written with the escapes of
`lib/fmt/jw`: `\"`, `\\`, `\u00xx` for a byte below 0x20 (lower-case hex), every other byte as it is; a string that is not
valid UTF-8 (a name, a brand name, or the url as one string, base then slug) makes the whole answer the error text.

How the error text is made: a fill function cannot change the reply's `is_error`, so a fill that meets an invalid text sets
a flag and stops, and the handler measures again with the error text. A prefix already above the 32,767 bytes of the old
text buffer is an overflow of the old tool (`call.reply` flagged `overflow`, or a text `rows_render` refuses), and the
invalid text then is written as it is, so that the overflow stays (`an_invalid_text_after_an_overflowing_prefix_is_still_an_overflow`).

What is broken (the `BROKEN` text): a `text_bytes` unlike the tail's length; a tool above 2; an outcome the tool cannot
give (`UPCOMING` for a tool but 0, `FOUND` and `FOUND_RANGE` for a tool but 1, `SERIES` for a tool but 2), an outcome
outside 1..6, an `UPCOMING` with `limit` outside 1..50, a `FOUND` with `first_night` unlike `last_night`, a
`FOUND_RANGE` of fewer than 1 or more than 62 nights; a missing selector, or scratch that is not 4,608 bytes. These come only
from a stored record (ruling T3), and a reply is still given so the call ends. The tail of `BROKEN` is ignored.

Values from state and from the answer are checked before use (T1, D41): `brand` is a slot only when 1 to 8 (the co-organizer
bit is shifted only then), a brand record counts only when its stored `brand` equals its slot (`caltool`'s `brand_of`), the
offset is compared as unsigned and cast only when below the count (at most 512), times and nights are clamped by
`lib/fmt/eutime` or by the ISO conversion (1970-01-01T00:00:00Z to 9999-12-31T23:59:59Z), and `end_utc - 1` is formed only
when the end is above the start.

## Files

| File | Content |
|---|---|
| `calendar_view.h` | shapes, keys, limits, the scratch type, the descriptor |
| `src/calendar_view_on.c` | the handler and the plan (which text, error or not), the two-pass measure |
| `src/calendar_view_json.c` | `list_upcoming_events`: the JSON writer over rows |
| `src/calendar_view_find.c` | `find_events`: matching, head, lines, paging |
| `src/calendar_view_series.c` | `list_series` |
| `src/calendar_view_time.c`, `src/calendar_view_put.c` | ISO time, local clock, days, uuids, plain names, counts |
| `src/calendar_view_text.c` | the argument, unavailable and invalid-text replies |
| `src/calendar_view_glue.h`, `src/calendar_view_glue.c` | the glue of `runtime.md` 5.2: thunk, handler row, read row, descriptor, emit function, accessor |
| `tests/calendar_view_bench.c`, `.h` | the bench (the calendar catalog, the real `venue.calendar` as the system's shared instance and this module on the kit; the calendar staged as a struct and published as a preset) and a direct harness for what the kit cannot deliver |
| `tests/calendar_view_upcoming_test.c` | the 17 cases of `caltool_list_test.c` |
| `tests/calendar_view_time_test.c` | the 10 cases of `caltool_time_test.c`, the admission time |
| `tests/calendar_view_text_test.c` | the reply cases of `caltool_text_test.c`, invalid text in brands and urls |
| `tests/calendar_view_find_test.c`, `_page_test.c` | the reply cases of `caltool_find_test.c`, all of `caltool_find_page_test.c`, the budget cut at the old place |
| `tests/calendar_view_series_test.c` | the reply cases of `caltool_series_test.c` |
| `tests/calendar_view_user_test.c` | `user_texts_are_written_as_caltool_wrote_them`: every byte value 1 to 127 in names, every byte 0x80 to 0xFF refusing the answer |
| `tests/calendar_view_table_test.c`, `_broken_test.c`, `_stored_test.c`, `_reply_test.c` | the argument texts of `calendar_ask`, stored answers no tool gives, stored extremes, one reply per answer, the descriptor, the overflow |
| `tests/calendar_view_model*.c`, `.h`, `tests/calendar_view_fuzz.c` | the model in standard C and the fuzz target: stored calendars with extreme times, bad texts and odd brand bytes, up to 130 events for the paging, arbitrary answers and tails, every reply compared byte for byte; a quarter of the inputs through the kit |

## Old cases not ported here, and where they went

- Argument cases (`caltool_args_test.c`, `caltool_find_args_test.c`, the argument half of `caltool_series_test.c`'s
  `arguments_are_refused`, and the brand and series lookups of `caltool_text_test.c`) are `calendar_ask`'s (T611b); here
  `the_brand_filter_matches_non_ascii_names_byte_for_byte`, `brand_filter_ignores_letter_case` and
  `series_matches_by_id_or_by_name_in_any_case` keep their names and their expected reply strings with the brand slot and
  series id the ask would have found, and `every_argument_text_of_the_ask_is_written_as_it_came` prints every ask text.
- The caller's text buffer cases (`a_text_too_small_for_the_result_returns_false`, `a_text_too_small_returns_false`,
  `a_null_text_or_error_flag_returns_false`), the binding cases (`bind_*`), the table cases (`the_toolset_has_three_read_only_tools_in_order`,
  `the_upcoming_row_describes_the_wave1_tool`, `the_limits_in_the_descriptions_are_the_constants`,
  `the_input_schemas_list_exactly_the_arguments`: the catalog's rows, T601a) and the wave 1 comparison
  `the_toolset_upcoming_events_gives_the_wave1_text` have no counterpart: the text is a reply's tail, the selector is the view
  the runtime gives, and the second table is gone (as in the README of `calendar_ask`).
- `a_context_without_calendar_or_call_is_unavailable_for_every_tool` is the missing selector (and, as
  `a_missing_or_short_scratch_is_unavailable_for_every_tool`, the missing scratch) of every tool.
