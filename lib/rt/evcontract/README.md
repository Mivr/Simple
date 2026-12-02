# evcontract

The module contract of the event runtime: the 32-byte event head, `ev_out`, `ev_view`, the inline calls a
module makes, and the handler and fold function types. Header only, no dependencies.

**This header is frozen.** It is a byte-for-byte copy of section 3.1 of `plan/wave5/runtime.md`, and every
module of every system is written against it. Nothing may change it once it is merged; a new need gets a new
header, never an edit of this one.

## The event head

An event is the head followed by its payload. The head is 32 bytes with no padding; the payload starts at
byte 32 and is 8-aligned. An event is at most `EV_MAX_EVENT_BYTES` (65,536) bytes, head included.

| Offset | Bytes | Field | Type | Meaning |
|---|---|---|---|---|
| 0 | 4 | `len` | `uint32_t` | payload bytes after the head: the entry's fixed part plus the tail in use |
| 4 | 2 | `kind` | `uint16_t` | `scope × 4096 + index` in the owning system's numbering; never `EV_NO_KIND` |
| 6 | 2 | `reserved` | `uint16_t` | always 0; the layout check refuses anything else |
| 8 | 8 | `seq` | `uint64_t` | position in the owning system's stream, from 1 |
| 16 | 8 | `cause` | `uint64_t` | `seq` of the event whose handler emitted this one; 0 for an input (a driver input, a routed input or `rt.started`); inside an imported range any value |
| 24 | 8 | `time_us` | `int64_t` | the step's stamp, microseconds since 1970 UTC; `INT64_MIN` when unknown; not monotonic within a stream, across steps or systems |

The field widths and offsets are fixed by `_Static_assert` in the header and proved by
`tests/evcontract_head_test.c`. Byte order is the machine's.

## Constants

| Name | Value | Meaning |
|---|---|---|
| `EV_HEAD_BYTES` | 32 | size of the head |
| `EV_ALIGN` | 8 | alignment of every head, payload, buffer and area |
| `EV_MAX_FIXED_BYTES` | 256 | largest fixed part of an entry |
| `EV_MAX_EVENT_BYTES` | 65,536 | largest event, head included |
| `EV_MAX_PAYLOAD_BYTES` | 65,504 | largest payload |
| `EV_SCOPE_KINDS` | 4,096 | kinds per scope; a catalog has at most 4,095 entries |
| `EV_SCOPE_SLOT` | 14 | the scope of a module's slots, never stored |
| `EV_NO_KIND` | `0xFFFF` | never a kind; what `ev_view_kind` returns past the slots |
| `EV_BLOB_HASH_BYTES` | 32 | size of a blob hash |

## Declarations

| Name | Meaning |
|---|---|
| `ev_bytes` | a read-only byte range; used for the tail argument of typed folds |
| `ev_view_read` | one declared read of the instance: the state object and its size |
| `ev_view` | everything a handler may read besides the fixed part of its event: its reads, the tail of the event being handled, the blob window, its relocated slots, its system number (index + 1) and its scope base (`scope × 4096`). The runtime owns it; a handler gets it `const` |
| `ev_out` | where a handler's outputs go; the runtime owns it |
| `ev_handle_fn` | the common type of a handler row's thunk: `head` points to the runtime's local copy of the head, `payload` to the record's payload in the group area, read-only, `head->len` bytes |
| `ev_fold_fn` | the common type of a fold row's thunk: `state` is the instance's state object plus the selector's offset |
| `ev_reserve` | returns `len` zeroed payload bytes, 8-aligned, inside the host's area, or `NULL` once the step is refused. `kind` may be a slot (scope 14), relocated for the calling instance. Called only by glue emit functions |
| `ev_commit` | closes the open reservation. It checks nothing; checks and sealing happen when the handler returns |
| `ev_scratch` | the module's scratch memory, zeroed before this call, `*bytes` set to its declared `scratch_bytes`; `NULL` and 0 when it declares none |
| `ev_view_state` | the state object of the instance's `index`-th declared read when its size is `bytes`, else `NULL` |
| `ev_view_tail` | the tail of the event being handled, read in place, and its length; `NULL` and 0 when it has none |
| `ev_view_blob` | a read-only window on the blob with this 32-byte hash and its length, or `NULL` and 0; always `NULL` in phase 1. A module asks only for a blob named in an event it handles |
| `ev_view_kind` | the real kind of slot `index` for this instance, `EV_NO_KIND` past the slots |
| `ev_view_base`, `ev_view_system` | the instance's scope base and system number, for values a module writes into payloads |
| `ev_time_known` | false when `time_us` is `INT64_MIN` |

## What the inline calls guarantee, and what they assume

| Call | Defined for | Assumes (the runtime's side of the contract) |
|---|---|---|
| `ev_reserve`, `ev_commit`, `ev_scratch` | every argument value; they pass `out`, `kind`, `len` and `bytes` through unchanged and return what the function returns | `out` and its three function pointers are valid; the runtime never hands a module an `ev_out` with a `NULL` function |
| `ev_view_state` | every `index` and `bytes`: an index at or past `read_count` or a size that differs gives `NULL` without reading the table | `reads` has `read_count` rows |
| `ev_view_tail` | every view | `bytes` is valid; `tail` is `NULL` exactly when `tail_bytes` is 0 |
| `ev_view_blob` | every view: `*bytes` is 0 before anything else; with no blob function the result is `NULL` and the hash is not read | `bytes` is valid |
| `ev_view_kind` | every `index`: at or past `slot_count` gives `EV_NO_KIND` without reading the table | `slots` has `slot_count` entries |
| `ev_time_known` | every head | `head` is valid |

## Rules for a module author

- Never read or write an event through a typed pointer into byte storage. A thunk copies the fixed part into a
  local of the entry's type with `memcpy`; the tail is read in place as `const unsigned char *` and a length.
- Call `ev_reserve`, `ev_view_state` and the other inline calls only from the module's glue
  (`src/<module>_glue.c`); module code uses the glue's typed emit functions and read accessors.
- Every pointer from the view, from `ev_reserve`, from `ev_scratch`, and the `head` and `payload` arguments,
  is valid only during the call. A handler keeps none of them.
- After a `NULL` from `ev_reserve` (an emit function's false or `NULL`) the step is already refused: return at
  once.
- A handler sees every state as of the event before the one it handles; the cascade is breadth first.
- Time may be unknown (`ev_time_known`) and is not monotonic.
- Ranges protect new input, not memory: a value used as an index, a size or a count is bounds-checked in code,
  in folds and handlers alike.
- A module never handles a runtime kind other than `rt.started`, never emits one, and may fold both.
- A module names kinds it does not own only through slots (`EV_SCOPE_SLOT × EV_SCOPE_KINDS + i`), and reads
  their real kinds with `ev_view_kind`.

## Tests

| File | Proves |
|---|---|
| `tests/evcontract_head_test.c` | head size, field widths and offsets, byte image of a head, constants, the kind scheme, `ev_time_known` |
| `tests/evcontract_out_test.c` | `ev_reserve`, `ev_commit` and `ev_scratch` reach their function pointers with the right arguments and return their results |
| `tests/evcontract_view_test.c` | `ev_view_state` (index past the reads, wrong size, no reads), `ev_view_tail`, `ev_view_kind` (past the slots, no slots), `ev_view_base`, `ev_view_system` |
| `tests/evcontract_blob_test.c` | `ev_view_blob` with and without a blob function |
| `tests/evcontract_types_test.c` | a handler thunk and a fold thunk of the common types, in the glue's shape |
