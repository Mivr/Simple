# money.venue

The system-scope selector of Money that copies the facts of Venue that Money reads: the calendar events, the people and the
shifts (`plan/wave5/port.md` sections 2.1 and 2.2 rows 5 to 11, 4.1 shape D, D5, D6, D49, D50 and the T642e row of section
11.4; rulings T1, AD1, AE4). It is fold-only: no handler, no read, no slot, no scratch. It replaces the reads of the old
`moneytool`, `ledgertool`, `booktool`, `banktool`, `invtool`, `closetool` and `monthcheck` code from the calendar slice (`cal_event`,
`cal_events_between`, `cal_event_night`), the people slice (`people_by_email`, `people_exists`, `people_name`) and the shifts
slice (`shifts_events_between`, `shifts_view`). The modules of `money`, `bank`, `invoices` and `books` read it.

| Part | Content |
|---|---|
| module name | `money.venue`; descriptor `money_venue_module`; C prefix `money_venue` (D50) |
| selector | `money.venue` (`money_venue_venue`, 323,624 bytes), the one member of `money_venue_state`; three parts side by side: `calendar` (`money_venue_calendar`, 90,128 bytes), `people` (`money_venue_people`, 17,416 bytes), `roster` (`money_venue_roster`, 216,080 bytes) |
| folds | the 14 entries of `money.foreign` (kinds `MONEY_FOREIGN_CALENDAR_EVENT_SET`, `_EVENT_NAMED`, `_EVENT_SLUGGED`, `_EVENT_REMOVED`, `_EVENT_SERIES_SET`, `MONEY_FOREIGN_PEOPLE_ADDED`, `_NAMED`, `_EMAIL_SET`, `_REMOVED`, `MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET`, `_DEFAULTS_SET`, `_ROW_SET`, `_ROW_DROPPED`, `_EVENT_FROZEN`) |
| reads | none |

One selector holds the three parts because a read of the shifts needs the calendar (`shifts_events_between` walks the
calendar, `shifts_view` needs the series of an event) and a fold may read only its own selector (D49): with one
selector every reader gets one pointer and the reads are plain functions of it.

## Fold rules

The rules are those of `venue.calendar` (`systems/venue/shared/venue_calendar`), `venue.people`
(`systems/venue/shared/venue_people`) and `staff.shifts` (`systems/venue/staff/shifts`), so the copy holds the same
records as its owners for the same facts. What Money does not receive is not copied: the brands, the series records and
`calendar.rejected` (the calendar's `n_rejected` counts only the facts this copy could not apply), `people.rejected`,
the notes of a shift and `staff.shifts_rejected`.

| Fact | Effect | Counted (`calendar.n_rejected`, `people.n_rejected` or `roster.n_unapplied`, saturating) and nothing else changed |
|---|---|---|
| `calendar.event_set` | the entry of that id (a new one in the first free slot) takes the core | no free slot or 512 events |
| `calendar.event_named`, `_slugged` | the 56-byte text of the entry, zero padded | text above 56 bytes or above the tail; no entry and none free |
| `calendar.event_removed` | the entry is cleared, `n_events` down by one, never below 0 | never |
| `calendar.event_series_set` | the entry of that id (a draft entry when new) takes the series id | no free slot or 512 events |
| `people.added` | record `person` gets `number`, `active` 1, name and email from the tails; an existing record has both replaced; `n_people` rises to `person` | `person` 0, above 128, or more than `n_people + 1`; a name or email above 64 bytes; a tail that is not name plus email |
| `people.named`, `people.email_set` | the name or the email of a known person (an empty tail clears the email) | an unknown person; a text above 64 bytes; a tail that is not the text |
| `people.removed` | `active` 0 | an unknown person |
| `staff.shifts_position_set` | slot `position - 1` takes number, pay and name | position 0 or above 32 |
| `staff.shifts_defaults_set` | 0 lines clear the series; else the lines (the tail) replace its set, `since_utc` from the head time when the series is new (`INT64_MIN` when unknown) and kept afterwards | more than 12 lines or a tail shorter than its lines; no shift or more than 12 in all; no free series |
| `staff.shifts_row_set` | the row of that key replaces its row in the entry of the event (a new entry in the first free place), or is appended | position or slot 0; 16 rows; no free entry |
| `staff.shifts_row_dropped` | the row leaves the entry in order; an open entry without rows is freed | never |
| `staff.shifts_event_frozen` | the entry takes the shown shifts of the event with times and pay fixed (state `FROZEN`), sorted by position then slot; an entry already frozen is left alone | no free entry |

Counts saturate or floor, so a stored count at the top or at zero never wraps; a stored count above its array never indexes
past it. Stored values are checked in code before they are used (ruling T1). Applying a state fact twice gives the bytes of once.

A copy folds the fact of a refused step like any input (AE4): `a_refused_step_still_copies_the_fact`, and one test per entry.

## Selectors

All take `const money_venue_venue *` and treat NULL as empty.

| Function | Old | Returns |
|---|---|---|
| `money_venue_event_of`, `_event_at` | `cal_event` | the used entry of an id, with or without a core; the used slot at an index (NULL past the array) |
| `money_venue_events_between` | `cal_events_between` | entries with a core whose nights overlap a span, by start then id bytes, the first `cap` |
| `money_venue_event_night` | `cal_event_night` | the night of the start; `INT32_MIN` without a core |
| `money_venue_event_series` | (shifts) | the series id of an event; false and zeroed when it has none |
| `money_venue_person_by_email` | `people_by_email` | the first active person with that email (ASCII case ignored, no trim); 0 for none, an empty or a 65-byte email |
| `money_venue_person_exists`, `_active`, `_name`, `_email`, `_count` | `people_exists`, `people_name` | 1 to `min(n_people, 128)`, removed people included; views into the state; `n_people` as stored |
| `money_venue_shifts_event_of` | `shifts_event` | planned, started or orphan, with times and the calendar entry |
| `money_venue_shifts_events_between` | `shifts_events_between` | events by start then id; at most 64 calendar events considered, in windows of 48 |
| `money_venue_shifts_view` | `shifts_view` | the shifts of an event by position then slot, rows first, at most 16 |
| `money_venue_position_of`, `_defaults_of` | `shifts_position`, `shifts_defaults` | a position by number; the set of a series |

The signatures with five old parameters take a `money_venue_span` (the limit of four parameters).

## Files

| File | Content |
|---|---|
| `money_venue.h` | types, constants, selector functions, `money_venue_module` |
| `src/money_venue_glue.h`, `.c` | the fold thunks, tables, descriptor |
| `src/money_venue_venue.c` | the 14 folds of the selector, each handing its fact to the part |
| `src/money_venue_part.h` | what the files of the module share |
| `src/money_venue_calendar_*.c` | calendar folds, search, order, selectors |
| `src/money_venue_people_*.c` | people folds and selectors |
| `src/money_venue_shifts_*.c` | position, defaults, row and freeze folds, the walk over defaults and rows, the view, the range scan |
| `tests/money_venue_bench.*`, `_bench_samples.c` | the bench (a test kit): Money with `money.foreign`, the money catalog, a test-only refuser and this module; one sample fact per entry |
| `tests/money_venue_module_test.c` | the descriptor |
| `tests/money_venue_calendar_{fold,select}_test.c` | the old `cal_fold` and `cal_select` cases for the five facts (same names where the case is kept) |
| `tests/money_venue_people_{fold,select,range,capacity}_test.c` | the people cases, one test per entry |
| `tests/money_venue_shifts_{fold,select}_test.c` | one test per shifts entry, the old view and range cases |
| `tests/money_venue_refused_test.c` | `a_refused_step_still_copies_the_fact`, one test per entry |
| `tests/money_venue_{range,stored,capacity}_test.c` | stored extremes, counts past the arrays, the edge of time, the limits |
| `tests/money_venue_model_*.c`, `money_venue_fuzz*.c` | a model in standard C and the fuzz target: stored facts with extreme fields first (the kit), then one more fact (the kit or the fold directly with a tail that does not fit), compared with the model, then reads, then a refold |
