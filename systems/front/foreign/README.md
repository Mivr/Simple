# front.foreign catalog

The foreign catalog of the `front` system (scope 15, kinds from 61440): Venue's people facts that Front receives across the
system border (decision D36 of `plan/wave5/host.md`; sections 4.5 and 4.8 of `plan/wave5/port.md`). It lists the owner's
entries by pointer, owns none, and its lock lines are those of `systems/venue/people/catalog`. `front.people` (T632a) copies
the facts; `alerttool` reads names from that copy. Front sends no event across the border here and receives no
`call.request_<n>`: Front is the system that emits those, so they are in the target systems' catalogs.

| Index | Kind | Entry | Use |
|---|---|---|---|
| 0 | `FRONT_FOREIGN_PEOPLE_ADDED` | `people.added` | a person is added, with name and email |
| 1 | `FRONT_FOREIGN_PEOPLE_NAMED` | `people.named` | a person's name is set |
| 2 | `FRONT_FOREIGN_PEOPLE_EMAIL_SET` | `people.email_set` | a person's email is set |
| 3 | `FRONT_FOREIGN_PEOPLE_REMOVED` | `people.removed` | a person is removed |

Front's system declaration (T634b) sets `.foreign` to this catalog; this package does not depend on it.

## Files

| File | Content |
|---|---|
| `front_foreign.h`, `front_foreign.c` | the kind names and the catalog |
| `front_foreign.lock` | produced by `python3 -I -B tools/evlock.py write systems/front/foreign` |
| `tests/front_foreign_lock_test.c` | `front_foreign_lock_matches`: the lock against the catalog through `lib/rt/evcat` |
| `tests/front_foreign_entries_test.c` | name, scope, count, the owner entries by pointer, kinds, resolution, the lock's lines, hashes and ranges |
