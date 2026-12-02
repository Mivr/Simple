# argnum: the amount and number readers of an `ask` module

`argnum` reads amounts of money, a VAT rate and daily working hours from a tool call's arguments (ruling K,
`plan/wave5/host.md` section 4.9): one reader per accepted-value rule 8 to 12, 47 and 48 of `plan/wave5/arguments.md`
section 3.3, each accepting exactly what today's helper accepts. It is built on `lib/view/args` and follows its
conventions: every reader has the shape `args_rc <reader>(args_reader *reader, const args_field *field, <value>
*value)`, starts with `args_presence`, does nothing and returns `ARGS_FAILED` once the reader is failing, writes no
text when it passes, leaves the value as it was on `ARGS_ABSENT` and `ARGS_FAILED`, and fails with no text for a NULL
reader, field, field name or value pointer.

The module is pure: no writable static data, no I/O, no allocation, no floating point. Files: `src/argnum_common.c`
(member, type, range, refusal), `src/argnum_digits.c` (the decimal text), `src/argnum_euro.c` (rules 8 to 12),
`src/argnum_rates.c` (rules 47 and 48).

## The text that is read

No reader converts through a `double`, and none of today's helpers does. A JSON number is read from its text as it
stands in the arguments (`json_number_text`, kept verbatim by `lib/fmt/jdom` and by `json_write`), so `12.10` is the
text `12.10`, `1e2` is refused because of its `e`, and `0.1` is ten cents. A JSON string is read after JSON decoding
(`"6.50"` is `6.50`), as today. JSON forbids leading zeros and a leading `+` in a number, so for numbers the
digit limits below only bind before the range when the range is wider than the digits.

The decimal text shared by rules 8 to 12 and 48: 1 to N unit digits `0`-`9`, then optionally `.` and 1 or 2 digits,
then the end. One decimal is tenths (`1.5` is 150 cents). Refused: an empty text, a decimal point without digits on
either side, 3 or more decimals, an exponent, a comma, a sign (except the `-` of rules 10 and 11), a space anywhere,
any other byte. The value is `units * 100 + hundredths` in 64-bit integers: at most 12 unit digits are read, so the
largest value, 99999999999999, cannot overflow, and a longer digit run is refused after N + 1 digits.

## Readers

| Rule | Reader | JSON types | Accepts | Range (`low`..`high`) | Returns | Families (today's helper) |
|---|---|---|---|---|---|---|
| 8 | `argnum_euro_7` | number | 1 to 7 unit digits, no sign | cents, from the field | `int64_t` cents | money set_forecast `expected`, `low`, `high`, `bar`, `door` (`moneytool_args.c` `cents_from_number`, 0..100000000); cash add `amount` (1..2000000), count `coins`, `total` (0..10000000) (`ledgertool_args.c` `cents_from_number`) |
| 9 | `argnum_euro_9` | number | 1 to 9 unit digits, no sign | cents, from the field | `int64_t` cents | bank request_payment `amount` (`banktool_cents_from_number`, 1..10000000) |
| 10 | `argnum_amount_12` | number | optional `-`, then 1 to 12 unit digits | cents, from the field | `int64_t` cents, signed | invoices submit_reading and correct `net`, `vat`, `gross` (`invtool_cents_of`, -100000000..100000000) |
| 11 | `argnum_cents_9` | number | optional `-`, then 1 to 9 unit digits | cents, from the field | `int64_t` cents, signed | books set_account `opening`, submit_statement balances, submit_lines `amount` and `balance_after`, match `amounts` values (`booktool_cents`); monthend submit_fiscal_report `figures` amounts (`closetool_cents`) |
| 12 | `argnum_pos_price` | number or string | 1 to 4 unit digits, no sign; leading zeros allowed in a string (`"0006.50"`, but not `"00006"`) | cents, from the field | `int64_t` cents | pos add_product, update_product `price_eur` (`postool_parse_price_eur`, 0..100000) |
| 47 | `argnum_vat_rate` | string | exactly `D.DD` or `DD.DD`: 4 or 5 bytes, `.` third from the end, digits elsewhere | hundredths, from the field | `uint16_t` hundredths, at most 9999 | monthend submit_fiscal_report `figures.rate_a` to `rate_g` (`closetool_figures.c` `rate_of`, 0..2500) |
| 48 | `argnum_daily_hours` | number | 1 unit digit, optionally `.` and 1 or 2 digits, a whole number of quarter hours | quarters, from the field | `uint16_t` quarters, at most 39 | labour set_contract `daily_hours` (`labourtool_contract_args.c` `hundredths_of`, `read_daily`: 4..32 quarters, that is 1 to 8 hours) |

Signed readers bound the signed value: today's `abs <= max` is `low = -max, high = max`, and `-0` reads as 0. The
range always applies, as in `args_u64`: a field with `low` and `high` left at 0 takes only 0.

## Texts

The field carries the `ask`'s constant texts: `missing` (NULL: optional), `wrong` for a JSON type the rule does not
take (`null` included), `bad` for a value outside the format or the range (`wrong` when NULL). Every copy today
answers one text for all three cases, which the ask builds from its own name and bounds, so an ask sets `wrong` (and
`missing`) only: money `expected: give euro as a number from 0 to 1000000 with at most two decimals.`, bank
`amount: give euro from 0.01 to 100000 with at most two decimals.`, pos `price_eur must be euro with at most two
decimals, from 0 to 1000, for example 6.50`, monthend `figures.rate_b: give a percent from 0.00 to 25.00 with two
decimals.`, labour `daily_hours: give hours from 1 to 8 in quarter hours.`. A module that ends failures with `\n`
adds it in its view.

## What the ask keeps

- Cross-field and extra rules with their own texts: books' line `amount` not 0 (`booktool_line_args.c`), match
  amounts above 0, money's `low <= expected` and `bar + door <= expected`, the labour hours per contract kind, pos'
  one of `price_eur` and `price_cents` (rule 6, `args_u64`).
- A member of a nested object (monthend `figures`, books `amounts`) is read through a reader whose `root` is that
  object: `args_reader inner = {.root = args_value(reader, "figures"), .arena = reader->arena, .text =
  reader->text};` then the ask fails its own reader when `inner` fails. The text goes to the same buffer.
- Minutes from quarters (`quarters * 15`, equal to today's `hundredths * 60 / 100` for every accepted value).

## Copies that differ

Each copy is its own reader, and the tests show an input the two treat differently: `12345678` (rule 8 refuses, rule
9 reads), `1234567890` (rule 10 reads, rule 11 refuses), `-1` (rules 10 and 11 read, rules 8 and 9 refuse), `"6.50"`
and `12345` (rule 12 reads the string and refuses five digits; rule 8 the other way round). Money's and cash's copies
of rule 8, and books' and monthend's copies of rule 11, accept the same set and differ only in their range.

## Proof

- `tests/argnum_euro_test.c`, `argnum_signed_test.c`, `argnum_price_test.c`, `argnum_rates_test.c`: today's tests'
  inputs and texts per rule, every price from 0.00 to 1000.00 as number and string, every rate in both spellings,
  every quarter hour in every spelling, the copies that differ, and a nested member.
- `tests/argnum_limits_test.c`: every unit digit count up to one past each limit, every decimal count up to one past
  two, the largest values without overflow, a 400-digit number, inclusive range ends.
- `tests/argnum_order_test.c`: the `args` conventions.
- `tests/argnum_fuzz.c`: arbitrary tails and seeded values with random fields; a pass writes nothing and lies in the
  field's range and the rule's largest value; a failure leaves the value untouched.
- Outside the commit (it links `systems/club`): each reader was compared with today's helper on 1,072,841 generated
  inputs (number shapes of 0 to 22 digits, 0 to 4 decimals, signs and exponents; every cent from 0 to 3000.00 and
  near each range end in every spelling; every string of up to 5 bytes over `0125.9,-+ ea` and of 6 bytes over
  `025.- `; other JSON types and escapes), with zero differences in result, value and text.
