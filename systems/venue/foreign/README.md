# venue.foreign catalog

The foreign catalog of the `venue` system (scope 15, kinds from 61440): the events of Front and Money that Venue receives, and the one it sends, across
the system border (decision D36 of `plan/wave5/host.md`; section 4.8 of `plan/wave5/port.md`). It lists the library
entries by pointer, owns neither, and its lock lines are those of the libraries' locks. No subsystem catalog of Venue
lists them. Venue is system 1, so the envelope is `call.request_1`.

| Index | Kind | Entry | Fixed part | Use |
|---|---|---|---|---|
| 0 | `VENUE_FOREIGN_CALL_REQUEST_1` | `call.request_1` | 32 bytes | the envelope Front routes to system 1; each tool subsystem's `call.unwrap_1` resolves its named slot to it |
| 1 | `VENUE_FOREIGN_ENDPOINTS_VERDICT` | `endpoints.verdict` | 48 bytes | Front's verdict on a declared row; each `declare.rows` folds the verdicts of its own address |
| 2 | `VENUE_FOREIGN_MONEY_SALES_NIGHT_FIGURES` | `money.sales_night_figures` | Money's night figures (D34 name; the old `sales.night_figures`); `venue.money` copies them |
| 3 | `VENUE_FOREIGN_BOOKS_FISCAL_DEVICE_SET` | `books.fiscal_device_set` | Money's fiscal device fact (D34 name; the old `fiscal.device_set`); `venue.money` copies it |
| 4 | `VENUE_FOREIGN_NOTIFY_RAISE` | `notify.raise` | the raise Venue sends to Front's `notify`; listed so that the route out of Venue has its kind |
| 5 | `VENUE_FOREIGN_NOTIFY_OPENED` | `notify.opened` | Front's answer to a raise, routed back to the raiser (BC1) |
| 6 | `VENUE_FOREIGN_NOTIFY_REJECTED` | `notify.rejected` | Front's refusal of a raise, routed back to the raiser (BC1) |

Entries 2 to 6 (T616a) are the owners' entries by pointer (`systems/money/money/catalog`, `systems/money/books/catalog`,
`systems/front/notify/catalog`), each lock line equal to the owner's. The catalog depends on those catalogs and the `call` and
`endpoints` library packages. The wiring tests wait for Venue's system declaration (T605b) and Front's catalog (T605c).

## Files

| File | Content |
|---|---|
| `venue_foreign.h`, `venue_foreign.c` | the kind names and the catalog |
| `venue_foreign.lock` | produced by `python3 -I -B tools/evlock.py write systems/venue/foreign` |
| `tests/venue_foreign_lock_test.c` | `venue_foreign_lock_matches`: the lock against the catalog through `lib/rt/evcat` |
| `tests/venue_foreign_entries_test.c` | `lists_call_request_1_and_endpoints_verdict`, name, scope, kinds, the Money and Front entries by pointer, the lock's lines, hashes and ranges |
