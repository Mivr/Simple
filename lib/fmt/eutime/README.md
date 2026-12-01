# eutime: local calendar under the EU summer-time rule

Converts between UTC seconds and the local calendar of a place that follows the European Union summer-time rule,
given the place's standard offset from UTC in seconds (`base_offset_s`, for example `7200` or `0`). No time-zone
database, no libc time functions, pure integer arithmetic, no state. Valid for the years 1970 to 2199.

A day is a count of days since 1970-01-01 (`int32_t`); day 0 is 1970-01-01 and day 84005 is 2199-12-31.

## Contract

| Function | Result | Tests |
|---|---|---|
| `eutime_offset_s(utc, base)` | `base + 3600` from 01:00 UTC on the last Sunday of March until (not including) 01:00 UTC on the last Sunday of October, `base` otherwise | `offset_test` |
| `eutime_local_day(utc, base)` | the local calendar date at that instant | `local_test` |
| `eutime_night(utc, base)` | the local date of the local wall time minus 12 hours: a night runs from local noon (`EUTIME_NIGHT_STARTS_AT_S`, 43200) to the next local noon and is named by the date it starts on | `night_test` |
| `eutime_night_start_utc(night, base)` | the UTC instant of local noon on that date; `eutime_night` of it is `night`, one second earlier is `night - 1` | `night_test` |
| `eutime_local_to_utc(day, second_of_day, base)` | the UTC instant of that local wall time | `local_test` |
| `eutime_day_from_text(text, &day)` | true and `*day` set for exactly `YYYY-MM-DD` | `text_test` |
| `eutime_day_to_text(day, out, cap)` | writes 10 bytes, no NUL, returns 10 | `text_test` |
| `eutime_month_first(day)` | the first day of the month that contains `day` | `month_test` |
| `eutime_month_next(month_first)` | the first day of the following month | `month_test` |
| `eutime_month_days(month_first)` | the number of days in the month, 28 to 31 | `month_test` |
| `eutime_weekday(day)` | 0 Monday, 1 Tuesday .. 6 Sunday | `week_test` |
| `eutime_week_monday(day)` | the Monday on or before `day`, at most 6 days earlier | `week_test` |
| `eutime_month_from_text(text, &month_first)` | true and `*month_first` set for exactly `YYYY-MM` | `month_text_test` |
| `eutime_month_to_text(month_first, out, cap)` | writes 7 bytes `YYYY-MM`, no NUL, returns 7 | `month_text_test` |

`eutime_local_to_utc`:

- a wall time that does not exist (the skipped hour in March) gives the instant as if standard time applied, so
  in a `7200` place both 03:00 and 04:00 on that Sunday give the switch instant;
- a wall time that occurs twice (the repeated hour in October) gives the first, summer-time, occurrence;
- `second_of_day` outside `0 .. 86399` is allowed and simply adds to the day.

A night is 23 hours long when it contains the March switch and 25 hours when it contains the October switch.

## Months and weeks

The month and week functions take local days of the years 2000 to 2099 only: day 10957 (2000-01-01) to day 47481
(2099-12-31). A day outside that range gives 0 from all five, and `eutime_weekday` of such a day is therefore 0
like a Monday: check the range first where it matters.

- `eutime_month_next` and `eutime_month_days` accept any day of the month, not only its first day, and answer for
  the month that contains it.
- Results may fall just outside the range: `eutime_month_next` of December 2099 is 47482 (2100-01-01), and
  `eutime_week_monday` of 2000-01-01 or 2000-01-02 is 10952 (1999-12-27). Both are ordinary eutime days.
- A month is a calendar month of local days; a week runs Monday to Sunday.
- `eutime_month_from_text` accepts exactly 7 bytes `YYYY-MM`: ASCII digits, `-` at offset 4, month 01 to 12,
  year 2000 to 2099. Anything else (other length, sign, space, other separator, month 00 or 13, 1999-12,
  2100-01, a NULL `month_first` or a NULL text pointer) returns false and leaves `*month_first` untouched. It
  reads only `text.len` bytes.
- `eutime_month_to_text` writes the month of any day in the range, so a mid-month day prints its month. It
  returns 0 and writes nothing when `out` is NULL, `cap < 7`, or the day is outside the range.

## Text

`eutime_day_from_text` accepts exactly 10 bytes `YYYY-MM-DD`: ASCII digits, `-` at offsets 4 and 7, a real
Gregorian date, year 1970 to 2199. Anything else (other length, sign, space, other separator, 2100-02-29, a
month 13, a day 31 of April, a NULL `day` or a NULL text pointer) returns false and leaves `*day` untouched. It
reads only `text.len` bytes.

`eutime_day_to_text` returns 0 and writes nothing when `out` is NULL, `cap < 10`, or the day is outside 0 to
84005.

## Outside the contract

The results below are defined and tested so that no input crashes or overflows; they are not calendar answers.

- `utc` below 0 counts as 0, and `utc` after 2199-12-31 23:59:59 UTC counts as that last second. So the first
  hours of 1970 belong to night -1, and in a place east of UTC the last hours of 2199 have local day 84006.
- A day below 0 counts as day 0 and a day above 84005 counts as day 84005 (`eutime_local_to_utc`,
  `eutime_night_start_utc`). The returned instant is not clamped: day 0 at 00:00 in a `7200` place is `-7200`.
- `base_offset_s` is clamped to `-64800 .. 64800` (18 hours).

## Layout

- `eutime.h`: the public interface.
- `src/eutime.c`: civil-date arithmetic (days from and to year, month, day), the summer window, the conversions,
  the text form, months and weeks.
- `tests/`: one test binary per area; `eufx.c` holds helpers shared by the time tests. Expected switch instants
  for 1970, 2000, 2018 (last Sunday 25 March), 2024 (31 March), 2026, 2029, 2100 (31 October) and 2199 are
  literal UTC seconds computed independently; the rule was also cross-checked against the tz database for
  `Europe/Sofia` and `Europe/London` from 1997 to 2199.
