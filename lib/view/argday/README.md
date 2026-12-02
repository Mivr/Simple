# argday: day, month and clock readers for an `ask` module

`argday` holds the format readers for calendar days, months and times of day that today's tool modules accept
(ruling K, `plan/wave5/host.md` section 4.9, rules 1 to 4, 20 and 21 of `plan/wave5/arguments.md` section 3.3).
Each reader has the shape `args_rc <reader>(args_reader *reader, const args_field *field, <value> *value)` and
follows `lib/view/args`: it starts with `args_string` (presence, `missing`, `wrong` for any JSON type but a
string, `null` included), does nothing once the reader is failing, writes nothing when it passes and leaves the
value as it was when it does not. A NULL reader, field, field name or value pointer fails with no text.

The module is pure: no writable static data, no I/O, no allocation. Days and months are parsed by
`lib/fmt/eutime` (`eutime_day_from_text`, `eutime_month_from_text`), as today's helpers do; the readers only
compare the result with constant bounds and with `reader->today`. Clock texts are read byte by byte after the
length check; the largest value, 99 × 60 + 59, fits `uint16_t`.

| Reader | Rule | Accepts (the decoded JSON string, exactly, no trim) | Range | Value | Texts | Used by (today's helper) |
|---|---|---|---|---|---|---|
| `argday_day_1970` | 1 | 10 bytes `YYYY-MM-DD`, digits and dashes, a real calendar day | 1970-01-01 to 2199-12-31 | `int32_t` days since 1970-01-01, 0 to 84005 | `bad` (or `wrong`) for any other string | calendar find (`day_of`), reservations list and book (`resvtool_arg_date`), shifts (`shifttool_read_date`) |
| `argday_day_2000` | 2 | as rule 1 | 2000-01-01 to 2099-12-31 | days, 10957 to 47481 | `bad` (or `wrong`) | money (`moneytool_arg_night`), notifications (`alerttool_arg_date`), cash (`ledgertool` `night_from`), bank (`banktool_arg_date`), invoices (`invtool_day_of`), books (`booktool_arg_day`), monthend (`closetool_arg_day`), labour (`labourtool_arg_day`) |
| `argday_month` | 3 | 7 bytes `YYYY-MM`, month 01 to 12 | 2000-01 to 2099-12 | `int32_t` day of the month's first day, 10957 to 47451 | `bad` (or `wrong`) | books (`booktool_arg_month`), labour (`labourtool_arg_month`) |
| `argday_month_started` | 4 | as rule 3, and not after the month of `reader->today` | 2000-01 to the month of today | as rule 3 | `wrong` for a wrong type and for a string outside rule 3; `bad` (or `wrong`) for a month that has not started | monthend (`closetool_arg_month`) |
| `argday_clock_hm` | 20 | 5 bytes `HH:MM`, digits and a colon, hour 00 to 23, minute 00 to 59 | 00:00 to 23:59 | `uint16_t` minutes, 0 to 1439 | `bad` (or `wrong`) | shifts `start_time`, `end_time` (`hm_of`) |
| `argday_arrival` | 21 | 5 bytes `HH:MM`, hour 00 to 99, minute 00 to 59 | 00:00 to 99:59 | `uint16_t` minutes, 0 to 5999 | `bad` (or `wrong`) | reservations `arrival` (`clock_minutes`); the ask refuses a value above 1439 later with its own text |

Texts are the ask module's constants in `args_field`: today one text covers the wrong type and the wrong
spelling in every copy, so an ask sets only `wrong` (and `bad` for rule 4's "has started"). `missing` is the
text for an absent member (reservations and shifts use the format's text, the others `<name>: required.`);
NULL makes the member optional. A module that ends failures with `\n` adds it in its view.

## Today and the clock

`argday_month_started` compares the month with `eutime_month_first(reader->today)`, as `closetool` compares with
`eutime_month_first(eutime_local_day(now))`. `args_open` leaves `today` at 0; a day outside 2000-01-01 to
2099-12-31 (0, negative, `INT32_MIN`, after 2099) has no month for `eutime`, so every month fails with the
`bad` text, exactly as `closetool_arg_month` answers with such a clock. Today's hub never runs a tool when its
clock read fails (it answers 503 before the tool, `serve.c`), and the edge keeps that answer for a step with
unknown time (host D21); an ask that still meets an unknown time gets the "has started" refusal, never a pass.

## Not in the readers

- The empty string that `invtool` (correct, clearing a date) and `closetool_arg_day(..., empty_ok)` accept as
  "clear" is refused by `argday_day_2000`. Those asks check `args_value` for `""` before calling the reader.
- Clock windows and cross-field rules (cash write night, bank due and paid windows, range order and length,
  defaults from the clock) carry texts with values or depend on other fields; they stay in the ask.

## Proof

- `tests/argday_day_test.c`, `argday_month_test.c`, `argday_clock_test.c`: every day of 1970 to 2199, every
  month of 2000 to 2099 and every `DD:DD` read back; one past each end; impossible days; other spellings, bytes
  that are not digits, escapes, NUL, full-width digits; every other JSON type; the texts of today's modules.
  The rule pairs that differ are shown on the inputs that split them: `1999-12-31` (rules 1 and 2), a future
  month (rules 3 and 4), `24:00` (rules 20 and 21).
- `tests/argday_order_test.c`: the `args` conventions (first failure wins, NULL arguments).
- `tests/argday_fuzz.c`: arbitrary tails, arbitrary string values (escaped and raw), date-alphabet strings and
  shaped `YYYY-MM-DD`, `YYYY-MM`, `HH:MM` values, with any `today`; every accepted value must print back to the
  exact input, lie in its range, and a failure must write exactly one field text.
