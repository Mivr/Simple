# outside.viva catalog

The subsystem catalog of the `viva` subsystem of the `outside` system of the club application (Outside, system 3,
scope 3, kinds from 12288; `plan/wave5/port.md` sections 4.5 and 4.7 are the contract). It holds the six own records of
the Viva connector (card payments, wallets, beneficiaries and account transactions) and lists the libraries `clock`,
`io` and `outcall`, so the entries it uses have kinds in this subsystem. It has no tool rows: the `sync` family's tools
are Front's and the `sync` subsystem's. Its `notify.raise`, `notify.opened`, `notify.rejected` and `call.request_3`
kinds, and the puts the walks send to Money, are in `systems/outside/foreign` (T676a). `sync.run_wanted` is the `sync`
catalog's external entry (T670d), folded by the sync module of this subsystem; it is not listed here.

| Index | Kind | Entry | Border | Fixed part | Tail |
|---|---|---|---|---|---|
| 0 | `VIVA_STARTED` 12288 | `viva.started` | external | 64 (`viva_started`) | none |
| 1 | `VIVA_ENDED` 12289 | `viva.ended` | external | 64 (`viva_ended`) | none |
| 2 | `VIVA_PARSE_NEXT` 12290 | `viva.parse_next` | internal | 160 (`viva_parse_next`) | none |
| 3 | `VIVA_PULL_AGAIN` 12291 | `viva.pull_again` | internal | 64 (`viva_pull_again`) | none |
| 4 | `VIVA_UNSURE` 12292 | `viva.unsure` | internal | 8 (`viva_unsure`) | none |
| 5 | `VIVA_RAISE_REFUSED` 12293 | `viva.raise_refused` | internal | 24 (`viva_raise_refused`) | none |
| 6 | `VIVA_CLOCK_TICK` 12294 | `clock.tick` | library | | |
| 7 | `VIVA_IO_BLOB_STORED` 12295 | `io.blob_stored` | library | | |
| 8 | `VIVA_OUTCALL_WANT` 12296 | `outcall.want` | library | | |
| 9 | `VIVA_OUTCALL_GO` 12297 | `outcall.go` | library | | |
| 10 | `VIVA_OUTCALL_RESULT` 12298 | `outcall.result` | library | | |
| 11 | `VIVA_OUTCALL_DONE` 12299 | `outcall.done` | library | | |
| 12 | `VIVA_OUTCALL_REQUEST` 12300 | `outcall.request` | library | | |
| 13 | `VIVA_OUTCALL_ANSWERED` 12301 | `outcall.answered` | library | | |
| 14 | `VIVA_PARSE_SLICE` 12302 | `viva.parse_slice` | internal | 56 (`viva_parse_slice`) | none |

`viva.parse_slice` was appended after the last entry by T674c (ruling BH1, H4): the lock grows by one line and its
head is the head of fifteen hashes; the fourteen earlier lines are unchanged (`VIVA_APPENDED_COUNT`).

Of `io` only `io.blob_stored` is listed (Outside has no `io.blob_part` or `io.blob_close`, D46). No record holds a
time or a token: the time of a call is the head time of its `viva.started` and `viva.ended` (port 4.7), and the OAuth
token is captured by the HTTPS driver and sent by a template segment, never carried in an event (D47). The 56-byte
argument and the 48-byte result keep the old `viva_arg_t` and `viva_done_t` layouts (J11); the pull's reference time
stays in the argument as `now_utc`.

## Own records

`viva.started` (external, so the shared `outside.status` folds it): the sync module's call, emitted with its
`outcall.want`; its fold opens the call.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `call` | u32 | call number |
| 4 | `operation` | u16, 1..5 | operation (`VIVA_OP_*`) |
| 6 | `reserved` | u16 | zero |
| 8 | `arg` | u8[56] | the codec argument of the want (`viva_arg`) |

`viva.ended` (external): emitted on the call's `outcall.done`; its fold closes the call and sets the counts. Its fields
are at the offsets of `icash.ended` (BC2), so the shared status module reads all three alike; `note` is the old
`VIVA_NOTE_*` byte.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `call` | u32 | call number |
| 4 | `operation` | u16, 1..5 | operation |
| 6 | `note` | u8, 0..3 | `VIVA_NOTE_NONE`, `NOT_CONFIGURED`, `ACCOUNT_OFF`, `GIVEN_UP` |
| 7 | `outcome` | u8, 0..10 | the `outcall` outcome |
| 8 | `http_status` | u16, 0..599 | the record's `status` of port 4.7 (AE3) |
| 10 | `retry_after_s` | u16, 0..3,600 | as capped by the queue |
| 12 | `commands` | u32 | commands the codec read |
| 16 | `done` | u8[48] | the result the parse module or the request module returned (`viva_done`) |

`viva.parse_next` (internal): the continuation of a bounded walk; its fold opens or advances the walk, and no module
handles it (finding 23); the next slice is ordered by `viva.parse_slice`. Same layout as `icash.parse_next`:

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `go_seq` | u64 | `seq` of the `outcall.go` the walk answers |
| 8 | `call` | u32 | call number |
| 12 | `operation` | u16, 1..4 | a read that returns a list (`SALES` to `ACCOUNT_TXNS`) |
| 14 | `phase` | u8, 0..7 | the parse module's own step within the walk |
| 15 | `reserved` | u8 | zero |
| 16 | `offset` | u32, 0..1,048,576 | start of the next array element in the blob |
| 20 | `rows` | u32, 0..1,048,576 | records read so far |
| 24 | `hash` | u8[32] | hash of the blob |
| 56 | `arg` | u8[56] | the call's argument (the window) |
| 112 | `done` | u8[48] | the running result |

`viva.parse_slice` (internal, ruling BH1): the order to read the next slice of a walk. `viva_parse`'s `clock.tick`
handler emits it for its open walk, from the state its `viva.parse_next` fold keeps; the same module handles it in the
same cascade, so the engine opens the blob window (the payload names the hash, ruling A6), and the handler emits the
slice's puts and `viva.parse_next`, or the walk's `outcall.result`. Its fold in `viva_parse` marks where the slice's
puts start. Same layout as `d1.parse_slice`:

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `go_seq` | u64 | `seq` of the `outcall.go` the walk answers |
| 8 | `hash` | u8[32] | hash of the blob |
| 40 | `offset` | u32, 0..1,048,576 | start of the next array element in the blob |
| 44 | `rows` | u32, 0..1,048,576 | records read so far |
| 48 | `phase` | u8, 0..7 | the parse module's own step within the walk |
| 49 | `reserved` | u8[7] | zero |

`viva.pull_again` (internal): emitted by `viva_parse` on a routed refusal of a put in its walk's `seq` range; folded by
the sync module to pull the window again (port 4.7). Fields: `operation` u16 1..4, `reserved` u8[6] zero, `arg` u8[56].

`viva.unsure` (internal): in the row of T670a to d for every connector. Viva has no write, so no outcome of it needs
asking first (4.7: every viva operation is read only and retried); the record is declared so that the five own
records of the family are alike, and nothing in the design emits it yet. Fields: `call` u32, `operation` u16 1..5,
`reserved` u16 zero. A module task that has no use for it leaves it unemitted; a lock may only grow, so deleting it
later would need a new lock.

`viva.raise_refused` (internal, D13, as `books.raise_refused` and `staff.raise_refused`): the sync module's own answer
to a routed refusal of its `notify.raise`; its fold ends the pending mark and nothing is forwarded in answer, so the
next tick's check raises again if the connector is still failing. Fields: `subject` u8[16] (the pair's subject: the
adapter number and the night the failing streak began, as `viva_failing_subject`), `kind` u16 (only
`VIVA_NOTIFY_ADAPTER_FAILING`, 0x0D01, the old kind), `reserved` u8[6] zero.

## Types

`viva_arg` (56 bytes, `now_utc` 0, `from_utc` 8, `to_utc` 16, `mark_utc` 24, `pass_to_utc` 32, `wallet` 40, `page` 48,
`flags` 52) and `viva_done` (48 bytes, `newest_utc` 0, `from_utc` 8, `to_utc` 16, `rows` 24, `put` 28, `skipped` 32,
`error_code` 36, `answer` 40, `flags` 41, `reserved` 42) are the old structs without the `_t`; the window times are
data (the pull's window and mark), as in the table of 4.7. Old `VIVA_OP_*`, `VIVA_ANSWER_*`, `VIVA_ARG_*`,
`VIVA_DONE_*` and `VIVA_NOTE_*` numbers are kept. The session of the old code (`viva_session_t`, `VIVA_SENT_*`,
`VIVA_TOKEN_*`) is not a record: the token is the driver's.

## Added beyond port 4.7's field lists (BC2)

| Record | Added field | Read by |
|---|---|---|
| `viva.started` | `arg` (the whole 56 bytes) | `viva_sync`: the fold opens the call with its window; `outside.status` ignores it |
| `viva.ended` | `commands`, `done` (48), `http_status`, `retry_after_s`, `note` | `viva_sync`: the fold of the closing record alone sets the counts, the next period and the retry |
| `viva.parse_next` | `call`, `operation`, `arg`, `done` | `viva_parse`: the next slice is built from the fold of the record alone (AE1) |
| `viva.pull_again` | `arg` | `viva_sync`: the window to pull again |

## Choices where the design is silent

- **The token call is operation 5, `VIVA_OP_TOKEN`.** 4.7 lists the token call as its own operation (read only, no
  blob), and the request module sends it as its own `outcall.want`, so `started`, `ended` and `unsure` take 1..5. The
  four old operations keep their numbers; `parse_next` and `pull_again` take 1..4 (the reads that return lists). The
  token result is its own 48-byte shape, `viva_done_token`, chosen by operation as d1's result shapes are:
  `expires_in_s` u32 at 0 (seconds, 300 to 86,400: `VIVA_TOKEN_LIFE_MIN_S`, `VIVA_TOKEN_LIFE_MAX_S`), `reserved_gap`
  u8[32] zero, `error_code` u32 at 36, `answer` u8 at 40 (`VIVA_ANSWER_TOKEN`), `flags` u8 at 41 zero, `reserved` u8[6]
  zero; `answer`, `error_code` and `flags` are where `viva_done` has them. It holds no token. The `done` bytes of an
  entry are opaque to the lock, so the range is checked by `viva_done_token_valid`, which `viva_sync` calls before it
  sets `token_left_s`; a refused token (`VIVA_ANSWER_TOKEN_REFUSED`) uses `viva_done`.
- `viva.unsure` carries `call` and `operation` (see above) because nothing else about it is known.
- `ended` keeps the old `note` byte (viva has `NOT_CONFIGURED`, `ACCOUNT_OFF` and `GIVEN_UP`), at icash's offset.
- `phase` of `parse_next` is bounded only to 0..7; `viva_parse` gives the values their meaning. The verdict byte
  of the result is not range-checked in the catalog (a stored result is checked in code, T1).
- `kind` of `raise_refused` is exactly 0x0D01, the one notification kind of viva; a catalog range of one value.

## `clock.wake`

`clock.wake` (`VIVA_CLOCK_WAKE` 12303, index 15) is appended after the last entry, so no kind listed before it moves;
`clock.tick` is now 16 bytes (`at_s`, `asked_s`), so its line and the head of `viva.lock` changed and the lock was
produced again with `tools/evlock.py write`. `tests/viva_wake_test.c` checks both against `tests/viva_before_wake.lock`,
this catalog's lock before the wake (`no_listed_kind_moves`, `every_listing_lock_is_produced_again`). No module emits or
folds the wake yet.

## `viva.config_set`

`viva.config_set` (`VIVA_CONFIG_SET` 12304, index 16) is appended after `clock.wake` by T679a, so no kind listed before
it moves and the lock grows by one line. It is internal and consumed: the club's start posts it when the till terminals
and the sales start day in the host's credentials file differ from the folded `viva.config`. It is 72 bytes: 16
terminal ids, the start day (`int32_t`, days since 1970-01-01), the terminal count (0..16), `start_set` (0..1) and 2
reserved bytes.

## `viva.account_set`

`viva.account_set` (`VIVA_ACCOUNT_SET` 12305, index 17) is appended after `viva.config_set` (CW8), so no kind listed
before it moves and the lock grows by one line. It is internal and consumed: the club's start posts it when whether
the host's credentials file gives both Viva account keys to `accounts.vivapayments.com` differs from the folded
`viva.sync`. It is 8 bytes: `keys` (0..1) and 7 reserved bytes. Without the keys the sync module never plans a token or
account call, as the old binary never made one.

## Files

| File | Content |
|---|---|
| `viva_catalog.h`, `viva_catalog.c` | kinds, constants, types, field rows, entries, the catalog and `viva_done_token_valid` |
| `viva.lock` | produced by `python3 -I -B tools/evlock.py write systems/outside/viva/catalog` |
| `tests/viva_lock_test.c` | layout and the lock against the catalog through `lib/rt/evcat` |
| `tests/viva_catalog_test.c` | name, scope, kind numbers, libraries, no collision, lock lines and head |
| `tests/viva_rows_test.c` | every own entry's rows against its struct, borders, no time or secret field |
| `tests/viva_payload_test.c` | every range at its edge and one past, reserved bytes, short and long parts |
| `tests/viva_types_test.c` | the 56 and 48 byte shapes, round trips through each record, the old numbers |
| `tests/viva_values_fuzz.c` | layout and value check of every own entry against a model in standard C |
