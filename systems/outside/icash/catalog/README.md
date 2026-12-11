# outside.icash catalog

The subsystem catalog of the `icash` subsystem of the `outside` system of the club application (Outside, system 3,
scope 1, kinds from 4096; `plan/wave5/port.md` sections 4.5 and 4.7 are the contract). It holds the nine own records of
the iCash connector and lists the libraries `clock`, `io` and `outcall`, so the entries it uses have kinds in this
subsystem. It has no tool rows: the `sync` family's tools are Front's and the `sync` subsystem's. Its `pos.*` and
`call.request_3` kinds, and the mirror inputs the walk puts, are in `systems/outside/foreign` (T676a).

| Index | Kind | Entry | Border | Fixed part | Tail |
|---|---|---|---|---|---|
| 0 | `ICASH_STARTED` 4096 | `icash.started` | external | 64 (`icash_started`) | none |
| 1 | `ICASH_ENDED` 4097 | `icash.ended` | external | 64 (`icash_ended`) | none |
| 2 | `ICASH_PARSE_NEXT` 4098 | `icash.parse_next` | internal | 160 (`icash_parse_next`) | none |
| 3 | `ICASH_PULL_AGAIN` 4099 | `icash.pull_again` | internal | 64 (`icash_pull_again`) | none |
| 4 | `ICASH_UNSURE` 4100 | `icash.unsure` | internal | 8 (`icash_unsure`) | none |
| 5 | `ICASH_CLOCK_TICK` 4101 | `clock.tick` | library | | |
| 6 | `ICASH_IO_BLOB_STORED` 4102 | `io.blob_stored` | library | | |
| 7 | `ICASH_OUTCALL_WANT` 4103 | `outcall.want` | library | | |
| 8 | `ICASH_OUTCALL_GO` 4104 | `outcall.go` | library | | |
| 9 | `ICASH_OUTCALL_RESULT` 4105 | `outcall.result` | library | | |
| 10 | `ICASH_OUTCALL_DONE` 4106 | `outcall.done` | library | | |
| 11 | `ICASH_OUTCALL_REQUEST` 4107 | `outcall.request` | library | | |
| 12 | `ICASH_OUTCALL_ANSWERED` 4108 | `outcall.answered` | library | | |
| 13 | `ICASH_LISTED` 4109 | `icash.listed` | internal | 72 (`icash_listed`) | none |
| 14 | `ICASH_QUEUED` 4110 | `icash.queued` | internal | 72 (`icash_queued`) | none |
| 15 | `ICASH_REFUSAL_TEXT` 4111 | `icash.refusal_text` | internal | 68 (`icash_refusal_text`) | none |
| 16 | `ICASH_PARSE_SLICE` 4112 | `icash.parse_slice` | internal | 56 (`icash_parse_slice`) | none |

Entries 13 to 15 are appended after the libraries by ruling BG (T672a), entry 16 by ruling BH1 (T672c): a catalog only
grows, so no kind before them
moves.

Of `io` only `io.blob_stored` is listed (Outside has no `io.blob_part` or `io.blob_close`, D46). No record holds a
time: the time of a call is the head time of its `icash.started` and `icash.ended` (port 4.7). No record holds a
secret or a session: the codec's argument and result bytes are the 56 and 48 bytes of the types below.

## Own records

`icash.started` (external, so the shared `outside.status` folds it): the sync module's call, emitted with its
`outcall.want`; its fold opens the call.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `call` | u32 | call number |
| 4 | `operation` | u16, 1..10 | operation (`ICASH_OP_*`) |
| 6 | `reserved` | u16 | zero |
| 8 | `arg` | u8[56] | the `icash_arg` of the want |

`icash.ended` (external): emitted on the call's `outcall.done`; its fold closes the call and sets the counts.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `call` | u32 | call number |
| 4 | `operation` | u16, 1..10 | operation |
| 6 | `note` | u8, 0..3 | `ICASH_NOTE_*`: none, stale, not configured, given up |
| 7 | `outcome` | u8, 0..10 | the `outcall` outcome |
| 8 | `http_status` | u16, 0..599 | the record's `status` of port 4.7 (AE3: kept where the record has a field) |
| 10 | `retry_after_s` | u16, 0..3,600 | as capped by the queue |
| 12 | `commands` | u32 | commands the codec read |
| 16 | `done` | u8[48] | the `icash_done` the parse module returned |

`icash.parse_next` (internal): the continuation of a bounded walk; its fold opens or advances the walk, and no module
handles it (finding 23).

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `go_seq` | u64 | `seq` of the `outcall.go` the walk answers |
| 8 | `call` | u32 | call number |
| 12 | `operation` | u16, 1..10 | operation |
| 14 | `phase` | u8, 0..7 | the parse module's own step within the walk |
| 15 | `reserved` | u8 | zero |
| 16 | `offset` | u32, 0..1,048,576 | start of the next array element in the blob |
| 20 | `rows` | u32, 0..1,048,576 | records read so far |
| 24 | `hash` | u8[32] | hash of the blob |
| 56 | `arg` | u8[56] | the call's `icash_arg` (the window) |
| 112 | `done` | u8[48] | the running `icash_done` |

`icash.pull_again` (internal): emitted by a parse module on a routed refusal of a put in its walk's `seq` range; folded
by the sync module to pull the window again (port 4.7). Fields: `operation` u16 1..10, `reserved` u8[6] zero, `arg` u8[56].

`icash.unsure` (internal): emitted by the sync module on a routed refusal of its own change or category result;
folded to run the operation's unknown-outcome row. Fields: `change` u32 (the change or group the result was for, any
value), `operation` u16 6..10 (`ADD` to `GROUP_UPDATE`), `reserved` u16 zero.

`icash.listed` (internal, ruling BG1): one chunk of up to 16 receipt ids of a `COMPLETED` or `OPEN` listing, emitted by
`icash_parse_receipts` (T672d) for each chunk of a listing walk slice; `icash_sync` handles it and decides which ids need a
detail fetch. The fields are the old `icash_listed_t`, byte for byte (BC2: `flags` and `prev_id` are read by
`icash_sync` to find the open receipts that left the open list; the ruling names `listing`, `ids`, `count`).

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `listing` | u8, 1..2 | `ICASH_LISTING_COMPLETED` 1, `ICASH_LISTING_OPEN` 2 (the old `pass`) |
| 1 | `count` | u8, 0..16 | ids used (the old `n`); `icash_sync` checks that exactly the first `count` ids are not zero |
| 2 | `flags` | u8, 0..3 | `ICASH_LISTED_END` 1 (the last chunk of the listing), `ICASH_LISTED_UNSORTED` 2 |
| 3 | `reserved` | u8 | zero |
| 4 | `prev_id` | u32 | the id listed before `ids[0]` in the walk |
| 8 | `ids` | u32[16] | receipt ids |

`icash.queued` (internal, ruling BG1): emitted by `icash_sync`'s handler of `icash.listed` with the ids that need a detail
fetch; its fold fills the receipt queue (AE1). The old `icash_queued_t`: `listing` u8 1..2, `count` u8 0..16, `overflow`
u8 0..1 (a completed listing offered more ids than the queue had room for), `reserved` u8 and `reserved_tail` u32 zero,
`ids` u32[16].

`icash.refusal_text` (internal, ruling BG2): the POS's refusal text of a write, emitted by the parse module that reads the
inline answer (`icash_parse_menu`, T672c) in the step of the answer and before its `outcall.result`; `icash_sync` folds it
into the reason slot of its open call and puts it into `pos.change_refused` or `pos.category_refused`. Fields: `call` u32
(the call it belongs to), `reason` char[64] (as `pos_failure.reason`).

`icash.parse_slice` (internal, ruling BH1): the order to read the next slice of a parse walk. A parse module's
`clock.tick` handler emits it for its own open walk, from the state its `icash.parse_next` fold keeps; the same module
handles it in the same cascade, so the engine opens the blob window (the payload names the hash, ruling A6) and the
handler emits the slice's puts and `icash.parse_next`, or the walk's `outcall.result`. Each parse module handles only the
slices of its own walks (the `go_seq` of a walk it opened). No fold reads it.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `go_seq` | u64 | `seq` of the `outcall.go` the walk answers |
| 8 | `hash` | u8[32] | hash of the blob |
| 40 | `offset` | u32, 0..1,048,576 | start of the next array element in the blob |
| 44 | `rows` | u32, 0..1,048,576 | records read so far |
| 48 | `phase` | u8, 0..7 | the parse module's own step within the walk |
| 49 | `reserved` | u8[7] | zero |

`ICASH_OP_LOGIN` (0) names the login call (build table entry 0, ruling BH2) in `outcall.want` and `outcall.go`; no own
record carries it (their `operation` ranges stay 1..10).

## Types

`icash_arg` (56 bytes, the codec argument carried by `outcall.want`, `outcall.go`, `icash.started`, `icash.pull_again`,
`icash.parse_next`) and `icash_done` (48 bytes, the result carried by `outcall.result`, `outcall.done`, `icash.ended`,
`icash.parse_next`) keep the layouts of the old `icash_arg_t` and `icash_done_t`, and the numbers `ICASH_OP_*`,
`ICASH_NOTE_*`, `ICASH_ANSWER_*` and the flag bits. `now_utc`, `from_utc` and `mark_utc` of the argument are data
times that set a window (4.7); `newest_utc` of the result is the data time of the newest receipt.

## Choices where the design is silent

The design (4.7) names the fields of `started` and `ended` and `parse_next` and `pull_again` only in part; this
catalog fixes: `started` carries the whole argument (the old record's 64 bytes), `ended` carries `note`, `commands` and
the result (the old record without its `now_utc`), `parse_next` carries the call, operation, argument and running result
so that the next slice can be built from the fold of the record alone (AD1), `unsure` carries the change and the
operation. `phase` is bounded only to 0..7; the parse module gives the values their meaning.

## `clock.wake`

`clock.wake` (`ICASH_CLOCK_WAKE` 4113, index 17) is appended after the last entry, so no kind listed before it moves;
`clock.tick` is now 16 bytes (`at_s`, `asked_s`), so its line and the head of `icash.lock` changed and the lock was
produced again with `tools/evlock.py write`. `tests/icash_wake_test.c` checks both against
`tests/icash_before_wake.lock`, this catalog's lock before the wake (`no_listed_kind_moves`,
`every_listing_lock_is_produced_again`). No module emits or folds the wake yet.

## `icash.tills_set`

`icash.tills_set` (`ICASH_TILLS_SET` 4114, index 18) is appended after `clock.wake` by T679a, so no kind listed before
it moves and the lock grows by one line. It is internal and consumed: the club's start posts it when the venue's
register map in the host's credentials file differs from the folded `icash.tills`. It is 224 bytes: four lists of 8
ids (door and bar registers, cash and card pay types), 4 tip items of 20 bytes, the 4 tip lengths (0..20), the four id
counts (0..8), the tip count (0..4) and 7 reserved bytes. All zero counts mean no map.

## Files

| File | Content |
|---|---|
| `icash_catalog.h`, `icash_catalog.c` | kinds, constants, types, field rows, entries and the catalog |
| `icash.lock` | produced by `python3 -I -B tools/evlock.py write systems/outside/icash/catalog` |
| `tests/icash_lock_test.c` | layout and the lock against the catalog through `lib/rt/evcat` |
| `tests/icash_catalog_test.c` | name, scope, kind numbers, libraries, no collision, lock lines and head |
| `tests/icash_rows_test.c` | every own entry's rows against its struct, borders, no time or secret field |
| `tests/icash_payload_test.c` | every range at its edge and one past, reserved bytes, short and long parts |
| `tests/icash_types_test.c` | the 56 and 48 byte types, round trips through each record, the old numbers |
| `tests/icash_values_fuzz.c` | layout and value check of every own entry, the appended four included, against a model in standard C |
