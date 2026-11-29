# cal: the calendar of the club system

Event types and payloads of the calendar, the fold that builds the calendar slice from facts, the import reactor
that turns commands into facts, the selectors other subsystems read it through, and the module export `cal_module`.
The calendar mirrors one outside events table and its series table: an adapter issues "put" commands and gap
commands that remove what disappeared outside. Pure: no malloc, no globals, no recursion, no I/O. Depends on
`//lib/rt/ev`, `//lib/rt/rxwire`, `//systems/club/base/kit` and `//lib/fmt/eutime` (nights) only; the reactor fills
`rx_emit_t` itself, as `rx_emit` would.

Compatibility: the ids, rows, payloads, rejection reasons and fold of the eleven wave 1 types are unchanged; the
slice grew only by bytes a wave 1 log leaves zero, so an old log reads as "no event has a series, there are no
series" (`cal_wave1_log_test` pins the facts and the wave 1 slice bytes of a fixed stream to hashes taken from the
code before the change).

## Memory and limits

- One `cal_slice_t` (slice `CLUB_SLICE_CALENDAR`): `CAL_EVENTS_CAP` = 512 entries, `CAL_BRANDS_CAP` = 8 brands,
  `CAL_SERIES_CAP` = 64 series, 95,312 bytes on LP64 (an entry is 176 bytes; its `series` sits at offset 153,
  right after the wave 1 bytes).
  A zero-initialised slice is the empty calendar. Only the payload layouts below are promised, not the in-memory
  layout of `cal_entry_t` / `cal_slice_t` (entries occupy any free slot; `used` marks a slot taken).
- Every fold and reactor call is O(`CAL_EVENTS_CAP`) (a linear search by id); a gap command is
  O(`CAL_GAP_REMOVES_MAX` x `CAL_EVENTS_CAP`). `cal_upcoming`, `cal_events_between` and `cal_events_on_night` are
  O(`CAL_EVENTS_CAP` x min(`cap`, matches)) worst case, O(1) extra space.
- An entry **has a core** when `core.brand != 0`; an entry made by a name, slug or series first is a draft with
  times 0. A series record with an all-zero id is free.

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
| 0x0105 | `cal.put_event_series` | ephemeral | `cal_event_series_t` | 32 |
| 0x0106 | `cal.put_series`    | ephemeral | `cal_series_t`     | 72    |
| 0x0107 | `cal.drop_series`   | ephemeral | `cal_series_id_t`  | 16    |
| 0x0108 | `cal.drop_event_gap` | ephemeral | `cal_gap_t`       | 40    |
| 0x0109 | `cal.drop_series_gap` | ephemeral | `cal_gap_t`      | 40    |
| 0x0116 | `cal.event_series_set` | durable | `cal_event_series_t` | 32 |
| 0x0117 | `cal.series_set`    | durable   | `cal_series_t`     | 72    |
| 0x0118 | `cal.series_removed` | durable  | `cal_series_id_t`  | 16    |

`cal_types` holds the eleven wave 1 rows first, then these eight in id order: 19 rows, no signal.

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

| `cal_event_series_t` (32) | offset | | `cal_series_t` (72) | offset | | `cal_gap_t` (40) | offset |
|---|---|---|---|---|---|---|---|
| `id[16]` the event | 0 | | `id[16]` the series, never all zero | 0 | | `after[16]` | 0 |
| `series[16]`, all zero = no series | 16 | | `name[56]` UTF-8, NUL-padded | 16 | | `before[16]` | 16 |
| | | | | | | `bounds`: bit 0 `CAL_GAP_FROM_LOWEST`, bit 1 `CAL_GAP_TO_HIGHEST` | 32 |
| | | | | | | `reserved[7]` (zero) | 33 |

`cal_series_id_t` (16): `id[16]`. A series id is the outside UUID as 16 raw bytes.

A gap names the open interval of ids strictly between `after` and `before`, compared as 16 bytes with `memcmp`.
`CAL_GAP_FROM_LOWEST` drops the lower end (`after` ignored), `CAL_GAP_TO_HIGHEST` the upper end (`before`
ignored); both name every id. An empty or inverted interval names nothing.

## Module export `cal_module`

- `name` `"cal"`, `types` = `cal_types`, 19 rows.
- Fold `cal_fold` on `CLUB_SLICE_CALENDAR`, `sizeof(cal_slice_t)` bytes, `in` = the nine facts, name `"cal"`.
- Reactor `cal_import_react`, rank `CLUB_RANK_DOMAIN`, `in` = the ten commands, `reads` = {`CLUB_SLICE_CALENDAR`}
  (it reads only `slices[0]`; further reads are ignored), `emits` = the nine facts, `max_emit` = 8, name
  `"cal_import"`.
- The wiring built from it passes `rxwire_validate` with depth 2 and fan-out 8. A wiring that lists only the wave 1
  commands and facts with `max_emit` 1 stays valid too: the wave 1 commands still yield at most one event.

## Import reactor rules

Each command yields at most one event (a gap command at most `CAL_GAP_REMOVES_MAX`), and only when it changes
something, so importing the same data twice appends nothing. Every emitted event copies `corr` and `mono_ms` from
the command. With an emit buffer too small for a gap, the first `cap` removals are kept and `n` is set to
`cap + 1`, as `rx_emit` marks an overflow. A command whose version or type
row does not match (`ev_get` fails) and any non-command type yield nothing; so do NULL arguments.

Wave 1 commands, checks in this order; the first failure emits `cal.rejected` with that reason and the command's
id:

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

New commands, checks in this order, the first failure emits `cal.rejected` (`id` = the event id, the series id,
or `after` for gaps):

| command | rule | reason |
|---|---|---|
| `put_event_series` | an unknown event, a non-zero `series` and `n_events == CAL_EVENTS_CAP` | `FULL` |
| `put_series` | `id` not all zero | `BAD_SERIES` (5) |
| `put_series` | `name` valid text as above | `BAD_TEXT` |
| `put_series` | an unknown series id while `n_series == CAL_SERIES_CAP` | `FULL` |
| `drop_event_gap`, `drop_series_gap` | `reserved` zero and `bounds` only bits 0 and 1 | `BAD_TEXT` |

Then: `put_event_series` emits nothing for an unknown event with a zero series or an unchanged series, otherwise
`cal.event_series_set` (an unknown event becomes a draft). The series is not checked against the series table.
`put_series` emits `cal.series_set` unless the stored record is identical. `drop_series` emits
`cal.series_removed` for a known id. `drop_event_gap` emits `cal.event_removed` for each used entry inside the
gap (drafts included) and `drop_series_gap` emits `cal.series_removed` for each series inside, lowest id first, at
most `CAL_GAP_REMOVES_MAX` (8) per command; a larger hole needs another command.

Wave 1 commands: `put_event` emits `cal.event_set` unless the stored core is identical; `put_name` / `put_slug` emit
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
- `event_series_set` finds or creates the entry (a zeroed draft) and copies `series` (all zero clears it); with no
  room the fact is dropped and counted.
- `series_set` overwrites the record with that id or takes the first free one (`n_series++`); an all-zero id or
  no room drops and counts the fact.
- `series_removed` zeroes the record (`n_series--`); an unknown id changes nothing; entries keep the series id.
  `event_removed` zeroes the whole entry, its series included.
- Other types, wrong versions and NULL arguments change nothing. The fold never fails.
- The state facts are idempotent (applied twice equals once) and the core, name and slug of one id commute.
  `n_rejected` is a counter, so a rejection or a dropped fact counts each time it is applied.

## cal_upcoming

Lists entries with status 1 (published), `end_utc >= now_utc` and, when `brand != 0`, `brand` as organizer or
co-organizer (`extra_brands` bit `brand - 1`; a brand above 8 matches organizers only), ordered by `start_utc`
then by id bytes (`memcmp`), at most `cap`. Algorithm: one pass over the slots with a bounded insertion sort into
`out[0..cap)`, dropping the latest when full. Returns 0 for a NULL slice, a NULL `out` or `cap == 0`. The pointers
are valid until the slice is next folded.

## Selectors

Pure, no extra memory; pointers stay valid until the slice is next folded. Order is always `core.start_utc`
ascending, then id bytes; with more matches than `cap` the first `cap` in that order are written. Nights come
from `lib/fmt/eutime` with `CLUB_UTC_OFFSET_S`: night `n` is `[night_start(n), night_start(n + 1))`, local noon to
local noon (23 or 25 hours on a change of summer time). An entry with a core has first night
`f = eutime_night(start_utc)`, last night `l = eutime_night(end_utc - 1)` when `end_utc > start_utc`, else `f`,
and night span `[night_start(f), night_start(l + 1))`.

| selector | returns | bad input |
|---|---|---|
| `cal_event(s, id)` | the used entry with that id, with or without a core | NULL, unknown id: NULL |
| `cal_events_between(s, from, to, out, cap)` | entries with a core whose night span overlaps `[from, to)`, every status, in order | NULL `s` or `out`, `cap == 0`, `from >= to`: 0 |
| `cal_events_on_night(s, n, out, cap)` | `cal_events_between` of night `n`'s bounds | as above |
| `cal_event_night(e)` | `f` | NULL or no core: `INT32_MIN` |
| `cal_event_series(s, id, series)` | true and the id copied when `cal_event` finds the entry and it names a series | false and `series` zeroed (when not NULL) |
| `cal_series(s, series)` | the record | NULL, all-zero or unknown id: NULL |
| `cal_series_name(s, series)` | the name up to its first NUL; a known series with an empty name gives a non-NULL pointer and length 0 | NULL, all-zero or unknown id: `{NULL, 0}` |
| `cal_series_list(s, out, cap)` | the series by the 56 `name` bytes (`memcmp`), then id | NULL `s` or `out`, `cap == 0`: 0 |
| `cal_series_upcoming(s, series, now)` | entries with a core in that series, status 1 and `end_utc >= now` | NULL or all-zero id: 0 |

## Layout

- `cal.h`: the public interface.
- `src/cal_types.c`: the type table and shared lookups; `src/cal_check.c`: text and field checks.
- `src/cal_react.c` (wave 1 commands and dispatch), `src/cal_react_series.c`, `src/cal_react_gap.c`: the reactor.
- `src/cal_fold.c`, `src/cal_fold_series.c`: the fold.
- `src/cal_order.c`, `src/cal_upcoming.c`, `src/cal_select.c`, `src/cal_series_select.c`: the selectors.
- `src/cal_module.c`: `cal_module`.
- `tests/`: one binary per area; `calfx.c` (wave 1) and `calsfx.c` (series and gaps) hold shared helpers;
  `cal_react_fuzz.c` feeds arbitrary bytes as one command of each type into a prepared slice and checks at most 8
  emits, counts within capacity and replay equality.
