# venue.foreign catalog

The foreign catalog of the `venue` system (scope 15, kinds from 61440): the two events of Front that Venue receives across
the system border (decision D36 of `plan/wave5/host.md`; section 4.8 of `plan/wave5/port.md`). It lists the library
entries by pointer, owns neither, and its lock lines are those of the libraries' locks. No subsystem catalog of Venue
lists them. Venue is system 1, so the envelope is `call.request_1`.

| Index | Kind | Entry | Fixed part | Use |
|---|---|---|---|---|
| 0 | `VENUE_FOREIGN_CALL_REQUEST_1` | `call.request_1` | 32 bytes | the envelope Front routes to system 1; each tool subsystem's `call.unwrap_1` resolves its named slot to it |
| 1 | `VENUE_FOREIGN_ENDPOINTS_VERDICT` | `endpoints.verdict` | 48 bytes | Front's verdict on a declared row; each `declare.rows` folds the verdicts of its own address |

The catalog depends on the `call` and `endpoints` library packages and nothing else. Later tasks (T616a) append Money's
and Front's entries; the wiring tests wait for Venue's system declaration (T605b) and Front's catalog (T605c).

## Files

| File | Content |
|---|---|
| `venue_foreign.h`, `venue_foreign.c` | the kind names and the catalog |
| `venue_foreign.lock` | produced by `python3 -I -B tools/evlock.py write systems/venue/foreign` |
| `tests/venue_foreign_lock_test.c` | `venue_foreign_lock_matches`: the lock against the catalog through `lib/rt/evcat` |
| `tests/venue_foreign_entries_test.c` | `lists_call_request_1_and_endpoints_verdict`, name, scope, kinds, the lock's lines, hashes and ranges |
