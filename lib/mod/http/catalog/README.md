# http library catalog

The `http` library catalog (`EV_SCOPE_LIBRARY`): the events the socket driver pushes into Front and the one it
receives back. It defines no kind numbers; a subsystem catalog that lists an entry gives it a kind. Every entry is
external and consumed. The fixed parts and the tails below are the structs of `http_catalog.h`.

All four entries of `plan/wave5/host.md` section 3.1.

| Index | Entry | Fixed part | Tail (most) |
|---|---|---|---|
| 0 | `http.received` | 56 bytes | text, 65,448 |
| 1 | `http.refused` | 48 bytes | text, 384 |
| 2 | `http.closed` | 16 bytes | none |
| 3 | `http.send` | 24 bytes | text, 65,480 |

`caller_check` (24 bytes) is nested in `http.received` and `http.refused`; its fields are named `check.<member>`.

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `check.present` | u8, 0..1 | 1 when the token header was there |
| 1 | `check.checked` | u8, 0..1 | 1 when the token check ran |
| 2 | `check.verdict` | u8, 0..15 | copied token verdict, meaningful when checked |
| 3 | `check.verdict_class` | u8, 0..4 | copied token verdict class |
| 4 | `check.mode` | u8, 0..2 | 0 none, 1 enforce, 2 log |
| 5 | `check.identity` | u8, 0..3 | 0 none, 1 email, 2 service reader, 3 other service, only on a pass |
| 6 | `check.times` | u8, 0..3 | bit 1 `exp` present, bit 2 `nbf` present |
| 7 | `check.reserved` | u8 | zero |
| 8 | `check.exp_utc` | i64 | token expiry |
| 16 | `check.nbf_utc` | i64 | token not-before |

## http.received

Emitted by the socket driver (an input of Front); consumed by `http.route`, `mcpserve.serve` and `signin.check`.
A request that matched an endpoint row.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `conn` | u64 | connection |
| 8 | `check.*` | caller_check | 24 bytes, offsets above plus 8 |
| 32 | `path_bytes` | u16, 0..256 | tail part 1 |
| 34 | `kid_bytes` | u16, 0..128 | tail part 2 |
| 36 | `email_bytes` | u16, 0..254 | tail part 3, only on a pass |
| 38 | `claim_bytes` | u16, 0..254 | tail part 4, log mode, not a pass |
| 40 | `version_bytes` | u16, 0..3328 | tail part 5 |
| 42 | `method_bytes` | u16, 0..3328 | tail part 6 |
| 44 | `name_bytes` | u16, 0..3328 | tail part 7 |
| 46 | `verb` | u8, 1..8 | request method code |
| 47 | `headers` | u8, 0..7 | bit 1 `MCP-Protocol-Version`, bit 2 `Mcp-Method`, bit 4 `Mcp-Name` present |
| 48 | `body_bytes` | u32, 0..61440 | tail part 8 |
| 52 | `reserved_body` | u32 | zero |

Tail: path, kid, email, claim, version, method, name, body in that order, at most 65,448 bytes.

`headers` has one bit per MCP header line present in the request (`HTTP_HEADER_VERSION` 1, `HTTP_HEADER_METHOD` 2,
`HTTP_HEADER_NAME` 4), whatever the value's length, so a header present with an empty value differs from an absent
one; a clear bit means the line was absent and its part is 0 bytes. The value check refuses any bit above 7. A part
longer than 0 bytes with its bit clear relates two fields, which a range cannot say: the reader refuses it. A stored
record may carry any value (ruling T1): the layout check passes it and readers must cope.

## http.refused

Emitted by the socket driver; consumed by `http.route` and `signin.check`. A request the edge refused; reason 1
frame, 2 unsynced, 3 forged, 4 origin, 5 endpoint (range 1..5).

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `conn` | u64 | connection |
| 8 | `check.*` | caller_check | 24 bytes |
| 32 | `path_bytes` | u16, 0..256 | tail part 1 |
| 34 | `status` | u16, 0..599 | status, 0 for reason 5 |
| 36 | `reason` | u8, 1..5 | why |
| 37 | `kid_bytes` | u8, 0..128 | tail part 2 |
| 38 | `verb` | u8, 0..8 | request method code, 0 when the request line was not read |
| 39 | `reserved` | u8 | zero |
| 40 | `head_bytes` | u32 | bytes of head read |
| 44 | `body_bytes` | u32 | bytes of body read |

Tail: path, kid, at most 384 bytes.

## http.closed

Emitted by the socket driver; consumed by `mcpserve.serve`, which drops the pending call.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `conn` | u64 | connection |
| 8 | `sent` | u32 | bytes sent |
| 12 | `reason` | u8, 1..5 | 1 sent, 2 send failed, 3 peer gone, 4 timeout, 5 unknown |
| 13 | `reserved` | u8[3] | zero |

No tail.

## http.send

Emitted by `http.route`, `mcpserve.serve` and `mcpserve.reply`; consumed by the socket driver (an outlet).

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `conn` | u64 | connection |
| 8 | `offset` | u32 | where this piece starts in the response |
| 12 | `total` | u32 | the response length when known, else 0 |
| 16 | `bytes` | u32, 0..65480 | tail part: length of this piece |
| 20 | `last` | u8, 0..1 | 1 on the final piece |
| 21 | `reserved` | u8[3] | zero |

Tail: the piece, `bytes` long, at most 65,480.

## Files

`http.lock` holds the hashes and range lines; `tests/` has the lock test, the row tests and the payload tests.
