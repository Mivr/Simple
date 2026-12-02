# tally.counts catalog

The subsystem catalog of the `counts` subsystem of the `tally` system of the sample application (scope 1, kinds from
4096). Section 4.1 of `plan/wave5/runtime.md` is the contract. It lists the library catalog `roll`, so that
`roll.present` has a kind in this subsystem.

| Index | Kind | Entry | Fixed part | Tail (most) |
|---|---|---|---|---|
| 0 | `COUNTS_ADD` 4096 | `counts.add` | 24 bytes (`counts_add`) | text, 32 |
| 1 | `COUNTS_ADDED` 4097 | `counts.added` | 24 bytes (`counts_added`) | none |
| 2 | `COUNTS_REFUSED` 4098 | `counts.refused` | 16 bytes (`counts_refused`) | none |
| 3 | `COUNTS_ROLL_PRESENT` 4099 | `roll.present` (library) | 16 bytes (`roll_present`) | text, 32 |

Ranges: `counts.add` `counter` 1..1000, `amount` -1000..1000, `label_bytes` 0..32; `counts.added` `total`
-5000..5000, `counter` 1..64; `counts.refused` `reason` 1..2 and no range on `counter` (a refusal echoes what it was
given). Refusal reasons: `COUNTS_REFUSED_FULL` 1, `COUNTS_REFUSED_UNKNOWN` 2.

## Files

| File | Content |
|---|---|
| `counts_catalog.h`, `counts_catalog.c` | structs, constants, field rows, entries and the catalog |
| `counts.lock` | produced by `python3 -I -B tools/evlock.py write systems/demo_tally/counts/catalog` |
| `tests/counts_lock_test.c` | the lock against the catalog through `lib/rt/evcat` |
| `tests/counts_catalog_test.c` | name, scope, kind numbers, kind to entry, the lock's lines, hashes, head and ranges |
| `tests/counts_rows_test.c` | every row against its struct, entry attributes, offsets, largest payloads |
| `tests/counts_payload_test.c` | every range at its edge and one past, lengths, tails and reserved bytes |
