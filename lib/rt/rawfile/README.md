# rawfile: the raw event file

The raw event file is the one record of truth of a host on the event runtime (`plan/wave5/runtime.md`, sections
3.4 and 8). This module creates it, opens it (cutting a torn tail, refusing a damaged file), appends one group of
records with two syncs, frames, seals, parses and checks records with CRC-32C, gives cursors over the committed
part, keeps the poison mark and writes the begun mark of a converted file.

All I/O goes through the storage port `ports_kfs_t` (`lib/base/ports/ports.h`); the module never touches the
operating system, allocates nothing and has no writable data. Depends on `lib/base/core`, `lib/base/ports` and
`lib/rt/evcontract`.

The header `rawfile.h` is a byte-for-byte copy of section 3.4 of `plan/wave5/runtime.md`; other modules are
written against it. Do not change it.

## File format

One kfs file, little-endian everywhere. Every field is written and read byte by byte; nothing is read through a
typed pointer into byte storage.

### Header (64 bytes, written once with `replace`)

| Offset | Bytes | Field |
|---|---|---|
| 0 | 8 | magic, the ASCII bytes `SIMPLEEV` |
| 8 | 4 | format version, 1 |
| 12 | 4 | header bytes, 64 |
| 16 | 4 | `group_max`: the largest group, COMMIT excluded, `RAWFILE_MIN_GROUP_BYTES` to `RAWFILE_MAX_GROUP_BYTES` |
| 20 | 4 | frame bytes, 16 |
| 24 | 8 | the file value: 8 bytes of `ports_random_t` at creation |
| 32 | 28 | zero |
| 60 | 4 | CRC-32C of bytes 0 to 59 |

The file value is never returned by any function and never copied into an event. It is what makes a COMMIT
unforgeable from inside a payload.

### Frame (16 bytes, at the start of every record, 8-aligned)

| Offset | Bytes | Field |
|---|---|---|
| 0 | 4 | CRC-32C of bytes `[4, size)` |
| 4 | 4 | `size`, the whole record, a multiple of 8, 16 to `RAWFILE_MAX_RECORD_BYTES` |
| 8 | 2 | system number (index + 1), not 0 for EVENT and RECEIVED; 0 for OPEN, COMMIT and IMPORT |
| 10 | 1 | type: 1 EVENT, 2 RECEIVED, 3 OPEN, 4 COMMIT, 5 IMPORT |
| 11 | 1 | zero |
| 12 | 4 | detail: the origin system for RECEIVED, the body bytes for OPEN and IMPORT, else 0 |

### Records

| Type | Bytes after the frame | Size |
|---|---|---|
| EVENT | head at 16 (`len u32`, `kind u16`, `reserved u16` = 0, `seq u64`, `cause u64`, `time_us i64`), payload at 48, zero padding | `48 + round8(len)` |
| RECEIVED | `origin_seq u64` at 16, `origin_offset u64` at 24, head at 32, payload at 64, zero padding | `64 + round8(len)` |
| OPEN | body at 16, zero padding | `16 + round8(body bytes)`, body at most 32,768 |
| COMMIT | `group_bytes u32` at 16, `records u32` at 20, `group_number u64` at 24, `file_value u64` at 32 | 40 |
| IMPORT | body at 16, zero padding | `16 + round8(body bytes)`, body at most 32,768 |

A record parses (`rawfile_parse`) when its size fits the bytes present and the limits above, its CRC matches, its
type is known, every zero field is zero, for EVENT and RECEIVED `reserved` is 0, `len` is at most
`EV_MAX_PAYLOAD_BYTES`, the size equals the formula and the padding is zero, for RECEIVED the origin system is
1 to 65,535 and not its own system, and for COMMIT the size is 40 and system and detail are 0. Parsing cannot
check a COMMIT's file value: the walk of `rawfile_open` and `rawfile_next` compare it with the header's.

### Bodies the module writes

The begun mark of a converted file is an IMPORT record with the 8-byte body below; the OPEN body and the ended
IMPORT body are written by `evlink` with `rawfile_put_body`.

| Offset | Bytes | IMPORT body field |
|---|---|---|
| 0 | 2 | system count `n` (0 for the begun mark) |
| 2 | 2 | state: 1 begun, 2 ended |
| 4 | 4 | zero |
| 8 | `n` × 8 | for an ended mark, the last imported `seq` of each system |

A converted file is created by one `replace` of 128 bytes: the header, the begun IMPORT record (24 bytes) and its
COMMIT (40 bytes, group number 1).

### Groups

A group is whole records followed by one COMMIT whose `group_bytes` is the bytes of those records, `records` their
count, `group_number` one more than the previous group's (the first group is 1) and `file_value` the header's.

## The write path (`rawfile_commit`)

1. Check the arguments: `RAWFILE_CLOSED` for a closed or read-only file; `RAWFILE_ARG` for an unaligned group,
   `used > group_max` or `cap < used + 40`, nothing written. `used == 0` is an OK no-op.
2. Parse every record of `group[0, used)` and verify its CRC. A record that fails, or a COMMIT inside the group,
   is `RAWFILE_DAMAGED`: nothing written, the file closed, the guard untouched.
3. `append_sync` the records.
4. Write the COMMIT at `group + used` and `append_sync` its 40 bytes.
5. On OK the synced end grows by `used + 40` and the next group number by one.

On any failure of step 3 or 4 the file truncates back to its synced end through the port. If that fails too, the
guard is poisoned and the poison mark `<name>.poisoned` is written with `replace` (content: the synced end in
decimal and a newline; a failure of that write is ignored). The file closes and the result is
`RAWFILE_NO_SPACE` for a port `E_NO_SPACE`, else `RAWFILE_IO`.

## What open does

`rawfile_open` checks its arguments before any I/O (`RAWFILE_ARG`; `RAWFILE_POISONED` for a poisoned guard),
probes the poison mark (found: `RAWFILE_POISONED` for a writable open, `opened->poisoned` for a read-only one),
creates a missing file (one `replace`) or refuses `import` on an existing one, checks the header, and walks the
file from byte 64 keeping `C`, the end of the last committed group, and `N`, its number. A COMMIT that closes a
group (sizes, count and number match, value equals the header's) makes its records visited in file order; while
they are visited `rawfile_synced_end` already includes the group, and the file is read-only, so a cursor opened in
a visit reads up to the group's end and nothing can be appended.

When the walk meets the end of the file or an invalid record:

| Situation | Verdict |
|---|---|
| the end is reached exactly at `C` | clean end |
| more than `group_max + 40` bytes after `C` | `RAWFILE_CORRUPT`, nothing changed |
| some 8-aligned offset in `[C, end)` holds a COMMIT frame (parses as a COMMIT with a valid CRC and carries the file value) | `RAWFILE_CORRUPT`, nothing changed |
| otherwise | torn tail: one `truncate` to `C` (only reported with `read_only`); `torn_bytes = end - C` |
| a bad header (size below 64, magic, version, sizes, zero bytes, CRC, `group_max` out of range) | `RAWFILE_CORRUPT` |

So a tail that was never acknowledged (any prefix, any subset of pages, zeros, whole records without COMMIT, a
COMMIT with another file's value, a forged COMMIT inside a payload) is cut, and damage under a real COMMIT is
refused. The walk reads the file in windows of `group_max + 40` bytes and keeps the unread part of a window, so
each byte is read about once.

## Failure cases

| Case | Result |
|---|---|
| poisoned guard | `RAWFILE_POISONED` before any I/O, read-only opens included |
| poison mark on disk | `RAWFILE_POISONED` for a writable open; a read-only open goes on and sets `opened->poisoned` |
| NULL pointer, unaligned buffer, name empty or above 55 bytes, buffer below `RAWFILE_MIN_GROUP_BYTES + 40`, `import` with `read_only` | `RAWFILE_ARG`, no I/O |
| name the port refuses (`E_NAME`) | `RAWFILE_ARG` |
| buffer below the file's `group_max + 40` (a new file: `group_max` out of range or above the buffer) | `RAWFILE_ARG` before any visit |
| missing file with `read_only` | `RAWFILE_MISSING` |
| `import` on an existing file | `RAWFILE_ARG`, nothing touched |
| NULL `random.ops` / failed `fill` when creating | `RAWFILE_ARG` / `RAWFILE_IO`, nothing written |
| no space when creating | `RAWFILE_NO_SPACE` |
| a visit returns false | `RAWFILE_REFUSED`, the file unchanged |
| any other port failure | `RAWFILE_IO` |

Every result but `RAWFILE_OK` leaves the file closed.

## Crash points

| Crash during | File after | Next open |
|---|---|---|
| the records' `append_sync` | old content, or old plus any part of the records | no COMMIT frame after the last group: cut |
| between the two syncs, or the COMMIT's append | old plus the whole group, maybe part of the COMMIT | cut |
| the COMMIT's fsync | old plus group plus COMMIT, or less | kept whole, or cut |
| the truncate after a failed commit | old content, or old plus the uncommitted group | cut |
| writing the poison mark | the mark absent or whole | with the mark: `RAWFILE_POISONED` until cleared |
| creating the file | absent or the whole header | creates again, or opens an empty file |
| creating a converted file | absent, or the header with the begun group | the converter creates again |
| the cut at open | old length or the cut length | cuts again if needed |

## Cursors

`rawfile_cursor_init` refuses a NULL or unaligned window and one below `RAWFILE_MIN_WINDOW_BYTES`.
`rawfile_next` returns the next EVENT, RECEIVED, OPEN or IMPORT record before the synced end, skipping COMMIT
records after comparing their file value; `RAWFILE_END` at the synced end, `RAWFILE_CORRUPT` for a bad record or a
COMMIT with another value, `RAWFILE_IO` for a port failure, `RAWFILE_CLOSED` for a closed file. The cursor keeps
its window starting at the current group: `window_at` is the offset after the last COMMIT it passed (or its
starting offset), `window_bytes` the bytes of the file held from there, `offset` the next record. A record that
does not fit the window from the group start (a group larger than the window) is read alone into the window
start, and `window_bytes` is then 0. `record.group` is `window_at`. Move a cursor only with `rawfile_cursor_init`.

## Tests

| File | Proves |
|---|---|
| `tests/rawfile_crc_test.c` | the CRC-32C vector `"123456789"` = `0xE3069283` and three published vectors |
| `tests/rawfile_layout_test.c` | header, EVENT, RECEIVED, OPEN, IMPORT, COMMIT and the begun group byte by byte; `rawfile_event_bytes`; constants |
| `tests/rawfile_put_test.c` | put, body and seal with their caps and refusals |
| `tests/rawfile_parse_test.c` | every structural check of a record, the COMMIT's bytes 16 to 40 |
| `tests/rawfile_open_test.c` | every argument rule of open, create, create with `import`, missing files |
| `tests/rawfile_walk_test.c` | visits, refusal, a cursor inside a visit, bad headers, accessors |
| `tests/rawfile_commit_test.c` | commit results, two syncs, `RAWFILE_DAMAGED`, group limits, the file value |
| `tests/rawfile_cursor_test.c` | cursors: groups, starting offsets, the synced end, groups larger than the window, failures |
| `tests/rawfile_crash_test.c` | the `SIMFS_FAULT_DIE` rows of section 8.9 (crash, revive, reopen with a fresh guard) |
| `tests/rawfile_tear_test.c` | the torn rows of section 8.9 through `tear_port` (in `tests/rawfile_fixture.c`) |
| `tests/rawfile_tail_test.c` | the hand-made files of section 8.9: forged, foreign, lost page, mismatched, long tails |
| `tests/rawfile_fault_test.c` | the fsync, crash, no-space and poison rows of section 8.9; `rawfile_unpoison` |
| `tests/rawfile_open_fuzz.c` | the fuzzer's bytes, or a generated file with a fuzzed tail or damage, open the same read-only and writable, again with nothing cut, and a cursor reads what open visited |
| `tests/rawfile_parse_fuzz.c` | a parsed record is consistent and rebuilds byte for byte with put and seal |

Every row of the table of section 8.9 is a test of the same name.
