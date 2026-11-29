# cal: the calendar of the club system

Event types and payloads of the calendar, the fold that builds the calendar slice from facts, the import reactor
that turns commands into facts, and one query (`cal_upcoming`). Pure: no malloc, no globals, no recursion, no I/O.
Depends on `//lib/rt/ev` and `//lib/rt/rxwire` only (the reactor fills `rx_emit_t` itself, as `rx_emit` would).

## Memory and limits

- One `cal_slice_t`: `CAL_EVENTS_CAP` = 512 entries, `CAL_BRANDS_CAP` = 8 brands, about 81 KiB on LP64.
  A zero-initialised slice is the empty calendar. Only the payload layouts below are promised, not the in-memory
  layout of `cal_entry_t` / `cal_slice_t` (entries occupy any free slot; `used` marks a slot taken).
- Every fold and reactor call is O(`CAL_EVENTS_CAP`) (a linear search by id). `cal_upcoming` is
  O(`CAL_EVENTS_CAP` x min(`cap`, matches)) worst case, O(1) extra space.

## Event types

Version 1 and rank 0 for every row. Commands are `EV_EPHEMERAL` (never logged), facts are `EV_DURABLE`.

| id     | name                | class     | payload            | bytes |
|--------|---------------------|-----------|--------------------|-------|
| 0x0100 | `cal.put_event`     | ephemeral | `cal_event_core_t` | 40    |
| 0x0101 | `cal.put_name`      | ephemeral | `cal_event_text_t` | 72    |
| 0x0102 | `cal.put_slug`      | ephemeral | `cal_event_text_t` | 72    |
| 0x0103 | `cal.put_brand`     | ephemeral | `cal_brand_t`      | 72    |
| 0x0104 | `cal.drop_event`    | ephemeral | `cal_event_id_t`   | 16    |
| 0x0110 | `cal.event_set`     | durable   | `cal_event_core_t` | 40    |
| 0x0111 | `cal.event_named`   | durable   | `cal_event_text_t` | 72    |
| 0x0112 | `cal.event_slugged` | durable   | `cal_event_text_t` | 72    |
| 0x0113 | `cal.brand_set`     | durable   | `cal_brand_t`      | 72    |
| 0x0114 | `cal.event_removed` | durable   | `cal_event_id_t`   | 16    |
| 0x0115 | `cal.rejected`      | durable   | `cal_rejected_t`   | 24    |

`cal.rejected` is durable because it sits in the fact range 0x0110..0x011F, because the fold counts it into the
slice (`n_rejected`) and the slice must be a fold of the durable log alone (a replay must rebuild the same
`n_rejected`), and because a rejection is the recorded answer to an import command. The cost: re-importing the
same invalid record appends one rejection per import.

## Payload layouts (little-endian, no implicit padding)

| `cal_event_core_t` (40) | offset | | `cal_brand_t` (72) | offset | | `cal_rejected_t` (24) | offset |
|---|---|---|---|---|---|---|---|
| `id[16]` | 0 | | `brand` (1..8) | 0 | | `id[16]` | 0 |
| `start_utc` (Unix s) | 16 | | `reserved[3]` (zero) | 1 | | `reason` | 16 |
| `end_utc` (Unix s) | 24 | | `name[28]` | 4 | | `reserved[7]` (zero) | 17 |
| `brand` (1..8) | 32 | | `url_base[40]` | 32 | | | |
| `extra_brands` (bit n-1: brand n) | 33 | | | | | | |
| `status` 0 draft, 1 published, 2 completed, 3 cancelled, 4 hidden | 34 | | | | | | |
| `kind` 0 none, 1 party, 2 social, 3 education | 35 | | | | | | |
| `flags` (bit 0 sold out) | 36 | | | | | | |
| `reserved[3]` (zero) | 37 | | | | | | |

`cal_event_text_t` (72): `id[16]` at 0, `text[56]` at 16. `cal_event_id_t` (16): `id[16]`. Text is UTF-8,
NUL-padded; a full field has no terminator.

## Wiring fragment

- Fold `cal_fold` on slice k, `in` = the six facts.
- Reactor `cal_import_react`, rank 1, `in` = the five commands, `reads` = {k} (it reads only `slices[0]`; further
  reads are ignored), `emits` = the six facts, `max_emit` = 1.
- With `cal_types` this passes `rxwire_validate` with depth 2 and fan-out 1.

## Import reactor rules

Each command yields at most one event, and only when it changes something, so importing the same data twice
appends nothing. The emitted event copies `corr` and `mono_ms` from the command. A command whose version or type
row does not match (`ev_get` fails) and any non-command type yield nothing; so do NULL arguments.

Checks run in this order; the first failure emits `cal.rejected` with that reason and the command's id:

| command | rule | reason |
|---|---|---|
| `put_event` | `brand` in 1..8 and already set; every `extra_brands` bit names a set brand | `BAD_BRAND` |
| `put_event` | `end_utc >= start_utc` | `BAD_TIME` |
| `put_event` | `reserved` zero, `status` <= 4, `kind` <= 3, `flags` only bit 0 | `BAD_TEXT` |
| `put_name`, `put_slug` | text valid UTF-8 (no overlong, surrogate or > U+10FFFF), only NULs after the first NUL | `BAD_TEXT` |
| `put_brand` | `brand` in 1..8 | `BAD_BRAND` |
| `put_brand` | `reserved` zero; `name` and `url_base` valid text as above | `BAD_TEXT` |
| `put_event`, `put_name`, `put_slug` | an unknown id while `n_events == CAL_EVENTS_CAP` | `FULL` |

`BAD_TEXT` stands for any malformed byte field, as there is no reason code for a bad reserved byte or enumeration.
A rejected `put_brand` carries the received brand byte in `id[0]`, the other id bytes zero.

Then: `put_event` emits `cal.event_set` unless the stored core is identical; `put_name` / `put_slug` emit
`cal.event_named` / `cal.event_slugged` unless the stored text is identical (a name or slug may come before the
core: it creates a draft entry); `put_brand` emits `cal.brand_set` unless the slot is identical; `drop_event`
emits `cal.event_removed` for a known id and nothing for an unknown one.

## Fold rules

- `event_set`, `event_named`, `event_slugged` overwrite the core, the name or the slug of the entry with that id,
  creating it (zeroed, draft) if there is room. With no room the fact is dropped and `n_rejected` counts it; the
  reactor's `FULL` check makes this unreachable in normal operation.
- `brand_set` overwrites slot `brand - 1`; a brand outside 1..8 is dropped and counted.
- `event_removed` zeroes the entry and frees its slot; an unknown id changes nothing.
- `rejected` increments `n_rejected` (saturating).
- Other types, wrong versions and NULL arguments change nothing. The fold never fails.
- The state facts are idempotent (applied twice equals once) and the core, name and slug of one id commute.
  `n_rejected` is a counter, so a rejection or a dropped fact counts each time it is applied.

## cal_upcoming

Lists entries with status 1 (published), `end_utc >= now_utc` and, when `brand != 0`, `brand` as organizer or
co-organizer (`extra_brands` bit `brand - 1`; a brand above 8 matches organizers only), ordered by `start_utc`
then by id bytes (`memcmp`), at most `cap`. Algorithm: one pass over the slots with a bounded insertion sort into
`out[0..cap)`, dropping the latest when full. Returns 0 for a NULL slice, a NULL `out` or `cap == 0`. The pointers
are valid until the slice is next folded.
