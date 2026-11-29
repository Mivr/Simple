# Wave 2: `calendar` (modules `cal` and `caltool`)

*2026-11-29 · contract T200 · implementation tasks T206a (`cal`) and T206b (`caltool`)*

## 1. Purpose and scope

The calendar holds the club's events and brands, and from this wave the series (recurring parties) they belong to.
It is a mirror of one outside events table: an adapter pulls and issues "put" commands, and a sweep removes what
disappeared outside. Other subsystems read it through fixed selectors and take `event_id`s that `find_events` gives.

Out of scope: changing an event from this server (no change requests, no write tools), event descriptions, tickets,
images, prices, series defaults, series status, the adapter itself (wire and sync modules; designed in
[adapters.md](adapters.md) on top of section 7), and `lib/fmt/eutime` (used, not designed here).

## 2. Compatibility (binding)

The production log holds facts `0x0110`..`0x0115`. Nothing below changes an existing id, a type row (id, version 1,
class, payload size, name), a payload layout, a rejection reason, or what a wave 1 command or fact does to the wave
1 fields of the slice. The new ids use the free places of the ranges wave 1 fixed: commands `0x0105`..`0x010F`,
facts `0x0116`..`0x011F` (the existing layout test requires every calendar id to be in `0x0100`..`0x011F`).

The slice is not persisted (it is a fold of the log), so its in-memory layout may grow. It grows only by bytes that
a replay of wave 1 facts leaves zero: an old log reads as "no event has a series, there are no series".

## 3. Event types

All rows: version 1, rank 0, commands `EV_EPHEMERAL`, facts `EV_DURABLE`. Ids as `CLUB_BASE_CALENDAR + offset`.
Rows marked *wave 1* exist and are unchanged.

| id | name | kind | payload (bytes) | emitted by | consumed by |
|---|---|---|---|---|---|
| +0x00 | `cal.put_event` | command | `cal_event_core_t` (40) | adapter, `clubd import` | `cal_import_react` *wave 1* |
| +0x01 | `cal.put_name` | command | `cal_event_text_t` (72) | adapter, import | `cal_import_react` *wave 1* |
| +0x02 | `cal.put_slug` | command | `cal_event_text_t` (72) | adapter, import | `cal_import_react` *wave 1* |
| +0x03 | `cal.put_brand` | command | `cal_brand_t` (72) | adapter, import | `cal_import_react` *wave 1* |
| +0x04 | `cal.drop_event` | command | `cal_event_id_t` (16) | import | `cal_import_react` *wave 1* |
| +0x05 | `cal.put_event_series` | command | `cal_event_series_t` (32) | adapter | `cal_import_react` |
| +0x06 | `cal.put_series` | command | `cal_series_t` (72) | adapter | `cal_import_react` |
| +0x07 | `cal.drop_series` | command | `cal_series_id_t` (16) | (none yet; for import and tests) | `cal_import_react` |
| +0x08 | `cal.drop_event_gap` | command | `cal_gap_t` (40) | adapter | `cal_import_react` |
| +0x09 | `cal.drop_series_gap` | command | `cal_gap_t` (40) | adapter | `cal_import_react` |
| +0x10 | `cal.event_set` | fact | `cal_event_core_t` (40) | `cal_import_react` | `cal_fold` *wave 1* |
| +0x11 | `cal.event_named` | fact | `cal_event_text_t` (72) | `cal_import_react` | `cal_fold` *wave 1* |
| +0x12 | `cal.event_slugged` | fact | `cal_event_text_t` (72) | `cal_import_react` | `cal_fold` *wave 1* |
| +0x13 | `cal.brand_set` | fact | `cal_brand_t` (72) | `cal_import_react` | `cal_fold` *wave 1* |
| +0x14 | `cal.event_removed` | fact | `cal_event_id_t` (16) | `cal_import_react` | `cal_fold` *wave 1* |
| +0x15 | `cal.rejected` | fact | `cal_rejected_t` (24) | `cal_import_react` | `cal_fold` *wave 1* |
| +0x16 | `cal.event_series_set` | fact | `cal_event_series_t` (32) | `cal_import_react` | `cal_fold` |
| +0x17 | `cal.series_set` | fact | `cal_series_t` (72) | `cal_import_react` | `cal_fold` |
| +0x18 | `cal.series_removed` | fact | `cal_series_id_t` (16) | `cal_import_react` | `cal_fold` |

`cal_types` gets the 8 new rows appended after the 11 wave 1 rows, in id order: 19 rows. No signal.

### New payloads (little-endian, no implicit padding, pinned in `cal.h`)

| `cal_event_series_t` (32) | offset | | `cal_series_t` (72) | offset | | `cal_gap_t` (40) | offset |
|---|---|---|---|---|---|---|---|
| `id[16]` the event | 0 | | `id[16]` the series, never all zero | 0 | | `after[16]` | 0 |
| `series[16]`, all zero = no series | 16 | | `name[56]` UTF-8, NUL-padded | 16 | | `before[16]` | 16 |
| | | | | | | `bounds`: bit 0 `CAL_GAP_FROM_LOWEST`, bit 1 `CAL_GAP_TO_HIGHEST` | 32 |
| | | | | | | `reserved[7]` (zero) | 33 |

`cal_series_id_t` (16): `id[16]`. Text rules are wave 1's: valid UTF-8, only NULs after the first NUL, a full
field has no terminator. A series id is the outside UUID as 16 raw bytes.

**Gap.** A `cal_gap_t` names the open interval of ids strictly between `after` and `before`, compared as 16 bytes
with `memcmp`. With `CAL_GAP_FROM_LOWEST` the interval has no lower end (`after` is ignored), with
`CAL_GAP_TO_HIGHEST` no upper end (`before` is ignored); both bits name every id. An id is *inside* when
(`FROM_LOWEST` or `memcmp(after, id) < 0`) and (`TO_HIGHEST` or `memcmp(id, before) < 0`). Raw-byte order equals the
order of lower-case canonical UUID text, so a list sorted by outside id text is sorted by gap order.

### Rejection reasons

`cal_rejected_t.id` holds the event id for event commands, the series id for series commands, `after` for gaps.

| code | name | wave |
|---|---|---|
| 1 | `CAL_REJECT_FULL` | 1 (now also for series) |
| 2 | `CAL_REJECT_BAD_BRAND` | 1 |
| 3 | `CAL_REJECT_BAD_TIME` | 1 |
| 4 | `CAL_REJECT_BAD_TEXT` | 1 (any malformed byte field) |
| 5 | `CAL_REJECT_BAD_SERIES` | new: a series id of all zero bytes in `put_series` |

## 4. The reactor `cal_import_react`

Wave 1 rules stay word for word for the five wave 1 commands (see `cal/README.md`): at most one event per command,
an event only when something changes, `corr` and `mono_ms` copied from the command, nothing for a command whose
`ev_get` fails, for a non-command type, or for NULL arguments. New commands, checks in this order, the first
failure emits `cal.rejected`:

| command | check (in order) | reason | otherwise emits |
|---|---|---|---|
| `put_event_series` | the event is unknown, `series` is not zero and `n_events == CAL_EVENTS_CAP` | `FULL` | event unknown and `series` zero: nothing. Stored `series` equal: nothing. Else `cal.event_series_set` (an unknown id becomes a draft entry, as `put_name` does) |
| `put_series` | `id` all zero | `BAD_SERIES` | |
| | `name` not valid text | `BAD_TEXT` | |
| | series id unknown and `n_series == CAL_SERIES_CAP` | `FULL` | stored record equal: nothing. Else `cal.series_set` |
| `drop_series` | (none) | | known id: `cal.series_removed`; unknown: nothing |
| `drop_event_gap` | `reserved` not zero, or `bounds` has a bit other than 0 and 1 | `BAD_TEXT` | `cal.event_removed` for each used entry inside the gap, lowest id first, at most `CAL_GAP_REMOVES_MAX` (8). Nothing inside (an empty or inverted interval included): nothing |
| `drop_series_gap` | as `drop_event_gap` | `BAD_TEXT` | `cal.series_removed` for each series inside, lowest id first, at most 8 |

The series of an event is not checked against the series table: an event may name a series that is not (yet, or
any more) in the table. This keeps the mirror order-free (the series table and the events table are pulled in
separate exchanges); a selector then gives the id and an empty name.

The reactor's `max_emit` becomes 8 (the gaps). Each other command still yields at most 1 event.

## 5. The fold `cal_fold`

Wave 1 rules are unchanged. `event_removed` and slot claiming already zero the whole entry, which now clears its
series as well. New facts:

- `event_series_set`: find or create the entry (zeroed draft), as `event_named` does; with no room the fact is
  dropped and `n_rejected` counts it. Then `series` is copied into the entry (all zero clears it).
- `series_set`: an all-zero id is dropped and counted. Otherwise overwrite the record with that id, or take the
  first free record (`n_series++`); with no room the fact is dropped and counted.
- `series_removed`: zero the record with that id (`n_series--`); an unknown id changes nothing. Entries that name
  the series keep its id.
- The new facts are idempotent and the fold never fails.

## 6. The slice `cal_slice_t` (slice `CLUB_SLICE_CALENDAR`)

```c
typedef struct {
    cal_event_core_t core;      /*   0, wave 1 */
    char name[CAL_TEXT];        /*  40, wave 1 */
    char slug[CAL_TEXT];        /*  96, wave 1 */
    bool used;                  /* 152, wave 1 */
    uint8_t series[16];         /* 153, new: all zero = no series */
} cal_entry_t;                  /* 176 bytes on LP64 (was 160) */

typedef struct {
    cal_entry_t ev[CAL_EVENTS_CAP];       /* wave 1 */
    cal_brand_t brand[CAL_BRANDS_CAP];    /* wave 1 */
    uint32_t n_events, n_rejected;        /* wave 1 */
    cal_series_t series[CAL_SERIES_CAP];  /* new: a record with an all-zero id is free */
    uint32_t n_series;                    /* new */
} cal_slice_t;
```

| constant | value | assumption |
|---|---|---|
| `CAL_EVENTS_CAP` | 512 (wave 1) | about 150 events a year are kept with their history: 3 years. See question Q1 |
| `CAL_BRANDS_CAP` | 8 (wave 1) | 3 brands today |
| `CAL_SERIES_CAP` | 64 | 23 series today, a few new ones a year |
| `CAL_GAP_REMOVES_MAX` | 8 | `RX_MAX_EMIT` |

Total **95,312 bytes** on LP64 (was 82,504); `_Static_assert(sizeof(cal_slice_t) <= 256 KB)`. Full: events as in
wave 1 (`FULL` for an unknown id), series `FULL` for an unknown series id. One slice is enough: no long text.

An entry **has a core** when `core.brand != 0` (every accepted `put_event` has a brand 1..8). An entry made by a
name, slug or series before its core has none; it is a draft with times 0.

## 7. Selectors (`cal.h`)

All are pure, O(`CAL_EVENTS_CAP`) or O(`CAL_EVENTS_CAP` x min(`cap`, matches)) like `cal_upcoming`, need no extra
memory, and return pointers into the slice that stay valid until the slice is next folded. "Order" below is always
`core.start_utc` ascending, then id bytes (`memcmp`) ascending; with more matches than `cap` the first `cap` in that
order are written.

Nights come from `lib/fmt/eutime` with `CLUB_UTC_OFFSET_S`. This contract relies on: `eutime_night(t)` is the local
date (days since 1970-01-01) of `t` minus 12 hours; `eutime_night_start_utc(n)` is the UTC instant of 12:00 local
on day `n`; night `n` is `[night_start(n), night_start(n + 1))` (23 or 25 hours on a change of summer time).

For an entry with a core: first night `f = eutime_night(start_utc)`; last night `l = eutime_night(end_utc - 1)` when
`end_utc > start_utc`, else `f`. Its **night span** is `[night_start(f), night_start(l + 1))`.

| selector | returns | bad input |
|---|---|---|
| `cal_event(s, id)` | the used entry with that id (with or without a core) | NULL `s` or `id`, unknown id: NULL |
| `cal_events_between(s, from, to, out, cap)` | the entries with a core whose night span overlaps `[from, to)`, i.e. `night_start(f) < to` and `night_start(l + 1) > from`; every status; in order; the count written | NULL `s` or `out`, `cap == 0`, `from >= to`: 0 |
| `cal_events_on_night(s, n, out, cap)` | exactly `cal_events_between(s, night_start(n), night_start(n + 1), out, cap)`: the entries with a core and `f <= n <= l` | as above |
| `cal_event_night(e)` | `f` of the entry | NULL, or an entry without a core: `INT32_MIN` |
| `cal_event_series(s, id, series)` | true and the series id copied when the event exists and names a series | otherwise false and `series` zeroed (when not NULL); NULL `s`, `id` or `series`: false |
| `cal_series_name(s, series)` | the name of that series up to its first NUL (length 0 for an empty name) | NULL, an all-zero or an unknown id: `{NULL, 0}` |
| `cal_series(s, series)` | the series record | NULL, an all-zero or an unknown id: NULL |
| `cal_series_list(s, out, cap)` | the series by `name` bytes (`memcmp` of the 56-byte field), then id; the count written | NULL `s` or `out`, `cap == 0`: 0 |
| `cal_series_upcoming(s, series, now)` | how many entries with a core name this series, have status 1 (published) and `end_utc >= now` (the rule of `cal_upcoming`) | NULL or all-zero id: 0 |

Example (invented): an event 2026-12-04 22:00 to 2026-12-05 06:00 local (20:00Z to 04:00Z) has `f = l` = night
2026-12-04; `cal_events_on_night` for 2026-12-04 returns it, for 2026-12-05 does not. An event starting at 01:00
local on 2026-12-05 also has night 2026-12-04. A sale at 07:30 local on 2026-12-05 lies in night 2026-12-04, so
`cal_events_between(sale, sale + 1)` finds the event of that night.

## 8. Module export

`const club_module_t cal_module` (in `src/cal_module.c`):

| field | value |
|---|---|
| `name` | `"cal"` |
| `types`, `n_types` | `cal_types`, 19 |
| fold | slice `CLUB_SLICE_CALENDAR`, bytes `sizeof(cal_slice_t)`, `cal_fold`, `in` = the 9 facts, name `"cal"` |
| reactor | `cal_import_react`, `in` = the 10 commands, `reads` = {`CLUB_SLICE_CALENDAR`}, `emits` = the 9 facts, `max_emit` 8, rank `CLUB_RANK_DOMAIN`, name `"cal_import"` |

With these the wiring validates with depth 2 and fan-out 8. The stub in the tree lists today's 11 types, 5 commands,
6 facts and `max_emit` 1, so it is valid now; T206a extends it (`CAL_TYPE_ROWS` in `src/cal_internal.h` becomes 19).

## 9. The mirror interface (for the adapter)

The adapter mirrors the outside tables `event` and `event_series`. It issues only the commands below; it never
issues `drop_event` or `drop_series` (gaps do the removing).

**A full pull** is a listing of the whole outside table, sorted by id ascending, in one response or in pages that
continue from the last id of the previous page (the sync module carries that id in the `CLUB_NET_WANTED`
argument bytes). Only a full pull issues gaps. An incremental pull (only changed rows) issues puts only.

**One outside series**, in this order:

1. `cal.put_series` {`id`, `name`}.
2. In a full pull: `cal.drop_series_gap` {`after` = the previous series id of this pull, or `CAL_GAP_FROM_LOWEST`
   for the first, `before` = this id}.

**One outside event**, in this order:

0. Once per pull, before the first event: `cal.put_brand` for every brand of the adapter's configuration (the
   outside table has no brand table; the mapping outside brand id -> slot 1..8, name and URL base is configuration).
1. `cal.put_event` {`id`, `start_utc`, `end_utc`, `brand`, `extra_brands`, `status`, `kind`, `flags`}.
2. `cal.put_name` {`id`, name}.
3. `cal.put_slug` {`id`, slug}.
4. `cal.put_event_series` {`id`, series id, all zero when the event has none}.
5. In a full pull: `cal.drop_event_gap` {`after` = the previous event id of this pull, or `FROM_LOWEST`, `before` =
   this id}.

**Pull complete.** After the last row of a full pull that ended without any failure: `cal.drop_event_gap`
{`after` = the last id, `CAL_GAP_TO_HIGHEST`} (for events) or `cal.drop_series_gap` likewise. A full pull that
returned no row issues one gap with both bounds. Together the gaps cover every id that is not in the listing, so
every mirrored record that disappeared outside is removed, and a pull that changed nothing outside appends no fact.

Rules for the adapter:

- Stop issuing gaps for the rest of a pull at the first id that is not greater than the previous one, at a failed
  page, and at any parse failure. The puts already issued stay.
- A gap removes at most 8 records; a larger hole shrinks by 8 per full pull. Refuse a sweep of an empty listing
  while the calendar holds events unless it is confirmed (the sync reactor can read the slice and say so in the
  argument bytes); an outside answer that is empty by mistake would otherwise remove 8 events per pull.
- Issue only records the reactor accepts: every rejection is a durable fact and would be appended again on every
  pull. Skip and count (in the sync status) a record that breaks a rule of section 4 or wave 1 (brand not in the
  configuration, end before start, a status or kind outside its value set). A skipped record is not in the listing,
  so its earlier mirror copy is swept.
- Field mapping (outside -> payload): `id` -> `id` (UUID text to 16 bytes); `start_datetime`, `end_datetime` ->
  Unix seconds; `brand_id` -> slot; `data.extra_brand_ids[]` -> bit mask of slots; `status` `draft` 0, `published`
  1, `completed` 2, `cancelled` 3, `hidden` 4 (every status is mirrored; `list_upcoming_events` shows published only);
  `kind` from the series' `data.event_type[0]`: `party` 1, `social` 2, `education` 3, else 0 (not the event's
  `type`); `flags` bit 0 from `data.sold_out`; `name` trimmed of white space and cut at a UTF-8 boundary to 56
  bytes; slug derived as today's import file does (lower case, drop every character but a-z, 0-9, white space and
  `-`, white-space runs to `-`, collapse `-` runs, append `-MM-DD` of the local start date), empty when longer than
  56 bytes; `data.series_id` -> series id. Series: `id` -> `id`, `name` -> `name` (trimmed, cut as above).
- Order of the two tables does not matter (an event may name a series before the series arrives).
- Commands per full pull: brands + 5 per event + 2 per series + 2. With today's 142 events and 23 series that is
  about 760 commands, each O(512), none of which appends a fact when nothing changed.

## 10. Tools (`caltool`)

### Toolset and context

```c
typedef struct { const cal_slice_t *cal; const club_call_t *call; } caltool_bound_t;
extern const club_toolset_t caltool_toolset;  /* name "caltool", 3 tools, ctx_bytes sizeof(caltool_bound_t) */
```

`bind(ctx, env)`: when `ctx`, `env`, `env->call` and `club_slice(env, CLUB_SLICE_CALENDAR)` are all non-NULL it sets
`cal` and `call` and returns true; otherwise it returns false and leaves `ctx` alone. Every tool reads the time as
`call->now_utc` at each call, so `bind` may run once. The tools of the toolset are, in this order,
`list_upcoming_events`, `find_events`, `list_series`, each with flags `MCP_TOOL_READ_ONLY` (T201). `caltool_ctx_t`,
`caltool_tools` and `caltool_n_tools` stay as they are (one tool) for the root until T204 switches to toolsets.

A context, slice or call that is NULL gives the tool error `the calendar is not available`. Checks run in the order
listed; the context is checked first (as `list_upcoming_events` does today). `call` returns false only when `text`
overflowed.

### `list_upcoming_events`

Unchanged: same arguments, JSON result, messages and description as wave 1 (`caltool/README.md`), `now_utc` taken
from `call`. The toolset's row runs the same code as `caltool_tools[0]`.

### `find_events`

- Title: `Find events`
- Description (exact):
  `Finds the club's events on one night or on a range of nights, past or future, and gives each event's id for the tools that take event_id. Give date for one night, or from_date and to_date for a range of at most 62 nights; brand and series narrow the list. A night is the local date the evening starts: an event that starts at 01:00 belongs to the night before. Each line holds the night, the start and end in local club time, the name, the series, the status and the id. Lists events of every status, including cancelled ones. Read-only: it changes nothing.`
- Input schema (exact):
  `{"type":"object","properties":{"date":{"type":"string","description":"One night, YYYY-MM-DD: the local date the evening starts."},"from_date":{"type":"string","description":"First night of a range, YYYY-MM-DD. Use with to_date."},"to_date":{"type":"string","description":"Last night of the range, YYYY-MM-DD, included. At most 62 nights in all."},"brand":{"type":"string","description":"Only events of this brand, as organizer or co-organizer; case does not matter."},"series":{"type":"string","description":"Only events of this series: its id, or its name (case does not matter)."}},"additionalProperties":false}`
- Flags: `MCP_TOOL_READ_ONLY`. Submits no command.

Rules. Dates are parsed with `eutime_day_from_text`. One night `n` = `date`; a range is `from_date`..`to_date`
inclusive with `to - from + 1 <= CALTOOL_FIND_NIGHTS_MAX` (62). Events: `cal_events_between(night_start(from),
night_start(to + 1))` into a buffer of `CAL_EVENTS_CAP`, then kept when `brand` takes part (organizer or
co-organizer, as `cal_upcoming`) and the event's series equals the chosen series. `brand` matches a brand name as in
`list_upcoming_events`. `series`: text that `club_id_from_uuid_text` accepts is a series id (any id, also one not in
the table); otherwise it is matched against series names, ASCII case-insensitive, and must match exactly one.

Output. First line, then one line per event in selector order, at most `CALTOOL_FIND_SHOWN_MAX` (100; about
22 KB at most):

```
<N> event[s] on the night of <date> (local time).
<N> event[s] on the nights <from> to <to> (local time).
<N> events on the nights <from> to <to> (local time); showing the first 100, ask for fewer nights to see the rest.
<night> <HH:MM>-<end> <name> | series: <series> | status: <status> | id: <uuid>
```

- "event" for N = 1, else "events". The range form is used for `from_date`/`to_date` even when they are equal.
- `<night>`: `cal_event_night` as `YYYY-MM-DD`. Times are local (`eutime_offset_s`), 24-hour `HH:MM`. `<end>` is
  `HH:MM` when the end falls on the start's local day or the day after, else `YYYY-MM-DD HH:MM`.
- `<name>`: up to the first NUL; each byte below 0x20 and 0x7F written as a space; `(no name)` when empty.
- `<series>`: `none` when the event has no series; the series name when the series is in the table and its name is
  not empty (written as `<name>` is); otherwise the series id as UUID text.
- `<status>`: `draft`, `published`, `completed`, `cancelled`, `hidden`; any other value `unknown`.
- `<uuid>`: `club_id_to_uuid_text`, lower case.

Example (invented): `{"from_date":"2026-12-04","to_date":"2026-12-05"}` gives

```
2 events on the nights 2026-12-04 to 2026-12-05 (local time).
2026-12-04 22:00-06:00 Example Night | series: Monthly Example | status: published | id: 6f1c2b8e-3d4a-4e5f-9a0b-1c2d3e4f5a6b
2026-12-05 23:00-07:00 Second Example | series: none | status: cancelled | id: 0a1b2c3d-4e5f-4a6b-8c7d-9e0f1a2b3c4d
```

Failures (tool errors, `*is_error = true`, the message is the whole text), in check order:

| cause | message | example arguments |
|---|---|---|
| NULL context, slice or call | `the calendar is not available` | any |
| arguments not an object (JSON null too) | `arguments must be an object` | `[1]` |
| a name other than the five | `unknown argument; the arguments are date, from_date, to_date, brand and series` | `{"day":"2026-12-04"}` |
| `date` with `from_date` or `to_date` | `give either date or from_date and to_date, not both` | `{"date":"2026-12-04","to_date":"2026-12-05"}` |
| none of the three (also absent arguments) | `give date, or from_date and to_date` | `{}` |
| only one of `from_date`, `to_date` | `from_date and to_date go together` | `{"from_date":"2026-12-04"}` |
| `date` not a string or not a date | `date must be a date as YYYY-MM-DD` | `{"date":"4.12.2026"}` |
| the same for `from_date`, then `to_date` | `from_date must be a date as YYYY-MM-DD`, `to_date must be a date as YYYY-MM-DD` | `{"from_date":"2026-13-01","to_date":"2026-12-05"}` |
| `to_date` before `from_date` | `to_date must not be before from_date` | `{"from_date":"2026-12-05","to_date":"2026-12-04"}` |
| more than 62 nights | `the range is at most 62 nights` | `{"from_date":"2026-01-01","to_date":"2026-03-04"}` |
| `brand` not a string / no such brand | `brand must be a string` / `unknown brand` | `{"date":"2026-12-04","brand":"Nobody"}` |
| `series` not a string | `series must be a string` | `{"date":"2026-12-04","series":7}` |
| no series has that name | `unknown series` | `{"date":"2026-12-04","series":"Nothing"}` |
| more than one series has that name | `more than one series has that name; give its id` | `{"date":"2026-12-04","series":"Twin"}` |
| a shown name or series name is not valid UTF-8 | `the calendar holds text that is not valid UTF-8` | |

### `list_series`

- Title: `List event series`
- Description (exact):
  `Lists the club's event series (a series is a recurring party, such as a monthly night), ordered by name, each with its id and the number of its upcoming published events (events that have not ended yet). Takes no arguments. Use a series name or id as the series argument of find_events. Read-only: it changes nothing.`
- Input schema (exact): `{"type":"object","properties":{},"additionalProperties":false}`
- Flags: `MCP_TOOL_READ_ONLY`. Submits no command.

Output: `<N> series.` then, in `cal_series_list` order, `<name> | upcoming: <k> | id: <uuid>` with `<name>` written
as in `find_events` and `k = cal_series_upcoming(series, call->now_utc)`. 64 lines at most (about 8 KB).

Example (invented):

```
2 series.
Monthly Example | upcoming: 3 | id: 1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f
Workshop Example | upcoming: 0 | id: 9e8d7c6b-5a49-4382-a716-152433425160
```

Failures, in order: NULL context, slice or call `the calendar is not available`; arguments not an object (absent
arguments are fine) `arguments must be an object`; any member `list_series takes no arguments` (example `{"x":1}`);
a name not valid UTF-8 `the calendar holds text that is not valid UTF-8`. With no series the text is `0 series.`

## 11. Open points from wave 1

| # | finding | resolution | in this design |
|---|---|---|---|
| W1 | `caltool/README.md` lists the NULL-context check after the argument checks; the code checks it first. | Document the code's order; the new tools do the same. | yes (README fix in T206b) |
| W2 | Wave 1 T103 writes `readOnlyHint: true` for every tool; wave 2 T201 moves that to `flags`. | Each calendar tool declares `MCP_TOOL_READ_ONLY`. | yes |
| W3 | `plan/wave2.md` section 8 says tool output is plain text "built like `caltool`", but `list_upcoming_events` returns JSON. | Keep its JSON (clients use it); new tools are plain text. Fix the wording of section 8 (Q3). | yes |
| W4 | `caltool_ctx_t.now_utc` is "set by the caller before each request"; a toolset is bound from `club_env_t`, maybe once. Adding a field to `caltool_ctx_t` would break the positional initializers in `root/app` and the tests under `-Wextra -Werror`. | New `caltool_bound_t` holds the `club_call_t` pointer and reads the time per call; `caltool_ctx_t` stays. | yes |
| W5 | T106 rejects a brand "out of range"; the code also rejects a brand (or co-organizer bit) whose slot is not set yet. | Keep (it is log semantics); the mirror puts brands first. | yes, documented |
| W6 | No reason code for a bad reserved byte or an out-of-range status, kind or flag; the code uses `BAD_TEXT`. | Keep; the new payloads use `BAD_TEXT` the same way. | yes |
| W7 | Wave 2 section 3 rule 1 says a command is never answered with silence; wave 1 answers an unchanged put, an unknown drop and an envelope that fails `ev_get` with nothing. | Keep: no fact means "nothing changed"; an envelope of a wrong type or version is refused by the hub before the reactor (`CLUB_SUBMIT_BAD_COMMAND`). Reword rule 1 (Q4). | yes |
| W8 | A name or slug before the core creates an entry with brand 0 and times 0; nothing said how readers treat it. | "Has a core" = `core.brand != 0`; time selectors skip entries without one; `cal_event` returns them. | yes |
| W9 | `put_event` accepts an all-zero (or all-0xFF) event id. | Keep (changing it changes log semantics); the gap bounds flags reach every id anyway. | yes |
| W10 | A rejection is durable, so a re-sent invalid record appends a rejection each time; a periodic mirror would grow the log on every pull. | The adapter validates before issuing (section 9); no change to `cal`. | yes |
| W11 | `cal/README.md` gives the slice as about 81 KiB. | 95,312 bytes now; README updated by T206a. | yes |
| W12 | An `extra_brands` bit may name the organizer's own brand; accepted. | Keep; harmless for every reader. | yes |
| W13 | `CAL_EVENTS_CAP` 512 was sized for upcoming events; the mirror keeps history (the outside table keeps past events). | Not safe now: a larger capacity changes how a full calendar folds. Q1. | no |
| W14 | `list_upcoming_events` shows UTC, the new tools local time. | Keep (wave 2 section 8 asks local nights; the old tool is kept as it is). Both descriptions say which. | yes |

## 12. Tests

T206a (`cal`), following `plan/wave2.md` section 9:

- **Layout:** size and offsets of the four new payloads; the 19 rows (id, version 1, class, payload size, name); the
  first 11 rows equal to wave 1; `offsetof(cal_entry_t, series) == 153`; the slice size on LP64. The existing pin
  `cal_n_types == 11` in `cal_layout_test.c` becomes 19: the only edit allowed to an existing test.
- **Fold per fact:** `event_series_set` on a known entry, on an unknown id (draft), with zero (clears), on a full
  calendar (dropped, counted); `series_set` new, overwrite, all-zero id (dropped, counted), full (dropped, counted);
  `series_removed` known (cleared, `n_series` down, events keep the id), unknown (nothing); `event_removed` clears
  the series of the entry.
- **Reactor per command:** each new command's normal answer and every rejection in its order (`BAD_SERIES`,
  `BAD_TEXT` for invalid UTF-8 and for bytes after a NUL, `FULL` for series and for `put_event_series`); unknown
  event with zero series gives nothing; unchanged puts give nothing; `drop_series` known / unknown; gaps: exclusive
  ends, each bounds flag, both flags, empty and inverted interval, 9 records inside (8 lowest removed, the 9th by a
  second command), records outside untouched, `BAD_TEXT` for reserved bytes and unknown bound bits, `corr` and
  `mono_ms` copied.
- **Capacity:** the 64th series accepted, the 65th `FULL`, a known series updates on a full table; a gap frees room.
- **Idempotent set:** every set fact twice equals once; one mirror pass (section 9) issued twice appends no fact
  the second time.
- **Replay:** the facts of a mirror pass fed into a zeroed slice give the same bytes.
- **Old log:** a fixed stream of wave 1 commands yields the same facts as before (golden bytes) and a slice whose
  series bytes are zero.
- **Selectors:** every row of section 7: overlap at both ends (an end exactly at the start of a night, a start
  exactly at the end of the range), zero-length events, an event over two nights, both change nights of summer
  time, entries without a core skipped, every status returned, order ties by id, `cap` truncation, NULL and
  `from >= to` inputs; `cal_events_on_night` equals `cal_events_between` of the night's bounds.
- **Runtime:** an `rx` wiring built from `cal_module` validates (depth 2, fan-out 8) and runs a gap command with 8
  removals through `rx` (8 facts logged, folded).
- **Fuzz:** `c_fuzz` `cal_react_fuzz`: arbitrary bytes as one command of each calendar type into a prepared slice,
  the emitted facts folded; asserts at most 8 emits, counts within capacity, replay equality.

T206b (`caltool`):

- `bind`: each NULL case false and `ctx` untouched; success sets both fields; a changed `call->now_utc` between
  calls changes `list_upcoming_events` and `list_series`.
- The toolset's `list_upcoming_events` gives the same text as `caltool_tools[0]`; the three flags.
- `find_events`: every failure row with its example; one night; a range of 1, 62 and 63 nights; brand as organizer
  and co-organizer; series by id, by name in other case, unknown name, ambiguous name, an unknown but valid id (0
  events); exact lines including an event starting at 01:00 (previous night), an end two days later, local time on
  both sides of a change of summer time, every status word, `(no name)`, series `none` / name / id, control bytes
  replaced; 101 matches (truncation line, 100 lines); invalid UTF-8; a too-small `text` returns false.
- `list_series`: order by name then id, upcoming counts (published, not ended), `0 series.`, each failure.
- **Fuzz:** `c_fuzz` `caltool_args_fuzz`: arbitrary bytes parsed with `jdom` and given to each of the three tools;
  never crashes, the text is valid UTF-8 whenever `call` returns true.

## 13. Implementation tasks

| task | paths | depends on |
|---|---|---|
| T206a `cal` | `systems/club/calendar/cal/**` | this contract; `lib/fmt/eutime` implemented (for the night selectors and their tests); `kit` (in tree) |
| T206b `caltool` | `systems/club/calendar/caltool/**` | T206a merged; T201 (`mcp_tool_t.flags`); `lib/fmt/eutime` implemented |

T206a: the 8 rows, the reactor and fold rules, the selectors (`src/cal_select.c`), `cal_module` (`src/cal_module.c`,
`CAL_TYPE_ROWS` 19), README. T206b: `src/caltool_toolset.c` (bind and the three rows), `find_events` and
`list_series` in their own files, README. The root keeps compiling throughout: no public name of wave 1 changes.

## 14. Open questions for the lead

- **Q1. Calendar capacity with history.** The mirror keeps past events (about 150 a year), so 512 lasts about three
  years. Recommended: keep 512 in this wave; before it is reached, either raise it (1024 entries make a slice of about 185 KB,
  and the change only affects a calendar that was full, which ours never was) or let the adapter mirror only events
  whose night is at most two years back, so the gaps sweep older ones.
- **Q2. Who implements `lib/fmt/eutime`?** It is a stub and `plan/wave2.md` section 6 names no task for it. Both
  calendar tasks need it. Recommended: a small task ahead of T206a (it is also needed by every subsystem that takes
  `date`).
- **Q3. Section 8 of `plan/wave2.md`.** Recommended wording: "Output of new tools is plain text: ..." and an
  exception for `list_upcoming_events`, which keeps its JSON.
- **Q4. Section 3 rule 1.** Recommended wording: "A refused command is answered with `*_REJECTED`; a command that
  changes nothing is answered with no fact."
- **Q5. Retiring `caltool_ctx_t` and `caltool_tools`.** Recommended: remove them in the task after T204, when the
  root uses `caltool_toolset`.
