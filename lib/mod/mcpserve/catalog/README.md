# mcpserve library catalog

The `mcpserve` library catalog (`EV_SCOPE_LIBRARY`): the events inside the MCP serving modules, a call that is sent
or parked while its caller is looked up, and a parked call that is resumed. It defines no kind numbers; a subsystem
catalog that lists an entry gives it a kind. Every entry is external and consumed. The fixed parts and the tails below
are the structs of `mcpserve_catalog.h`.

Both entries of `plan/wave5/host.md` section 3.6. Neither crosses a subsystem border.

| Index | Entry | Fixed part | Tail (most) |
|---|---|---|---|
| 0 | `mcpserve.pending` | 40 bytes | text, 65,464 |
| 1 | `mcpserve.resumed` | 16 bytes | none |

## mcpserve.pending

Emitted by `mcpserve.serve` when it sends (`state` 1) or parks (`state` 2) a call, right after the envelope it
describes, so its `seq` minus 1 is the envelope's `seq`; folded into `mcpserve.calls`.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `conn` | u64 | connection |
| 8 | `due_us` | i64 | step time plus 100 s, or 0 when the time is unknown |
| 16 | `family` | u16, 0..23 | index into `endpoints.rows` |
| 18 | `action` | u16, 0..191 | index into `endpoints.rows` |
| 20 | `tool` | u16, 0..159 | index into `endpoints.rows` |
| 22 | `state` | u8, 1..2 | 1 sent, 2 parked |
| 23 | `reader` | u8, 0..1 | 1 for the reader client |
| 24 | `id_bytes` | u16, 0..256 | tail part 1 |
| 26 | `version_bytes` | u16, 0..3,328 | tail part 2 |
| 28 | `method_bytes` | u16, 0..3,328 | tail part 3 |
| 30 | `name_bytes` | u16, 0..3,328 | tail part 4 |
| 32 | `email_bytes` | u16, 0..254 | tail part 5, parked only |
| 34 | `headers` | u8, 0..7 | bit 1 `MCP-Protocol-Version`, bit 2 `Mcp-Method`, bit 4 `Mcp-Name` present |
| 35 | `reserved` | u8 | zero |
| 36 | `args_bytes` | u32, 0..65,464 | tail part 6, parked only |

Tail: the id, version, method, name, email and arguments, in that order; at most 65,464 bytes.

`headers` is copied from the `http.received` this call came in on: one bit per MCP header line present in the request
(the bits of `http.received`'s `headers`, `HTTP_HEADER_VERSION` 1, `HTTP_HEADER_METHOD` 2, `HTTP_HEADER_NAME` 4; this
catalog does not depend on the `http` catalog, so the numbers are pinned here by the range and by the plan, 3.1 and
3.6), so the answer pass sees presence as the serving pass did: a clear bit means the line was absent and its part is
0 bytes. The value check refuses any bit above 7 (range 0..7). A stored record may carry any value (ruling T1): the
layout check passes it and readers must cope. The record is still 40 bytes; the old two reserved bytes at 34 are now
`headers` at 34 and one reserved byte at 35 (ruling Z1, T534f).

## mcpserve.resumed

Emitted by `mcpserve.serve` when a parked call is sent (`outcome` 1) or answered with a refusal (`outcome` 2);
folded.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `conn` | u64 | connection |
| 8 | `person` | u32 | directory person |
| 12 | `outcome` | u8, 1..2 | 1 sent, 2 refused |
| 13 | `reserved` | u8[3] | zero |

No tail.
