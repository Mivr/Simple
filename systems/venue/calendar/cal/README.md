# calendar.cal

The domain module of Venue's calendar subsystem: it receives the calendar inputs Outside sends (the mirror of the
events table and of the series table) and either records them as facts or refuses them, each in the step of the input
(`plan/wave5/port.md` 4.5 calendar row, D22, T611a row; rules 4.2, D33, D41; rulings T1, AD1, AE1). It replaces the
import reactor of the old `cal` module (`cal_react.c`, `cal_react_series.c`, `cal_react_gap.c`, `cal_check.c`,
`systems/club/calendar/cal`). The state it decides on is `venue.calendar` (T602a), folded from the facts this module
emits; the readers of the calendar are `calendar_ask` (T611b) and `calendar_view` (T611c).

| Part | Content |
|---|---|
| module name | `calendar.cal`; descriptor `cal_module` (`src/cal_glue.c`) |
| handles | `calendar.put_event`, `put_name`, `put_slug`, `put_brand`, `drop_event`, `put_event_series`, `put_series`, `drop_series`, `drop_event_gap`, `drop_series_gap` |
| emits | `calendar.event_set`, `event_named`, `event_slugged`, `brand_set`, `event_removed`, `event_series_set`, `series_set`, `series_removed`, `rejected` |
| reads | the system-scope `venue.calendar` (`venue_calendar_calendar`) |
| state | none (`state_bytes` 0): no conversation, no deadline, no tick, no forward |

Every input is answered in its own step: a fact when it changes something, a `calendar.rejected` when it is refused, and
nothing when it changes nothing, so importing the same data twice emits nothing. A fact carries the input's time and
cause (the step's origin). A gap emits at most 8 removals, lowest id first; a larger hole needs another input. A step
refused elsewhere drops every fact and leaves the calendar as it was (the retry decides again); there is nothing to
close.

## Rules, in the order of the old reactor

| Input | Checks in order, the first failure emits `rejected` (subject, reason) |
|---|---|
| `put_event` | brand 1 to 8 and set, every `extra_brands` bit names a set brand: `BAD_BRAND`; end before start: `BAD_TIME`; reserved not zero, status above 4, kind above 3, a flag other than bit 0: `BAD_TEXT`; an unknown id with `n_events` at or above 512: `FULL`. Unchanged core: nothing |
| `put_name`, `put_slug` | text length above 56 or unlike the tail, not UTF-8, or bytes after the first NUL: `BAD_TEXT`; an unknown id when full: `FULL`. A name or slug before the core makes a draft entry. Unchanged zero-padded text: nothing |
| `put_brand` | brand 0 or above 8: `BAD_BRAND` (subject: the brand byte in `id[0]`); reserved, a name above 28 or url above 40, a tail unlike the lengths, a text not UTF-8 or with bytes after a NUL: `BAD_TEXT`. Unchanged slot: nothing |
| `drop_event`, `drop_series` | a known id: the removal; else nothing (a zero series id is never known) |
| `put_event_series` | an unknown event, a non-zero series and `n_events` full: `FULL` (subject: the event). Unchanged series (or an unknown event with a zero series): nothing; else the link, which makes a draft entry for an unknown event. The series is not checked against the series table |
| `put_series` | zero id: `BAD_SERIES`; text as above: `BAD_TEXT`; an unknown id with `n_series` at or above 64: `FULL`. Unchanged record: nothing |
| `drop_event_gap`, `drop_series_gap` | reserved not zero or a bound bit other than 1 and 2: `BAD_TEXT` (subject: `after`). Else the removals of every used entry (drafts included) or series strictly between `after` and `before` (16 bytes compared with `memcmp`), `FROM_LOWEST` ignoring `after` and `TO_HIGHEST` ignoring `before`, lowest first, at most 8 |

## Values read from state (ruling T1)

`n_events` and `n_series` are only compared with their limits (never added to), whatever a stored record put there; every
entry and series is reached through `venue_calendar_event`, `venue_calendar_series`, `venue_calendar_event_at` and
`venue_calendar_series_at`, which check their index; a brand is set only when its slot holds its own number; a tail is
compared with its declared lengths before a byte is read; no time is used in a sum.

## Differences from the old reactor

- The input carries its texts as a tail whose length is a field (D10); the old fixed 56-byte fields are compared zero
  padded, so the decisions are the same.
- A reserved byte that is not zero, a text length above its range and a tail unlike its length are refused by the
  layout check before the handler (T601a note); the handler still answers `BAD_TEXT` for them, tested by calling it
  directly.
- Old cases with no counterpart: the wrong-version and null-argument cases (no version in the head, the glue passes
  the state), `zero_emit_capacity_sets_the_overflow_mark` (the runtime owns the emit buffer, an emit past `most` refuses
  the step), `cal_module_rx_test` and `cal_layout_test`, `cal_series_layout_test` (the layouts and wiring are the
  catalog's and the system's), `cal_wave1_log_test` (the converter's, T606b). `new_commands_of_a_wrong_version_emit_nothing`
  and `facts_unknown_types_and_null_args_emit_nothing` keep their names for what remains of them: a fact kind is not an
  input, and a call without the calendar state emits nothing. `cal_rx_test`'s four cases are `every_input_that_changes_something_emits_its_fact_in_the_step`,
  `identical_second_import_emits_nothing`, `every_refusable_input_is_refused_in_its_step` and the replay case of
  `cal_mirror_test`.

## Files

| File | Content |
|---|---|
| `cal.h` | the descriptor |
| `src/cal_glue.h`, `src/cal_glue.c` | the glue of runtime 5.2: thunks, emit tables, the read accessor, the nine emit functions |
| `src/cal_event.c`, `cal_brand.c`, `cal_series.c`, `cal_gap.c` | the ten handlers |
| `src/cal_check.c` | the text rule (UTF-8, NULs), the event and brand problems, the limits |
| `src/cal_text.c` | the tails and the text facts |
| `tests/cal_bench.*`, `cal_bench_send.c`, `cal_direct.*` | the bench on the kit (the calendar subsystem with this module and `venue.calendar` as the system's shared instance, a refusing instance) and a direct harness for payloads the layout check refuses |
| `tests/cal_react_test.c`, `cal_series_react_test.c`, `cal_gap_test.c`, `cal_capacity_test.c`, `cal_series_capacity_test.c`, `cal_mirror_test.c` | the old cases of `cal_react_test`, `cal_series_react_test`, `cal_gap_test`, `cal_capacity_test`, `cal_series_capacity_test` and `cal_mirror_test`, with their names |
| `tests/cal_open_test.c`, `cal_stored_test.c`, `cal_direct_test.c` | the step, the refused step, refold, time, stored values with extremes, the tails the layout check would refuse |
| `tests/cal_model.*`, `cal_fuzz*.c` | a model of the rules in standard C and the fuzz target: up to 12 stored facts with extreme fields (and a prelude of counts at the limits), then up to 2 inputs, compared with the model byte for byte, by the kit and directly |
