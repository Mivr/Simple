# tally.foreign catalog

The foreign catalog of the `tally` system (scope 15, kinds from 61440): the two events of Front that tally receives across
the system border (decision D36 of `plan/wave5/host.md`; sections 4.6 and 6 of `plan/wave5/runtime.md`). It lists the
library entries by pointer, owns neither, and its lock lines are those of the libraries' locks. No subsystem catalog of
tally lists them.

| Index | Kind | Entry | Fixed part | Use |
|---|---|---|---|---|
| 0 | `TALLY_FOREIGN_CALL_REQUEST_2` | `call.request_2` | 32 bytes | the envelope Front routes to system 2; each tool subsystem's `call.unwrap_2` resolves its named slot to it |
| 1 | `TALLY_FOREIGN_ENDPOINTS_VERDICT` | `endpoints.verdict` | 48 bytes | Front's verdict on a declared row; each `declare.rows` folds the verdicts of its own address |

Front's own kinds of the same entries are `MCP_CALL_REQUEST_2` and `MCP_ENDPOINTS_VERDICT`; the routes of section 7.1
run from those into these. The catalog depends on the `call` and `endpoints` library packages and nothing else.

## Wiring

The wiring check refuses nothing here: a foreign catalog may list a library entry although no subsystem catalog of its
system lists the library (`tests/tally_foreign_wiring_test.c`: tally with this catalog alone in bench mode, and Front's
`mcp` catalog with tally and the two routes in both modes). Alone in strict mode it reports finding 8
`foreign-not-owned`, since no other system lists the entries. Finding 3 concerns module names, which need the library
listed by the subsystem catalog; that is the `counts` catalog's growth in T563a.

## Files

| File | Content |
|---|---|
| `tally_foreign.h`, `tally_foreign.c` | the kind names and the catalog |
| `tally_foreign.lock` | produced by `python3 -I -B tools/evlock.py write systems/demo_tally/foreign` |
| `tests/tally_foreign_lock_test.c` | the lock against the catalog through `lib/rt/evcat` |
| `tests/tally_foreign_entries_test.c` | name, scope, pointers, kinds, Front's kinds, the lock's lines, hashes and ranges |
| `tests/tally_foreign_bench.h`, `tests/tally_foreign_bench.c` | the fixture applications |
| `tests/tally_foreign_wiring_test.c` | the wiring check on the fixtures |
