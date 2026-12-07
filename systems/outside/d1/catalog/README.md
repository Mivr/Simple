# outside.d1 catalog

The subsystem catalog of the `d1` subsystem of the `outside` system of the club application (Outside, system 3,
scope 2, kinds from 8192; `plan/wave5/port.md` sections 4.5 and 4.7 are the contract). It holds the six own records of
the D1 connector (the reservations database of the booking site) and lists the libraries `clock`, `io` and `outcall`,
so the entries it uses have kinds in this subsystem. It has no tool rows: the `sync` family's tools are Front's and the
`sync` subsystem's. Its `resv.apply`, `resv.fail` and `call.request_3` kinds, and the mirror inputs the walks put, are in
`systems/outside/foreign` (T676a). `sync.run_wanted` is the `sync` catalog's external entry (T670d), folded by the sync
module of this subsystem; it is not listed here.

| Index | Kind | Entry | Border | Fixed part | Tail |
|---|---|---|---|---|---|
| 0 | `D1_STARTED` 8192 | `d1.started` | external | 64 (`d1_started`) | none |
| 1 | `D1_ENDED` 8193 | `d1.ended` | external | 64 (`d1_ended`) | none |
| 2 | `D1_PARSE_NEXT` 8194 | `d1.parse_next` | internal | 160 (`d1_parse_next`) | none |
| 3 | `D1_PULL_AGAIN` 8195 | `d1.pull_again` | internal | 64 (`d1_pull_again`) | none |
| 4 | `D1_UNSURE` 8196 | `d1.unsure` | internal | 8 (`d1_unsure`) | none |
| 5 | `D1_CLOCK_TICK` 8197 | `clock.tick` | library | | |
| 6 | `D1_IO_BLOB_STORED` 8198 | `io.blob_stored` | library | | |
| 7 | `D1_OUTCALL_WANT` 8199 | `outcall.want` | library | | |
| 8 | `D1_OUTCALL_GO` 8200 | `outcall.go` | library | | |
| 9 | `D1_OUTCALL_RESULT` 8201 | `outcall.result` | library | | |
| 10 | `D1_OUTCALL_DONE` 8202 | `outcall.done` | library | | |
| 11 | `D1_OUTCALL_REQUEST` 8203 | `outcall.request` | library | | |
| 12 | `D1_OUTCALL_ANSWERED` 8204 | `outcall.answered` | library | | |
| 13 | `D1_PARSE_SLICE` 8205 | `d1.parse_slice` | internal | 56 (`d1_parse_slice`) | none |

Entry 13 is appended after the libraries by ruling BH1 (T673c): a catalog only grows, so no kind before it moves.

Of `io` only `io.blob_stored` is listed (Outside has no `io.blob_part` or `io.blob_close`, D46). No record holds a
time: the time of a call is the head time of its `d1.started` and `d1.ended` (port 4.7). No record holds a secret or a
manage token: the codec's argument and result bytes are the 56 and 48 bytes of the types below, and the token is
computed by a template segment of the request (D47).

## Own records

`d1.started` (external, so the shared `outside.status` folds it): the sync module's call, emitted with its
`outcall.want`; its fold opens the call.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `call` | u32 | call number |
| 4 | `operation` | u16, 1..7 | operation (`D1_OP_*`) |
| 6 | `reserved` | u16 | zero |
| 8 | `arg` | u8[56] | the codec argument of the want (one of the four `d1_arg_*` shapes, by operation) |

`d1.ended` (external): emitted on the call's `outcall.done`; its fold closes the call and sets the counts. Its first
fields are at the offsets of `icash.ended`, so the shared status module reads both alike; D1 has no `note`, so byte 6 is
reserved.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `call` | u32 | call number |
| 4 | `operation` | u16, 1..7 | operation |
| 6 | `reserved` | u8 | zero |
| 7 | `outcome` | u8, 0..10 | the `outcall` outcome |
| 8 | `http_status` | u16, 0..599 | the record's `status` of port 4.7 (AE3: kept where the record has a field) |
| 10 | `retry_after_s` | u16, 0..3,600 | as capped by the queue |
| 12 | `commands` | u32 | commands the codec read |
| 16 | `done` | u8[48] | the result the parse module returned (one of the four `d1_done_*` shapes, by operation) |

`d1.parse_next` (internal): the continuation of a bounded walk; its fold opens or advances the walk, and no module
handles it (finding 23).

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `go_seq` | u64 | `seq` of the `outcall.go` the walk answers |
| 8 | `call` | u32 | call number |
| 12 | `operation` | u16, 1..5 | operation (a read that returns a list: the five `D1_OP_RESV_CHANGED` to `D1_OP_SERIES`) |
| 14 | `phase` | u8, 0..7 | the parse module's own step within the walk |
| 15 | `reserved` | u8 | zero |
| 16 | `offset` | u32, 0..1,048,576 | start of the next array element in the blob |
| 20 | `rows` | u32, 0..1,048,576 | records read so far |
| 24 | `hash` | u8[32] | hash of the blob |
| 56 | `arg` | u8[56] | the call's argument (the window) |
| 112 | `done` | u8[48] | the running result |

`d1.parse_slice` (internal, ruling BH1): the order to read the next slice of a walk. `d1_parse`'s `clock.tick` handler
emits it for its open walk, from the state its `d1.parse_next` fold keeps; the same module handles it in the same
cascade, so the engine opens the blob window (the payload names the hash, ruling A6), and the handler emits the slice's
puts and `d1.parse_next`, or the walk's `outcall.result`. Its fold in `d1_parse` marks where the slice's puts start.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `go_seq` | u64 | `seq` of the `outcall.go` the walk answers |
| 8 | `hash` | u8[32] | hash of the blob |
| 40 | `offset` | u32, 0..1,048,576 | start of the next array element in the blob |
| 44 | `rows` | u32, 0..1,048,576 | records read so far |
| 48 | `phase` | u8, 0..7 | the parse module's own step within the walk |
| 49 | `reserved` | u8[7] | zero |

`d1.pull_again` (internal): emitted by `d1_parse` on a routed refusal of a put in its walk's `seq` range; folded by the
sync module to pull the window again (port 4.7). Fields: `operation` u16 1..5, `reserved` u8[6] zero, `arg` u8[56].

`d1.unsure` (internal): emitted by `d1_sync` on a routed refusal of its own `resv.apply` or `resv.fail`; its fold sends
the push of that change to the `CHECK` phase before anything else, as `D1_DONE_UNSURE` does today (port 4.7). Fields:
`change` u32 (the change the result was for, any value), `reserved` u32 zero. Only a push can be unsure, so there is no
operation field; a change the module no longer holds changes nothing.

## Types

The argument has four shapes, chosen by `operation`, each 56 bytes with the old layout and numbers:

| Shape | Operations | Fields (offset) |
|---|---|---|
| `d1_arg_page` | `RESV_ALL`, `EVENTS`, `SERIES` | `after_row` (0), `after_issued` (16), `page` (32), `flags` (34, `D1_PAGE_*`) |
| `d1_arg_changed` | `RESV_CHANGED` | `from_ms` (0), `from_id` (8), `page` (24) |
| `d1_arg_missing` | `RESV_MISSING` | `after` (0), `upto` (16), `count` (32), `from_lowest` (34) |
| `d1_arg_change` | `CHECK`, `PUSH` | `change` (0), `rounds` (4), `kind`, `fields`, `texts`, `resv` (8), `table` (24), `notes_hash` (40), `arrival_min` (48), `party` (50) |

`d1_arg_change` is the 56-byte argument of the old `d1_arg_change_t`, `notes_hash` at offset 40, unchanged (4.7, J11).
`from_ms` of `d1_arg_changed` and `last_ms` of `d1_done_changed` are data times (the mark of the changed-reservations
pull), as in the table of 4.7. The result has four 48-byte shapes with the verdict (`D1_DONE_*`) as byte 0: `d1_done_page`,
`d1_done_changed`, `d1_done_missing` (with `dropped`) and `d1_done_change` (with `change`). Names are the old ones
without the `_t`, and `reserved2`, `reserved3` are `reserved_tail` or `reserved_gap` (no name of one or two letters).
Old `D1_OP_*`, `D1_DONE_*` and `D1_PAGE_*` numbers are kept.

## Added beyond port 4.7's field lists (BC2)

Each field and the module that reads it.

| Record | Added field | Read by |
|---|---|---|
| `d1.started` | `arg` (the whole 56 bytes) | `d1_sync`: the fold opens the call with its window; `outside.status` ignores it |
| `d1.ended` | `commands`, `done` (48), `http_status`, `retry_after_s` | `d1_sync`: the fold of the closing record alone sets the verdict's counts, the next period and the retry |
| `d1.parse_next` | `call`, `operation`, `arg`, `done` | `d1_parse`: the next slice is built from the fold of the record alone (AE1) |
| `d1.pull_again` | `arg` | `d1_sync`: the window to pull again |

## Choices where the design is silent

- `unsure` carries the change only. 4.7 says a routed refusal of `resv.apply` or `resv.fail` sends the change to the
  `CHECK` phase; the rounds count and the phase are in the sync module's own state and its fold reads them there.
- `pull_again` and `parse_next` take operations 1..5 (the reads that return lists), not `CHECK` or `PUSH`, which answer
  inline. `started` and `ended` take 1..7.
- `ended` has a reserved byte where `icash.ended` has `note`: D1 has no note. The layouts agree elsewhere.
- `phase` of `parse_next` is bounded only to 0..7; `d1_parse` gives the values their meaning.
- The verdict byte of `done` is not range-checked in the catalog (the four shapes share byte 0 and a stored result is
  checked in code, T1).

## `clock.wake`

`clock.wake` (`D1_CLOCK_WAKE` 8206, index 14) is appended after the last entry, so no kind listed before it moves;
`clock.tick` is now 16 bytes (`at_s`, `asked_s`), so its line and the head of `d1.lock` changed and the lock was
produced again with `tools/evlock.py write`. `tests/d1_wake_test.c` checks both against `tests/d1_before_wake.lock`,
this catalog's lock before the wake (`no_listed_kind_moves`, `every_listing_lock_is_produced_again`). No module emits or
folds the wake yet.

## `d1.brands_set`

`d1.brands_set` (`D1_BRANDS_SET` 8207, index 15) is appended after `clock.wake` by T679a, so no kind listed before it
moves and the lock grows by one line. It is internal and consumed: the club's start posts it when the brands in the
host's credentials file differ from the folded `d1.brands`. Its 8 fixed bytes hold the count (0..8, `EV_TAIL_COUNT`) and
7 reserved bytes; the tail holds that many records of 96 bytes (`d1_brand_row`: the outside id, the brand number 1..8,
the name length 1..28, the address length 1..40, the name and the address), at most 768 bytes.

## Files

| File | Content |
|---|---|
| `d1_catalog.h`, `d1_catalog.c` | kinds, constants, types, field rows, entries and the catalog |
| `d1.lock` | produced by `python3 -I -B tools/evlock.py write systems/outside/d1/catalog` |
| `tests/d1_lock_test.c` | layout and the lock against the catalog through `lib/rt/evcat` |
| `tests/d1_catalog_test.c` | name, scope, kind numbers, libraries, no collision, lock lines and head |
| `tests/d1_rows_test.c` | every own entry's rows against its struct, borders, no time or secret field |
| `tests/d1_payload_test.c` | every range at its edge and one past, reserved bytes, short and long parts |
| `tests/d1_types_test.c` | the 56 and 48 byte shapes, round trips through each record, the old numbers |
| `tests/d1_values_fuzz.c` | layout and value check of every own entry, the appended one included, against a model in standard C |
