# calendar.ask

The argument module of Venue's calendar tools (`plan/wave5/port.md` 4.1, 4.5 and the T611b row of 11.2;
`plan/wave5/host.md` 5.1 its shape; `plan/wave5/arguments.md` "calendar" its order and texts). It reads the raw
arguments of a `call.asked` with `lib/view/args`, `lib/view/argday` and `lib/view/argtext` in the order and with the
texts of the old `caltool` (`systems/club/calendar/caltool`), looks up what the old tool looked up before it answered
(a brand by name, a series by name), and closes every call with one `calendar.answered`. The three tools only read,
so there is no typed request (D8: a read goes from `ask` straight to `answered`).

| Part | Content |
|---|---|
| module name | `calendar.ask`; descriptor `calendar_ask_module` (`src/calendar_ask_glue.c`) |
| handles | `call.asked` (`CALENDAR_CALL_ASKED`, with its tail: the arguments object) |
| emits | `calendar.answered` (at most 1, exactly one per call that is not dropped) |
| reads | `venue.calendar` (`venue_calendar_calendar`: brand records, series records) |
| state | none; scratch `calendar_ask_scratch` (arena 262,144 and text 4,096 bytes, 266,240, Venue's scratch) |
| tool index | `call.ticket.tool` is the row of `calendar_table`: 0 `list_upcoming_events` (`CALENDAR_ASK_UPCOMING`), 1 `find_events` (`CALENDAR_ASK_FIND`), 2 `list_series` (`CALENDAR_ASK_SERIES`) |

## Order of checks

1. A `call.asked` whose fixed part is outside the ranges `calendar.answered` accepts (`ticket.tool` above 159, a caller
   outside 1..3, a non-zero reserved byte, a system outside 1..16, a slot outside 1..5, `args_bytes` above 65,472) is
   dropped without an answer (ruling AQ1, AF2, as `people.ask`). Only a stored record can carry one.
2. No `venue.calendar` selector, no scratch or a smaller one, a tool of 3 or more, a tail not as long as `args_bytes`,
   or arguments that are not a JSON object (not JSON, a duplicate key, invalid UTF-8, another JSON type):
   `calendar.answered {BROKEN}` with the internal-failure text `the calendar is not available` (the old tool's text
   before any argument check, for all three tools) as its tail. Front sends only objects, so this is a defect path.
3. The unknown-key check over the whole object, no key echoed, constant text per tool:
   `unknown argument; the arguments are limit and brand`,
   `unknown argument; the arguments are date, from_date, to_date, brand, series_id and offset`,
   `list_series takes no arguments` (any member at all).
4. The arguments in `caltool`'s order; the first failure is `calendar.answered {BAD_ARGUMENTS}` with the text as its
   tail and no newline:

| Tool | Order and texts |
|---|---|
| `list_upcoming_events` | `limit` (`args_i64` 1..50, default 20): `limit must be an integer from 1 to 50` for a wrong type, a fraction, `null`, a bool or a value out of range; `brand`: `brand must be a string`, then the lookup `unknown brand` |
| `find_events` | the presence rules of `date`, `from_date`, `to_date` before any format (`give either date or from_date and to_date, not both`; `give date, or from_date and to_date`; `from_date and to_date go together`; a `null` member is present); then `date` or `from_date` then `to_date` (`argday_day_1970`, 1970-01-01 to 2199-12-31: `<name> must be a date as YYYY-MM-DD`); `to_date must not be before from_date`; `the range is at most 62 nights` (63 nights or more); `brand` as above; `series_id`: `series_id must be a string`, then a UUID (36 bytes, dashes at 8, 13, 18, 23, hex in either case) is taken as given, also when no series has it, else a name: `unknown series` (none, and always for the empty name), `more than one series has that name; give its id`; `offset` (`args_i64` 0..`INT64_MAX`): `offset must be an integer, 0 or more` |
| `list_series` | nothing after the key check |

Lookups, as the old `caltool_brand_by_name` and `series_by_name`: a name ends at the first NUL of its padded field (a
full field has none) and compares in ASCII case only (bytes from 0x80 compare exactly). A brand is the first of
slots 1 to 8 whose record is set (`venue_calendar_brand_of`) and whose name matches; the answer carries the slot. A
series name counts each listed record once (the first record of a non-zero id, `venue_calendar_series`), so a
second stored record of one id is not a second series.

## Outputs (`calendar.answered`, the contract `calendar_view` reads)

Every answer starts with the `call.asked` fixed part copied whole; `reserved` is zero.

| Outcome | Fields set | Tail |
|---|---|---|
| `UPCOMING` (1) | `limit` 1..50, `brand` 0 (every brand) or the slot | none |
| `FOUND` (2) | `find_events` with `date`: `first_night` equal to `last_night`, `brand`, `series_given` 1 with `series_id` when `series_id` was given, `offset` | none |
| `FOUND_RANGE` (6) | `find_events` with `from_date` and `to_date`, also a range of one night (ruling BD1): the fields of `FOUND` with the range's ends, at most 62 nights | none |
| `SERIES` (3) | nothing else | none |
| `BAD_ARGUMENTS` (4) | nothing else | the argument error text, no newline |
| `BROKEN` (5) | nothing else | `the calendar is not available` |

"Now" is the call's admission time, `head->time_us` of the answer (D11, 4.10): the view compares event ends with it.

## Values from state (T1, D41)

The module reads brand and series records only: it never uses a stored value as an index, a size or a count, and does
no arithmetic on one (brand slots come from the loop, never from the stored `brand` byte; names are bounded by their
fields). The fuzz target folds up to 12 stored calendar facts with extreme values (brand numbers past 8, names past
their range, zero and repeated series ids, removals, extreme event times) and sometimes presets a calendar with brand
bytes unlike their slot, unterminated names and repeated series, and only then delivers.

## Files

| File | Content |
|---|---|
| `calendar_ask.h` | `calendar_ask_scratch`, the tool indexes, the limits and the descriptor |
| `src/calendar_ask_on.c` | the handler: envelope, selector, scratch, tool and tail checks, the reader, the answers |
| `src/calendar_ask_tools.c` | `list_upcoming_events`, `list_series` and the brand argument |
| `src/calendar_ask_find.c` | `find_events`: presence rules, nights, series, offset |
| `src/calendar_ask_names.c` | the ASCII-case comparison, padded names, the brand and series lookups |
| `src/calendar_ask_glue.h`, `src/calendar_ask_glue.c` | the glue of `runtime.md` 5.2 |
| `tests/calendar_ask_bench.c`, `_seed.c`, `.h` | the bench (the calendar catalog with this instance and the real `venue.calendar` as the system's shared instance, on the kit; facts folded to seed), and a direct harness for what the kit cannot deliver |
| `tests/calendar_ask_args_test.c` | the argument cases of the old `caltool_args_test.c` |
| `tests/calendar_ask_find_test.c` | every case of the old `caltool_find_args_test.c`; `presence_rules_run_before_formats` |
| `tests/calendar_ask_lookup_test.c` | brand and series lookups, the fields of `FOUND` and `FOUND_RANGE`, the date bounds, `arguments_are_refused` of the old `caltool_series_test.c` |
| `tests/calendar_ask_call_test.c` | broken and dropped calls, the call prefix, one record per call, the argument parts of the old `caltool_toolset_test.c` |
| `tests/calendar_ask_model*.c`, `.h`, `tests/calendar_ask_fuzz.c` | arbitrary fixed parts and tails, and structured arguments over a calendar of stored extremes against a model in standard C; a quarter of the inputs through the kit, the rest straight to the handler |

## Old cases not ported here

- Reply cases (the JSON of `list_upcoming_events`, the lines of `find_events` and `list_series`, invalid UTF-8 in the
  calendar, the budget) are `calendar_view`'s (T611c). Where an old argument case also checked a reply's first line
  (`sixty_two_nights_are_accepted_and_sixty_three_refused`, `a_name_that_two_series_share_needs_the_id`), this module
  pins the `FOUND` fields the view prints from; the text itself is the view's and the parity cases' (BB1).
- `arguments_that_are_not_an_object_are_a_tool_error` (`caltool_args_test.c`), `arguments_that_are_not_an_object_are_refused`
  (`caltool_find_args_test.c`) and the non-object half of `arguments_are_refused` (`caltool_series_test.c`) keep their
  names and now answer the internal-failure text, not `arguments must be an object` (host 4.9: `args_open` refuses a
  non-object, and Front never sends one; as `people.ask` and `reservations.ask`). Calls the old tests made with no
  arguments send `{}`.
- The caller's text buffer cases (`a_text_buffer_too_small_for_the_result_returns_false`,
  `the_smallest_sufficient_buffer_works`, `a_text_buffer_too_small_for_an_error_message_returns_false`,
  `an_error_message_that_does_not_fit_returns_false`, `a_null_text_or_error_flag_returns_false`) have no counterpart:
  the text goes into the answer's tail, which always holds it. The binding cases (`bind_*`) have none either: the
  selector is the view the runtime gives. The table cases (`the_table_has_one_tool_with_utc_in_its_description`,
  `the_input_schema_is_a_json_object_with_the_two_properties`, `the_toolset_has_three_read_only_tools_in_order`,
  `the_upcoming_row_describes_the_wave1_tool`, `the_limits_in_the_descriptions_are_the_constants`,
  `the_input_schemas_list_exactly_the_arguments`) are the catalog's rows (T601a, `tool_rows_equal_golden`).

## Date or range (ruling BD1)

The old tool printed `on the night of X` for `date` and `on the nights X to X` for a range, also of one night. The
outcome tells the view which: `FOUND` for `date`, `FOUND_RANGE` for `from_date` and `to_date`
(`a_date_answers_found`, `a_range_of_one_night_answers_found_range`). The catalog's `outcome` range was widened from
1..5 to 1..6 for it; no field was added.
