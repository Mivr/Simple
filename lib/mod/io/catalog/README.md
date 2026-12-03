# io library catalog

The `io` library catalog (`EV_SCOPE_LIBRARY`): the events of the drivers that are not HTTP, the operator's console
line and the blob store. It defines no kind numbers; a subsystem catalog that lists an entry gives it a kind. Every
entry is external and consumed. The fixed parts and the tails below are the structs of `io_catalog.h`. A blob is
immutable and named by the SHA-256 of its content (32 bytes); an event carries that hash and the length, never the
content of a large blob.

All four entries of `plan/wave5/host.md` section 3.2.

| Index | Entry | Fixed part | Tail (most) |
|---|---|---|---|
| 0 | `io.line` | 16 bytes | text, 1,024 |
| 1 | `io.blob_part` | 24 bytes | text, 65,480 |
| 2 | `io.blob_close` | 32 bytes | none |
| 3 | `io.blob_stored` | 56 bytes | none |

Codes: `IO_STREAM_OUT` 1, `IO_STREAM_ERROR` 2; `IO_SOURCE_DRIVER` 1 (the driver stored a whole blob),
`IO_SOURCE_PARTS` 2 (the blob was assembled from parts). `IO_SYSTEM_MAX` is 16.

## io.line

Emitted by `signin.check` and any module that reports; consumed by the console part of `lib/drv/root` (outlet).
Crosses a border.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `starts` | u64 | start count |
| 8 | `bytes` | u16, 0..1,024 | tail part: the line without newline |
| 10 | `stream` | u8, 1..2 | 1 out, 2 error |
| 11 | `reserved` | u8[5] | zero |

Tail: the line, at most 1,024 bytes.

## io.blob_part

Emitted by a module; consumed by the blob driver (outlet). Crosses a border. One part of a blob run.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `starts` | u64 | start count |
| 8 | `stream` | u64 | the run the part belongs to |
| 16 | `index` | u32 | position of the part in the run |
| 20 | `bytes` | u32, 1..65,480 | tail part: the content of this part |

Tail: the part, at most 65,480 bytes (head, fixed part and tail together fill the 65,536-byte record limit).

## io.blob_close

Emitted by the module that sent the parts; consumed by the blob driver (outlet). Crosses a border. Closes the run.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `starts` | u64 | start count |
| 8 | `stream` | u64 | the run being closed |
| 16 | `parts` | u32 | parts sent |
| 20 | `reserved` | u32 | zero |
| 24 | `bytes` | u64 | length of the whole blob |

No tail.

## io.blob_stored

Emitted by the blob driver (input); consumed by the module that wrote the stream and by any fold that tracks blobs.
Crosses a border. The store's answer: with `outcome` 0 the blob is ready under its hash; any other `outcome` answers a store that failed, `bytes` is the bytes received and `hash` is 32 zero bytes.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `stream` | u64 | the run answered |
| 8 | `bytes` | u64 | length of the blob |
| 16 | `system` | u16, 1..16 | system that owns the stream |
| 18 | `source` | u8, 1..2 | 1 driver, 2 parts |
| 19 | `outcome` | u8, 0..4 | 0 stored, 1 disk, 2 limit, 3 refused, 4 expired |
| 20 | `reserved` | u8[4] | zero |
| 24 | `hash` | u8[32] | SHA-256 of the content |

No tail.
