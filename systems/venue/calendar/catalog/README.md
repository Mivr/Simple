# venue.calendar catalog

The subsystem catalog of the `calendar` subsystem of the `venue` system (scope 1, kinds from 4096; slot 1 of Venue, fixed from
phase 3). Contract: `plan/wave5/port.md` section 4.1 (the catalog part), 4.5 (calendar row), D8, D10, D22, D33, D34, D43, D50 and the T601a
row of section 11.2. It declares the calendar's entries and its tool rows and has no instance in phase 3 (`port.md` 4.4 table row
"calendar state"); the shared module `venue.calendar` (T602a), `cal` (T611a), `calendar_ask` (T611b) and `calendar_view` (T611c) are built on it.

The old calendar is one event module (`cal`), so the family is replaced by the subsystem (D34): `cal.event_set` is `calendar.event_set`.
Entries 0 to 9 are the mirror inputs Outside emits (D22); 10 to 18 the facts of the calendar, external, which the shared module folds and the
copies of Money and Outside receive; 19 the closing `calendar.answered` (D8, D35: one view, one kind), internal; 20 to 23 the library entries
of `clock`, `call` (`call.asked`, `call.reply`) and `declare` (`declare.row`), listed once, in that library order. The three read tools
send no typed request: `calendar_ask` reads the shared selectors and emits `calendar.answered` straight (D8). `call.request_1` and
`endpoints.verdict` are in `venue.foreign`.

| Index | Kind | Entry | Fixed part | Tail (most) | Border |
|---|---|---|---|---|---|
| 0 | `CALENDAR_PUT_EVENT` 4096 | `calendar.put_event` | 40 bytes (`calendar_put_event`) | none | external |
| 1 | `CALENDAR_PUT_NAME` | `calendar.put_name` | 24 (`calendar_put_name`) | name, 56 | external |
| 2 | `CALENDAR_PUT_SLUG` | `calendar.put_slug` | 24 (`calendar_put_name`) | slug, 56 | external |
| 3 | `CALENDAR_PUT_BRAND` | `calendar.put_brand` | 8 (`calendar_put_brand`) | name 28 then url base 40 | external |
| 4 | `CALENDAR_DROP_EVENT` | `calendar.drop_event` | 16 (`calendar_drop_event`) | none | external |
| 5 | `CALENDAR_PUT_EVENT_SERIES` | `calendar.put_event_series` | 32 | none | external |
| 6 | `CALENDAR_PUT_SERIES` | `calendar.put_series` | 24 (`calendar_put_series`) | name, 56 | external |
| 7 | `CALENDAR_DROP_SERIES` | `calendar.drop_series` | 16 | none | external |
| 8 | `CALENDAR_DROP_EVENT_GAP` | `calendar.drop_event_gap` | 40 (`calendar_drop_event_gap`) | none | external |
| 9 | `CALENDAR_DROP_SERIES_GAP` | `calendar.drop_series_gap` | 40 (same struct) | none | external |
| 10 | `CALENDAR_EVENT_SET` | `calendar.event_set` | 40 (`calendar_event_set`) | none | external |
| 11, 12 | `CALENDAR_EVENT_NAMED`, `_SLUGGED` | `calendar.event_named`, `calendar.event_slugged` | 24 (`calendar_put_name`) | text, 56 | external |
| 13 | `CALENDAR_BRAND_SET` | `calendar.brand_set` | 8 (`calendar_brand_set`) | name 28 then url base 40 | external |
| 14 | `CALENDAR_EVENT_REMOVED` | `calendar.event_removed` | 16 (`calendar_drop_event`) | none | external |
| 15 | `CALENDAR_REJECTED` | `calendar.rejected` | 24 (`calendar_rejected`) | none | external |
| 16 | `CALENDAR_EVENT_SERIES_SET` | `calendar.event_series_set` | 32 (`calendar_put_event_series`) | none | external |
| 17 | `CALENDAR_SERIES_SET` | `calendar.series_set` | 24 (`calendar_put_series`) | name, 56 | external |
| 18 | `CALENDAR_SERIES_REMOVED` | `calendar.series_removed` | 16 (`calendar_drop_series`) | none | external |
| 19 | `CALENDAR_ANSWERED` | `calendar.answered` | 72 (`calendar_answered`) | argument error text, 4,096 | internal |
| 20 to 23 | 4116 to 4119 | `clock.tick`, `call.asked`, `call.reply`, `declare.row` | library | library | external |

Layouts are the old payloads of `systems/club/calendar/cal/cal.h`, with its 16-byte ids kept raw. A name, slug, series name, brand name and
brand url base were NUL-padded fields and are now text tails whose lengths are `part` fields (D10: the name and the slug stay facts of their
own); the `reserved` bytes of the old payloads are `reserved` fields, which the layout check keeps at zero.

## Ranges (D33)

- A mirror input (entries 0 to 9) bounds only what the old payload could not exceed: the text lengths. Every other value (brand, status,
  kind, flags, the `bounds` of a gap) is what `cal.put_event`, `cal.put_brand` and the gap commands accepted and answered with a
  `cal.rejected` of reason `BAD_BRAND`, `BAD_TIME` or `BAD_TEXT`; a range here would turn that rejection into a refused step of the sender, so the
  handler of T611a decides, as the old reactor did.
- A fact (entries 10 to 18) is what the reactor had accepted: `brand` 1..8, `status` 0..4, `kind` 0..3, `flags` 0..1, text parts 0..56
  (brand name 0..28, url base 0..40), `reason` 1..5 (`FULL` 1, `BAD_BRAND` 2, `BAD_TIME` 3, `BAD_TEXT` 4, `BAD_SERIES` 5). Times, `extra_brands` and the ids have
  no range. A fold or handler still checks every value in code (D41): a stored record is checked for layout only.
- `calendar.answered`: the call prefix as every other `answered` (`call.ticket.tool` 0..159, `call.ticket.caller` 1..3, `call.address.system`
  1..16, `call.address.slot` 1..5, `call.args_bytes` 0..65,472); `offset` 0..`INT64_MAX` (the old `offset` was any non-negative `i64`);
  `first_night`, `last_night` 0..84,005 (nights of 1970-01-01 to 2199-12-31, the dates `calendar.find` accepts; 0 when the read has none);
  `series_id` (the series the ask resolved, all zero when none) with `series_given` 0..1; `brand` 0..8 (0 every brand, else the slot the ask found by name);
  `limit` 0..50 (the upcoming list's limit, 0 for the other reads); `outcome` 1..6 (`UPCOMING`, `FOUND`, `SERIES`, `BAD_ARGUMENTS`, `BROKEN`, `FOUND_RANGE`; ruling BD1: `find_events` answers `FOUND` for `date` and `FOUND_RANGE` for `from_date` and `to_date`, also for a range of one night, since the old tool printed "on the night of X" for the one and "on the nights X to X" for the other; 6 widened the range from 1..5, no field was added);
  the tail is the argument error text (`BAD_ARGUMENTS`) or the internal-failure text (`BROKEN`). "Now" is `head->time_us`, not a field.

## Tool rows

`calendar_table` (`declare_table`, tool rows only) holds the three tools of the old `caltool` toolset, in toolset order, byte for byte:
`list_upcoming_events`, `find_events`, `list_series`, all read-only. They are the `initial` content of Venue's calendar `declare.rows` instance (T605b).
`tool_rows_equal_golden` compares them with `tools/parity/golden/rows/calendar.txt` (`tools/parity/golden:rows_calendar`).

## `clock.wake`

`clock.wake` (`CALENDAR_CLOCK_WAKE` 4120, index 24) is appended after the last entry, so no kind listed before it moves;
`clock.tick` is now 16 bytes (`at_s`, `asked_s`), so its line and the head of `calendar.lock` changed and the lock was
produced again with `tools/evlock.py write`. `tests/calendar_wake_test.c` checks both against
`tests/calendar_before_wake.lock`, this catalog's lock before the wake (`no_listed_kind_moves`,
`every_listing_lock_is_produced_again`). No module emits or folds the wake yet.

## Files

| File | Content |
|---|---|
| `calendar_catalog.h` | kinds, constants, the payload structs with their size and offset assertions, the declarations |
| `calendar_entries.c` | field rows and entries 0 to 18 (the shared layouts share their rows) |
| `calendar_answered.c` | the rows and the entry of `calendar.answered` |
| `calendar_catalog.c` | the entry list, the three listed libraries and the catalog |
| `calendar_table.c` | the three tool rows (`calendar_rows`, exported, count `CALENDAR_TOOLS`, ruling AT1) and `calendar_table` |
| `calendar.lock` | produced by `python3 -I -B tools/evlock.py write systems/venue/calendar/catalog` |
| `tests/calendar_lock_test.c` | `calendar_lock_matches` and the layout check |
| `tests/calendar_catalog_test.c` | name, scope, kinds, `lists_clock_call_and_declare`, borders, the lock's lines, ranges and head |
| `tests/calendar_rows_test.c` | every layout's rows against its struct: offsets, roles, ranges, tails, largest payloads |
| `tests/calendar_values_test.c` | layout and value checks per entry: edges, one past, tails, reserved bytes, lengths |
| `tests/calendar_answered_test.c` | the same for `calendar.answered` and its call prefix |
| `tests/calendar_table_test.c` | `tool_rows_equal_golden`, `declare_table_check` |
| `tests/calendar_values_fuzz.c` | fuzz of `evcat_layout` and `evcat_values` on the 20 own entries against a model in standard C |
