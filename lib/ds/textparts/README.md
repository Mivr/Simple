# textparts: long text as a sequence of 72-byte event payloads

A text longer than one event payload travels as numbered parts, one `textparts_part_t` per event, in order. This
module cuts a text into parts and puts the parts back together. It is pure: no allocation, no globals, no I/O. The
contract is `plan/wave2.md`, section 5; this file records what was decided where the plan is silent.

## The part

`textparts_part_t` is exactly 72 bytes with no implicit padding (pinned by `_Static_assert`):

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0 | 16 | `owner` | the record the text belongs to; set by the caller, left zero here |
| 16 | 1 | `field` | which text of that record; set by the caller, left zero here |
| 17 | 1 | `part` | index of this part, `0 .. n_parts - 1` |
| 18 | 1 | `n_parts` | number of parts of the whole text, `1 .. 255` |
| 19 | 1 | `len` | bytes of `text` in use, `1 .. 52` |
| 20 | 52 | `text` | the bytes; every byte from `len` on is zero |

A module that stores text declares its own command and fact ids with this payload and says what `field` means.

## Limits

- At most 255 parts of at most 52 bytes: a text is at most 13,260 bytes.
- Text must be valid UTF-8 (strict: no overlong forms, no surrogates, nothing above U+10FFFF, no truncated
  sequence). U+0000 is a valid character: NUL bytes travel like any other.
- Parts are cut greedily: each part takes as many whole characters as fit in 52 bytes. A character is never split,
  so a part of 4-byte characters can hold 52 bytes and a part of 3-byte characters holds 51. Text under 13,260 bytes
  can therefore still need more than 255 parts (4,336 three-byte characters need 256), and then it has none.

## Functions

| Function | Result |
|---|---|
| `textparts_count(text)` | number of parts; 0 for empty text, a NULL pointer, invalid UTF-8, or more than 255 parts |
| `textparts_make(text, part, out)` | true and `*out` filled; false for `out` NULL, a text with count 0, or `part >= count` |
| `textparts_part_ok(part)` | true for a structurally valid part (below); false for NULL |
| `textparts_apply(state, dst, cap, part)` | `TEXTPARTS_MORE`, `TEXTPARTS_COMPLETE` on the last part, or `TEXTPARTS_REFUSED` |
| `textparts_complete(state)` | true once the last part was applied; false for NULL |
| `textparts_text(state, dst)` | `{dst, len}` when complete, otherwise `{NULL, 0}` |

`textparts_make` writes all 72 bytes of `*out` on success (`owner` and `field` zero, unused `text` bytes zero), so
two equal calls give byte-identical parts. On false `*out` is not touched. Each call walks the text from its start,
so making all parts of a text costs `count x length`.

`textparts_part_ok` checks one part alone: `n_parts >= 1`, `part < n_parts`, `len` in `1 .. 52`, every byte from
`len` on zero, and the first `len` bytes are whole valid UTF-8 characters. `owner` and `field` are not judged.

## Applying parts

The caller keeps a `textparts_state_t`, zeroed before the first part, and a buffer `dst` of `cap` bytes. `dst` is
never NUL-terminated; only `textparts_text` says how many bytes are the text.

A part is accepted when all hold, else it is refused:

1. `state`, `dst` and `part` are not NULL, and `textparts_part_ok(part)`.
2. Part 0 is always in sequence: it restarts the text, whatever the state (mid-way, complete, or fresh).
3. Part `k > 0` is in sequence only directly after part `k - 1` with the same `n_parts`. So a skipped or repeated
   part, a part with another count, and any part other than 0 after completion are refused.
4. The text so far plus this part fits in `cap` (the restart of part 0 counts from 0).

On refusal neither `state` nor `dst` changes; in particular a part 0 that does not fit keeps the old text. On
acceptance the part's bytes are copied after the text so far (part 0: at the start) and the state advances.

The module does not compare `owner` or `field`; the caller routes parts of one text to one state.

## UTF-8 check: local, not `lib/fmt/jutf8`

`lib/fmt/jutf8` has the same strict check (`json_utf8_seq_len`). It is not used: `lib/ds` sits below `lib/fmt` in
the tier order (base, ds, rt, fmt, io, ui, sim), and depending on it would be an upward edge. The module keeps a
small private copy of the same rules in `src/textparts.c`; `textparts_count_test` pins them (overlong, surrogate,
above U+10FFFF, lone continuation, truncated, and the boundary code points that are valid).

## Layout

- `textparts.h`: the public header. `src/textparts.c`: the UTF-8 check, cutting, making and applying.
- `tests/tpfx.c`: a text builder and a make-all-then-apply-all round trip helper shared by the tests.
- `tests/textparts_count_test.c`, `tests/textparts_make_test.c`, `tests/textparts_part_ok_test.c`,
  `tests/textparts_apply_test.c`: one test per rule above.
- `tests/textparts_round_trip_test.c`: fixed and pseudo-random valid texts (1- to 4-byte characters, NUL, boundary
  code points, up to the 255-part limit) reproduce exactly.
- `tests/textparts_fuzz.c` (`c_fuzz`): the input as a text (count, make every part twice and compare, apply in
  order, and the result equals the input; a count of 0 means no part can be made), then the same input as a
  capacity byte followed by 72-byte parts fed to `textparts_apply` (a refusal changes nothing; an accepted part is
  well formed, lands after the text so far, and a completed text is valid UTF-8 needing at most `n_parts` parts).
