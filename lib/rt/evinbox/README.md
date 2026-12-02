# evinbox: the inbox of one system

`evinbox` is the queue of driver inputs that wait to become steps. A driver pushes an input (a kind and its payload
bytes); the host looks at the oldest with `evinbox_peek` and drops it with `evinbox_take` when it starts that input's
step. One `evinbox` serves one system, over bytes the caller provides. `evinbox.h` is a byte-for-byte copy of the
header of `plan/wave5/runtime.md` section 3.13. The module does no I/O, reads no clock, allocates nothing and
calls only `evplan` (the kind table) and `evcat` (the payload checks).

## Two bounds and what "full" guarantees

The inbox is bounded twice: by `cap` bytes (the system's `inbox_bytes` rounded up to 8) and by `max_entries` inputs
(the system's `inbox_inputs`). A push that would pass either bound returns `EVINBOX_FULL` and changes nothing: not
a byte of the storage, not a field. The driver may keep the input and push it again later; no input is half stored,
dropped or reordered by a full inbox. Pushes are checked in a fixed order, so `EVINBOX_FULL` is only returned for
an input that is otherwise valid.

## The drain bound it gives the host

The count bound makes the free-space rule of section 8.7 exact: at most `inbox_inputs` inputs wait, and each runs
as one step of at most `step_bytes`, so the bytes the queued inputs can still write are at most
`inbox_inputs x step_bytes` (the term `D` of the push mark `P`). The byte bound never lets more than `inbox_inputs`
fit through, and the count bound never lets more than `cap` bytes in.

## Layout in the storage

The storage is `cap` bytes, 8-aligned, handled only as bytes: entries are written and read with `memcpy` into and
out of local structs, never through a typed pointer into the storage.

| Offset in the entry | Size | Field |
|---|---|---|
| 0 | 2 | `kind`, never 0 (kind 0 is not an input) |
| 2 | 2 | 0 |
| 4 | 4 | `len`, the payload bytes |
| 8 | `len` | the payload |
| 8 + `len` | up to 7 | zero padding to a multiple of 8 |

An entry takes `8 + round8(len)` bytes (`EV_INBOX_ENTRY_OVERHEAD` plus the padded payload) and never wraps. The
fields `first`, `end` and `entries` describe a ring: `first` is the offset of the oldest entry, `end` the offset
where the next one goes, `entries` the count (an empty inbox has `first` = `end` = 0).

The skip at the end: when the entry does not fit between `end` and `cap`, the rest up to `cap` is skipped, zeroed,
and the entry goes to offset 0, provided it fits before `first` (`end` after the push may equal `first`; then the
inbox is full of bytes). Skipped bytes count: a push that fits only without the skip is `EVINBOX_FULL`. A zero
header (kind 0), or `first` at `cap`, is how the reader recognises the skip, so `peek` and `take` jump to offset 0.
Unused bytes are always zero: `take` zeroes the entry it drops, `clear` zeroes the whole storage.

## Results

| Function | Result |
|---|---|
| `evinbox_init` | true: empty, storage zeroed, `inbox_next` true, `cap` and `max_entries` from the plan. False, nothing changed, for a NULL pointer, an unbuilt plan, an unknown system or `bytes` not 8-aligned |
| `evinbox_push` | `EVINBOX_ARG`: NULL, a NULL payload with `len` above 0, or an inbox whose fields are unsound (never initialised, `bytes` NULL, `cap`, `first` or `end` not multiples of 8 or past `cap`, `entries` above `max_entries`). `EVINBOX_NOT_INPUT`: `kind` is not a declared input of the system, or is `rt.started`. `EVINBOX_INVALID`: `evcat_layout` or `evcat_values` refuses the payload. `EVINBOX_FULL`: `max_entries` waiting, or no room (skip included). `EVINBOX_OK`: stored. A failure changes nothing |
| `evinbox_peek` | true with the oldest entry (its payload points into the storage, valid until the next take or push). False when empty, and false when the stored entry is damaged: a kind of 0, a nonzero reserved field, a `len` above `EV_MAX_PAYLOAD_BYTES`, or an entry that runs past `end` (or past `cap`). The output is untouched on false |
| `evinbox_take` | drops and zeroes the oldest entry, `inbox_next` false. Nothing on an empty inbox. When the oldest entry is damaged it drops the whole inbox as `evinbox_clear` does and sets `inbox_next` false, so a damaged storage is never read past its bounds and cannot block the system |
| `evinbox_link_taken` | `inbox_next` true |
| `evinbox_first` | true when the inbox has an entry and (`link_ready` is false or `inbox_next` is true): the alternation of section 9.1 |
| `evinbox_count` | the entries waiting; 0 for NULL |
| `evinbox_clear` | empty, storage zeroed (when the fields are sound), `inbox_next` true |

Every length and offset read back from the storage is checked against `cap`, `first`, `end` and the event cap
before use, with sums done in 64 bits.

## Tests

`tests/` has a kit (`kit.c`) that builds a one-system plan with three inputs (`ping` with no payload, `tick` with
bounds, `note` with a text tail) and a kind that is not an input, and tests named after each behaviour: init,
push results, full by count and by bytes, nothing changed after a refusal, the skip, FIFO order, peek and take,
zeroed bytes, `evinbox_first` and the alternation, damaged storage, the largest input and the empty one. The fuzz
target `evinbox_fuzz` runs generated pushes, peeks, takes and clears against an array model, with guard bytes on
both sides of the storage.
