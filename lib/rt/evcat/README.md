# evcat: catalog layout, entry hash, lock files, payload checks

`evcat` checks the descriptors of an event catalog (`lib/rt/evdecl`), builds the canonical text of an entry and
its SHA-256, chains the entry hashes into a catalog head, checks a lock file against a catalog, and checks one
event payload against its entry. It is pure: no writable data, no I/O, no allocation; SHA-256 comes from mbedTLS
as in `lib/fmt/hmac`. `evcat.h` is a byte-for-byte copy of section 3.3 of `plan/wave5/runtime.md`.

Source files, by concern: `src/evcat_names.c` (scalars, name grammar), `src/evcat_fields.c` (field rules,
padding), `src/evcat_tail.c` (tail rules), `src/evcat_entry.c` (the entry check), `src/evcat_catalog.c` (the
catalog check, libraries, `evcat_entry`), `src/evcat_text.c` (canonical text), `src/evcat_hash.c` (entry hash,
chain), `src/evcat_lock_lines.c` (the lines a lock must hold), `src/evcat_lock_parse.c` (lock tokens),
`src/evcat_lock_check.c` (the lock walk), `src/evcat_payload.c`, `src/evcat_layout.c` (layout check),
`src/evcat_values.c` (value check).

## Layout rules (`evcat_check`, `evcat_entry_check`)

An entry is a C struct for the fixed part, at most one tail, and a descriptor row per field.

- Every field is a scalar `u8 u16 u32 u64 i8 i16 i32 i64 char` (`char` is a text byte of size 1) or an array of
  one (`count` > 1), at an offset that is a multiple of its scalar size.
- The fields cover `[0, fixed_bytes)` exactly, in order, without gaps: padding is explicit, as a reserved field.
  `fixed_bytes` is at most 256, and a multiple of 8 when the entry has a tail.
- Nested structs are flattened: their fields are rows of their own with dotted names (`call.scope`).
- Roles: `plain`; `reserved` (unsigned or array of unsigned, must be zero); `part` (a `u8`, `u16` or `u32` scalar
  giving the byte length of one part of a text tail; parts follow each other in field order and fill the tail);
  `count` (a `u8`, `u16` or `u32` scalar giving the number of tail records). Tail record fields are `plain` or
  `reserved`.
- Tails: `none`; `text` (at least one part field, `tail_max_bytes` > 0); `records` (exactly one count field,
  `tail_record_bytes` > 0 that its record fields cover exactly, `tail_max_bytes` a multiple of it).
- `32 + fixed_bytes + tail_max_bytes` is at most 65,536, computed in 64 bits. At most 64 fields per part.
- A range (`bounded`, `low`, `high`) lies inside its scalar's range, `low <= high`, never on `char`; unsigned bounds
  lie in `0 .. INT64_MAX`.

`evcat_check` reports the first failure; `report` (may be NULL) names the entry and field index or
`EVCAT_NO_INDEX`, and `in_tail`. Order: the catalog's own fields (`ARG`, then `SCOPE`, then `CATALOG_NAME`, then
`TOO_MANY`); the listed libraries; then entries in order, and inside an entry the rows below top to bottom, each
row over the fixed fields in order and then the tail fields.

| Code | When |
|---|---|
| `EVCAT_ARG` | NULL catalog, entry pointer, list with a non-zero count |
| `EVCAT_CATALOG_NAME` | the name breaks its form: `rt` for scope 0, `<system>.<subsystem>` for 1 to 5, `<system>.foreign` for 15, one word for a library |
| `EVCAT_SCOPE` | a scope other than 0, 1 to 5, 15 or `EV_SCOPE_LIBRARY`; scope 0 with a name other than `rt` |
| `EVCAT_TOO_MANY` | 0 or more than 4,095 entries; more than 16 libraries; more than 64 fields in a fixed part or a tail record |
| `EVCAT_ENTRY_NAME`, `EVCAT_ENTRY_TWICE` | entry name grammar (at least two words) or the `rt.` prefix of the runtime catalog; two entries with one name |
| `EVCAT_BORDER` | `border` or `use` outside its enum; an internal entry in a foreign or library catalog |
| `EVCAT_FIELD_NAME`, `EVCAT_FIELD_TWICE` | field name grammar; two fields of one part with one name |
| `EVCAT_SCALAR` | scalar outside `ev_scalar`, or `count` 0 |
| `EVCAT_ALIGNMENT` | an offset that is not a multiple of the scalar size |
| `EVCAT_PADDING` | the fields do not cover `[0, fixed_bytes)` (or `[0, tail_record_bytes)` for a records tail) exactly, in order, without gaps; `fixed_bytes` 0 needs 0 fields |
| `EVCAT_FIXED_TOO_LARGE` | `fixed_bytes` above 256 |
| `EVCAT_ROLE` | `part` or `count` on a signed scalar, on `u64`, on `char` or on an array; `reserved` on a signed scalar or `char`; a part or count role in a tail record; a role outside `ev_role` |
| `EVCAT_RANGE` | `bounded` with `low > high`, a bound outside the scalar's range, a bound on `char`, an unsigned bound below 0 |
| `EVCAT_TAIL` | `none` with a tail size, record size, tail fields or part and count roles; `text` with `tail_max_bytes` 0, without a part field, with record fields, a record size or a count role; `records` without exactly one count role, with a part role, with `tail_record_bytes` 0 or `tail_max_bytes` not a multiple of it; any tail with `fixed_bytes % 8 != 0`; a tail form outside `ev_tail_form` |
| `EVCAT_TOO_LARGE` | `32 + fixed_bytes + tail_max_bytes > 65,536`, computed in 64 bits |
| `EVCAT_LIBRARY` | a catalog other than a subsystem catalog that lists libraries (a library that lists libraries included); a listed library that is not a library catalog or fails its own check (reported with entry `EVCAT_NO_INDEX`); an entry of a subsystem catalog without the catalog's prefix that is not an entry (the same pointer) of a listed library; a library entry whose name prefix is not its library's name |

Names: a word is `[a-z][a-z0-9_]*`; names are words joined by `.`, 1 to 47 bytes. The prefix of a subsystem
catalog `<system>.<subsystem>` is `<subsystem>`; of a library, its name; of `rt`, `rt`. A foreign catalog has no
prefix rule.

Speed of the name rules (P756). Every `convert_run` checks its application's wiring two or three times
(`check_wiring`, then `evreach_check` inside each `evreplay_run`), and each wiring check runs `evcat_check` on every
catalog, so the name rules dominate the convert fuzzers (`tools/convert/venue`, `money`, `books`). The rules are
unchanged; only their cost is: `evcat_name_bytes` and `evwire_name_bytes` find the end with one `memchr` of at most
48 bytes, `evcat_name_words` classifies each byte through a 256-entry table, and `evcat_same_name` and
`evwire_same_name` return false on a differing first byte or length before `memcmp`. A differential check of the
old and new functions over every name of up to 6 bytes from `az09_.A`, byte 0x80 and `-`, 3 million random pairs and
equal names of 40 to 59 bytes found no difference in 12.5 million cases. Measured with `-seed=1 -runs=200000` on one
core, median of three on 2026-12-07 (a loaded machine): `venue_fuzz` 761 s to 205 s, `money_fuzz` 707 s to 182 s,
`books_fuzz` 548 s to 168 s.

`evcat_entry(catalog, kind)` returns the entry at the low 12 bits of `kind` when the scope bits equal the catalog's
scope, else NULL (a library catalog never matches: its entries have kinds only where a catalog lists them).
`evcat_payload_max` is `fixed_bytes + tail_max_bytes`, saturated at `UINT32_MAX`, 0 for NULL.

## Canonical text and hash

```
entry <entry name>
field <name> <type> <offset> <bytes> <role>      one line per fixed field, in order
tail none | tail text <max> | tail records <max> <record bytes>
record <name> <type> <offset> <bytes> <role>     one line per tail record field, records only
```

ASCII, every line ends in `\n`, numbers decimal without leading zeros. `<type>` is the scalar name, followed by
`[<count>]` when `count > 1`; `<bytes>` is scalar size × count; `<role>` is `plain`, `reserved`, `part` or
`count`. Ranges, border and use are not part of the text. `evcat_canonical` writes the text and a terminating NUL
and returns its length; it returns 0 (and leaves an empty string when `cap > 0`) when `cap` cannot hold the text
and its NUL or the entry fails `evcat_entry_check`. `evcat_entry_hash` streams the same lines into SHA-256 one
line at a time (one 160-byte line buffer), false for an entry failing the check.

Chain: `h(0) = SHA-256(catalog name)`, `h(n) = SHA-256(h(n-1) ‖ entry_hash(n))` over 64 raw bytes. `evcat_head`
gives `h(length)`; false for NULL arguments, a name that breaks the grammar, `length` above the entry count or an
entry that does not hash. A foreign or library catalog chains its listed entries under its own name.

## Lock file (`evcat_lock_check`)

```
lock 1 <catalog name> <scope number, or the word library>
<index> <entry name> <entry hash, 64 lowercase hex>       one line per entry, index from 0
range field <field name> <low> <high>                    after its entry line: one per bounded fixed field
range record <field name> <low> <high>                   then one per bounded tail record field
head <entry count> <h(entry count), 64 lowercase hex>
```

Example (`tests/fixtures/roll.lock`, the library catalog `roll`):

```
lock 1 roll library
0 roll.present 991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83
range field system 1 16
range field label_bytes 0 32
head 1 ab4c676b8b295fb4d01d96cf03a2390f975944b4c6a7950389a44e20fc9b4b78
```

Every line ends in `\n` and is at most 159 bytes before it; tokens are separated by one space; numbers are decimal
without leading zeros (`-` only before a non-zero bound). A library entry listed by a subsystem catalog appears with
its own name, hash and range lines. The walk goes line by line; each line is first checked against the grammar,
then against the catalog. It returns the first problem:

| Code | When | `expected` |
|---|---|---|
| `EVCAT_LOCK_ARG` | NULL catalog, text or report (with a NULL report nothing is written) | empty |
| `EVCAT_LOCK_SYNTAX` | a line that breaks the grammar or is too long, an index out of sequence, a missing last `\n`, no head line, text after the head line, a range line before any entry line, the catalog failing `evcat_check` (line 0) | empty |
| `EVCAT_LOCK_SCOPE` | the first line names another catalog or scope | the right first line |
| `EVCAT_LOCK_ENTRY_REMOVED` | a lock line whose index is past the catalog, or whose name is in no entry | empty |
| `EVCAT_LOCK_ENTRY_REORDERED` | a lock line whose name is at another index in the catalog | empty |
| `EVCAT_LOCK_ENTRY_CHANGED` | same index and name, another hash | the right line |
| `EVCAT_LOCK_RANGE_CHANGED` | under an entry line, a range line that differs from the entry's next range, one missing (seen at the next entry or head line), or one too many | the right range line, empty for one too many |
| `EVCAT_LOCK_STALE` | the catalog has more entries than the lock, or the head line is wrong | the first missing entry line, or the right head line |
| `EVCAT_LOCK_OK` | every line matches | empty |

`line` is the 1-based line of the problem (0 on success and for a catalog failing its check); `entry` is the index
on the lock line for entry problems, the entry whose ranges are wrong, the first missing entry, else
`EVCAT_NO_INDEX`. `expected` is always NUL-terminated and never holds the `\n`. Since the grammar admits one
spelling of every line, `EVCAT_LOCK_OK` means the text equals the lock the catalog would write byte for byte. That
a range only widens is checked against history by `tools/evlock.py grows`, not here.

## Payload checks

`evcat_layout(entry, payload, len)` runs on every event, stored ones included. It reads values with `memcpy`,
little-endian (a `_Static_assert` refuses other hosts), all sizes in `uint64_t`:

1. `len < fixed_bytes`: `EVCAT_SHORT`. `len > fixed_bytes + tail_max_bytes`: `EVCAT_LONG`.
2. A non-zero byte in a reserved field: `EVCAT_NOT_ZERO`.
3. Text tail: `remaining = len - fixed_bytes`; for each part field in field order, a part above `remaining` is
   `EVCAT_TAIL_MISMATCH`, else `remaining -= part`; `remaining` must end at 0. No sum is ever formed, so parts that
   add up past 2^32 cannot wrap. Records tail: `count × tail_record_bytes` in 64 bits must equal
   `len - fixed_bytes` (a count above `tail / record_bytes` is refused before the product). No tail: `len` must
   equal `fixed_bytes` (`EVCAT_LONG` otherwise).
4. Each tail record's reserved fields as in step 2.

`evcat_values(entry, payload, len)` checks every bounded element of the fixed part and of each tail record: outside
its range is `EVCAT_OUT_OF_RANGE`. Signed fields compare as `int64_t`, unsigned ones as `uint64_t`. It assumes a
payload that passed `evcat_layout`, but stays inside `len` on any input. Both return `EVCAT_SHORT` for a NULL
entry, a NULL payload with `len > 0`, or `len < fixed_bytes`. For an entry that fails `evcat_entry_check` the
verdicts are unspecified, but no byte outside `[payload, payload + len)` is read.

| Where | Layout | Values |
|---|---|---|
| `evhost_push` (driver input) | yes | yes |
| an emitted record, when its handler returns | yes, plus zero padding | yes |
| `rt.started` and refusal records the runtime writes | yes | yes |
| a record read from the file (recovery, refold, replay input, link cursor) | yes | no |
| a record the converter writes | yes | yes |
| `evtest_fold`, `evtest_deliver` | yes | yes, unless the event is marked `stored` |

Ranges protect new input, not memory: a fold or handler bounds-checks every value it uses as an index, a size or a
count in code.

## Tests

`tests/fixtures/` holds copies of every entry layout of `runtime.md` sections 4.1, 4.6 and 4.7 and the probe of
section 3.3, and every lock block of the design. `tests/fixtures/runtime.lock` is a regular copy of
`lib/rt/evdecl/runtime.lock`;
`fixture_runtime_lock_equals_evdecl` fails when the two differ by one byte. Each result code has a
test named after it; the wrap seeds (parts summing past 2^32, count × size past 2^32) are tests and seeds of
`evcat_layout_fuzz`, which compares `evcat_layout` with an independent 64-bit oracle; `evcat_lock_fuzz` checks
that an accepted lock equals the fixture byte for byte.
