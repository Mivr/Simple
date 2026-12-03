# money.ask_money

The argument module of Money's three money tools (`plan/wave5/port.md` 4.1, 4.5 and the T643d row of 11.4;
`plan/wave5/host.md` 5.1 its shape; `plan/wave5/arguments.md` "money" its order and texts). It reads the raw arguments
of a `call.asked` with `lib/view/args`, `argday`, `argnum` and `argtext` in the order and with the texts of the old
`moneytool` (`systems/club/money/moneytool`), looks up what the old tool looked up before it answered (the event of an
`event_id` in Money's copy of the calendar), and turns the call into the typed request `money.forecast_put` or the
closing `money.answered_money`. It replaces the argument half of `moneytool`; the replies are `view_money`'s (T643f).

| Part | Content |
|---|---|
| module name | `money.ask_money`; descriptor `ask_money_module` (`src/ask_money_glue.c`) |
| handles | `call.asked` (`MONEY_CALL_ASKED`, with its tail: the arguments object) |
| emits | `money.forecast_put` or `money.answered_money`, exactly one record per call that is not dropped or left to `ask_cash` |
| reads | `money.venue` (`money_venue_venue`: `money_venue_event_of`, `money_venue_event_night`) |
| state | none; scratch `ask_money_scratch` (arena 262,144 and text 4,096 bytes, 266,240) |
| tool index | `call.ticket.tool` is the row of `money_table`: 0 `get_night_income`, 1 `list_income`, 2 `set_night_forecast` (`MONEY_TOOL_*`) |

The module is pure: no writable data, no I/O, no call into another module, no allocation, no recursion. It does not
read `money.sales_shared` (the row lists T642a): no argument check of the old tool read the sales slice, and a read
would digest 819,232 bytes in every step for nothing (AW4). The old bind refused to start without the sales slice;
the selectors a module reads are the plan's to give, so that check has no counterpart.

## Order of checks

1. A `call.asked` whose fixed part is outside the ranges `money.answered_money` accepts (`ticket.tool` above 159, a
   caller outside 1..3, a non-zero reserved byte, a system outside 1..16, a slot outside 1..5, `args_bytes` above
   65,472) is dropped without an answer (rulings AQ1, AF2, as `people.ask` and `calendar.ask`).
2. Tools 3 to 10 are the cash tools of the same `call.asked` kind: this module emits nothing for them and leaves them to
   `ask_cash` (T643e). A tool of 11 or more is answered here (below), so `ask_cash` must leave those.
3. No `money.venue` selector, no scratch or a smaller one, a tool of 11 or more, a tail not as long as `args_bytes`, or
   arguments that are not a JSON object (not JSON, a duplicate key, invalid UTF-8, another JSON type):
   `money.answered_money {BROKEN}` with the old internal-failure text `the money data is not available.` as its tail.
   `arguments: give a JSON object.` is not answered any more (host 4.9: Front sends only objects).
4. The unknown-key check over the whole object before any value: the first unknown key in source order is
   `unknown argument: <key>.`, the key cut to 64 bytes and back to a UTF-8 boundary, control bytes kept
   (`ARGS_ECHO_KEEP_CONTROL`, as `moneytool_put_arg_name`).
5. The arguments in `moneytool`'s order. The first failure is `money.answered_money {BAD_ARGUMENTS}` with the text
   in its tail and no line end: `view_money` adds the `\n` the old tool wrote, as every merged view does.

| Tool | Order and texts |
|---|---|
| `get_night_income` | keys `date`, `event_id`; exactly one of them is present (a `null` member is present): `give either date or event_id.`; then `date` (`argday_day_2000`, 2000-01-01 to 2099-12-31): `date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.`, or `event_id` (`argtext_uuid`: 36 bytes, dashes at 8, 13, 18, 23, hex in either case): `event_id: not a UUID.` for a wrong type too; then the lookup: no used entry of that id, or one without a core (brand 0, a draft): `event_id: no event with this id in the calendar.`; the night of the event's start (`money_venue_event_night`, noon to noon local time) outside 10,957..47,481: `event_id: the event's night is not between 2000-01-01 and 2099-12-31.` |
| `list_income` | keys `from_date`, `to_date`, `offset`; `from_date` then `to_date`: `<name>: required.`, else the night text with `<name>`; `to_date: must not be before from_date.`; `from_date, to_date: the range holds <n> nights; at most 62.` (63 nights or more, `<n>` the count); `offset` (`args_i64` 0..62: an integer literal, `-0` reads as 0): `offset: give a whole number from 0 to 62.` |
| `set_night_forecast` | keys `date`, `expected`, `low`, `high`, `bar`, `door`; `date` (required, the night text); `expected` (required); then `low`, `high`, `bar`, `door`, each `argnum_euro_7` (a JSON number of 1 to 7 unit digits and at most two decimals, no sign, no exponent, at most 1000000 euro): `<name>: give euro as a number from 0 to 1000000 with at most two decimals.`; then `low: must not be above expected.` (low given), `high: must not be below expected.` (high given), `bar, door: together must not be above expected.` (absent parts count 0) |

## Outputs

Every record starts with the `call.asked` fixed part copied whole; reserved bytes are zero.

| Tool | Record | Fields set | Tail |
|---|---|---|---|
| `get_night_income` | `money.answered_money {READ}` | `night`, whichever argument gave it | none |
| `list_income` | `money.answered_money {READ}` | `first_night`, `last_night` (at most 62 nights), `offset` 0..62 | none |
| `set_night_forecast` | `money.forecast_put` | `night`, `expected_cents`; `has` bit 1 low, 2 high, 4 bar, 8 door for each part given (the bits `forecast` reads as `FORECAST_PART_*`), its cents in its field; absent parts 0 | none |
| any, refused | `money.answered_money {BAD_ARGUMENTS}` | nothing else | the argument text, no newline |
| any, broken | `money.answered_money {BROKEN}` | nothing else | `the money data is not available.` |

The `forecast` module (T643b) answers the put with `money.answered_money {CHANGED, UNCHANGED or REFUSED}`; the time of
the call is the head time (D11), so the old `made_utc` comes from the step. "Now" for the reads is the head time of
the answer, which the view reads; this module decides nothing from time.

## Values from state (T1, D41)

The module reads event entries only. It never uses a stored value as an index, a size or a count, and does no
arithmetic on one: an entry is found by a scan of the fixed array (`money_venue_event_of`), its night is computed by
`eutime_night`, which clamps any stored time, and the night is compared with the range before it is used. A stored
`brand` past 8 still counts as a core, as the old `core.brand == 0` test did. The fuzz target folds up to 12 stored
calendar facts with extreme fields (any brand, status and flags, starts from `INT64_MIN` to `INT64_MAX` and the edges
of the nights, names up to 56 bytes for unknown ids, removals, series links, ids with a random byte) and sometimes
presets entries with random `used` and `brand` bytes, repeated ids and extreme counts, and only then delivers.

## Texts of `port.md` 6.3

All four money texts that 6.3 lists, or the conformance script alone holds, are argument texts of this module:
115 (`date: give a night ...` of `get_night_income`) in `a_get_date_outside_the_nights_is_named`, 184 (`from_date: ...`)
in `a_from_date_outside_the_nights_is_named`, 653 (`to_date: ...`) in `a_to_date_outside_the_nights_is_named`, and 114
(`date: ...` of `set_night_forecast`, the conformance script's only) in `a_set_date_outside_the_nights_is_named`.

## Files

| File | Content |
|---|---|
| `ask_money.h` | `ask_money_scratch`, the `has` bits, the limits and the descriptor |
| `src/ask_money_on.c` | the handler: envelope, the cash tools, selector, scratch, tool and tail checks, the reader, the answers |
| `src/ask_money_get.c`, `_list.c`, `_set.c` | the three tools |
| `src/ask_money_glue.h`, `src/ask_money_glue.c` | the glue of `runtime.md` 5.2 |
| `tests/ask_money_bench.c`, `_seed.c`, `.h` | the bench: the money catalog with this module and `forecast`, Money's foreign catalog and the real `money.venue` as the shared instance on the kit (calendar facts folded to seed); a direct harness for what the kit cannot deliver |
| `tests/ask_money_args_test.c` | every case of the old `moneytool_args_test.c` with its text |
| `tests/ask_money_set_test.c` | the argument cases of the old `moneytool_set_test.c`, the put's fields, the order of parts and checks |
| `tests/ask_money_read_test.c` | the `READ` fields of the old get and list cases, the night of an event, the edges of the nights, texts 115, 184, 653 |
| `tests/ask_money_call_test.c` | broken and dropped calls, the cash tools, the call prefix, one record per call, the descriptor |
| `tests/ask_money_chain_test.c` | a step through this module and the real `forecast`: the stored forecast, `UNCHANGED` on a repeat, a refused call ends at the ask |
| `tests/ask_money_stored_test.c` | stored extremes (T1): times, brands, a full calendar, repeated ids, a removed event |
| `tests/ask_money_model*.c`, `.h`, `tests/ask_money_fuzz.c` | structured arguments against a model in standard C written from `moneytool` (its own JSON, UUID, entry scan and a table of nights for the stored times), and arbitrary fixed parts and tails; one input in four through the kit, the rest straight to the handler |

## Old cases (D24)

`moneytool_args_test.c`, all 11: nine keep their names in `ask_money_args_test.c`.
`arguments_that_are_not_an_object_are_refused` now answers the internal-failure text (step 3);
`bind_needs_every_slice_and_a_call` is a view without `money.venue` and an empty tail; calls the old tests made with
no arguments send `{}`. `toolset_declares_three_tools_with_their_flags` and
`descriptions_and_schemas_state_the_limits_of_the_constants` are the catalog's rows (T640a, `tool_rows_equal_golden`).

`moneytool_set_test.c`: `euro_amounts_parse_exactly_from_the_number_text`, `bad_euro_amounts_are_argument_errors` and
`parts_must_agree_with_expected` keep their names in `ask_money_set_test.c` (an accepted call is pinned as the put it
sends; the line the old tool printed is the view's). The other eleven cases (set, replace, unchanged, refused, full,
other reason, not recorded) are the forecast module's (T643b) and the view's (T643f);
`a_failed_submit_is_not_set_and_changes_nothing` has no counterpart (D8: a refused step drops every output).

`moneytool_get_test.c`: `event_id_and_date_give_the_same_night` keeps its name in `ask_money_read_test.c` (the same
`night` in both answers; the text is the view's). `moneytool_list_test.c`:
`sixty_two_nights_are_accepted_and_sixty_three_refused` keeps its name (the range in the answer, then the refusal);
`long_range_stops_within_the_budget_and_offset_continues` passes `offset` through, pinned by
`list_offset_is_a_whole_number_up_to_the_range_limit`. Every other get, list and text case is a reply case of
`view_money` (T643f). `moneytool_fuzz.c` is replaced by `ask_money_fuzz.c` here and the view's fuzz.

## Mutation check

Each key guard of `src/` was broken once, alone; the san build of the package's tests and the fuzz target
(`-seed=1 -runs=100000`, local run) were run each time, and `src/` was restored with `git checkout`.

| Mutant | Guard broken | Directed tests failing | Fuzz |
| --- | --- | --- | --- |
| M1 | the tool above `CALL_TOOL_MAX` is no longer dropped | 1 (`a_ticket_outside_its_ranges_is_dropped`) | crash, 13 s |
| M2 | the cash filter takes `<=` `MONEY_TOOLS` | 1 | crash |
| M3 | a tail longer than `args_bytes` passes | 1 (`a_tail_longer_than_its_length_is_broken`) | crash, 13 s |
| M4 | no scratch size check | 1 (`no_scratch_or_a_small_one_is_broken`) | crash, 5 s |
| M5 | a draft event (brand 0) is found | 3 | crash |
| M6 | the last night `2099-12-31` is refused for an event | 2 | crash |
| M7 | no lower night bound for an event | 2 | crash |
| M8 | both `date` and `event_id` pass | 1 | crash |
| M9 | 62 nights are refused | 1 (`sixty_two_nights_are_accepted_and_sixty_three_refused`) | crash, 20 s |
| M10 | `to_date` one night before `from_date` passes | 2 | crash |
| M11 | `low` equal to `expected` is refused | 1 | crash |
| M12 | `door` no longer counts with `bar` | 1 | crash |
| M13 | the `has` bits are never set | 7 | crash |
| M14 | the unknown key's control bytes become `?` | 1 (`an_unknown_key_keeps_its_control_bytes`) | crash, 8 s |
| M15 | `high` equal to `expected` is refused | 3 | crash |

M1, M3, M4, M9 and M14 were run against the final tests and fuzz; the others were run against the tests and fuzz
before the five directed tests named above were added, which those changes only extend. `src/` was clean after
every run.
