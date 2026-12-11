# rawfile: the raw event file

The raw event file is the one record of truth of a host on the event runtime (`plan/wave5/runtime.md`, sections
3.4 and 8). This module creates it, opens it (cutting a torn tail, refusing a damaged file), appends one group of
records with two syncs, frames, seals, parses and checks records with CRC-32C, gives cursors over the committed
part, keeps the poison mark and writes the begun mark of a converted file.

All I/O goes through the storage port `ports_kfs_t` (`lib/base/ports/ports.h`); the module never touches the
operating system, allocates nothing and has no writable data. Depends on `lib/base/core`, `lib/base/ports` and
`lib/rt/evcontract`.

The header `rawfile.h` is section 3.4 of `plan/wave5/runtime.md` with the additive diff of section 8.4b applied
(`RAWFILE_UNSAVED`, `opened.saved`, `opened.saved_at`, and the enum of `RAWFILE_CUT_HEAD_BYTES`,
`RAWFILE_CUT_LIMIT_GROUPS`, `RAWFILE_FIRST_GROUP_MAX`) and the additive part of the diff of `plan/wave5/format2.md`
section 4.1 (P710a, rulings BY1 and BY5: `rawfile_origin.crc`, `rawfile_record.crc`, `RAWFILE_REFERENCE_BYTES`,
`RAWFILE_ORIGIN_WINDOW_BYTES`, `rawfile_resolve`); other modules are written against it. Changed once, by ruling BX1
(format 2, P710); do not change it again without a ruling.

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
| no COMMIT verified in the whole file (`C` is 64) and more than `RAWFILE_FIRST_GROUP_MAX` (32,824) bytes after the header | `RAWFILE_CORRUPT`, nothing changed, read-only opens included |
| otherwise | torn tail, `torn_bytes = end - C`: saved in `<name>.cut`, then one `truncate` to `C` (below); only reported with `read_only` |
| a bad header (size below 64, magic, version, sizes, zero bytes, CRC, `group_max` out of range) | `RAWFILE_CORRUPT` |

So a tail that was never acknowledged (any prefix, any subset of pages, zeros, whole records without COMMIT, a
COMMIT with another file's value, a forged COMMIT inside a payload) is cut, and damage under a real COMMIT is
refused. The walk reads the file in windows of `group_max + 40` bytes and keeps the unread part of a window, so
each byte is read about once.

The first group of every file a host writes is its OPEN group, at most `RAWFILE_FIRST_GROUP_MAX` = `16 + 32,768 + 40`
= 32,824 bytes, and a converted file's first group is committed by the creating `replace`. So a file in which no
COMMIT verifies and more than 32,824 bytes follow the header is not a fresh file torn in its first group: it is
damage (a header replaced with another file value makes every COMMIT look foreign) and is refused. Up to 32,824
bytes the two look the same, so that tail is cut, and saved. A writer other than a host keeps its first group within
the same bound, or a torn first group of it is refused rather than cut.

## The cut never destroys bytes: `<name>.cut`

Cutting a torn tail is the only act of the module that destroys bytes of an event file it did not write in the
current open, and its judgement can be wrong (a damaged last COMMIT, a replaced header). So a writable open saves
every byte it is about to cut, whole and synced, in the side file `<name>.cut` next to the event file before it
truncates (section 8.4b, rulings AA1 and AA2). The truncate back to the synced end after a failed commit removes only
bytes this open wrote and never acknowledged, and is unchanged.

The side file is created with mode 0600 and written only with `append_sync`. It is a sequence of cut records, each a
48-byte head followed by the cut bytes, with no padding; all integers little-endian:

| Offset | Bytes | Field |
|---|---|---|
| 0 | 8 | magic, the ASCII bytes `rawcut01` |
| 8 | 4 | `crc`: CRC-32C of the 8 bytes `{u32 CRC-32C of head bytes 12 to 47, u32 CRC-32C of the cut bytes}` |
| 12 | 4 | 0 |
| 16 | 8 | `offset`: where the cut begins in the event file (`C`) |
| 24 | 8 | `length`: the bytes cut (`end - C`), at most `group_max + 40` |
| 32 | 8 | `file_size`: the event file's size before the cut (`offset + length`) |
| 40 | 4 | `header_crc`: CRC-32C of the event file's 64-byte header as it stood, which names the file without copying its value |
| 44 | 4 | `group_max` of the event file |
| 48 | `length` | the cut bytes, exactly as they were |

The order of a cut (`src/rawfile_cut.c`):

1. Probe the side file's size with `read_all(<name>.cut, NULL, 0)` (missing: 0). If `size + 48 + length` is above
   `RAWFILE_CUT_LIMIT_GROUPS × (group_max + 88)` (64 cuts of the largest size), stop with `RAWFILE_UNSAVED`.
2. The bytes `[C, end)` are those the walk holds in its buffer (it read them to judge the tail); compute the CRC of
   the head and of the bytes.
3. `append_sync` the 48-byte head (this creates the file and syncs the directory the first time).
4. `append_sync` the cut bytes.
5. `truncate` the event file to `C`. A failure here poisons the guard and writes the poison mark `<name>.poisoned`
   (content `C` in decimal), as a failed truncate after a failed commit does; the result is `RAWFILE_IO` and
   `opened.saved` is true, since the bytes are already saved.

Any failure of steps 1 to 4 (`E_IO`, `E_NO_SPACE`, `E_NAME`, any other port error, the limit) is `RAWFILE_UNSAVED`:
nothing of the event file is touched, the guard is not poisoned, the file is closed and `opened.torn_bytes` says what
would have been cut. On success `opened.saved` is true and `opened.saved_at` is the side record's offset in
`<name>.cut` (the size probed in step 1). A read-only open never writes the side file and never cuts; a clean file
never creates it. The module never reads the side file's content, only its size, and never removes, truncates or
rewrites it.

What a crash leaves, at each point (`crash_at_every_step_of_a_cut_keeps_every_byte`,
`torn_side_record_is_followed_by_a_whole_one`):

| The process dies | Event file | Side file | Next open |
|---|---|---|---|
| before or inside step 3 | whole | as before, or a torn head at its end | the same cut again: a whole record after the torn one |
| between 3 and 4, or inside 4 | whole | a head without all its bytes, or (after step 4's sync) a whole record | the same cut: a whole record after it |
| between 4 and 5 | whole | a whole record | the same cut again: a second, identical record |
| inside 5 | the old length or `C` | a whole record | the same cut (a second record), or a clean end |
| after 5 | cut at `C` | a whole record | a clean end |

At every point every byte the open found in the event file is in the event file or in a whole side record; a torn
side record holds only bytes the event file still has.

**What an operator does with it.** On an open that cut, the host's root prints the cut and where it is saved; on
`RAWFILE_UNSAVED` it does not start. Read `<name>.cut` with any reader of the format above: walk records from
offset 0; a record is whole when its head is complete, its magic is `rawcut01`, bytes 12 to 15 are zero, its `length`
bytes are present and both CRCs hold; at anything else, look for the next `rawcut01` from the next byte on (a torn
head can be shorter than 8 bytes, so the next record can start anywhere after it) and report the bytes skipped. Two
whole records with the same `offset`, `length`, `header_crc` and bytes are one cut saved twice. `header_crc` tells
which event file a record came from (compare it with the CRC-32C of that file's first 64 bytes). To put a cut group
back (a damaged last COMMIT that was a real group), stop the host, check the bytes, and rebuild the file from the
event file's first `offset` bytes plus the saved bytes, with the COMMIT repaired; then move `<name>.cut` away. The
limit: after 64 cuts' worth (`64 × (group_max + 88)` bytes) every writable open that needs a cut is `RAWFILE_UNSAVED`
until the operator moves the side file away. A side file takes disk space like any other file.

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
| a torn tail that cannot be saved in `<name>.cut` (a port error on the size probe or either append, or the side file at its limit) | `RAWFILE_UNSAVED`, nothing cut, guard clean |
| the truncate after the save fails | `RAWFILE_IO`, guard poisoned, poison mark written, `opened.saved` true |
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
| the cut at open (the save, then the truncate) | whole, or the cut length once the side record is whole | saves and cuts again if needed (the table above) |

## Resolving a RECEIVED record (`rawfile_resolve`)

`rawfile_resolve(file, record, window, window_cap)` finds the origin of a RECEIVED record in the same file
(`plan/wave5/format2.md` 1.4). `record` was read from `file` by a visit, a cursor or a parse of a committed group, and
`record->group` is the offset of its group's first record. The function reads exactly `48 + round8(len)` bytes at
`origin.offset` with one `read_at` into `window` (8-aligned, at least `RAWFILE_ORIGIN_WINDOW_BYTES` = 65,552, the
largest EVENT), checks them, and on `RAWFILE_OK` sets `record->payload` to the origin's payload in `window`, valid
until the window is used again. Nothing else of `record` changes, and nothing at all unless the result is OK. The
window must not hold the record's own bytes.

| Case | Result |
|---|---|
| NULL file or record, a record that is not RECEIVED, `window` NULL or not 8-aligned, `window_cap` below 65,552 | `RAWFILE_ARG` |
| closed file | `RAWFILE_CLOSED` |
| missing: `origin.offset` below 64 or unaligned, `len` above `EV_MAX_PAYLOAD_BYTES`, or the origin does not end at or before both `record->group` and the synced end | `RAWFILE_CORRUPT`, nothing read |
| short or damaged: the bytes do not parse as one record of exactly `48 + round8(len)` bytes (the parse of the bytes read fixes the size by the origin's own `len`, so a smaller record is refused by the `len` check below) | `RAWFILE_CORRUPT` |
| another kind: not an EVENT, or an EVENT of another system, `seq`, `len` or `time_us` than the record names | `RAWFILE_CORRUPT` |
| the content differs (below) | `RAWFILE_CORRUPT` |
| a port failure of any kind, or a read shorter than asked | `RAWFILE_IO` |

The content check. A record with `payload == NULL` is a reference (format 2): the origin's frame CRC (bytes 0 to 3,
which parse verified over `[4, size)`) must equal `record->origin.crc`. A record with a payload is a format 1 copy, as
every RECEIVED this module writes today: its own payload must equal the origin's byte for byte, and `origin.crc`
is not read. That second branch is transitional and goes with the switch to version 2 (P710h). Every parsed record
carries its stored frame CRC in `record.crc`; a writer of a reference copies an origin's `crc` into
`rawfile_origin.crc`.

The LINK rule is enforced here and by the cursors: an origin ends at or before its RECEIVED and lies in the synced part
of the file, so in an earlier committed group or earlier in the same group (P762 amends ruling C9 and BY1: a group
commits atomically, so an origin cut with a torn group goes with its copy). `rawfile_commit` takes it over with P710h
(ruling BY5).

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
| `src/rawfile_crc.c`, `src/rawfile_crc_table.c` | `rawfile_crc32c` is slicing-by-8: eight bytes a step through `rawfile_load32` and eight 256-entry const tables (Castagnoli, reflected polynomial `0x82F63B78`), the tail byte by byte; the output is that of the byte-wise loop for every input |
| `tests/rawfile_crc_test.c` | the CRC-32C vector `"123456789"` = `0xE3069283` and the four RFC 3720 vectors (32 zero bytes, 32 `0xFF` bytes, ascending, descending) |
| `tests/rawfile_crc_slicing_test.c` | all eight tables regenerated from the polynomial and compared entry by entry; every length 0 to 64 at every start offset 0 to 7, constant-byte buffers, lengths up to 65,536 and every byte value at every position of two words, each against a bitwise reference kept in the test |
| `tests/rawfile_crc_fuzz.c` | `rawfile_crc32c` of the input (from a start offset taken from its first byte) equals a bitwise reference; the function does not chain, so there is no split |
| `tests/rawfile_layout_test.c` | header, EVENT, RECEIVED, OPEN, IMPORT, COMMIT and the begun group byte by byte; `rawfile_event_bytes`; constants |
| `tests/rawfile_put_test.c` | put, body and seal with their caps and refusals |
| `tests/rawfile_parse_test.c` | every structural check of a record, the COMMIT's bytes 16 to 40 |
| `tests/rawfile_open_test.c` | every argument rule of open, create, create with `import`, missing files |
| `tests/rawfile_walk_test.c` | visits, refusal, a cursor inside a visit, bad headers, accessors |
| `tests/rawfile_commit_test.c` | commit results, two syncs, `RAWFILE_DAMAGED`, group limits, the file value |
| `tests/rawfile_cursor_test.c` | cursors: groups, starting offsets, the synced end, groups larger than the window, failures |
| `tests/rawfile_crash_test.c` | the `SIMFS_FAULT_DIE` rows of section 8.9 (crash, revive, reopen with a fresh guard) |

`walk_kit` (`tests/walk_kit.c`, public, for tests that walk a host's file): `walk_kit_keep` is a visit that keeps each
committed record (offset, group, CRC, size, type, system, kind, cause, origin offset); `walk_kit_prefix` checks a
crashed file against a clean one record by record and that it ends on a group boundary; `walk_kit_kinds` counts the
EVENT and RECEIVED records of a system and kind; `walk_kit_group_steps` counts each group's steps (records with no
cause), the groups above a bound, and the groups closed short: under the bound, within a room, and followed by a
group that takes a routed record older than it (OPEN groups and groups holding a set-aside kind are left out). The
apps' group-size tests use it (P753).
| `tests/rawfile_tear_test.c` | the torn rows of section 8.9 through `tear_port` (in `tests/rawfile_fixture.c`) |
| `tests/rawfile_tail_test.c` | the hand-made files of section 8.9: forged, foreign, lost page, mismatched, long tails |
| `tests/rawfile_fault_test.c` | the fsync, crash, no-space and poison rows of section 8.9; `rawfile_unpoison` |
| `tests/rawfile_cut_test.c` | the side record byte for byte (`side_record_vector`, pinned bytes), saved before the cut, a second record, no side file for a read-only open or a clean file, the first-group bound at 32,823, 32,824 and 32,825 bytes with and without a verifying COMMIT, a replaced header (refused above a first group, saved and cut below), a failed truncate after the save |
| `tests/rawfile_cut_crash_test.c` | `DIE` at every step from the start of the open through the first commit after it, and the side file's head and bytes torn at every byte: every byte is kept, the reopen succeeds and ends clean |
| `tests/rawfile_cut_fail_test.c` | every failure of the save fails closed (`RAWFILE_UNSAVED`, file unchanged, guard clean), through simfs faults and a refusing port; the side file at its limit |
| `tests/rawfile_side.c` | the tests' own reader of the side file and of the invariant "every byte is in the event file or in a whole side record" (its own CRC-32C, not the module's) |
| `tests/rawfile_resolve_test.c` | `rawfile_resolve`: the origin's payload for a copy and for a reference, the missing (below the header, unaligned, inside, at and after its own group, past the synced end, ending exactly at the group), short, other-kind (COMMIT, OPEN, RECEIVED, mid-record, other system, `seq`, `len`, `time_us`) and differing-CRC cases, one read of exactly the origin, port failures, the window rules, a closed file |
| `tests/rawfile_reference_test.c` | a resolve inside a visit reads only earlier groups; every parsed record carries its CRC; `DIE` at every step of committing an origin group and a referencing group never leaves a reference without its origin |
| `tests/rawfile_refkit.c` | the tests' file of three groups (two EVENTs and an OPEN; a format 1 copy of the first EVENT; one more EVENT) and a counting, failing port |
| `tests/rawfile_resolve_model.c` | the fuzz target's own model of `rawfile_resolve` (its own parse of an EVENT, the side file's CRC-32C) |
| `tests/rawfile_open_fuzz.c` | the fuzzer's bytes, or a generated file with a fuzzed tail or damage, open the same read-only and writable, again with nothing cut, and a cursor reads what open visited; every byte of the file before the writable open is afterwards in the file or in a whole side record, and a side file exists exactly when bytes were cut. Generated groups hold EVENTs, OPENs and format 1 copies of earlier or same-group EVENTs, some with a changed `seq`, system, `len`, `time_us`, payload byte or origin offset; every visited record is resolved as it is, with its group moved to the origin's end and to the end of the file, as a reference with the right and a wrong CRC, as the origin of a reference to itself, and with one written EVENT as origin, and the result is the model's exactly; a resolve writes no byte of the window past the origin |
| `tests/rawfile_parse_fuzz.c` | a parsed record is consistent and rebuilds byte for byte with put and seal |

Every row of the table of section 8.9 is a test of the same name.

The fuzz targets run repeatably with the built binary (`setarch -R <bin> -seed=1 -runs=200000 -reload=0
-rss_limit_mb=2048`). `tests/mutate.sh` (from the repository root) applies each mutant of `rawfile_resolve` named
in format2.md 5.1 and checks that a directed test and that fuzz run both kill it. The CRC mutants (every step size,
shift, mask, slice index, start and finish value and a digit of the tables) are killed by `rawfile_crc_test`,
`rawfile_crc_slicing_test` and `rawfile_crc_fuzz` with the same command; two mutants that only widen the table
(`RAWFILE_CRC_SLICES` or `RAWFILE_CRC_ENTRIES` plus one) change no output and are killed by the shape test alone, and
`>=` to `>` in the loop condition is equivalent (the tail handles the last eight bytes to the same value).

The SSE4.2 `crc32` instruction is not used: it needs inline assembly or `__builtin_ia32_crc32di` with `-msse4.2` for the
unit, which the build rules do not give, and the wasm build cannot use it.
