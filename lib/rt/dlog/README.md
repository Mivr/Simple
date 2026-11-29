# dlog: the durable event log

An append-only file of framed `ev_t` records behind the `kfs` port (`lib/base/ports/ports.h`). No allocation, no
globals, no recursion; every effect is a port call. One thread at a time per log. Little-endian hosts only (a
`_Static_assert` in the source refuses other hosts).

`dlog_t` keeps the port and the name view given to `dlog_open`: the name bytes and the port's ctx must outlive
the log. `io` (at least `DLOG_REC_BYTES`) is scratch used only during `dlog_open`.

## File format

One kfs file: a 32-byte header, then zero or more 104-byte records. All integers little-endian.

| Header offset | Size | Field |
|---|---|---|
| 0 | 8 | `DLOG_MAGIC`: the bytes `D L O G 1 0 0 0` |
| 8 | 4 | format version, `1` |
| 12 | 4 | record size, `104` |
| 16 | 8 | `first_seq`: seq of the first record, in `1 .. UINT64_MAX - 1` |
| 24 | 4 | reserved, `0` |
| 28 | 4 | CRC-32C of header bytes `0 .. 28` |

| Record offset | Size | Field |
|---|---|---|
| 0 | 96 | the `ev_t` bytes as they are in memory (`ev.h` layout; seq at offset 8) |
| 96 | 4 | CRC-32C of record bytes `0 .. 96` |
| 100 | 4 | low 32 bits of the event's seq |

Record `i` carries seq `first_seq + i`. `UINT64_MAX` is never stored, so the log is full when
`dlog_next_seq` reaches it.

Checksum: CRC-32C (Castagnoli), reflected polynomial `0x82F63B78`, init `0xFFFFFFFF`, final xor `0xFFFFFFFF`,
bitwise (no table). Test vector: `"123456789"` gives `0xE3069283`.

## dlog_open

Opens `name`, creating it with a header carrying `first_seq` (one `replace`, mode 0600) when the port reports it
missing. For an existing file the stored `first_seq` wins and the argument is only range-checked. It then reads
the records with `read_at`, in chunks of the largest multiple of 104 bytes that fits `io` (at most 4096 records),
and passes each record to `fn` (when not NULL) right after the record is checked. The record handed to `fn` is a
copy valid only during the call.

A record whose trailer does not match (CRC or seq low bits) is a torn tail when no byte follows it; a partial
record at the end is a torn tail. A torn tail is cut with one `truncate` back to the last valid record and its size
reported in `*torn_bytes`. A record whose trailer matches but whose seq is not the expected one is `DLOG_CORRUPT`
wherever it is, even last: a tear cannot produce it.

| Result | When | State after |
|---|---|---|
| `DLOG_OK` | done | log open; `*n_events` replayed, `*torn_bytes` cut (0 if none) |
| `DLOG_ARG` | `l`, `io`, `n_events` or `torn_bytes` NULL; `io_cap < 104`; `first_seq` 0 or `UINT64_MAX`; `fs.ops` or one of `read_at`, `truncate`, `replace`, `append_sync` NULL; the port reports an invalid name; `fn` returned false | log closed; nothing written or truncated |
| `DLOG_IO` | the port failed (create, read or truncate) | log closed; file as the crash model below says |
| `DLOG_CORRUPT` | file shorter than the header; bad magic, version, record size, reserved field, header CRC or `first_seq`; a bad record that is not the last; a seq that breaks continuity | log closed; file unchanged |

On every result `*l` is reset first, so a failure leaves it closed (also an `l` that was open before).
`*n_events` is the number of records `fn` accepted (all checked records when `fn` is NULL) before the result;
the caller discards what it folded unless the result is `DLOG_OK`. `*torn_bytes` is non-zero only once the cut
is durable.

## dlog_append

One `append_sync` of one 104-byte record.

| Result | When | State after |
|---|---|---|
| `DLOG_OK` | written and durable | `dlog_next_seq` + 1, `dlog_bytes` + 104 |
| `DLOG_ARG` | `l` or `e` NULL, or the log is not open | unchanged |
| `DLOG_SEQ` | `e->h.seq != dlog_next_seq`, or the log is full | unchanged, no port call |
| `DLOG_IO` | `append_sync` failed | see below |

After a failed `append_sync`, dlog truncates the file back to `dlog_bytes`. If that succeeds the event is not in
the log and the log stays open with the same `dlog_next_seq` (a retry is safe). If it fails the log is closed: the
file may hold nothing, a prefix, or the whole record after the valid end, and a reopen decides (whole record:
replayed; prefix: cut).

`dlog_next_seq` and `dlog_bytes` return 0 for NULL or a closed log. Cost: `dlog_open` is O(file size) reads plus
at most one probe read and one truncate; `dlog_append` is one port call (two when it fails); the getters are O(1).

## Crash model

| Crash during | File after | Reopen |
|---|---|---|
| create (`replace`) | absent, or the whole header | creates again, or opens an empty log |
| `append_sync` | old content, old plus the whole record, or old plus a prefix of it | replays what is whole, cuts the prefix |
| the cut in `dlog_open` or the undo in `dlog_append` (`truncate`) | old length or the cut length | cuts again if needed |

Only one record is ever in flight, so tail damage never spans more than 104 bytes. Damage anywhere else is
`DLOG_CORRUPT` and is never repaired.

## Test gaps

`simfs` has no read fault, so `DLOG_IO` from `read_at` (and a port returning more bytes than asked) is not tested.
