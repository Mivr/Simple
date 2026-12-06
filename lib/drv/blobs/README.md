# blobs: the blob driver

`lib/drv/blobs` stores blobs, the payloads above the 64 KB event cap, and gives the host its read window
(`plan/wave5/host.md` 4.4, D23, D37, 6.7, 7.2; `runtime.md` 3.8 "Blobs", 3.10, 9.3; `docs/architecture.md` 9.4;
rulings R, V1, V2). A blob is named by the SHA-256 of its content. It comes from another driver (`blobs_put`, the
HTTPS driver's large answers) or from a module's `io.blob_part` run closed by `io.blob_close`. The driver answers
a stream with `io.blob_stored`: `outcome` 0 (`IO_STORED_OK`) only once the blob is durable, any other outcome at
once for every failure it knows (host.md 4.4 "T548b", 3.2). `blobs_window` returns a blob only when its bytes hash
to the name asked for. It does I/O only through the `ports_kfs_t` it is given, allocates nothing and recurses
nowhere; it decides nothing for the owner of a stream, which reads the outcome.

`blobs.h` is the fenced block of 4.4 byte for byte with the changes of 4.4 "T548b" applied in place:
`BLOBS_STREAM_IDLE_MS`, the stream's `idle_ms`, the request's `kind`, and `blobs_window` of `evhost_blob_fn`'s
type.

| File | Concern |
|---|---|
| `src/blobs_store.c` | `blobs_init`, the config checks, the sweep of staging files, free space, writing a blob |
| `src/blobs_parts.c` | the port's `take`: parts, closes, the stream table, failure answers, the end of an idle stream |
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
6. `io.blob_stored {stream, bytes, system number, source 2, outcome 0, hash}` is pushed into the system the stream
   came from, with the stored kind of the row whose first part opened it. Only after step 4 found the blob or step 5
   returned OK.
7. The staging file is removed (unlink, fsync directory). If that fails it stays until the next start.

From another driver (`blobs_put`): steps 3 to 6 on the caller's bytes; `source` is the caller's (1 or 2). The asker
names itself: `put->kind` is the `io.blob_stored` kind of the subsystem that asked, in `put->system` (an index, as
`evhost_input.system`), and must be the `stored_kind` of one of the driver's rows for that system, else the put is
`false`; the answer goes into exactly that system and kind (the HTTPS driver passes the `stored_kind` of the row of
the `outcall.request` it answers). `true` means the blob is durable under `*hash` and its answer was pushed, held or
queued. A put that fails pushes nothing: it is `false` to its caller, which answers its own record.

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

`blobs_window` is an `evhost_blob_fn` itself (`void *context`, a `blobs *`): the root passes `blobs_window` and the
store to `evhost_set_blobs`, and as `evreplay_config.blobs` to a verification replay, with no adapter. It only
reads; the window memory stays in `blobs_config.windows`. That the driver keeps every window the engine lets a
handler hold is a compile-time check, `_Static_assert(BLOBS_WINDOWS >= EVSTEP_BLOB_WINDOWS, ...)`, in
`tests/blobs_window_test.c`: the driver may not depend on `lib/rt/evstep` (`driver_may_use`), its tests reach it
through `lib/rt/evtest`, which exports it.

## Streams and their limits

| Limit | Value | At the limit | One past |
|---|---|---|---|
| blob size | `BLOBS_BYTES_MAX` 1,048,576 (the HTTPS driver's `HTTPS_BODY_MAX`) | stored | a put is refused; a part that would pass it ends its stream, answered `LIMIT` |
| parts per stream | `BLOBS_PARTS_MAX` 1,024 | stored | the part ends its stream, answered `LIMIT` |
| open streams | `BLOBS_STREAMS` 8 | opened | the first part opens nothing (no staging file) and is answered `LIMIT` |
| idle time of a stream | `BLOBS_STREAM_IDLE_MS` 120,000 | open | the stream is ended at the turn that reaches it, answered `EXPIRED` |
| waiting answers | `BLOBS_ANSWERS` 16 behind the one the inlet holds | queued | that answer is dropped (the owner's deadline ends its wait) |
| kind rows | `BLOBS_KINDS` 16 | accepted | `blobs_init` false |

A row is `blobs_kinds {system, part_kind, close_kind, stored_kind, stored_only}`. A row that writes
(`stored_only` false, a subsystem that writes blobs itself) needs three distinct kinds; a row with `stored_only`
true (a subsystem that only gets answers, such as a connector whose large HTTPS answers the driver stores) carries
only `stored_kind`: its `part_kind` and `close_kind` are never compared, neither at `blobs_init` nor when a part or a
close is taken, so a part or close pushed for that system matches no row and is ignored (nothing staged, stored or
answered). The kinds a system's rows use (every row's `stored_kind`, and `part_kind` and `close_kind` of a row that
writes) must all differ, else `blobs_init` is false.

A stream is keyed by (system, `stream`) and belongs to the row (subsystem) whose first part (`index` 0) opened it;
parts and closes of the same key from another row are ignored. Every field of a part and a close is checked in code
(ruling T1): `bytes` 1..65,480 and the record length equal to 24 + `bytes`, `index` equal to the parts received,
`starts` equal to the host's count of starts, a close's `reserved` 0, `parts` and `bytes` equal to what was
received, its length exactly 32.

**Every failure the driver knows is answered at once, once** (host.md 4.4 "T548b" items 4 and 5, 3.2): the stream
is ended (staging file removed, slot freed) and `io.blob_stored` is pushed like any answer, into the system and
the stored kind of the row that opened it, with `source` 2, `bytes` the bytes received before the failure, `hash`
32 zero bytes (no blob's name) and `outcome`:

| `outcome` | When |
|---|---|
| 1 `IO_STORED_DISK` | an append, the read of the staging file at the close (or a size other than received), the free-space check of a part or of the close, the final `replace`, or the removal of an old staging file at the first part |
| 2 `IO_STORED_LIMIT` | a part past `BLOBS_BYTES_MAX` or `BLOBS_PARTS_MAX`; a first part while `BLOBS_STREAMS` are open |
| 3 `IO_STORED_REFUSED` | a part or close of an open stream, or a first part, that fails a field check above |
| 4 `IO_STORED_EXPIRED` | no part for `BLOBS_STREAM_IDLE_MS`: each open stream adds the `away_ms` of every driver turn since its last part (`idle_ms`) and is ended in the turn that reaches 120,000, low space or not; twice the owner's 60 s wait, so no stream its owner still waits for is ended |

Silence stays only for what the driver cannot tie to a stream: a part or close of a key not open (`index` above 0,
or anything after the stream was ended or answered), one of another row, a record shorter than its fixed part,
and anything delivered "again". So the driver answers a stream once, by its close or by its failure, never twice,
and the parts and close that follow a failure answer nothing (an answer is still lost when the waiting answers are
full or the process dies before its step commits). The answer stays best effort (V1): the owner keeps its 60 s
deadline and its `rt.started` rule for an answer that is lost, and simply stops waiting sooner.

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
- **A failing disk**: a failed `append_sync` (write, file sync, directory sync, torn, full) ends the stream and is
  answered `DISK`; a failed `replace` (write, temp sync, rename, directory sync, full) at a close is answered `DISK`
  and leaves no file under the final name; a put returns false and pushes nothing. A failed removal of a staging
  file after the answer leaves it for the next start.
  The driver keeps serving reads and later stores, and `take` stays true: no disk failure closes the host.

## What the owner of a stream must do (ruling V2, 6.7)

The module that writes a stream owns the wait for its `io.blob_stored`. That answer is best effort (V1): it is
lost if the process dies before its step commits while a later group is durable, and a stream redelivered
"again" gets none. So the owner ends the wait as "not stored" when it handles `rt.started` and at a due time
60 s after the step that emitted the close, compared on `clock.tick` steps; an answer after that changes nothing.
It never treats a blob as stored without an answer of `outcome` 0. An answer of any other outcome ends the wait at
once as "not stored", as the deadline would (owner's test `a_stored_hash_unlike_the_expected_is_not_stored` covers
an owner that knows the hash it expects). Storing again is safe: the owner writes the same content under a new
`stream` number, and the driver answers without writing (step 4).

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
only for a store that did not start or a NULL delivery; `turn` records `low_space`, ends the streams its `away_ms`
makes idle for 120 s, retries the held answer and pushes waiting ones in order; `idle_ms` is 0 while an answer waits
and the disk is not low, else the milliseconds until the oldest open stream is due (`UINT32_MAX` with none open);
`busy` is false. A held
`io.blob_stored` goes in before a held `outcall.answered` only when the root places the blob driver before the
HTTPS driver in the loop's array (left to `lib/drv/root`). No function has more than four parameters.

## Tests

| File | Proves |
|---|---|
| `tests/blobs_parts_test.c` | a stream stored and answered; out of order, repeated, size and parts mismatches, malformed parts and closes answered `REFUSED`; not open and short records ignored |
| `tests/blobs_limits_test.c` | the largest blob and one byte more, the most parts, streams and waiting answers and one more (answered `LIMIT`), a stream with no time passing, answers in order |
| `tests/blobs_answers_test.c` | each known failure answered at once (disk, size, parts, streams, a bad field, expiry); a failure answered into the row that opened the stream; a part of a key not open answered by nothing, and nothing after a failure; a stream idle 120 s ended and its slot reused, low space or not; a part every 100 s keeps a stream open; `idle_ms` follows the oldest stream |
| `tests/blobs_put_test.c` | puts, the same content again, the largest put and one more, the empty blob, every field out of range, the asker's kind and a kind of no row, low space, kept free space, a damaged file written again |
| `tests/blobs_rows_test.c` | `a_row_without_writes_matches_no_part_or_close` (a `stored_only` row whose part and close kinds equal the pushed ones takes nothing, its stored kind still matches, a writing row beside it still stores), `a_part_for_a_system_without_part_kind_is_refused` (the row the root makes for an HTTPS call: parts and closes of any kind, 0 included, stage, store and answer nothing), `a_row_without_writes_needs_only_its_stored_kind` (which kinds of such a row are compared at `blobs_init`) |
| `tests/blobs_rows_fuzz.c` | any rows (systems, kinds from a small pool so they collide, `stored_only` or not, 0 to 17 rows) and any pushes: `blobs_init` is true exactly when a model that never calls the driver says the kinds each system uses all differ, and `blobs_row_taking` (row and close or part) and `blobs_row_storing` match the model's first writing row with that part or close kind and the row with that stored kind |
| `tests/blobs_init_test.c` | every configuration refusal, the most kind rows and one more, staging files removed at start and nothing else, across listing pages, a start that cannot clear them |
| `tests/blobs_window_test.c` | the read rule case by case, the window's lifetime, `blobs_window` installed with no adapter, a handler reading through the host, a handler that reads two windows and checks both after the second read, and a handler that asks for three blobs through a real host: the driver is asked twice, the step is refused with reason 10 naming the handled kind, and no output carries a byte of the third blob; `BLOBS_WINDOWS >= EVSTEP_BLOB_WINDOWS` at compile time |
| `tests/blobs_disk_test.c` | each failing write, sync, rename and directory sync of a part and a close answered `DISK`, and of a put (false, no answer); reads go on |
| `tests/blobs_again_test.c` | "again" ignored; after a crash the owner sees "not stored" at `rt.started` and storing again answers without a write |
| `tests/blobs_crash_test.c` | `SIMFS_FAULT_DIE` at every step of a stream (exactly one answer: `OK` after the directory sync, `DISK` before) and of a put; the answer follows the directory sync |
| `tests/blobs_tear_test.c` | a tear at every byte of a creating and of a later part append, answered `DISK` once |
| `tests/blobs_fuzz.c` | deliveries with extreme fields, puts with any kind, reads, turns of any `away_ms`, faults and at most one restart per input: every final name hashes right, every `OK` answer names a readable blob, every other answer has outcome 1 to 4, source 2 and no hash; each delivery, put and turn produces exactly the answers its streams owe (one for a stream that ends or fails to open, none otherwise), each stream's `idle_ms` equals a shadow count kept by the target and it ends exactly when that reaches 120 s; no other name is touched, and after a last turn of 120 s no stream is open. The host and both file systems are started once per process and restored from a saved copy per input (checked once against a second fresh start); the host's own state checks are off here and on in every unit test |

They run on the real host (`lib/rt/evhost`) over two `lib/sim/simfs` directories, one for the event file and one
for the blobs, with the fixture application of `tests/fixture_app.c`: systems `ink` and `pad`, each with a module
that writes streams and reads the blob its `io.blob_stored` of outcome 0 names, and in `ink` a second subsystem,
`ledger`, whose `io.blob_stored` kind is the third row's, so an answer can be seen to reach the subsystem that asked.
`tests/reader_app.c` is a one-system application whose handler reads up to three blobs named in its input, for the
window tests.
