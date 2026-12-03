# money.view_money

The view module of Money's `money` tool group (`plan/wave5/port.md` 4.1, 4.5 and the T643f row of 11.4; `plan/wave5/host.md`
5.2 to 5.4 its shape): it turns the one closing record `money.answered_money` into the bytes a client gets, as one `call.reply`
of rows (`lib/view/rows`), with every reply text of the old `moneytool` (`systems/club/money/moneytool`). It is built against what
`ask_money` (T643d) and `forecast` (T643b) put in `money.answered_money` (`plan/wave5/decisions.md`, notes from T643d).

| Part | Content |
|---|---|
| module name | `money.view_money`; descriptor `view_money_module` (`src/view_money_glue.c`) |
| handles | `money.answered_money` (`MONEY_ANSWERED_MONEY`, with its tail: the argument error text or the internal-failure text) |
| emits | `call.reply` (`MONEY_CALL_REPLY`), exactly one per answer, `conn` the answer's `call.ticket.conn` |
| reads | `money.sales_shared` (`money_sales_shared_sales`: nights, the taken-in mark), `money.venue` (`money_venue_venue`: the calendar's events), `money.forecast` (`forecast_nights`) |
| state, selector, scratch | none; the module is pure |

The tool is `call.ticket.tool`: 0 `get_night_income`, 1 `list_income`, 2 `set_night_forecast` (`VIEW_MONEY_TOOL_*`, the rows of
`money_table`). "Now" is the call's admission time, `head->time_us` of the answer in whole seconds (D11, 4.10: the old tool read it
from the call). An unknown time (`INT64_MIN`) counts as the epoch, as `calendar.view` does. The module reads the three selectors
as the answer's own fold left them: the forecast a `set_night_forecast` call stored is already in `money.forecast` (the answer is
emitted last, 4.1).

## Texts, by outcome

| Outcome | Tool | Text | `is_error` |
|---|---|---|---|
| `READ` (1), `night` in 2000-01-01 to 2099-12-31 | 0 | the night: state line, events line, income lines, notes, forecast lines, the table warning (below) | 0 |
| `READ`, `first_night` to `last_night` (1 to 62 nights in the same dates), `offset` 0 to 62 | 1 | the head line, the night lines, the totals, `Tips:` line, the `more nights` line (below) | 0 |
| `CHANGED` (2) | 2 | `Set.\n`, or with `replaced` `Set; it replaces the forecast made <time> by hand\|import (expected <e> EUR).\n`, then the stored forecast line | 0 |
| `UNCHANGED` (3) | 2 | `Unchanged.\n`, then the stored forecast line | 0 |
| `REFUSED` (4), reason 4 | 2 | `Refused: the stored forecast of <date> was made later (<time>) than this call; nothing changed.\n`, then the stored forecast line | 1 |
| reason 5 | 2 | `Refused: the forecast table is full (1024 nights); nothing changed.\n`, then the stored forecast line | 1 |
| any other reason | 2 | `Refused: the forecast is not valid (reason <code>); nothing changed.\n`, then the stored forecast line | 1 |
| `BAD_ARGUMENTS` (5) | any of 0 to 2 | the tail as it is and `\n` (`moneytool_fail`) | 1 |
| `BROKEN` (6) and every combination below | any | `the money data is not available.\n` | 1 |

The stored forecast line is `Forecast for night <date> (<weekday>): <forecast>, gross (VAT included).\n`, or `Forecast for night
<date> (<weekday>): none.\n`; `<forecast>` is `<expected> EUR[ (low .., high ..; bar .., door ..)], made <time> by hand|import`
(a source other than hand is "import"). Times are local (`MONEY_VENUE_UTC_OFFSET_S` with summer time, `lib/fmt/eutime`) as
`YYYY-MM-DD HH:MM`, clamped to 1970-01-01 to 2199-12-31; a night in a set answer is printed clamped to the same dates.

The night (`get_night_income`) and the lines of `list_income` are the texts of the old module, in its order: the first state
that applies is imported (source totals), final (the totals source or the taken-in mark at or past the night's end) with or
without a record, not started (now before the start and no record), nothing taken in (mark 0), running. The events of a night are
the calendar events with a core (brand not 0) whose nights overlap it, by start then id, at most 8 (`money_venue_events_between`);
a cancelled event (status 3) gets `, cancelled`, an empty name is `(no name)`, a name ends at its first NUL. A list holds the nights
with a record, a forecast or an event; its text stops before 24,000 bytes less 128 and the trailer (`rows_restore`, as `list_reservations`),
and the closing line is `<n> more night[s] not shown; call again with offset <m> to see them.\n`.

User texts (event names, the argument error text) are written with `rows_text`: every byte as it is (D43; `moneytool` wrote the
bytes raw). `user_texts_are_written_as_moneytool_wrote_them` checks every byte value 1 to 255 in a name, in both tools;
`an_argument_text_keeps_every_byte_value` every byte 0 to 255 in a tail.

What is broken (the last row): a `text_bytes` unlike the tail's length; a tool above 2 (a `BROKEN` answer of tool 11 or more, which
`ask_money` gives, is among them); a `READ` for a tool but 0 and 1; `CHANGED`, `UNCHANGED` and `REFUSED` for a tool but 2; an
outcome of 0 or above 6; a `READ` of tool 0 with a night outside 2000-01-01 to 2099-12-31, or of tool 1 with a first or last night
outside them, a last night before the first, more than 62 nights or an offset above 62; a missing selector. These come only from a
stored record (ruling T3), and a reply is still given so the call ends. The tail of `BROKEN` is ignored (it is the same text).

## Values from state (T1, D41)

Every sum and difference of a stored amount saturates at `INT64_MAX` and `INT64_MIN` (`view_money_add`, `view_money_subtract`): the
income of a night, the paid amount, the totals of a range, the difference to expected. Counts of receipts and voids are summed in 64
bits. A percent is `difference * 100 / expected` to one decimal, rounded half away from zero, as `moneytool_put_percent`; when
`expected` is above 2^53 - 1 both are halved until it is not (the old product `rest * 1000` wrapped there; for amounts below 2^53
cents, 9e13 euro, the text is the old one), and a quotient above 1.8e16 prints `UINT64_MAX / 100` tenths as the old guard did.
The stored counts of the nights and of the forecasts are read as `min(count, table)` by the selectors' own functions; `source`
bytes other than 0, 1 and 2 are treated as the old `else` branches did (a night line with receipt figures, in neither the imported
nor the POS count); `has` bits other than the four parts are ignored, a forecast source other than hand is "import"; an event's
status other than 3 is not cancelled; a time is clamped before any date is formed; a night or a range of an answer is checked
before any state is read. No test needs `refold_gives_the_same_state` or `stored_fold_outside_the_array...`: the module has no fold.

## Files

| File | Content |
|---|---|
| `view_money.h` | shapes, keys, limits, the descriptor |
| `src/view_money_on.c` | the handler and the plan (which text, error or not, broken) |
| `src/view_money_get.c` | `get_night_income`: the night |
| `src/view_money_list.c`, `src/view_money_line.c` | `list_income`: totals, trailer, budget, the night lines |
| `src/view_money_set.c` | `set_night_forecast`: the answers |
| `src/view_money_night.c` | the view of one night, the forecast text, the differences |
| `src/view_money_text.c` | saturating sums, amounts, percent, dates, local times, uuids, event names |
| `src/view_money_reply.c` | the argument and unavailable replies |
| `src/view_money_glue.h`, `src/view_money_glue.c` | the glue of `runtime.md` 5.2: thunk, handler row, read rows, descriptor, emit function, accessors |
| `tests/view_money_bench.c`, `.h` | the bench: Money's catalog and foreign catalog with this module, `forecast` (for its selector) and the real `money.venue` and `money.sales_shared` as shared instances on the kit; the three states staged as structs and published as presets before each delivery; a direct harness for what the kit cannot deliver (a missing selector) |
| `tests/view_money_get_test.c`, `_text_test.c` | the reply cases of `moneytool_get_test.c` and `moneytool_text_test.c` |
| `tests/view_money_list_test.c` | the cases of `moneytool_list_test.c` |
| `tests/view_money_set_test.c` | the reply cases of `moneytool_set_test.c` |
| `tests/view_money_reply_test.c`, `_stored_test.c`, `_user_test.c` | one reply per answer, argument and broken texts, every combination, call time, descriptor; stored extremes; user texts byte for byte |
| `tests/view_money_model*.c`, `.h`, `tests/view_money_fuzz.c` | the model in plain C written from `moneytool` (its own scans of the three tables, its own text code) and the fuzz target |

## Old cases (D24)

`moneytool_get_test.c`, 15: fourteen keep their names in `view_money_get_test.c`; `event_id_and_date_give_the_same_night` is
`ask_money`'s (`ask_money_read_test.c`; the text of an `event_id` and of a `date` answer is the same function here); a new
`a_draft_event_is_not_an_event_of_the_night`. `moneytool_text_test.c`, 5, and `moneytool_list_test.c`, 9: all keep their names in
`view_money_text_test.c` and `view_money_list_test.c`, except that `sixty_two_nights_are_accepted_and_sixty_three_refused` is
`sixty_two_nights_are_listed_and_sixty_three_answer_broken` here (the refusal text is `ask_money`'s; a stored 63-night answer is
broken); the long-range budget case reads the old figures from staged nights (a night per receipt, five events per night, a
forecast). `moneytool_set_test.c`, 14: the eleven replies are in `view_money_set_test.c` under their old names (the state each
case needs is the forecast table and the answer's replaced fields, which `forecast` fills); `euro_amounts_parse_exactly_from_the_number_text`,
`bad_euro_amounts_are_argument_errors` and `parts_must_agree_with_expected` are `ask_money`'s;
`a_failed_submit_is_not_set_and_changes_nothing` and its text `Not set: the change could not be recorded.` have no counterpart
(D8: a refused step drops every output). `moneytool_args_test.c` is `ask_money`'s. `moneytool_fuzz.c` is replaced by
`view_money_fuzz.c`. The bind cases (`bind_*`) are the missing-selector rows of `a_missing_selector_is_broken`.

## Fuzz

`view_money_fuzz` stages up to 12 night records (any source byte, extreme amounts, counts up to `UINT32_MAX`), up to 12 forecasts
(any `has` byte, any source, extreme amounts and times), up to 12 calendar events (repeated ids, brand 0, 255, status 255, names with
control bytes and without a terminator, ends before the start and at `INT64_MAX`) and one in a far slot, a taken-in mark and a call
time from the extremes, and an answer of any tool, outcome and fields with a tail that sometimes disagrees with `text_bytes`; the
reply is compared byte for byte with the model's text. Most inputs call the handler directly with the staged states; one in 64
goes through the kit (publish, deliver, output). The model does not call the module under test. The stored tables are staged
sorted and unique with `n_nights` equal to their count (the shared selectors' own tests cover counts past the table, and
`stored_counts_past_the_tables_are_read_as_the_tables` here).
