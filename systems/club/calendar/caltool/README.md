# caltool: the MCP tools of the club calendar

Read-only tools over a `cal_slice_t`. Pure: no malloc, no mutable globals, no recursion, no I/O, no clock.
The contract is `plan/wave2/calendar.md` section 10 with the rulings of `plan/wave2.md` section 11; this file states
what the code does where they differ or are silent.

Two exports:

- `caltool_toolset` (`club_toolset_t`, name `caltool`): `list_upcoming_events`, `find_events`, `list_series`, in
  this order, each with flags `MCP_TOOL_READ_ONLY` alone. Its context is `caltool_bound_t` (`ctx_bytes`
  `sizeof(caltool_bound_t)`); it submits no command.
- `caltool_tools` / `caltool_n_tools` (one tool, `list_upcoming_events`) with `caltool_ctx_t`, kept for the root until
  it uses the toolset. The toolset's first row has the same name, title, description and schema and runs the same
  function, with `now_utc` read from the call.

## Binding

`bind(ctx, env)` is true when `ctx`, `env`, `env->call` and `club_slice(env, CLUB_SLICE_CALENDAR)` are all non-NULL;
it then sets `cal` and `call`. Otherwise it is false and `ctx` is not touched. Each call reads `call->now_utc`
afresh, so binding once is enough.

## Common rules

- A tool error sets `*is_error` and the whole text is a one-line message; `call` still returns true. `call` returns
  false only when `text` or `is_error` is NULL or `text` overflowed (also for a message that does not fit).
- The context is checked first: a NULL context, slice or call gives `the calendar is not available`.
- Names are NUL-padded fields: each ends at its first NUL, a full field has no terminator. In plain text, each byte
  below 0x20 and 0x7F is written as a space, and an empty name is `(no name)`. A shown name that is not valid UTF-8
  makes the whole answer the error `the calendar holds text that is not valid UTF-8`.
- Plain-text times are local club time (`lib/fmt/eutime` with `CLUB_UTC_OFFSET_S`), `HH:MM`, 24-hour. Every line
  ends with a newline.
- No plain-text answer is longer than 24,000 bytes.

## `list_upcoming_events`

Arguments: an object, or none. Both are optional.

| name    | type    | meaning                                                                           |
|---------|---------|-----------------------------------------------------------------------------------|
| `limit` | integer | 1 to 50, default 20. A fraction, a string, null, a bool or a value out of range is an error. |
| `brand` | string  | a brand name of the slice, ASCII case-insensitive (bytes of 0x80 and above match exactly). Selects events the brand organizes or co-organizes. |

The result is a JSON object, written with `jw`:

`{"now_utc":"2026-12-05T20:00:00Z","count":1,"events":[{"name":"...","start_utc":"...","end_utc":"...","brand":"...","kind":"party","sold_out":false,"url":"..."}]}`

- Events are the `cal_upcoming` result for `now_utc`, the brand and the limit, in its order: published, not ended
  (`end_utc >= now_utc`), by start time then id. `count` is the length of `events`.
- Times are ISO 8601 UTC with a trailing `Z`, converted by a pure function from Unix seconds. Years 1970 to 9999
  are supported; a time outside them is shown as the nearest supported second (1970-01-01T00:00:00Z or
  9999-12-31T23:59:59Z). Leap years follow the Gregorian rule.
- `brand` is the organizer's brand name, an empty string when that brand slot is not set.
- `kind` is `none`, `party`, `social` or `education`; any other stored value shows as `none`.
- `sold_out` is a JSON boolean (flag bit 0).
- `url` is the brand's `url_base` followed by the slug. It is omitted when either is empty or the brand is unset.
- Text is escaped by `jw`. The largest result is about 50 events of about 330 bytes.

Failures, in check order:

| cause                                                  | message                                                |
|--------------------------------------------------------|--------------------------------------------------------|
| NULL context or NULL slice (toolset: also NULL call)   | `the calendar is not available`                        |
| `args` not an object (including JSON null)             | `arguments must be an object`                          |
| an argument other than `limit` and `brand`             | `unknown argument; the arguments are limit and brand`  |
| bad `limit`                                            | `limit must be an integer from 1 to 50`                |
| `brand` not a string                                   | `brand must be a string`                               |
| `brand` matches no brand name in the slice             | `unknown brand`                                        |
| a name, slug or brand holds invalid UTF-8              | `the calendar holds text that is not valid UTF-8`      |

## `find_events`

Arguments: `date`, or `from_date` and `to_date` (`YYYY-MM-DD`, `eutime_day_from_text`; a range is inclusive and at
most `CALTOOL_FIND_NIGHTS_MAX` = 62 nights); optional `brand` (as above), `series_id` and `offset` (integer, 0 or
more, default 0).

`series_id`: text that `club_id_from_uuid_text` accepts is a series id (any id, also one not in the series table);
otherwise it is a series name, ASCII case-insensitive, that exactly one series must have (empty text matches none).

Selection: entries with a core whose night span overlaps the nights, i.e. first night `<= to` and last night
`>= from` (`cal_events_between` of the nights' bounds), with `brand` as organizer or co-organizer and the chosen
series; every status. Order: start, then id bytes, as the selectors.

```
<N> event[s] on the night of <date> (local time).
<N> event[s] on the nights <from> to <to> (local time).
<night> <HH:MM>-<end> <name> | series: <series> | status: <status> | id: <uuid>
<M> more event[s] not shown; call find_events again with offset <K>.
```

- The first line counts every match. With `offset > 0` it ends `(local time); showing from offset <offset>.` and
  the lines start at that position; an offset at or past the end shows only the first line.
- At most `CALTOOL_FIND_SHOWN_MAX` (100) lines per call, and fewer when the next line would bring the answer within
  96 bytes of the 24,000-byte budget. When matches remain, the last line says how many and `K = offset + shown`.
- `<night>`: `cal_event_night`. `<end>` is `HH:MM` when the end falls on the start's local day or the day after,
  else `YYYY-MM-DD HH:MM`.
- `<series>`: `none` for no series; `<name> (<uuid>)` when the series is in the table with a non-empty name; else
  the id alone.
- `<status>`: `draft`, `published`, `completed`, `cancelled`, `hidden`, any other value `unknown`.

Failures, in check order (example arguments in `tests/caltool_find_args_test.c`):

| cause | message |
|---|---|
| NULL context, slice or call | `the calendar is not available` |
| arguments not an object (JSON null too) | `arguments must be an object` |
| a name other than the six | `unknown argument; the arguments are date, from_date, to_date, brand, series_id and offset` |
| `date` with `from_date` or `to_date` | `give either date or from_date and to_date, not both` |
| none of the three, also absent arguments | `give date, or from_date and to_date` |
| only one of `from_date`, `to_date` | `from_date and to_date go together` |
| `date`, then `from_date`, then `to_date` not a date string | `<name> must be a date as YYYY-MM-DD` |
| `to_date` before `from_date` | `to_date must not be before from_date` |
| more than 62 nights | `the range is at most 62 nights` |
| `brand` not a string / no such brand | `brand must be a string` / `unknown brand` |
| `series_id` not a string | `series_id must be a string` |
| no series has that name | `unknown series` |
| more than one series has that name | `more than one series has that name; give its id` |
| `offset` not an integer of 0 or more | `offset must be an integer, 0 or more` |
| a shown name or series name is not valid UTF-8 | `the calendar holds text that is not valid UTF-8` |

## `list_series`

No arguments (an empty object or none). Output `<N> series.` and then, by name bytes then id (as
`cal_series_list`), `<name> | upcoming: <k> | id: <uuid>` with `k = cal_series_upcoming(series, now_utc)`: published,
`end_utc >= now_utc`. 64 series fit the budget (a compile-time check). Failures, in order: `the calendar is not
available`; `arguments must be an object`; any member `list_series takes no arguments`; a name that is not valid
UTF-8.

## Memory and cost

The gate limits a stack frame to 512 bytes, so the new tools keep no list of matches: they walk the slice once to
count and once per shown line to find the next entry in order (O(`CAL_EVENTS_CAP`) per line, at most
`offset + 101` walks; `list_series` O(`CAL_SERIES_CAP`^2)). One line is built in a 264-byte buffer before it is
copied, so a line that would pass the budget is never half written.

## Layout

- `caltool.h`: `caltool_ctx_t`, the wave 1 table, `caltool_bound_t`, `caltool_toolset`, the find limits.
- `src/caltool_toolset.c`: the tool texts, both tables, `bind`. `src/caltool.c`: `list_upcoming_events`;
  `src/caltool_args.c`: its arguments and the brand lookup; `src/caltool_out.c`: its JSON; `src/caltool_time.c`: UTC
  text. `src/caltool_find_args.c` and `src/caltool_find.c`: `find_events`; `src/caltool_series.c`: `list_series`;
  `src/caltool_plain.c`: plain-text pieces (names, local times, ids, tool errors). `src/caltool_impl.h`: internal.
- `tests/`: the wave 1 tests (`caltool_time_test`, `caltool_list_test`, `caltool_args_test`, `caltool_text_test`, on
  the fixture `ctfx.c`, which folds facts into a slice); the toolset tests (`caltool_toolset_test`,
  `caltool_find_args_test`, `caltool_find_test`, `caltool_find_page_test`, `caltool_series_test`) on `cthub.c`,
  which composes `cal_module` in a `hub`, fills the calendar by submitting `cal`'s commands (and by replaying a
  fact where a command would be refused), binds the toolset to the hub's slices and calls the tools with JSON;
  `caltool_args_fuzz` (fuzz mode) gives every tool arbitrary JSON and checks valid UTF-8 and the budget.
