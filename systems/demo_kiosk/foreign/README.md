# kiosk.foreign catalog

The foreign catalog of the `kiosk` system (scope 15, kinds from 61440): the events of another system that kiosk
receives. Sections 4.6 and 6 of `plan/wave5/runtime.md` are the contract. It lists the three `tally.counts` entries by
pointer, owns none of them, and its lock lines are those of the owner's lock.

| Index | Kind | Entry | Fixed part | Tail (most) |
|---|---|---|---|---|
| 0 | `KIOSK_FOREIGN_COUNTS_ADD` | `counts.add` | 24 bytes | text, 32 |
| 1 | `KIOSK_FOREIGN_COUNTS_ADDED` | `counts.added` | 24 bytes | none |
| 2 | `KIOSK_FOREIGN_COUNTS_REFUSED` | `counts.refused` | 16 bytes | none |

The desk's three slots relocate to these kinds in the plan; `kiosk_foreign.h` names them for the routes. It depends on
the `tally.counts` catalog package and nothing else of tally.

## Files

| File | Content |
|---|---|
| `kiosk_foreign.h`, `kiosk_foreign.c` | the kind names and the catalog |
| `kiosk_foreign.lock` | produced by `python3 -I -B tools/evlock.py write systems/demo_kiosk/foreign` |
| `tests/kiosk_foreign_lock_test.c` | the lock against the catalog through `lib/rt/evcat` |
| `tests/kiosk_foreign_entries_test.c` | name, scope, each entry is tally's by pointer, kinds, the desk's slots, the lock's lines and ranges |
