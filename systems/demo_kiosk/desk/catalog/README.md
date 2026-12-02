# kiosk.desk catalog

The subsystem catalog of the `desk` subsystem of the `kiosk` system of the sample application (scope 1, kinds from
4096). Section 4.6 of `plan/wave5/runtime.md` is the contract. It lists the library catalog `roll`, so that
`roll.present` has a kind in this subsystem. Its entry hashes and head equal the lock text of the section; its one range line differs (`outcome 1 6`, ruling T3).

| Index | Kind | Entry | Border | Fixed part | Tail (most) |
|---|---|---|---|---|---|
| 0 | `DESK_ASK` 4096 | `desk.ask` | internal | 16 bytes (`desk_ask`) | text, 32 |
| 1 | `DESK_WAITING` 4097 | `desk.waiting` | internal | 8 bytes (`desk_waiting`) | none |
| 2 | `DESK_ANSWER` 4098 | `desk.answer` | internal | 24 bytes (`desk_answer`) | none |
| 3 | `DESK_ROLL_PRESENT` 4099 | `roll.present` (library) | external | 16 bytes (`roll_present`) | text, 32 |

Ranges: `request` 0..255 in all three own entries, `label_bytes` 0..32 in `desk.ask`, `outcome` 1..6 in
`desk.answer`. `desk.ask.counter` and `desk.ask.amount` have no range: the desk judges them itself and answers
outcome 4. Outcomes: `DESK_OUTCOME_ADDED` 1, `FULL` 2, `UNKNOWN` 3, `REJECTED` 4, `DUPLICATE` 5, `OTHER` 6 (refused for a reason the desk does not know: a waiting module always completes
the conversation).

## Files

| File | Content |
|---|---|
| `desk_catalog.h`, `desk_catalog.c` | structs, constants, field rows, entries and the catalog |
| `desk.lock` | produced by `python3 -I -B tools/evlock.py write systems/demo_kiosk/desk/catalog` |
| `tests/desk_lock_test.c` | the lock against the catalog through `lib/rt/evcat` |
| `tests/desk_catalog_test.c` | name, scope, kind numbers, kind to entry, the lock's lines, hashes, head and ranges |
| `tests/desk_rows_test.c` | every row against its struct, entry attributes, offsets, largest payloads |
| `tests/desk_payload_test.c` | every range at its edge and one past, lengths, tails and reserved bytes |
