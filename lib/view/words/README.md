# words: the reply formatters every view shares

`words` writes the small values of a reply (a date, a month, a local time, a clock, an amount in euro, an amount with
its currency, a count with its noun, hours and minutes, a UUID) through the `rows` builder (`lib/view/rows`), or as
bytes into a caller's buffer for the argument modules that still write a `core_buf_t`. It is ruling BU2 of
`plan/wave5/rulings.md` (task T701a): before it, about twenty view packages of Venue, Money, Outside and Front each
carried a private copy of these functions.

The module is pure: no writable static data, no I/O, no allocation. It depends on `lib/view/rows`,
`lib/fmt/eutime` (the calendar) and `lib/fmt/euro` (the fixed lev rate). It is generic: no system's catalog,
selector or constant. The caller gives the `key` of every value cell, the base offset of the venue's time zone and
the noun of a count (`words_noun`, two strings). A NULL noun or noun word writes nothing for the word.

## Functions and the old tools they serve

Every row was proven equal, byte for byte of the rendered text, to the private copies it replaced, by the
`words_copies_*` tests (below). "Old tools" are the tools of `systems/club` that printed this form.

| Function | Prints | Holds | Replaces | Old tools |
|---|---|---|---|---|
| `words_put_date`, `words_date_text` | `YYYY-MM-DD` of a day number | day to 0 .. 84005 (1970-01-01 .. 2199-12-31) | `view_lines`, `view_match`, `view_status`, `view_card`, `view_cash_books`, `view_cash_write`, `view_money`, `view_records`, `view_shifts` (`put_day`), `view_report`, `notify_view`, `invoices_lines`, `calendar_view` (`put_day`), `feedback_view` (date of an instant), `ask_cash`, `bank_ask` (`put_day`) | alerttool, banktool, booktool, closetool, invtool, labourtool, ledgertool, moneytool, reqtool |
| `words_put_month`, `words_month_text` | `YYYY-MM` of the month holding the held day; empty outside 2000 .. 2099 | as the date | `view_lines`, `view_match`, `view_status`, `view_records`, `view_report`, `notify_view` (`put_month_text`), `ask_labour` | booktool, closetool, labourtool |
| `words_put_time`, `words_time_text` | `YYYY-MM-DD HH:MM`, local, EU summer time | the instant to the base's first local second of 1970 .. its last local second of 2199 | `view_cash_books`, `view_card`, `view_cash_write` and `view_money` (`put_local_time`), `invoices_lines`, `notify_view`, `feedback_view`, `reservations_view`, `sync_view`, `ask_cash` (`put_local_time`) | alerttool, banktool, invtool, reqtool, resvtool, synctool |
| `words_put_clock`, `words_clock_text` | `HH:MM`, local | the instant to 0 .. 7258118399 (the last UTC second of 2199) | `view_status`, `view_records`, `view_report`, `view_shifts` (`put_hm`) | closetool, labourtool, shifttool |
| `words_put_hours_minutes` | `[-]H:MM` of a signed number of minutes | none | `view_records` and `view_report` (`put_hm`) | labourtool, shifttool |
| `words_put_count` | `N noun`: the noun's `one` for exactly 1, else `many` | none | every `_put_count` of the packages above, `view_products`, `view_categories`, `reservations_view`, `calendar_view`, `feedback_view` | the thirteen tools with a `_put_count` |
| `words_put_euro` | `C EUR` (`rows_cents` and ` EUR`) | none | `_put_euro` of `view_lines`, `view_match`, `view_status`, `invoices_lines`; `view_card_put_eur`; `notify_view_put_cents`; `_put_price` of `view_products`, `view_categories` | closetool (`put_eur`), banktool, postool, alerttool |
| `words_put_signed` | `+C` from zero up, `-C` below | none | `view_cash_books_put_signed`, `view_cash_write_put_signed`, `view_money_put_signed_cents` | ledgertool, moneytool |
| `words_put_code`, `words_currency_code` | the ISO code of 13 currencies, else `currency N` | none | `put_code` of `view_lines`, `view_match`; `invoices_lines_currency_code` | booktool |
| `words_put_sum` | `C CODE` | none | `view_lines_put_sum` | booktool |
| `words_put_money` | `C CODE`, then ` (E EUR)` for another currency with a euro value, or ` (no euro value)` | none | `put_money` of `view_lines`, `view_match` | booktool (`booktool_put_money`) |
| `words_put_money_blank_code` | as `words_put_money`, but an unknown currency's code is left out (`C  (no euro value)`) | none | `view_status_put_money` | closetool (`closetool_put_money`) |
| `words_put_uuid`, `words_uuid_text` | `8-4-4-4-12` lower-case hex of 16 bytes | none | `put_uuid` of `view_money`, `view_shifts`, `reservations_view`, `calendar_view`, `ask_shifts` | banktool, moneytool, resvtool, shifttool |
| `words_cents_text` | `-?D+.DD`, the `rows_cents` form, into a buffer | none | `ask_cash_put_cents` | ledgertool |

The `_text` functions write into `place` and return the bytes written, without a NUL: 0 when `place` is NULL or
`capacity` is below the form's size (`WORDS_DATE_BYTES` 10, `WORDS_MONTH_BYTES` 7, `WORDS_TIME_BYTES` 16,
`WORDS_CLOCK_BYTES` 5, `WORDS_CENTS_BYTES` 24, `WORDS_UUID_BYTES` 36), and for a month outside 2000 .. 2099.

The base offset is held to plus or minus 64,800 seconds, as `eutime` holds it.

## Variants kept separate, and why

- **Money with a currency** has two forms because the old tools printed two: `booktool_put_money` writes
  `currency N` for a code it does not know (`words_put_money`), `closetool_put_money` writes nothing
  (`words_put_money_blank_code`). They agree on every known currency
  (`the_two_money_forms_differ_only_for_an_unknown_currency`).
- **A view's own bound on an instant** stays in the view. The library holds an instant to the widest range any
  copy used; a view that held it lower keeps its bound and passes the held value: `view_cash_books`, `view_card`,
  `view_cash_write`, `view_money`, `invoices_lines`, `notify_view` and `ask_cash` hold at 2199-12-31 00:00 UTC,
  `feedback_view` and `reservations_view` at 7258107599. Their output is the same for every input (proven).
- Not moved, because the copy prints differently from every library form, or there is one copy:
  `reservations_view_put_day`, `reservations_ask_put_day` and `ask_shifts_put_day` (no hold: an empty text for a
  day outside 1970 .. 2199 where every other copy holds it); `view_card_put_money` (` EUR` only for euro, no code
  otherwise); `invoices_lines_put_amount` and `_put_currency` (invtool's form: `(currency not read)`, a three-digit
  number); `view_shifts_put_money` (`EUR C` or `no pay`); `view_shifts_put_minutes`; `view_money_put_percent`;
  `calendar_view_put_clock` (holds the local time, not the instant); `reservations_view_put_arrival`;
  `view_report_put_hour_label`; the weekday names (four tables with different first days and holds).

## Keys and cells

A value cell carries the key the caller gives. A view that wrote a currency code or the `currency N` number under a
second key now writes it under the amount's key; the rendered text is unchanged. Rows are the reply's text form; no
test pins a view's tail bytes.

## Tests

| Target | Proves |
|---|---|
| `words_date_test` | dates and their holds, the cell and key, the text sizes; months and their empty range |
| `words_time_test` | local times across both summer-time switches, the holds at both ends, offsets west of UTC and beyond the eutime limit, the clock and its holds; signed hours and minutes |
| `words_uuid_test` | UUIDs of mixed and extreme bytes, the cell and key, the text size |
| `words_money_test` | cents text, euro, signed, codes, sums, both money forms, counts with and without a noun, the cells' keys |
| `words_copies_date_test`, `words_copies_time_test`, `words_copies_money_test`, `words_copies_number_test` | every replaced copy, kept as a test-local model (`old_<view>_put_...`), against the library as the view now calls it, over generated inputs: edges (0, -1, the holds, `INT32`/`INT64` extremes, the summer-time switches, plural forms), a stride over 1970 .. 2199 and 65,536 random values; every currency code 0 .. 65535 |
| `words_fuzz` | every numeric formatter against a plain-C model (`snprintf` and a civil-from-days model of the calendar): dates, months, times and clocks under arbitrary base offsets, cents, counts, hours and minutes, UUIDs, money in 1,000 currencies, signed and euro amounts |

Repeatable fuzz run (as the mutation script runs it):

```
setarch -R <words_fuzz__bin> -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048
```

`tests/mutate.sh` applies each mutant of the sources in turn and requires that a directed test fails and that the
repeatable fuzz run fails; it prints one line per mutant and `SURVIVORS n`.
