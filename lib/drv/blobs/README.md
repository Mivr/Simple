# blobs: the blob driver

`lib/drv/blobs` stores blobs, the payloads above the 64 KB event cap, and gives the host its read window
(`plan/wave5/host.md` 4.4, D23, D37, 6.7, 7.2; `runtime.md` 3.8 "Blobs", 3.10, 9.3; `docs/architecture.md` 9.4;
rulings R, V1, V2). A blob is named by the SHA-256 of its content. It comes from another driver (`blobs_put`, the
HTTPS driver's large answers) or from a module's `io.blob_part` run closed by `io.blob_close`. The driver answers
with `io.blob_stored` only once the blob is durable, and `blobs_window` returns a blob only when its bytes hash to
the name asked for. It does I/O only through the `ports_kfs_t` it is given, allocates nothing and recurses nowhere.

`blobs.h` holds the fenced block of 4.4 byte for byte (the request type and the four functions). The block names
`blobs`, `blobs_config` and the `drv` port but defines neither of the first two, so the header adds them before the
block, with the limits, the kind rows (`blobs_kinds`) and the window memory (`blobs_windows`).

| File | Concern |
|---|---|
| `src/blobs_store.c` | `blobs_init`, the config checks, the sweep of staging files, free space, writing a blob |
| `src/blobs_parts.c` | the port's `take`: parts, closes, the stream table |
| `src/blobs_answer.c` | `io.blob_stored` pushes and the waiting answers, `blobs_put`, the port's `turn`, `idle_ms`, `busy` |
| `src/blobs_window.c` | `blobs_window` |
| `src/blobs_names.c` | SHA-256, file names, kind rows |

## Files

The root gives the driver one `ports_kfs_t` on `<dir>/blobs`. A kfs name is a plain name in that one directory:
it cannot hold `/`, cannot be `.` or `..` and cannot start with `.` (`lib/base/ports/ports.h`). Two forms are
used, both rendered by the driver from numbers it holds; no byte of an event is ever copied into a name.

| File | Name | Content |
|---|---|---|
| a blob | the 64 lower-case hex digits of its SHA-256, byte 0 first | the blob's bytes and nothing else, mode 0600, written only with `replace` |
| a staging file | `part-<system number, 4 hex>-<stream, 16 hex>` (26 bytes; the number is index + 1, D4) | the parts of one open stream, appended in order with `append_sync` |

So no input can make the driver touch a path outside its directory: a blob name is 32 bytes of hash rendered
as hex, a staging name is two integers rendered as hex. Every staging name sorts after every blob name (`p` is
above `f`), which the sweep uses.

## The store path

From parts (`io.blob_part` with `index` 0 opens the stream; then `io.blob_close`):

1. First part: any staging file under the stream's name is removed (left by an earlier run). Nothing is durable.
2. Each part: free space is checked, then `append_sync` to the staging file. On OK the part is durable in the
   staging file, which no event names and the next start removes.
3. Close: the staging file is read whole into the driver's work memory; its size must equal the bytes received
   and the close's `bytes`, and the close's `parts` the parts received. The content is hashed.
4. If a file under the final name already holds exactly these bytes, nothing is written (it was made durable by
   an earlier `replace`): storing the same content again is a no-op that still answers.
5. Free space is checked, then `replace(<hash>, bytes, 0600)`: write a temp file (nothing durable), fsync it (the
   bytes are durable under no name), rename (visible, not durable), fsync the directory (**the blob is durable
   under its name**). A file under the name whose bytes differ (damage) is replaced by the right bytes.
6. `io.blob_stored {stream, bytes, system number, source 2, hash}` is pushed into the system the stream came from,
   with the stored kind of the row that took the close. Only after step 4 found the blob or step 5 returned OK.
7. The staging file is removed (unlink, fsync directory). If that fails it stays until the next start.

From another driver (`blobs_put`): steps 3 to 6 on the caller's bytes; `source` is the caller's (1 or 2), the
answer goes into `put->system` (an index, as `evhost_input.system`) with the stored kind of the first row of that
system. `true` means the blob is durable under `*hash` and its answer was pushed, held or queued.

Every write step can fail; what follows is in "A failing disk". A crash at any step leaves no file under a final
name whose bytes do not hash to it (only `replace` writes there, and it is atomic) and no answer for a blob that
is not durable (step 6 comes after step 5's directory sync).

## The read rule

`blobs_window(store, hash, &bytes)` reads the file named by the hash into the next of `BLOBS_WINDOWS` (2) window
buffers, hashes what it read and returns it only when the digest equals `hash`, with `*bytes` its length. Anything
else is the runtime's "absent": `NULL` and `*bytes` 0 (`evcontract` `ev_view_blob`). It writes nothing to disk.

| Case | Result |
|---|---|
| the blob's bytes | the window, length set; the empty blob is a window of length 0 |
| one byte changed, truncated, empty (for a non-empty blob), longer by any number of bytes | absent: the digest differs |
| larger than `BLOBS_BYTES_MAX` | absent (`E_TOO_BIG`) |
| missing | absent (`E_NOT_FOUND`) |
| a directory or anything the adapter cannot read (`E_IO`) | absent; the kfs port has no subdirectories, and `lib/io/posix_fs` answers a directory under the name with `E_IO` or `E_TOO_BIG` |
| NULL store, hash or length, a store not started | absent |

Links: the port cannot create or name a link. `lib/io/posix_fs` opens without `O_NOFOLLOW`, so a link planted in
the directory by someone with write access is followed; the hash check still returns only bytes whose SHA-256 is
the name asked for, so a followed link yields either exactly the blob or absent.

A window stays valid until `BLOBS_WINDOWS` further calls of `blobs_window` (the buffers are used in turn), so a
handler may hold two windows at once. The engine now holds a handler to that: at most `EVSTEP_BLOB_WINDOWS` (2, in
`evstep.h`, kept equal to `BLOBS_WINDOWS`) windows per handler call, each valid only until the call returns, and a
third request that would reach `blobs_window` is not passed on: it answers `NULL` and 0 and the step is refused with
`EV_REFUSED_BLOB_WINDOWS` (`runtime.md` 3.8 "Blob windows", ruling AC3), so no handler reads another blob's bytes
through a reused buffer. Replay calls the same function and reads the same bytes (`runtime.md`
10.2) while the file is kept (ruling R: phase 2 removes no blob).

`blobs_window` has the type the 4.4 block gives it, `(const blobs *, ...)`, not `evhost_blob_fn`'s
`(void *, ...)`, so the root installs it through a one-line function of `evhost_blob_fn`'s type that calls it
(`window_thunk` in `tests/fixture_host.c` is that function).

## Streams and their limits

| Limit | Value | At the limit | One past |
|---|---|---|---|
| blob size | `BLOBS_BYTES_MAX` 1,048,576 (the HTTPS driver's `HTTPS_BODY_MAX`) | stored | a put is refused; a part that would pass it ends its stream |
| parts per stream | `BLOBS_PARTS_MAX` 1,024 | stored | the part ends its stream |
| open streams | `BLOBS_STREAMS` 8 | opened | the first part is ignored: no staging file, no answer |
| waiting answers | `BLOBS_ANSWERS` 16 behind the one the inlet holds | queued | that answer is dropped; the blob stays durable |
| kind rows | `BLOBS_KINDS` 16 | accepted | `blobs_init` false |

A stream is keyed by (system, `stream`) and belongs to the row (subsystem) whose part opened it; parts and closes
of the same key from another row are ignored. Every field of a part and a close is checked in code (ruling T1):
`bytes` 1..65,480 and the record length equal to 24 + `bytes`, `index` equal to the parts received, `starts`
equal to the host's count of starts, a close's `reserved` 0, `parts` and `bytes` equal to what was received, its
length exactly 32. A record shorter than its fixed part is ignored. Any other failure **ends the stream**: the
staging file is removed, the stream takes no more parts and its close frees the slot with no answer. A part or
close for a key that is not open is ignored. A stream that is never closed holds its slot and its staging file
until the next start, which removes every staging file; nothing else frees it.

There is no failure answer: `io.blob_stored` is the only answer the `io` catalog has. A refused or failed store is
silence, which the owner of the stream ends at its deadline (below).

## At start, "again", low space and a failing disk

- **Start** (`blobs_init`): checks the configuration, then lists the directory from `part` and removes every name
  that starts with `part-`. A listing or removal that fails makes `blobs_init` false, and a store that did not
  start refuses everything (`take` false, `blobs_put` false, `blobs_window` absent).
- **"Again"** (D23, M2): every part and close delivered with `again` true is ignored and nothing is pushed: its
  staging file was removed at start, and no `io.blob_stored` follows.
- **Low space** (4.1): while the last turn said `low_space`, `blobs_put` is false (the HTTPS driver answers
  `HTTPS_NO_ROOM`). Parts wait in their modules: no step runs while the host is low on space, so none is delivered.
- **Free space of its own**: a write of `n` bytes needs `keep_free_bytes + n` free (`free_bytes` of the port); else
  it is refused as if the disk were full. The root sets `keep_free_bytes` to the host's push mark `P` when the
  blob directory shares the event file's disk, so blobs never take the event file's reserve.
- **A failing disk**: a failed `append_sync` (write, file sync, directory sync, torn, full) ends the stream; a failed
  `replace` (write, temp sync, rename, directory sync, full) answers nothing and leaves no file under the final
  name; a put returns false. A failed removal of a staging file after the answer leaves it for the next start.
  The driver keeps serving reads and later stores, and `take` stays true: no disk failure closes the host.

## What the owner of a stream must do (ruling V2, 6.7)

The module that writes a stream owns the wait for its `io.blob_stored`. That answer is best effort (V1): it is
lost if the process dies before its step commits while a later group is durable, and a stream redelivered
"again" gets none. So the owner ends the wait as "not stored" when it handles `rt.started` and at a due time
60 s after the step that emitted the close, compared on `clock.tick` steps; an answer after that changes nothing.
It never treats a blob as stored without the answer. Storing again is safe: the owner writes the same content
under a new `stream` number, and the driver answers without writing (step 4).

## Memory and disk

| What | Size | Whose |
|---|---|---|
| `blobs` | about 1,055,500 bytes: the 1 MiB work buffer, a 4 KiB compare buffer, the tables | the caller's `static` |
| `blobs_windows` | 2 × 1,048,576 + 8 bytes | the caller's `static`, passed in `blobs_config.windows` because `blobs_window` gets the store `const` |
| disk, per blob | its bytes | |
| disk, while storing | each open stream's staging file (at most 1 MiB, 8 streams) plus a temp file of the blob's size during `replace` | |

No blob is removed (ruling R); a later removal must first prove that no stored record names the hash.

## Port and functions

`blobs_driver(store)` gives `drv {take, idle_ms, turn, busy}`: `take` handles parts and closes and returns false
only for a store that did not start or a NULL delivery; `turn` records `low_space`, retries the held answer and pushes waiting ones
in order; `idle_ms` is 0 while an answer waits and the disk is not low, else `UINT32_MAX`; `busy` is false. A held
`io.blob_stored` goes in before a held `outcall.answered` only when the root places the blob driver before the
HTTPS driver in the loop's array (left to `lib/drv/root`). No function has more than four parameters.

## Tests

| File | Proves |
|---|---|
| `tests/blobs_parts_test.c` | a stream stored and answered; out of order, repeated, not open, size and parts mismatches, malformed parts and closes, short records |
| `tests/blobs_limits_test.c` | the largest blob and one byte more, the most parts, streams and waiting answers and one more, a stream never closed, answers in order |
| `tests/blobs_put_test.c` | puts, the same content again, the largest put and one more, the empty blob, every field out of range, low space, kept free space, a damaged file written again |
| `tests/blobs_init_test.c` | every configuration refusal, the most kind rows and one more, staging files removed at start and nothing else, across listing pages, a start that cannot clear them |
| `tests/blobs_window_test.c` | the read rule case by case, the window's lifetime, a handler reading through the host, and a handler that asks for three blobs through a real host: the driver is asked twice, the step is refused with reason 10 and no output carries a byte of the third blob |
| `tests/blobs_disk_test.c` | each failing write, sync, rename and directory sync of a part, a close and a put; reads go on |
| `tests/blobs_again_test.c` | "again" ignored; after a crash the owner sees "not stored" at `rt.started` and storing again answers without a write |
| `tests/blobs_crash_test.c` | `SIMFS_FAULT_DIE` at every step of a stream and of a put; the answer follows the directory sync |
| `tests/blobs_tear_test.c` | a tear at every byte of a creating and of a later part append |
| `tests/blobs_fuzz.c` | deliveries with extreme fields, puts, reads, turns, faults and at most one restart per input: every final name hashes right, every answer names a readable blob, no other name is touched. The host and both file systems are started once per process and restored from a saved copy per input (checked once against a second fresh start); the host's own state checks are off here and on in every unit test |

They run on the real host (`lib/rt/evhost`) over two `lib/sim/simfs` directories, one for the event file and one
for the blobs, with the fixture application of `tests/fixture_app.c`: systems `ink` and `pad`, each with a module
that writes streams and reads the blob its `io.blob_stored` names.
