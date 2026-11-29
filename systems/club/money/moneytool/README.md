# moneytool: the money tools

The tool module of the `money` subsystem: three MCP tools over the `sales`, `forecast` and calendar slices. The
contract is `plan/wave2/money.md` section 5 with the rulings of `plan/wave2.md` section 11, which win where they
differ (local time, refusals as tool errors, flags, the text budget, `from_date` / `to_date`, a known event has
its core). Pure: no allocation, no globals, no recursion, no I/O; the clock is `env.call->now_utc`.

## Binding

`moneytool_toolset` (`name` `"money"`, 3 tools, `ctx_bytes` = `sizeof(moneytool_ctx_t)`). `bind(ctx, env)` zeroes
the context, then reads `SALES_SLICE`, `FORECAST_SLICE` and `CLUB_SLICE_CALENDAR` through `club_slice` and copies
`env`. It returns false, leaving the context zeroed, when `ctx` or `env` is NULL, `env->call` is NULL or a slice
is missing. A tool on a zeroed context answers `the money data is not available.` with `is_error`.

## Tools

| tool | title | flags | submits |
|---|---|---|---|
| `get_night_income` | Get one night's income | `MCP_TOOL_READ_ONLY` | nothing |
| `list_income` | List income by night | `MCP_TOOL_READ_ONLY` | nothing |
| `set_night_forecast` | Set a night's forecast | `MCP_TOOL_IDEMPOTENT` | one `forecast.put` (source hand, `made_utc` = now) |

Descriptions and schemas are those of `money.md` with these changes: "Times are local time."; `list_income` takes
`from_date`, `to_date` and `offset` (an integer 0 to `MONEYTOOL_RANGE_MAX_NIGHTS`, the listed nights to skip). The
numbers 62, 61 and 1000000 in the texts are pinned to `MONEYTOOL_RANGE_MAX_NIGHTS` and `MONEYTOOL_EURO_MAX` by
`_Static_assert` in `src/moneytool.c` and by `descriptions_and_schemas_state_the_limits_of_the_constants`.
Limits in answers (62 nights, 1024 nights, the dates 2000-01-01 and 2099-12-31, 1000000 euro) are printed from the
constants.

## Text

Every line, also an error, ends with `\n`. Amounts are euro with two decimals and no thousands separator; a
difference always has a sign. A percent is `difference * 100 / expected` to one decimal, rounded half away from
zero, with the sign of the difference (`-0.0%` is possible); expected 0 gives `n/a`. Dates are `YYYY-MM-DD`, times
local `YYYY-MM-DD HH:MM` (`lib/fmt/eutime`, `CLUB_UTC_OFFSET_S`, summer time included). Weekdays are full in
`get_night_income` and `set_night_forecast`, three letters in `list_income`. Event names are cut at the first NUL;
an empty name is `(no name)`; a cancelled event (status 3) gets `, cancelled`. The text formats of every line are
`money.md` 5.2 to 5.4.

A night's state, the first that applies: imported (source totals), final (`sales_night_final`) with or without a
record, not started (now before the night's start and no record), not final with nothing taken in
(`sales_taken_up_to` 0), not final with a mark. With nothing taken in, a night that has a record says `not final,
the receipts are still being taken in` (money.md 5.2 says `no receipts taken in yet`, which contradicted the
receipt count printed below it); a night without one keeps `no receipts taken in yet`. A not-final state ends `; the
night ends <time>`, or `; the night ended <time>` once the end is past. A record of source none counts as no record; in `get_night_income` the
open, refused and replaced-totals lines read the stored night whatever its source. The difference to expected is shown once the night
has started; income of a night without a record is 0.

## `list_income` and the budget

A night is listed when it has a record, a forecast or at least one event (`cal_events_between` over the night,
at most `MONEYTOOL_EVENTS_PER_NIGHT`). The totals cover every listed night of the range, whatever `offset` is; the
forecast comparison covers listed nights with a forecast that have started; the not-final count counts the
nights shown as `not final`. Counts read `1 night`, `1 of these nights is not final`, `1 more night not shown`.
Cash, card, tips and receipts in the totals come from POS nights only: when every listed night with income is
imported the segment reads `cash, card and tips not known: imported night totals have bar and door only` (and the
income sum has no `+ other`); when both kinds are listed the receipts segment ends `on the <r> nights with POS
receipts; cash, card and tips not known for the <i> imported nights`. With no started night to compare but
forecasts for nights not started, the forecast segment reads `forecast <sum> over <u> nights not started yet;
nothing to compare yet.` instead of `no forecast to compare.` At most `MONEYTOOL_NAMES_PER_LINE` names are printed per line, then `; and <n> more`.

No answer is longer than 24,000 bytes (`MONEYTOOL_TEXT_BUDGET`). `list_income` measures its trailing lines first,
then writes whole night lines while they fit in the budget less the trailer and 128 bytes; when nights remain it
ends with `<n> more nights not shown; call again with offset <m> to see them.` An offset past the listed nights
shows no night lines and no such line.

## Argument errors

All are `is_error` true, one line, nothing submitted. Checked in this order: arguments not an object
(`arguments: give a JSON object.`), an unknown name (`unknown argument: <name>.`, the name cut to 64 bytes on a
character boundary), then each tool's own:

- `get_night_income`: `give either date or event_id.`; `date: give a night as YYYY-MM-DD between 2000-01-01 and
  2099-12-31.`; `event_id: not a UUID.`; `event_id: no event with this id in the calendar.` (also for an entry
  without a core); `event_id: the event's night is not between 2000-01-01 and 2099-12-31.`
- `list_income`: `from_date: required.`, `to_date: required.`, the night text for either; `to_date: must not be
  before from_date.`; `from_date, to_date: the range holds <n> nights; at most 62.`; `offset: give a whole number
  from 0 to 62.`
- `set_night_forecast`: `date: required.`, the night text, `expected: required.`, then for each of `expected`,
  `low`, `high`, `bar`, `door`: `<arg>: give euro as a number from 0 to 1000000 with at most two decimals.` (the
  number text is read exactly: no sign, no exponent, at most two decimals, not a string); then `low: must not be
  above expected.`, `high: must not be below expected.`, `bar, door: together must not be above expected.`

## `set_night_forecast` answers

The stored forecast is copied before the submit; the second line shows the forecast as stored afterwards.

| outcome | first line | `is_error` |
|---|---|---|
| `forecast.set`, none before | `Set.` | false |
| `forecast.set`, one before | `Set; it replaces the forecast made <time> by import\|by hand (expected <e> EUR).` | false |
| no fact | `Unchanged.` | false |
| `forecast.rejected` `OLDER` | `Refused: the stored forecast of <date> was made later (<time>) than this call; nothing changed.` | true |
| `forecast.rejected` `FULL` | `Refused: the forecast table is full (1024 nights); nothing changed.` | true |
| `forecast.rejected`, other | `Refused: the forecast is not valid (reason <code>); nothing changed.` | true |
| `club_submit` not OK | `Not set: the change could not be recorded.` (no second line) | true |

## Layout

- `moneytool.h`: the public contract (fixed). `src/moneytool_impl.h`: internal declarations.
- `src/moneytool.c`: descriptions, schemas, the tool table, `bind`. `src/moneytool_text.c`: amounts, percent,
  dates, times, names. `src/moneytool_args.c`: argument reading. `src/moneytool_night.c`: the night view, forecast
  and difference text. `src/moneytool_get.c`: `get_night_income`. `src/moneytool_range.c`, `src/moneytool_list.c`,
  `src/moneytool_line.c`: `list_income`. `src/moneytool_set.c`: `set_night_forecast`.
- `tests/mtfx.c`: a `hub` over `cal_module`, `sales_module` and `forecast_module`, filled by submitting their own
  commands, with the toolset bound to the hub's slices and sink; tools are called through their `mcp_tool_t`
  function with JSON arguments. `tests/mtweek.c`: an invented week (the examples of `money.md`). One test binary
  per area (`get`, `list`, `set`, `text`, `args`) compares whole texts. `tests/moneytool_fuzz.c` (`c_fuzz`) drives
  all three tools with arbitrary or templated JSON at four clock values and checks that every call succeeds and
  writes valid UTF-8 lines within the budget.
