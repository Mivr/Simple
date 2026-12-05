# tally.counts catalog

The subsystem catalog of the `counts` subsystem of the `tally` system of the sample application (scope 1, kinds from
4096). Section 4.1 of `plan/wave5/runtime.md` is the contract. It lists the library catalogs `roll`, `clock`, `call`, `declare` and `caller`, so that their entries have kinds in this
subsystem (the entries are listed once, after the three own ones, and the libraries in the same order). Section 5.6 of
`plan/wave5/host.md` ("The catalog edit") is the contract of the growth (kinds 4100 to 4109, task T563a).

| Index | Kind | Entry | Fixed part | Tail (most) |
|---|---|---|---|---|
| 0 | `COUNTS_ADD` 4096 | `counts.add` | 24 bytes (`counts_add`) | text, 32 |
| 1 | `COUNTS_ADDED` 4097 | `counts.added` | 24 bytes (`counts_added`) | none |
| 2 | `COUNTS_REFUSED` 4098 | `counts.refused` | 16 bytes (`counts_refused`) | none |
| 3 | `COUNTS_ROLL_PRESENT` 4099 | `roll.present` (library) | 16 bytes (`roll_present`) | text, 32 |
| 4 | `COUNTS_ASK_ADD` 4100 | `counts.ask_add` (own, internal) | 40 bytes (`counts_ask_add`) | none |
| 5 | `COUNTS_ASK_SHOW` 4101 | `counts.ask_show` (own, internal) | 40 bytes (`counts_ask_show`) | none |
| 6 | `COUNTS_ANSWERED` 4102 | `counts.answered` (own, internal) | 56 bytes (`counts_answered`) | text, 4,096 (`text_bytes`) |
| 7 | `COUNTS_CLOCK_TICK` 4103 | `clock.tick` (library) | 16 bytes | none |
| 8 | `COUNTS_CALL_ASKED` 4104 | `call.asked` (library) | 32 bytes (`call_request`) | arguments, 65,472 |
| 9 | `COUNTS_CALL_REPLY` 4105 | `call.reply` (library) | 16 bytes (`call_reply`) | rows, 65,488 |
| 10 | `COUNTS_DECLARE_ROW` 4106 | `declare.row` (library) | 48 bytes | wire, 32,768 |
| 11 | `COUNTS_CALLER_ASK` 4107 | `caller.ask` (library) | 16 bytes | email and name, 318 |
| 12 | `COUNTS_CALLER_KNOWN` 4108 | `caller.known` (library) | 16 bytes | email, 254 |
| 13 | `COUNTS_CALLER_REFUSED` 4109 | `caller.refused` (library) | 16 bytes | email, 254 |

Ranges: `counts.add` `counter` 1..1000, `amount` -1000..1000, `label_bytes` 0..32; `counts.added` `total`
-5000..5000, `counter` 1..64; `counts.refused` `reason` 1..2 and no range on `counter` (a refusal echoes what it was
given). Refusal reasons: `COUNTS_REFUSED_FULL` 1, `COUNTS_REFUSED_UNKNOWN` 2.

The three own entries of the tool group start with the 32-byte `call_request` (`call`), described by the rows
`call.ticket.conn`, `call.ticket.person`, `call.ticket.tool`, `call.ticket.caller`, `call.ticket.reserved` (reserved),
`call.starts`, `call.address.system`, `call.address.slot` and `call.args_bytes`; `call.args_bytes` is a plain field in
them (the typed records carry no arguments), never a tail part. Ranges: `call.ticket.tool` 0..159, `call.ticket.caller`
1..3, `call.address.system` 1..16, `call.address.slot` 1..5, `call.args_bytes` 0..65,472 in all three; `counts.ask_add`
`counter` 1..64 and `amount` -1,000..1,000; `counts.ask_show` `counter` 1..64; `counts.answered` `total` -5,000..5,000,
`counter` 0..64, `amount` -1,000..1,000, `text_bytes` 0..4,096 (the tail part) and `outcome` 1..5. Outcomes:
`COUNTS_OUTCOME_ADDED` 1, `SHOWN` 2, `FULL` 3, `BAD_ARGUMENTS` 4, `BROKEN` 5. The own entries are internal (they never
leave the subsystem); the library entries are external, as their library catalogs declare them.

## `clock.wake`

`clock.wake` (`COUNTS_CLOCK_WAKE` 4110, index 14) is appended after the last entry, so no kind listed before it moves;
`clock.tick` is now 16 bytes (`at_s`, `asked_s`), so its line and the head of `counts.lock` changed and the lock was
produced again with `tools/evlock.py write`. `tests/counts_wake_test.c` checks both against
`tests/counts_before_wake.lock`, this catalog's lock before the wake (`no_listed_kind_moves`,
`every_listing_lock_is_produced_again`). No module emits or folds the wake yet.

## Files

| File | Content |
|---|---|
| `counts_catalog.h`, `counts_catalog.c` | structs, constants, field rows, entries and the catalog |
| `counts.lock` | produced by `python3 -I -B tools/evlock.py write systems/demo_tally/counts/catalog` |
| `tests/counts_lock_test.c` | the lock against the catalog through `lib/rt/evcat` |
| `tests/counts_catalog_test.c` | name, scope, kind numbers, kind to entry, the lock's lines, hashes, head and ranges |
| `tests/counts_rows_test.c` | every row against its struct, entry attributes, offsets, largest payloads |
| `tests/counts_payload_test.c` | every range at its edge and one past, lengths, tails and reserved bytes |
| `tests/counts_ask_rows_test.c` | the rows of the three own entries against their structs, the nine rows of the call prefix, tails, largest payloads, the new constants |
| `tests/counts_ask_payload_test.c` | the payloads of the three own entries full, empty and one off: every range, the length, the tail, the reserved bytes |
