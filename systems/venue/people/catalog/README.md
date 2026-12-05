# venue.people catalog

The subsystem catalog of the `people` subsystem of the `venue` system of the club application (scope 2, kinds from
8192; `plan/wave5/port.md` section 4.3 is the contract, `plan/wave5/host.md` 5.1 the shape of the ask and view). It
lists the libraries `clock`, `call`, `declare` and `caller`, so their entries have kinds in this subsystem. Its
`call.request_1` and `endpoints.verdict` are in `systems/venue/foreign`.

| Index | Kind | Entry | Border | Fixed part | Tail (most) |
|---|---|---|---|---|---|
| 0 | `PEOPLE_ADD` 8192 | `people.add` | internal | 40 (`people_add`) | name, email: 128 |
| 1 | `PEOPLE_UPDATE` 8193 | `people.update` | internal | 48 (`people_update`) | name, email: 128 |
| 2 | `PEOPLE_REMOVE` 8194 | `people.remove` | internal | 40 (`people_remove`) | none |
| 3 | `PEOPLE_ADDED` 8195 | `people.added` | external | 8 (`people_added`) | name, email: 128 |
| 4 | `PEOPLE_NAMED` 8196 | `people.named` | external | 8 (`people_named`) | name: 64 |
| 5 | `PEOPLE_EMAIL_SET` 8197 | `people.email_set` | external | 8 (`people_email_set`) | email: 64 |
| 6 | `PEOPLE_REMOVED` 8198 | `people.removed` | external | 8 (`people_removed`) | none |
| 7 | `PEOPLE_REJECTED` 8199 | `people.rejected` | external | 12 (`people_rejected`) | none |
| 8 | `PEOPLE_ANSWERED` 8200 | `people.answered` | internal | 48 (`people_answered`) | text: 4,096 |
| 9 | `PEOPLE_SEED_NEXT` 8201 | `people.seed_next` | internal | 8 (`people_seed_next`) | none |
| 10 | `PEOPLE_IMPORTED_CALL` 8202 | `people.imported_call` | internal, recorded only | 8 (`people_imported_call`) | none |
| 11 | `PEOPLE_CLOCK_TICK` 8203 | `clock.tick` | library | | |
| 12 | `PEOPLE_CALL_ASKED` 8204 | `call.asked` | library | | |
| 13 | `PEOPLE_CALL_REPLY` 8205 | `call.reply` | library | | |
| 14 | `PEOPLE_DECLARE_ROW` 8206 | `declare.row` | library | | |
| 15 | `PEOPLE_CALLER_ASK` 8207 | `caller.ask` | library | | |
| 16 | `PEOPLE_CALLER_KNOWN` 8208 | `caller.known` | library | | |
| 17 | `PEOPLE_CALLER_GONE` 8209 | `caller.gone` | library | | |
| 18 | `PEOPLE_CALLER_REFUSED` 8210 | `caller.refused` | library | | |

The three request entries and `people.answered` start with the 32-byte `call_request` (nine rows, ranges as the
counter's). Ranges: `person` 1..4,294,967,295 in the requests and in `added`, `named`, `email_set`, `removed`
(`rejected` and `answered` carry 0 and any value); name and email lengths 0..64 (`named` 1..64); `*_given` and
`include_removed` 0..1; `rejected` `request` 1..4 (add, update, remove, caller) and `reason` 1..7 (the old codes);
`answered` `outcome` 1..5 (read, changed, unchanged, refused, bad arguments), `reason` 0..7 (0 is the internal-failure
text of a refused outcome), `text_bytes` 0..4,096 (the argument error text, the request's email for an `EMAIL_TAKEN`
refusal, or the internal-failure text); `seed_next` `next` 0..128 and `done` 0..1. `people.imported_call` takes any
value (the converter's record, nothing consumes it).

`people_table` holds the four tool rows (`list_people`, `add_person`, `update_person`, `remove_person`) byte for byte
as `tools/parity/golden/rows/people.txt`; its row index is the call ticket's `tool` (`PEOPLE_TOOL_*`). It has no family,
action or endpoint row (Front's table has them).

## `clock.wake`

`clock.wake` (`PEOPLE_CLOCK_WAKE` 8211, index 19) is appended after the last entry, so no kind listed before it moves;
`clock.tick` is now 16 bytes (`at_s`, `asked_s`), so its line and the head of `people.lock` changed and the lock was
produced again with `tools/evlock.py write`. `tests/people_wake_test.c` checks both against
`tests/people_before_wake.lock`, this catalog's lock before the wake (`no_listed_kind_moves`,
`every_listing_lock_is_produced_again`). No module emits or folds the wake yet.

## Files

| File | Content |
|---|---|
| `people_catalog.h`, `people_catalog.c` | structs, constants, field rows, entries and the catalog |
| `people_table.c` | the four tool rows |
| `people.lock` | produced by `python3 -I -B tools/evlock.py write systems/venue/people/catalog` |
| `tests/people_lock_test.c` | layout and the lock against the catalog through `lib/rt/evcat` |
| `tests/people_catalog_test.c` | name, scope, kind numbers, libraries, lock lines and head |
| `tests/people_rows_test.c`, `tests/people_call_rows_test.c` | every row against its struct, borders, tails |
| `tests/people_payload_test.c`, `tests/people_call_payload_test.c` | every range at its edge and one past, lengths, reserved bytes |
| `tests/people_table_test.c` | the tool rows against the golden file and `declare_table_check` |
| `tests/people_values_fuzz.c` | layout and value check of every own entry against a model in standard C |
