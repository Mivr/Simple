# outcall library catalog

The `outcall` library catalog (`EV_SCOPE_LIBRARY`): the events of a call to an outside service, from a subsystem
wanting a call to the result handed back. It defines no kind numbers; a subsystem catalog that lists an entry gives
it a kind. Every entry is external and consumed. The fixed parts and the tails below are the structs of
`outcall_catalog.h`. A credential appears only as a template in the request tail, never as a value.

All six entries of `plan/wave5/host.md` section 3.8.

| Index | Entry | Fixed part | Tail (most) |
|---|---|---|---|
| 0 | `outcall.want` | 72 bytes | none |
| 1 | `outcall.go` | 96 bytes | none |
| 2 | `outcall.result` | 72 bytes | none |
| 3 | `outcall.done` | 72 bytes | none |
| 4 | `outcall.request` | 64 bytes | text, 65,440 |
| 5 | `outcall.answered` | 104 bytes | text, 65,400 |

`arg` is 56 bytes and `done_arg` 48. A budget of 0 is the driver's 10,000 ms. `deadline_us` and `start_by_us` are
data (times the call must meet), not the time of their record.

## Outcomes

`OK` 0, `REFUSED` 1, `UNREACHABLE` 2, `TIMEOUT` 3, `BAD_ANSWER` 4, `TOO_LARGE` 5, `UNAUTHORIZED` 6, `LIMITED` 7,
`NOT_CONFIGURED` 8, `UNKNOWN` 9 (in flight at a restart, or delivered again), `LOST` 10 (no result by `deadline_us`
plus 15 s); `OUTCALL_OUTCOME_*` in the header. The driver's own outcome in `outcall.answered` is 0 to 9 (`https_outcome`).

## outcall.want

Emitted by the service's sync module; consumed by `outcall.queue`. A subsystem wants a call.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `call` | u32 | call number |
| 4 | `service` | u16 | service |
| 6 | `operation` | u16 | operation |
| 8 | `budget_ms` | u32, 0..15,000 | time budget, 0 for the driver's default |
| 12 | `attempts_max` | u8, 1..8 | attempts allowed |
| 13 | `reserved` | u8[3] | zero |
| 16 | `arg` | u8[56] | argument bytes |

No tail.

## outcall.go

Emitted by `outcall.queue`; consumed by the service's codec module. The call goes out.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `starts` | u64 | start count |
| 8 | `start_by_us` | i64 | latest start |
| 16 | `deadline_us` | i64 | deadline |
| 24 | `call` | u32 | call number |
| 28 | `service` | u16 | service |
| 30 | `operation` | u16 | operation |
| 32 | `budget_ms` | u32, 0..15,000 | time budget |
| 36 | `attempt` | u8, 1..8 | this attempt |
| 37 | `reserved` | u8[3] | zero |
| 40 | `arg` | u8[56] | argument bytes |

No tail.

## outcall.result

Emitted by the codec module; consumed by `outcall.queue`.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `go_seq` | u64 | `seq` of the `outcall.go` served |
| 8 | `retry_after_s` | u32 | as received |
| 12 | `commands` | u32 | commands the codec read |
| 16 | `http_status` | u16, 0..599 | status |
| 18 | `outcome` | u8, 0..10 | outcome |
| 19 | `exchanged` | u8, 0..1 | 0 when no request byte left the host |
| 20 | `reserved` | u8[4] | zero |
| 24 | `done_arg` | u8[48] | result bytes for the sync module |

No tail.

## outcall.done

Emitted by `outcall.queue`; consumed by the sync module. The result with its outcome.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `call` | u32 | call number |
| 4 | `service` | u16 | service |
| 6 | `operation` | u16 | operation |
| 8 | `retry_after_s` | u32, 0..3,600 | capped by the queue |
| 12 | `commands` | u32 | commands |
| 16 | `http_status` | u16, 0..599 | status |
| 18 | `outcome` | u8, 0..10 | outcome |
| 19 | `attempts` | u8, 0..8 | attempts made |
| 20 | `reserved` | u32 | zero |
| 24 | `done_arg` | u8[48] | result bytes |

No tail.

## outcall.request

Emitted by the codec module; consumed by the HTTPS driver (outlet). Crosses a border.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `starts` | u64 | start count |
| 8 | `go_seq` | u64 | `seq` of the `outcall.go` served |
| 16 | `start_by_us` | i64 | latest start |
| 24 | `deadline_us` | i64 | deadline |
| 32 | `budget_ms` | u32, 0..15,000 | time budget |
| 36 | `answer_max` | u32, 0..1,048,576 | most answer bytes |
| 40 | `method_bytes` | u16, 1..16 | tail part 1 |
| 42 | `host_bytes` | u16, 1..253 | tail part 2 |
| 44 | `path_bytes` | u16 | tail part 3: path template |
| 46 | `type_bytes` | u16 | tail part 4: content type |
| 48 | `auth_bytes` | u16 | tail part 5: authorization template |
| 50 | `capture_bytes` | u16 | tail part 6: capture rules |
| 52 | `body_bytes` | u32 | tail part 7: body template |
| 56 | `to_blob` | u8, 0..1 | store the body as a blob |
| 57 | `reserved` | u8[7] | zero |

Tail: method, host, path, type, auth, capture, body in that order, at most 65,440 bytes.

## outcall.answered

Emitted by the HTTPS driver (input); consumed by the codec module. Crosses a border.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `go_seq` | u64 | `seq` of the `outcall.go` served |
| 8 | `retry_after_s` | u32 | as received |
| 12 | `body_bytes` | u32, 0..65,400 | tail part 1: the body, only without capture rules |
| 16 | `captured` | u32, 0..4 | secret values stored |
| 20 | `status` | u16, 0..599 | status |
| 22 | `outcome` | u8, 0..9 | the driver's outcome |
| 23 | `in_blob` | u8, 0..1 | body stored as a blob |
| 24 | `exchanged` | u8, 0..1 | 0 when no request byte left the host |
| 25 | `plain_count` | u8, 0..4 | plain rules of the request |
| 26 | `plain_state` | u8[4], each 0..3 | 0 absent, 1 given, 2 cut, 3 refused |
| 30 | `plain_bytes_1` | u16, 0..256 | tail part 2 |
| 32 | `plain_bytes_2` | u16, 0..256 | tail part 3 |
| 34 | `plain_bytes_3` | u16, 0..256 | tail part 4 |
| 36 | `plain_bytes_4` | u16, 0..256 | tail part 5 |
| 38 | `reserved` | u8[2] | zero |
| 40 | `plain_number` | u64[4] | plain number values |
| 72 | `blob_hash` | u8[32] | hash of the stored blob |

Tail: the body, then the plain texts, at most 65,400 bytes; never both.
