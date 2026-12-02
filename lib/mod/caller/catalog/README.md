# caller library catalog

The `caller` library catalog (`EV_SCOPE_LIBRARY`): the conversation by which the front of a server learns who a
signed-in caller is. It defines no kind numbers; a subsystem catalog that lists an entry gives it a kind. Every entry
is external and consumed. The fixed parts and the tails below are the structs of `caller_catalog.h`.

All four entries of `plan/wave5/host.md` section 3.5.

| Index | Entry | Fixed part | Tail (most) |
|---|---|---|---|
| 0 | `caller.ask` | 16 bytes | text, 318 |
| 1 | `caller.known` | 16 bytes | text, 254 |
| 2 | `caller.gone` | 8 bytes | none |
| 3 | `caller.refused` | 16 bytes | text, 254 |

## caller.ask

Emitted by `mcpserve.serve`; consumed by the directory system. Asks the directory for the caller with an email.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `conn` | u64 | connection |
| 8 | `email_bytes` | u16, 0..254 | tail part 1 |
| 10 | `name_bytes` | u16, 0..64 | tail part 2: the name `caller.c` computes (the email's local part, or `Invoice reader`) |
| 12 | `reader` | u8, 0..1 | 1 for the reader client |
| 13 | `reserved` | u8[3] | zero |

Tail: the email, then the name; at most 318 bytes.

## caller.known

Emitted by the directory system on every add and email change, for every person with an email after every start, and
as the answer to an ask (with the holder when the email was already held); consumed by `caller.directory` (folds) and
`mcpserve.serve` (resumes).

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `conn` | u64 | connection, 0 when not an answer |
| 8 | `person` | u32 | directory person |
| 12 | `email_bytes` | u16, 0..254 | tail part 1 |
| 14 | `reserved` | u16 | zero |

Tail: the email; at most 254 bytes.

## caller.gone

Emitted by the directory system when an email is cleared or its person removed; consumed by `caller.directory`.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `person` | u32 | the person who has no email now |
| 4 | `reserved` | u32 | zero |

No tail.

## caller.refused

Emitted by the directory system; consumed by `mcpserve.serve`, which answers every call parked on that email.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `conn` | u64 | connection |
| 8 | `email_bytes` | u16, 0..254 | tail part 1 |
| 10 | `reason` | u8, 1..3 | 1 bad email, 2 full, 3 not added |
| 11 | `reserved` | u8[5] | zero |

Tail: the email; at most 254 bytes.
