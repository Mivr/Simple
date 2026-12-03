# money.foreign catalog

The foreign catalog of the `money` system (scope 15, kinds from 61440): the events of Venue and Front that Money receives across the
system border, and the one it sends (decision D36 of `plan/wave5/host.md`; D6, D22 and sections 2.2, 2.3 and 4.8 of `plan/wave5/port.md`). It
lists the library and owner entries by pointer, owns none, and its lock lines are those of the owners' locks. No subsystem catalog of Money
lists them. Money is system 2, so the envelope is `call.request_2`. `money.venue` (T642e) copies the Venue facts; the raisers
(`payreq`, `invoices.watch`, `monthcheck`) send `notify.raise` and fold the answers.

| Index | Kind | Entry | Use |
|---|---|---|---|
| 0 | `MONEY_FOREIGN_CALL_REQUEST_2` | `call.request_2` | the envelope Front routes to system 2; each tool subsystem's `call.unwrap_2` resolves its named slot to it |
| 1 | `MONEY_FOREIGN_ENDPOINTS_VERDICT` | `endpoints.verdict` | Front's verdict on a declared row; each `declare.rows` folds the verdicts of its own address |
| 2 to 6 | `MONEY_FOREIGN_CALENDAR_EVENT_SET`, `_EVENT_NAMED`, `_EVENT_SLUGGED`, `_EVENT_REMOVED`, `_EVENT_SERIES_SET` | `calendar.event_set`, `calendar.event_named`, `calendar.event_slugged`, `calendar.event_removed`, `calendar.event_series_set` | the calendar facts of an event (`cal_event`, `cal_events_between`, `cal_event_night`, `cal_event_series`; rows 5 and 6 of section 2.2) |
| 7 to 10 | `MONEY_FOREIGN_PEOPLE_ADDED`, `_NAMED`, `_EMAIL_SET`, `_REMOVED` | `people.added`, `people.named`, `people.email_set`, `people.removed` | the people facts (row 8) |
| 11 to 15 | `MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET`, `_DEFAULTS_SET`, `_ROW_SET`, `_ROW_DROPPED`, `_EVENT_FROZEN` | `staff.shifts_position_set`, `staff.shifts_defaults_set`, `staff.shifts_row_set`, `staff.shifts_row_dropped`, `staff.shifts_event_frozen` | the shifts facts (`shifts_events_between`, `shifts_view`; row 6): the rows, the freeze, and the positions and defaults that give a row its pay and default shifts |
| 16 | `MONEY_FOREIGN_NOTIFY_RAISE` | `notify.raise` | the raise Money sends to Front's `notify`, listed so that the route out of Money has its kind |
| 17, 18 | `MONEY_FOREIGN_NOTIFY_OPENED`, `MONEY_FOREIGN_NOTIFY_REJECTED` | `notify.opened`, `notify.rejected` | Front's answers to a raise, routed back to the raiser (BC1) |

Choices where section 2.2 and the shared-copy row of 2.1 are not exact. Money reads of the calendar only the event, its night, its
series and its brand number, never a series record or a brand record, so `calendar.brand_set`, `calendar.series_set`,
`calendar.series_removed` and `calendar.rejected` are not listed. `calendar.event_slugged` is listed because the shifts view hands
out the whole calendar entry. The Venue-side border marks of these entries are all external, so the catalog needs no change of Venue.
Entries of Outside's mirror inputs are not listed: Money owns those kinds and Outside lists them (D22, T676a).

Money's system declaration (T650b) sets `.foreign` to this catalog and the application wires it (T650c); this package depends on
neither. The catalog depends on the catalogs of the entries it lists and on the `call` and `endpoints` library packages.

## Files

| File | Content |
|---|---|
| `money_foreign.h`, `money_foreign.c` | the kind names and the catalog |
| `money_foreign.lock` | produced by `python3 -I -B tools/evlock.py write systems/money/foreign` |
| `tests/money_foreign_lock_test.c` | `money_foreign_lock_matches`: the lock against the catalog through `lib/rt/evcat` |
| `tests/money_foreign_entries_test.c` | `lists_call_request_2_and_endpoints_verdict`, name, scope, count, every entry by pointer, kinds, resolution, the lock's lines, hashes and ranges |
