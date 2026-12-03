# venue.calendar

The calendar state of the Venue system, folded once from the external facts of the calendar subsystem and read by
every module of the system that needs it (calendar, reservations, staff). Contract: `plan/wave5/port.md` section 2.1
(the row of `venue.calendar`), 4.1 (shared), 4.2 (rules), D5, D33, D41, D49, D50 and the T602a row of section 11.2;
rulings T1 and AD1; `plan/wave5/runtime.md` 4.8, 5 and 6.5. It replaces the state of the old `cal` slice and its
selector functions (`systems/club/calendar/cal`).

| Part | Content |
|---|---|
| module name | `venue.calendar`; descriptor `venue_calendar_module` |
| kind | shared (system scope): no handler, no read, no slot, no emit; folds external kinds only |
| selector | `venue.calendar`, one part `venue_calendar_calendar`, 95,312 bytes (the size of the old slice), state `venue_calendar_state` |
| folds | the nine facts of the catalog: `calendar.event_set`, `event_named`, `event_slugged`, `brand_set`, `event_removed`, `rejected`, `event_series_set`, `series_set`, `series_removed` |
| reads | `venue_calendar_calendar` through any reader's accessor over the selector `venue.calendar` |

The part holds 512 event entries (the old cap), 8 brand records, 64 series records and three counts
(`event_count`, `series_count`, `rejected_count`). The mirror inputs `calendar.put_*` and the drops are the handler's
(T611a) and are not folded here.

## Fold rules

The folds are the old `cal_fold`, with the new catalog's layouts: an event id is `event_id`, a text is a tail whose
length is a `part` field. A value from a record is checked in code before it is used (D41, T1).

| Fact | Effect | Counted as unapplied (`rejected_count` up by one, saturating) |
|---|---|---|
| `event_set` | the entry of that id (a new one in the first free slot) takes the core | no free slot or 512 events |
| `event_named`, `event_slugged` | the 56-byte text of the entry, zero padded | text above 56 bytes or above the tail; no entry and none free |
| `brand_set` | slot `brand - 1` is rewritten: name (28 bytes) and url base (40 bytes), zero padded | brand 0 or above 8; a text above its range or above the tail |
| `event_removed` | the entry is cleared, `event_count` down by one, never below 0 | never |
| `rejected` | nothing but the count | always |
| `event_series_set` | the entry of that id (a draft entry when new) takes the series id | no free slot or 512 events |
| `series_set` | the record of that id (the first free one when new) takes id and name | the zero id; no free record; a text above 56 bytes or above the tail |
| `series_removed` | the record is cleared, `series_count` down by one, never below 0 | never |

A stored record is checked for layout only (T1). `status`, `kind`, `flags`, `extra_brands` and the event `brand` are
kept as stored, as the old fold kept what the old reactor had accepted; no selector uses them as an index (a brand
above 8 never reaches a shift). `event_count` and `series_count` saturate or floor, so a stored count at the top or at
zero never wraps; `event_count` at or above 512 refuses a new entry, whatever the array holds.

## Selectors

Pure functions over `const venue_calendar_calendar *`; a NULL pointer or a NULL output gives nothing. Lists are
caller arrays with a cap and keep the first `cap` entries in order.

| Function | Old | Returns |
|---|---|---|
| `venue_calendar_event` | `cal_event` | the used entry of an id (with or without a core), else NULL |
| `venue_calendar_event_at`, `venue_calendar_series_at` | (new) | the used slot at an index; NULL for an index past the array (used by dumps) |
| `venue_calendar_events_between` | `cal_events_between` | entries with a core whose nights overlap a span, by start then id bytes |
| `venue_calendar_events_on_night` | `cal_events_on_night` | the same for one night |
| `venue_calendar_event_night` | `cal_event_night` | the night of the start; `INT32_MIN` without a core |
| `venue_calendar_upcoming` | `cal_upcoming` | published entries ending at or after a time, brand and co-organisers, by start then id |
| `venue_calendar_event_series` | `cal_event_series` | the series id of an event; false and zeroed when it has none |
| `venue_calendar_series`, `venue_calendar_series_name`, `venue_calendar_series_list` | `cal_series`, `cal_series_name`, `cal_series_list` | a record, its name up to the first NUL, the records by name bytes then id |
| `venue_calendar_series_upcoming` | `cal_series_upcoming` | the number of published, unfinished events of a series |
| `venue_calendar_brand_of` | (new) | the record of a brand 1 to 8, NULL when never set |

Five-argument old signatures take a span or a filter struct (`venue_calendar_span`, `venue_calendar_filter`), the
limit of four parameters. A night is local noon to local noon at `VENUE_CALENDAR_UTC_OFFSET_S` (7,200, the old
`CLUB_UTC_OFFSET_S`, which the new tree has no other home for) with summer time, by `lib/fmt/eutime`, which clamps every
time to its range, so an extreme stored start or end gives a night and never an overflow.

## Files

| File | Content |
|---|---|
| `venue_calendar.h` | types, constants, the selector functions, `venue_calendar_module` |
| `src/venue_calendar_glue.h`, `.c` | the fold thunks, the fold and selector tables, the descriptor (the shape of `runtime.md` 5.2) |
| `src/venue_calendar_fold.c`, `venue_calendar_fold_series.c` | the nine folds |
| `src/venue_calendar_find.c`, `venue_calendar_part.h` | id search, counts, text copy |
| `src/venue_calendar_select.c`, `venue_calendar_upcoming.c`, `venue_calendar_series_select.c`, `venue_calendar_order.c` | the selectors |
| `tests/venue_calendar_bench.*` | the bench: the calendar subsystem with no instance and this module as the system's shared instance, event builders |
| `tests/venue_calendar_{fold,series_fold,select,series_select,upcoming}_test.c` | every old `cal_fold`, `cal_select` and series case, same names |
| `tests/venue_calendar_stored_test.c`, `venue_calendar_range_test.c` | the T1 tests: stored indexes, counts, extremes, texts past their ranges |
| `tests/venue_calendar_model.*`, `venue_calendar_fuzz.c` | a model in standard C and the fuzz target (stored extremes folded first, `stored` on and off) |

## Old cases not carried

`wrong_version_fact_is_ignored` and `wrong_version_series_fact_is_ignored`: an event has no version in the new head;
the catalog's lock identifies the layout. The NULL slice and NULL event arguments of `cal_fold`: the generated glue
passes the state and the payload.
