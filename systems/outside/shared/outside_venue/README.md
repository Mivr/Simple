# outside.venue

The system-scope selector of Outside that copies the Venue facts Outside reads: the calendar events and series, and the
reservation mirror with its outbound changes (`plan/wave5/port.md` sections 2.1 and 2.2 rows 15, 16 and 18, 4.1 shape D,
D5, D6, D49, D50 and the T671a row of section 11.5; rulings T1, AD1, AE4, BF1). It is fold-only: no handler, no read,
no slot, no scratch. It replaces the reads of the old `d1sync`, `d1wire`, `icashsync` and `vivasync` code from the
calendar slice (`cal_events_between`, `cal_series_list`) and the two reservation slices (`resv_next_change`,
`resv_outbound`, `resv_counts`, `resv_record_ids`). The modules of `icash`, `d1` and `viva` read it.

| Part | Content |
|---|---|
| module name | `outside.venue`; descriptor `outside_venue_module`; C prefix `outside_venue` (D50) |
| selector | `outside.venue` (`outside_venue_venue`, 520,752 bytes), the one member of `outside_venue_state`; two parts side by side: `calendar` (`outside_venue_calendar`, 94,736 bytes) and `reservations` (`outside_venue_reservations`, 426,016 bytes) |
| folds | the 13 entries 2 to 14 of `outside.foreign`, in its order: `calendar.event_set`, `event_named`, `event_slugged`, `event_removed`, `event_series_set`, `series_set`, `series_removed`; `reservations.requested`, `applied`, `failed`, `change_forgotten`, `set`, `removed` |
| reads | none |

One selector holds both parts so that every reader gets one pointer; no fold of one part reads the other.

## Fold rules

The rules are those of the owners, `venue.calendar` (`systems/venue/shared/venue_calendar`) and `reservations.resv`
(`systems/venue/reservations/resv`), for the facts Outside receives, so the copy holds the same events, series, mirror
records and change entries as its owners for the same facts. What Outside does not receive is not copied: brands,
`calendar.rejected`, and the reservation facts the owner keeps internal (`text_set`, `cancelled_at`,
`changed_outside`, `rejected`).

| Fact | Effect | Counted (`calendar.n_rejected`, `reservations.n_dropped` or `n_refused`, saturating) and nothing else changed |
|---|---|---|
| `calendar.event_set` | the entry of that id (a new one in the first free slot) takes the core | no free slot or 512 events |
| `calendar.event_named`, `_slugged` | the 56-byte text of the entry, zero padded | text above 56 bytes or above the tail; no entry and none free |
| `calendar.event_removed` | the entry is cleared, `n_events` down by one, never below 0 | never |
| `calendar.event_series_set` | the entry of that id (a draft entry when new) takes the series id | no free slot or 512 events |
| `calendar.series_set` | the record of that id (the first free one when new) takes id and name | the zero id; no free record of 64; a name above 56 bytes or above the tail |
| `calendar.series_removed` | the record is cleared, `n_series` down by one, never below 0 | never |
| `reservations.set` | the record of that id (the first free one of 2,048 when new) takes the core; `SEEN`, and `FRESH` on first sight; the same core again changes nothing | `n_dropped`: no free record; a zero id is ignored |
| `reservations.removed` | the record is cleared, `n_records` down by one, never below 0 | never |
| `reservations.requested` | the entry of that change (the first free one of 256 when new) waits with the request, `at_utc` the head time in seconds (0 when unknown); `last_change` rises; the change's old texts go and its declared texts are stored | `n_dropped`: no free entry; change 0 is ignored; `n_refused`: lengths that do not sum to the tail, or per text one not declared, above its limit or not fitting the pool |
| `reservations.applied` | a waiting entry only: `APPLIED`; with `applies` the request is written into the mirror (a booking claims its record); the change's texts go | `n_dropped`: a booking with no free record |
| `reservations.failed` | a waiting entry only: `FAILED` with the 48-byte reason | never |
| `reservations.change_forgotten` | an `APPLIED` or `FAILED` entry and its texts are freed; a waiting one stays | never |

### Texts (BF1)

The change texts live in a pool of 229,376 bytes (the owner's size and layout: a 28-byte header per change, the change
number in its first four bytes, kind 2 at byte 16, five 16-bit lengths from byte 18, then the texts back to back). A
change's texts are written once, by its `requested`, after its old texts are removed, so a pool that is full refuses
exactly where the owner's would have: the copy holds only change texts, a subset of the owner's pool. The texts of the
mirror records (the tail of `reservations.set`) are not kept: no Outside reader asks for them, and the owner's
`applied` moves a change's texts into its record where this copy removes them. A pool use stored above the pool
refuses every text and finds none; a stored blob whose lengths run past the pool use ends the walk, so it and every
blob after it are never read.

Counts saturate or floor, so a stored count at the top or at zero never wraps; a stored count above its array never
indexes past it. Stored values are checked in code before they are used (ruling T1). Applying a state fact twice gives
the bytes of once. A copy folds the fact of a refused step like any input (AE4): `a_refused_step_still_copies_the_fact`.

## Selectors

All take `const outside_venue_venue *` and treat NULL as empty.

| Function | Old | Returns |
|---|---|---|
| `outside_venue_event_of`, `_event_at` | `cal_event` | the used entry of an id, with or without a core; the used slot at an index (NULL past the array) |
| `outside_venue_events_between` | `cal_events_between` | entries with a core (brand not 0) whose nights overlap a span, by start then id bytes, the first `cap`; a night is local noon to noon at 7,200 seconds with summer time (`lib/fmt/eutime`) |
| `outside_venue_series_of`, `_series_at`, `_series_list` | `cal_series`, `cal_series_list` | a record; the used slot at an index; the records by name bytes then id |
| `outside_venue_record_of`, `_record_at` | (mirror) | the used record of an id; the used slot at an index |
| `outside_venue_entry_of` | `resv_change` | the entry of a change number (0 is none) |
| `outside_venue_next_outbound` | `resv_next_change` | the ready change with the lowest number, its request and five texts |
| `outside_venue_outbound_of` | `resv_outbound` | the same for one change, false when it is not ready |
| `outside_venue_counts` | `resv_counts` | records, waiting changes, failed marks (the newest change of a reservation failed and nothing of it waiting), bookings waiting without a record |
| `outside_venue_record_ids` | `resv_record_ids` | the mirror ids after `after` (NULL: from the lowest) in byte order, the first `cap` |

A change is ready when it waits, every text it declares is held, and no older change of the same reservation waits.
Port.md 2.1 also names `resv_valid`; the old `resv_valid` is a static function of `d1wire_resv.c` that checks the
columns of a parsed walk, not a read of reservation state, so it belongs to `d1_parse` and is not here.

## Files

| File | Content |
|---|---|
| `outside_venue.h` | types, constants, selector functions, `outside_venue_module` |
| `src/outside_venue_glue.h`, `.c` | the fold thunks, tables, descriptor |
| `src/outside_venue_venue.c` | the 13 folds of the selector, each handing its fact to its part |
| `src/outside_venue_part.h` | what the files of the module share |
| `src/outside_venue_find.c` | id compare, counts, event and series search, text copy |
| `src/outside_venue_calendar_fold.c`, `_calendar_select.c`, `_series_select.c` | calendar folds and selectors |
| `src/outside_venue_book_find.c`, `_book_fold.c`, `_book_pool.c`, `_book_effect.c`, `_book_select.c` | reservation search, folds, the text pool, the request effects and readiness, the selectors |
| `tests/outside_venue_bench.*`, `_bench_facts.c`, `_bench_samples.c` | the bench (a test kit): Outside with `outside.foreign`, the `d1` catalog, a test-only refuser and this module; fact builders; one sample per entry |
| `tests/outside_venue_module_test.c` | the descriptor |
| `tests/outside_venue_calendar_test.c`, `_series_test.c` | the old `cal_fold` and `cal_select` cases for the facts copied (same names where kept) |
| `tests/outside_venue_book_fold_test.c` | one test per reservation fact |
| `tests/outside_venue_outbound_test.c` | `outbound_change_as_resv_outbound` and the old queue cases |
| `tests/outside_venue_counts_test.c` | `ids_and_counts_as_before` and the old counts and id cases |
| `tests/outside_venue_refused_test.c` | `a_refused_step_still_copies_the_fact`, one test per entry |
| `tests/outside_venue_stored_test.c` | stored extremes, counts past the arrays, the pool past its size, the edge of time, refold |
| `tests/outside_venue_model_*.c`, `outside_venue_fuzz*.c` | a model in standard C and the fuzz target: stored facts with extreme fields first (the kit), then one more fact (the kit or the fold directly with a tail that does not fit), compared with the model, then reads, then a refold |
