# euro

The fixed-rate conversion of an amount in cents to euro cents: euro amounts pass through, Bulgarian lev amounts are
converted at the official rate, any other currency is refused. Pure: no clock, no I/O, no allocation, no state.

Contract: `plan/wave5/port.md` D15 and the T641a row. This module is the former `invoices_to_euro` of
`systems/club/invoices/invoices`.

**It must stay equal to `invoices_to_euro`, input for input, until the old Money modules are deleted (T698a).**
`euro_differential_test` and `euro_differential_fuzz` feed the same inputs to both and compare every answer. They are
the only targets here that depend on `systems/club`; delete them with the old function.

## Contract

| Function | Result | Tests |
|---|---|---|
| `euro_from_cents(cents, currency, &euro_cents)` | false and nothing written when `euro_cents` is NULL; otherwise `*euro_cents` is set to 0 first. Currency 978 (`EURO_CURRENCY_EUR`): true and `*euro_cents = cents`, any value. Currency 975 (`EURO_CURRENCY_BGN`): true and the amount times 100000 plus half the rate, divided by 195583, with the sign of `cents` (halves round away from zero), when `cents` is within plus or minus `euro_input_max()`; false and 0 beyond. Any other code: false and 0 | `euro_convert_test`, `euro_limits_test` |
| `euro_input_max()` | the largest lev amount that converts: `(INT64_MAX - 195583 / 2) / 100000`, so the multiplication cannot overflow | `euro_limits_test` |

## Tests

| Target | Proves |
|---|---|
| `euro_convert_test` | the old case `euro_amounts_convert_bgn_at_the_fixed_rate` by name (its refusal checks split into `other_currencies_and_a_missing_slot_are_refused`, the check limit is 10), the constants, rounding, the extremes |
| `euro_limits_test` | the range limit, the answer left at zero on refusal, every other currency code refused |
| `euro_differential_test` | equal answers to `invoices_to_euro` over a sweep, a stride, the edges and every currency code |
| `euro_differential_fuzz` | equal answers to `invoices_to_euro` on arbitrary amounts and currency codes |
