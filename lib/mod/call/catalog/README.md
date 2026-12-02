# call library catalog

The `call` library catalog (`EV_SCOPE_LIBRARY`): the events that carry a tool call from the MCP module to the
subsystem that answers it, and the answer back. It defines no kind numbers; a subsystem catalog that lists an entry
gives it a kind. Every entry is external and consumed. The fixed parts and the tails below are the structs of
`call_catalog.h`. All eighteen entries of `plan/wave5/host.md` section 3.3.

| Index | Entry | Fixed part | Tail (most) |
|---|---|---|---|
| 0 to 15 | `call.request_1` to `call.request_16` (index `n - 1`) | 32 bytes (`call_request`) | text, 65,472 |
| 16 | `call.asked` | 32 bytes (`call_request`) | text, 65,472 |
| 17 | `call.reply` | 16 bytes (`call_reply`) | text, 65,488 |

The seventeen entries with the fixed part `call_request` share one field array.

## call.request_<n>, n = 1..16

Emitted by `mcpserve.serve` (open slot `n - 1`); consumed by `call.unwrap_<n>` of each subsystem in system `n`. The
tool call as the MCP module admits it: the ticket, the admission-order counter, the address of the answering
subsystem, and the arguments object as the tail (`json_write` of `strip_action`'s object). It crosses a subsystem
border.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `ticket.conn` | u64 | connection |
| 8 | `ticket.person` | u32 | directory person (the service person for a reader, 0 without a directory) |
| 12 | `ticket.tool` | u16, 0..159 | index of the tool in its subsystem's table |
| 14 | `ticket.caller` | u8, 1..3 | 1 a person, 2 the service reader, 3 a caller admitted in log mode |
| 15 | `ticket.reserved` | u8 | zero |
| 16 | `starts` | u64 | start counter |
| 24 | `address.system` | u16, 1..16 | system number |
| 26 | `address.slot` | u16, 1..5 | subsystem slot |
| 28 | `args_bytes` | u32, 0..65,472 | tail part 1 |

Tail: one part, `args_bytes`; at most 65,472 bytes. No entry holds the admission time: it is the `time_us` of every
event of the call's chain. `call.unwrap_<n>` checks `args_bytes` against the tail it was given before it copies.

## call.asked

Emitted by `call.unwrap_<n>`, one entry per subsystem that answers tools; consumed by the subsystem's `ask` modules.
The envelope re-emitted byte for byte: same fixed part, same ranges, same tail. Stays inside one subsystem.

## call.reply

Emitted by a view; consumed by Front's `call.reply` kind (many to one) and `mcpserve.reply`. The closing answer:
rows as the tail. It crosses a subsystem border.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `conn` | u64 | connection |
| 8 | `is_error` | u8, 0..1 | 1 when the answer is an error |
| 9 | `overflow` | u8, 0..1 | 1 when the rows were cut |
| 10 | `rows` | u16 | row count |
| 12 | `bytes` | u32, 0..65,488 | tail part 1 |

Tail: one part, `bytes`; at most 65,488 bytes of rows.

`call_ticket` (16 bytes) and `call_address` (4 bytes) are nested in `call_request`; their fields are named
`ticket.<member>` and `address.<member>`. The ticket is copied unchanged into the typed request and the closing
answer.
