# Wave 2 contract: `staff` (shifts of club events)

*2026-11-29 · task T200-staff · binds the implementers of `systems/club/staff/shifts` and `systems/club/staff/shifttool`*

## 1. Purpose and scope

Every club event needs its shifts filled. A series (a recurring party) has a **default set** of shifts; each event
shows that set, changed by its own additions and removals, with people put on the shifts. Everything lives in
`clubd` only: no outside system, every write is immediate.

Out of scope: payroll, payments and cash, hours worked, availability, swaps, roles and permissions (any signed-in
person may call every tool in this wave), notifications, archiving old events, positions being deleted.

Headers in the tree are the contract: `systems/club/staff/shifts/shifts.h`, `systems/club/staff/shifttool/shifttool.h`.
Names, types, constants and signatures there are fixed.

## 2. The model, and why

**Derived until the event starts, materialised when it starts.**

- Before an event starts (state *planned*), its shifts are **derived** by a selector: the current default set of its
  current series, overlaid by the event's own **rows**. A row exists only where something was done to that event:
  a person assigned, a time, pay or note set, a shift added by hand, or a default shift removed (a *tombstone*).
- When an event starts, a reactor on `CLUB_TICK` emits `SHIFTS_EVENT_FROZEN`. Its fold copies the merged view into
  the event's rows with times and pay resolved. From then on (state *started*) the event shows its rows only, and the
  defaults no longer touch it. Edits to a started event (filling in who actually worked) still work.
- A shift is identified by `(event, position, slot)`; `slot` is its number within that position on that event
  (barman 1, barman 2). Default shifts are numbered by expanding the default lines in order.

Why this and not one of the two pure designs:

- *Materialise when first touched*: the first write would have to copy up to 12 default shifts, plus the change,
  past the 8-events-per-command limit (one fact that makes the fold copy from its own slice avoids that, and is what
  `SHIFTS_EVENT_FROZEN` does). Worse, untouched past events would still follow later edits of the defaults, and a
  touched future event would stop following them: both break case (a).
- *Derive always*: past events would change on every edit of the defaults unless every revision of every default
  set were kept; that history has no bound and no clear "full" rule.
- The hybrid needs no history: an edit of the defaults reaches exactly the events that have not started.

The requirement cases:

| case | what happens |
|---|---|
| (a) defaults edited | Started events: frozen, unchanged. Planned events with nobody: follow at once (they have no rows, or only rows that follow). Planned events with people: follow too, and keep every person: a row whose key is still a default shift overlays it; a row with a person whose key is gone stays as a *kept* shift. Times and pay a row has not fixed follow the new defaults and the position's pay. |
| (b) no series, or a series without defaults | The view is the rows only: `add_shift` builds the set by hand. |
| (c) same person twice on one event | Refused (`SHIFTS_REJECT_TWICE`). Overlap with another event: allowed; the tool's answer lists the overlapping shifts, and person lists mark them. |
| (d) event removed from the calendar | Started: kept and still listed (header says removed). Planned with rows: becomes an *orphan*: shown by `event_id` and in person lists, without times; it cannot get new shifts, but its people can be unassigned and its shifts removed; when its last row goes the entry is freed. If the calendar brings the event back (same id), everything reappears. |
| (d) event changes its series | Planned: follows the new series' defaults; rows overlay by key, people are kept as above. Started: unchanged. |

**Since.** A series' default set carries `since_utc`, the wall time of the commit that first gave the series a
non-empty set (kept by later commits, reset only after the set is cleared). Defaults apply to an event only when
its start is at or after `since_utc`. So events that were over before a series had defaults never gain them, and
the tick never has to freeze history. Consequence: a set made during a night that has already started does not
apply to that night (add its shifts by hand).

**Replay.** The log alone rebuilds the slice. Folds read only the staff slice: `SHIFTS_EVENT_FROZEN` carries the
series and the event's start and end as they were, and its fold copies the default lines and position pay from the
staff slice as they are at that point of the log, which is the same in a replay. The calendar and people slices are
read only by reactors (which never consume facts) and by selectors at read time. Ticks are not logged; the freeze
facts they caused are. Rows store a person id because the selectors need it (rule 3 of wave2.md section 3).

### Event states

| state | input | output | next state |
|---|---|---|---|
| planned, no entry | `ROW_SET` | entry created (`OPEN`) | planned |
| planned | tick with `start <= now < start + 31 days`, view not empty, room | `EVENT_FROZEN` | started |
| planned | tick, view empty, or no room for a new entry | nothing | planned |
| planned, entry | event removed from the calendar | nothing | orphan |
| orphan | event back in the calendar | nothing | planned |
| planned or orphan, entry | last row dropped | entry freed | planned, no entry (or gone) |
| started | any write command | `ROW_SET`, `ROW_DROPPED`, `NOTE_SET` | started (never freed) |
| started | event removed from the calendar | nothing | started, shown as removed |

A planned event missed by the freeze (`clubd` down for more than 31 days around its start, or the store full) stays
planned and keeps following the defaults: the only way a past event can change.

## 3. Event types

Version 1, rank 0 on every row. Commands `EV_EPHEMERAL`, facts `EV_DURABLE`. No signals.

| id | name | kind | payload | bytes | emitted by | consumed by |
|---|---|---|---|---|---|---|
| `CLUB_BASE_STAFF + 0x00` | `shifts.put_position` | command | `shifts_position_t` | 32 | `set_position` | `shifts_react` |
| `+ 0x01` | `shifts.stage_defaults` | command | `shifts_stage_t` | 72 | `set_default_shifts` | `shifts_react` |
| `+ 0x02` | `shifts.commit_defaults` | command | `shifts_commit_t` | 32 | `set_default_shifts` | `shifts_react` |
| `+ 0x03` | `shifts.assign` | command | `shifts_put_t` | 32 | `assign_shift` | `shifts_react` |
| `+ 0x04` | `shifts.unassign` | command | `shifts_key_t` | 20 | `unassign_shift` | `shifts_react` |
| `+ 0x05` | `shifts.add` | command | `shifts_put_t` | 32 | `add_shift` | `shifts_react` |
| `+ 0x06` | `shifts.remove` | command | `shifts_key_t` | 20 | `remove_shift` | `shifts_react` |
| `+ 0x07` | `shifts.put_note` | command | `shifts_note_t` | 72 | `assign_shift`, `add_shift` | `shifts_react` |
| `+ 0x40` | `shifts.position_set` | fact | `shifts_position_t` | 32 | `shifts_react` | `shifts_fold` |
| `+ 0x41` | `shifts.defaults_staged` | fact | `shifts_stage_t` | 72 | `shifts_react` | `shifts_fold` |
| `+ 0x42` | `shifts.defaults_set` | fact | `shifts_commit_t` | 32 | `shifts_react` | `shifts_fold` |
| `+ 0x43` | `shifts.row_set` | fact | `shifts_row_set_t` | 32 | `shifts_react` | `shifts_fold` |
| `+ 0x44` | `shifts.row_dropped` | fact | `shifts_key_t` | 20 | `shifts_react` | `shifts_fold` |
| `+ 0x45` | `shifts.note_set` | fact | `shifts_note_t` | 72 | `shifts_react` | `shifts_fold` |
| `+ 0x46` | `shifts.event_frozen` | fact | `shifts_frozen_t` | 48 | `shifts_freeze_react` | `shifts_fold` |
| `+ 0x47` | `shifts.rejected` | fact | `shifts_rejected_t` | 28 | `shifts_react` | `shifts_fold` |

`shifts_freeze_react` also consumes `CLUB_TICK` (root). Every emitted event copies `corr` and `mono_ms` from its
input. `shifts.rejected` is durable and counted, as in `cal`.

### Payloads (little-endian, no implicit padding, pinned in the header)

| struct | fields (offset) |
|---|---|
| `shifts_position_t` (32) | `id` 0 (1..32; 0 in a command = add), `reserved[3]` 1, `pay_cents` 4 (`SHIFTS_NO_PAY` -1 or 0..1000000), `name[24]` 8 |
| `shifts_line_t` (6) | `position` 0, `count` 1 (1..12), `start_offset` 2 (minutes from the event start), `end_offset` 4 (minutes from the event end); both -1440..1440 |
| `shifts_stage_t` (72) | `series[16]` 0, `first` 16, `n` 17 (1..8), `total` 18 (1..12), `reserved` 19, `line[8]` 20, `reserved2[4]` 68 |
| `shifts_commit_t` (32) | `series[16]` 0, `since_utc` 16 (the call's wall time), `total` 24 (0..12; 0 clears), `reserved[7]` 25 |
| `shifts_put_t` (32) | `event[16]` 0, `position` 16, `slot` 17 (0 for `add`), `fix` 18 (`SHIFTS_FIX_TIMES` 1, `SHIFTS_FIX_PAY` 2), `reserved` 19, `person` 20 (0 = nobody; only `add`), `start_offset` 24, `end_offset` 26, `pay_cents` 28; fields not named by `fix` are zero |
| `shifts_key_t` (20) | `event[16]` 0, `position` 16, `slot` 17, `reserved[2]` 18 |
| `shifts_row_t` (16) | `position` 0, `slot` 1, `flags` 2 (`ADDED` 1, `TIMES_FIXED` 2, `PAY_FIXED` 4, `REMOVED` 8), `reserved` 3, `person` 4, `start_offset` 8, `end_offset` 10, `pay_cents` 12 |
| `shifts_row_set_t` (32) | `event[16]` 0, `row` 16 |
| `shifts_note_t` (72) | `event[16]` 0, `position` 16, `slot` 17, `reserved[2]` 18, `text[52]` 20 (UTF-8, NUL-padded; empty clears) |
| `shifts_frozen_t` (48) | `event[16]` 0, `series[16]` 16 (zero: none), `start_utc` 32, `end_utc` 40 |
| `shifts_rejected_t` (28) | `id[16]` 0, `command` 16 (the command's type id), `reason` 18, `position` 19, `slot` 20, `reserved[3]` 21, `person` 24 |

`shifts_rejected_t.id` is the event id for shift commands, the series id for default commands, and for
`put_position` the given position id in `id[0]` with the other bytes zero. `position`, `slot`, `person` are the
command's, except: `TWICE` gives the shift the person already holds, `TAKEN` gives the person on the shift.

### Rejection reasons

| code | name | meaning |
|---|---|---|
| 1 | `MALFORMED` | a reserved byte, unused line, `fix` bit or field the command must leave zero is not zero; a count out of its range; slot 0 where one is needed |
| 2 | `FULL_POSITIONS` | 32 positions exist and the command adds one |
| 3 | `FULL_SERIES` | 64 series have defaults and the commit adds one |
| 4 | `FULL_EVENTS` | 704 event entries in use and the command needs a new one |
| 5 | `FULL_EVENT` | the event has 16 rows, or its view has 16 shifts and the command adds one |
| 6 | `FULL_NOTES` | 512 notes stored and the command adds one |
| 7 | `NO_EVENT` | the event is not in the calendar (and not started) for `assign`, `add`; unknown to both for the others |
| 8 | `NO_SERIES` | `cal_series_name` gives empty text for the series of a non-empty commit |
| 9 | `NO_POSITION` | a position id that is not set |
| 10 | `NO_SHIFT` | `(position, slot)` is not in the event's view |
| 11 | `NO_PERSON` | `people_exists` is false (unknown or not active) |
| 12 | `TWICE` | the person already has another shift of this event |
| 13 | `TAKEN` | `assign`: another person is on the shift; `remove`: a person is on it |
| 14 | `BAD_TIME` | an offset outside -1440..1440, or fixed times that end at or before they start for this event |
| 15 | `BAD_PAY` | pay outside -1 and 0..1000000 |
| 16 | `BAD_TEXT` | a name or note that breaks the text rules below |
| 17 | `NAME_TAKEN` | another position has this name (ASCII case-insensitive) |
| 18 | `BAD_DEFAULTS` | a line count outside 1..12, an incomplete or mismatched staging, more than 12 shifts in a set |

Text rules: valid UTF-8 (no overlong form, surrogate or code point above U+10FFFF), only NULs after the first NUL,
no byte below 0x20 and no 0x7F. A position name is 1 to 24 bytes, has no `|`, and neither starts nor ends with a space.

## 4. The slice

One slice, `SHIFTS_SLICE` = `CLUB_SLICE_STAFF` (20). Slice ids 21..23 stay free. Zero bytes are the empty state.

| part | count | bytes each | bytes | free marker | full |
|---|---|---|---|---|---|
| `position[]` (index id-1) | `SHIFTS_POSITIONS_CAP` 32 | 32 | 1,024 | `id == 0` | `FULL_POSITIONS` |
| `series[]` | `SHIFTS_SERIES_CAP` 64 | 104 | 6,656 | `n_lines == 0` | `FULL_SERIES` |
| `staging` | 1 | 96 | 96 | | |
| `event[]` | `SHIFTS_EVENTS_CAP` 704 | 296 (40 + 16 rows of 16) | 208,384 | `state == SHIFTS_ENTRY_FREE` | `FULL_EVENTS`; the freeze skips silently |
| `note[]` | `SHIFTS_NOTES_CAP` 512 | 72 | 36,864 | `position == 0` | `FULL_NOTES` |
| counters `n_events`, `n_series`, `n_notes`, `n_rejected`, `n_unapplied`, `reserved` | | 4 | 24 | | saturate |
| **total** | | | **253,048** (247.1 KiB) | | |

Per series: `SHIFTS_LINES_CAP` 12 lines, at most `SHIFTS_DEFAULT_SHIFTS_CAP` 12 shifts in all (`n_heads`).
Per event: `SHIFTS_PER_EVENT` 16 rows and 16 shifts in its view.

Assumptions and why the numbers: the private research (structure only) shows about 10 positions, 23 series, the
largest real set 9 to 11 shifts over 6 positions, most nights 3 to 7 shifts. About 150 events a year get an entry
(started events with a non-empty view, plus touched future ones), so 704 entries last about 4.7 years; the calendar
itself holds 512 events. Rows sit in a fixed array of 16 per entry (12 defaults and 4 by hand) instead of a shared
pool: it wastes about half the row bytes but keeps every lookup a scan of one entry and makes "full" exact. Notes
(52 bytes) are expected on about one shift in ten; 512 last as long as the entries. One slice, because the freeze
fold must see the defaults, positions, rows and notes together; it stays under the 256 KiB guidance with 9 KB to
spare. Log volume: about 8 facts of 104 bytes per event, about 125 KB a year.

When the event store is full, `list_shifts`, `my_shifts` and every write tool end their answer with the line
`Warning: the shift store is full (704 events); events that start now keep following their series defaults.`

## 5. The view of one event

Input: the slice and a `shifts_event_t` (from `shifts_event`). Defaults **apply** when the state is planned, the
series has a set, and `start_utc >= since_utc`. Expansion of a set: line by line, `count` shifts each, numbered per
position in order (two barman lines of 1 give barman 1 and barman 2).

1. *Row-backed shifts*, in row order. A row whose key is a default shift (when defaults apply): skipped if
   `REMOVED`, else source `SHIFTS_FROM_DEFAULTS`, offsets the row's when `TIMES_FIXED` else the default's. A row whose
   key is not a default shift: shown if `ADDED` (source `SHIFTS_ADDED`) or `person != 0` (source `SHIFTS_KEPT`), with
   the row's offsets; hidden otherwise (a leftover overlay or tombstone). On a started event every row is shown, with
   source `ADDED` when flagged, else `FROM_DEFAULTS`.
2. *Default-only shifts*: every default shift without a row, in expansion order, open, while fewer than 16 shifts
   are taken.
3. Sort by position id, then slot. At most 16; `cap` cuts further.

Per shift: `start_utc = event start + 60 * start_offset`, `end_utc = event end + 60 * end_offset` (zero for an
orphan); `pay_cents` = the row's when `PAY_FIXED`, else the position's (`SHIFTS_NO_PAY` when it has none);
`flags` = the row's flags or 0.

## 6. `shifts_react`: commands

Reads `slices[0]` staff, `slices[1]` calendar, `slices[2]` people. `max_emit` 2, rank `CLUB_RANK_DOMAIN`. A command
whose `ev_get` fails, a non-command type and NULL arguments yield nothing. A command that would change nothing yields
nothing. Checks run in the order listed; the first failure emits `shifts.rejected` with that reason.

**put_position**: `reserved` → `MALFORMED`; `id > 32`, or `id != 0` and not set → `NO_POSITION`; name → `BAD_TEXT`;
pay → `BAD_PAY`; name of another id → `NAME_TAKEN`; `id == 0` with 32 set → `FULL_POSITIONS`. Then `position_set`
with `id` (0 becomes the lowest free id), unless identical to the stored one.

**stage_defaults**: `reserved`, `reserved2`, `n` 0 or > 8, `total` 0 or > 12, `first + n > total`, a line at index
`>= n` not zero → `MALFORMED`; a line's position not set → `NO_POSITION` (that id in `position`); a count outside
1..12 → `BAD_DEFAULTS`; an offset outside ±1440 → `BAD_TIME`. Then `defaults_staged` unless the staging would stay
byte-identical.

**commit_defaults**: `reserved`, `total > 12` → `MALFORMED`. `total == 0`: `defaults_set` if the series has a set,
else nothing. Otherwise: staging not for this series, not this total, or a line `0..total-1` missing →
`BAD_DEFAULTS`; sum of counts > 12 → `BAD_DEFAULTS`; `cal_series_name` empty → `NO_SERIES`; new series with 64
in use → `FULL_SERIES`. Then `defaults_set` unless the stored lines are identical to the staging.

**assign** (`slot >= 1`, `person != 0`): `MALFORMED` (also `position == 0`, a `fix` bit above 2, a field `fix`
does not name not zero); the event not in the calendar and not started → `NO_EVENT`; position → `NO_POSITION`;
`people_exists` → `NO_PERSON`; key not in the view → `NO_SHIFT`; another person on it → `TAKEN`; the person on
another shift of this event → `TWICE`; fixed times out of range or `end <= start` → `BAD_TIME`; fixed pay → `BAD_PAY`;
a new row with no entry and 704 in use → `FULL_EVENTS`; a new row with 16 rows → `FULL_EVENT`. Then `row_set`: the
existing row, or a new row `{key, flags 0, offsets of the shift, pay -1}` (flag `ADDED` kept from the source), with
`person` set and the fixed fields written and flagged. Nothing when identical.

**unassign**: `MALFORMED` (`reserved`, `slot == 0`, `position == 0`); event unknown to both → `NO_EVENT`; key not
in the view → `NO_SHIFT`. Open already → nothing. Else `row_set` with `person` 0, all else kept.

**add**: `MALFORMED` as for assign, except that `slot` must be 0 and `person` may be 0; not in the calendar and not started → `NO_EVENT`; `NO_POSITION`;
`person != 0`: `NO_PERSON`, `TWICE`; `BAD_TIME`; `BAD_PAY`; view has 16 shifts or entry has 16 rows →
`FULL_EVENT`; no entry and 704 in use → `FULL_EVENTS`; the new slot (1 + the highest slot of that position over the
view and every row, hidden ones included) above 255 → `FULL_EVENT`. Then `row_set` with `ADDED`, the person,
offsets: the fixed ones, else the first default line of that position when defaults apply, else 0 and 0.

**remove**: `MALFORMED`; `NO_EVENT` (unknown to both); `NO_SHIFT`; a person on it → `TAKEN`. A default shift of a
planned event: `row_set` with `REMOVED` and `person` 0 (needs room: `FULL_EVENTS`, `FULL_EVENT`); anything else
(added, kept, started, orphan): `row_dropped`.

**put_note**: `MALFORMED`; text → `BAD_TEXT`; `NO_EVENT` (unknown to both); `NO_SHIFT`. Empty text: `note_set` if
a note exists, else nothing. Same text: nothing. New note with 512 stored → `FULL_NOTES`. No row for the key: room
checks as for assign, then `row_set` (the overlay a fresh assign would build, person 0) followed by `note_set`.
Every note therefore has a row.

## 7. `shifts_freeze_react`: the freeze

Consumes `CLUB_TICK`; reads staff and calendar; `max_emit` 8 (`SHIFTS_FREEZE_PER_TICK`). With `now` from the tick:
take `cal_events_between(cal, now - SHIFTS_FREEZE_LOOKBACK_S, now + 1, ...)` (scratch of `SHIFTS_RANGE_CAP`), in the
order returned. Each event with `start_utc <= now`, `start_utc >= now - SHIFTS_FREEZE_LOOKBACK_S`, not started, a
non-empty view, and an entry or a free entry, gets `event_frozen` with its id, `cal_event_series` (zero if none) and
its calendar start and end. At most 8 per tick; the rest follow on later ticks. A full store yields nothing (no
rejection: a signal is not a command, and a fact per second would flood the log).

## 8. `shifts_fold`

Consumes the eight facts. Never fails; what it cannot apply increments `n_unapplied` (unreachable after the
reactor's checks). Applying any state fact twice equals applying it once.

- `position_set`: overwrite slot `id - 1`; id outside 1..32 unapplied.
- `defaults_staged`: when `first == 0`, or the staging holds another series or total, zero it and set series and
  total; copy the lines, set their bits in `have`.
- `defaults_set`: `total == 0` frees the series entry. Else find or claim the entry (`since_utc` from the fact only
  when claimed), copy `total` lines from the staging when it matches, set `n_heads`. The staging is left as it is
  (so a second application gives the same bytes; the next stage with `first == 0` resets it).
- `row_set`: find or claim the entry (`OPEN`); replace the row with that key or append it. A `REMOVED` row drops the
  note of its key.
- `row_dropped`: remove the row, keeping the order of the others, and the note of its key; an `OPEN` entry left
  with no rows is freed with its notes.
- `note_set`: empty text removes the note of the key; else overwrite or claim a note.
- `event_frozen`: an already started entry is left alone. Else find or claim the entry, compute the view (section
  5) for a planned event with the fact's series, start and end, replace the rows by the view's shifts as rows (flags
  `TIMES_FIXED | PAY_FIXED`, plus `ADDED` where it was), set times and state `STARTED`, and drop the notes of keys no
  longer present.
- `rejected`: `n_rejected` + 1.

## 9. Selectors

All return 0, NULL, false or empty text for NULL arguments. Pointers stay valid until the next fold.

| function | returns |
|---|---|
| `shifts_position(s, id)` | the position with that id, NULL when unset or out of range |
| `shifts_position_by_name(s, name)` | the id whose name equals `name` ASCII case-insensitively (other bytes exact), 0 if none |
| `shifts_defaults(s, series)` | the set of that series, NULL if it has none |
| `shifts_default_series(s, out, cap)` | the number of series with a set; writes the first `cap`, ordered by `since_utc` then id bytes |
| `shifts_event(s, cal, id, out)` | false when neither knows the id. Started entry: state `STARTED`, frozen times, series and `cal` from the calendar when it still has the event. Else in the calendar: `PLANNED`, calendar times and series. Else an `OPEN` entry: `ORPHAN`, times zero |
| `shifts_events_between(s, cal, from, to, out, cap)` | events whose `start_utc` (as `shifts_event` gives it) is in `[from, to)`: those of `cal_events_between` (at most 64 considered) plus started entries the calendar no longer has; ordered by start, then id. Returns the count, writes the first `cap` |
| `shifts_orphans(s, cal, out, cap)` | orphan events in slot order; count, first `cap` |
| `shifts_view(s, ev, out, cap)` | section 5; the count written |
| `shifts_of_person(s, cal, person, from, to, out, cap)` | shifts of `person` (not orphans) with `start_utc < to && end_utc > from`, ordered by start, event id, position, slot; the count, first `cap` written; `out` may be NULL when `cap` is 0 |
| `shifts_note(s, event, position, slot)` | the note text up to its first NUL, empty if none |
| `shifts_store_full(s)` | `n_events == SHIFTS_EVENTS_CAP` |

## 10. Tools (`shifttool`)

`shifttool_ctx_t` holds the `club_env_t`; `bind` copies it and fails on NULL. Each call reads `SHIFTS_SLICE`,
`CLUB_SLICE_CALENDAR` and `CLUB_SLICE_PEOPLE` through `club_slice`; any NULL is the tool error
`the staff data is not available`. Arguments are checked fully before any command. A tool error sets `*is_error`
and writes one line. A refusal (`shifts.rejected` among the facts) is also written with `*is_error` set; it starts
with `Refused: `. `club_submit` other than `CLUB_SUBMIT_OK` is the tool error `the change could not be recorded`.
Facts are read with a buffer of 8.

### 10.1 Formats

| token | text |
|---|---|
| `<date>` | `YYYY-MM-DD` of the night of the event start (`eutime_night`, `CLUB_UTC_OFFSET_S`) |
| `<dow>` | `Mon`..`Sun` of that date |
| `<hm>` | local `HH:MM` (`utc + eutime_offset_s`) |
| `<uuid>` | `club_id_to_uuid_text`, lower case |
| `<money>` | `EUR <euros>.<cc>`, or `no pay` for `SHIFTS_NO_PAY` |
| `<who>` | `OPEN`; `<name> (#<id>)`; `#<id>` when `people_name` is empty |
| `<pos>` | the position name; `position <id>` if unset |
| `<ename>` | the event name up to its NUL, `(no name)` when empty, `(removed from the calendar)` when `cal` is NULL; then ` (cancelled)` when `core.status == 3` |
| `<sname>` | `cal_series_name`, `none` for a zero series or empty name |
| `<m>` | signed minutes: `+60`, `-30`, `+0` |

- Event header: `<date> <dow> <hm>-<hm> | <ename> | series <sname> | event <uuid>`; an orphan:
  `(no date) | (removed from the calendar) | event <uuid>`.
- Shift line: `  <pos> <slot> | <hm>-<hm> | <who> | <money>[ | note: <note>][ | added][ | kept]`; an orphan has
  `no times` instead of `<hm>-<hm>`. An event without shifts has the line `  no shifts`.
- Person line: `<date> <dow> <hm>-<hm> | <pos> <slot> | <ename> | event <uuid> | <money>[ | note: <note>][ | overlaps]`;
  `overlaps` when `shifts_of_person` over that shift's times counts more than 1. Orphan:
  `(no date) | <pos> <slot> | (removed from the calendar) | event <uuid> | <money>[ | note: <note>]`.
- Default block: `<sname> | series <uuid> | <L> lines, <H> shifts | since <local date of since_utc>`, then per line
  `  <pos> x<count> | start <m> | end <m> | <money of the position>`.
- Position line: `  <id> | <name> | <money>`.
- Budget: a block (event header with its lines, a default block, a person line) is written only while the text
  stays at most 30,000 bytes (`APP_TEXT_CAP` is 32,768); then `More not shown: <n> events.` (or `shifts.`,
  `series.`) ends the answer. Counts on the first line cover everything selected.
- Time arguments `start`, `end`: `HH:MM`, 00..23 and 00..59. On the event's night N, a time at or after 12:00 is on
  day N, earlier on day N + 1 (`eutime_local_to_utc`). Offsets are `(utc - event start) / 60` and
  `(utc - event end) / 60`; outside ±1440 is the tool error `<arg> must lie within a day of the event`. Giving one
  of them fixes both: the other keeps the shift's current offset.
- Event argument: `event_id` (UUID text) or `date` (`YYYY-MM-DD`; the night must have exactly one event among
  `shifts_events_between` of that night).
- Person argument: an integer id (1..4294967295) or an email (a string with `@`, `people_by_email`).

### 10.2 Argument errors (exact; `<x>` filled in)

| cause | message |
|---|---|
| `args` not an object | `arguments must be an object` |
| unknown name | `unknown argument <name>; the arguments are <names, comma and space separated, schema order>` |
| bad `event_id` | `event_id must be a UUID such as 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33` |
| unknown `event_id` | `event_id: no such event in the calendar or in the shifts` |
| bad `date`, `from`, `to` | `<arg> must be a date YYYY-MM-DD` |
| both given | `give event_id or date, not both` |
| neither (write tools) | `give event_id or date` |
| no event that night | `no event on <date>` |
| several | `<n> events on <date>; give event_id: <uuid> <ename>; <uuid> <ename>` |
| `from` xor `to` | `from and to must be given together` |
| `to < from` | `to must not be before from` |
| more than 31 nights | `a range holds at most 31 nights` |
| a forbidden combination | `use event_id, date, or from and to, each alone or (date or from and to) with person` |
| bad `position` | `position must be a position name; list_positions shows them` |
| unknown position | `unknown position <x>; list_positions shows them` |
| bad `slot` | `slot must be an integer from 1 to 255` |
| bad `person` | `person must be a person id or an email` |
| unknown email | `person: no person with the email <x>` |
| bad `start`, `end` | `<arg> must be a local time HH:MM` |
| bad `pay_cents` | `pay_cents must be an integer from 0 to 1000000, or null` |
| bad `note` | `note must be text of at most 52 bytes without control characters` |
| no open shift (assign, remove without slot) | `no open <pos> shift on this event; give slot, or use add_shift` |
| unassign: neither | `give person, or position and slot` |
| unassign: position without slot | `give slot with position` |
| unassign: person not on the event | `<who> has no shift on this event` |
| caller without person (`my_shifts`) | `you are not signed in as a person` |
| `series` bad | `series must be a UUID` |
| defaults: no selector | `give series, event_id or date` |
| defaults: more than one | `give only one of series, event_id and date` |
| defaults: event without series | `the event has no series` |
| `shifts` bad | `shifts must be a list of at most 12 lines` |
| a line | `shifts[<i>] must be an object with position, count, start and end`; `shifts[<i>].count must be an integer from 1 to 12`; `shifts[<i>].start must be minutes from -1440 to 1440` (same for `end`); `shifts[<i>].position: unknown position <x>` |
| more than 12 shifts | `shifts: at most 12 shifts in all` |
| `set_position`: nothing | `give name, or id` |
| `set_position`: id alone | `give name or pay_cents to change` |
| bad `id` | `id must be an integer from 1 to 32` |
| unknown `id` | `id: no position with that id` |
| bad `name` | `name must be 1 to 24 bytes of text without control characters or a bar, and no space at either end` |

### 10.3 Refusal lines

| reason | line |
|---|---|
| `FULL_POSITIONS` | `Refused: there are 32 positions already; change one with set_position and its id.` |
| `FULL_SERIES` | `Refused: 64 series have default shifts already; clear one with an empty list.` |
| `FULL_EVENTS` | `Refused: the shift store is full (704 events).` |
| `FULL_EVENT` | `Refused: this event has 16 shifts already.` |
| `FULL_NOTES` | `Refused: the note store is full (512 notes); clear notes with an empty note.` |
| `NO_EVENT` | `Refused: the event is not in the calendar.` |
| `NO_SERIES` | `Refused: the series is not in the calendar.` |
| `NO_POSITION` | `Refused: position <id> does not exist.` |
| `NO_SHIFT` | `Refused: this event has no <pos> <slot>.` |
| `NO_PERSON` | `Refused: person #<id> is unknown or not active.` |
| `TWICE` | `Refused: <who> is already on <pos> <slot> of this event.` |
| `TAKEN` (assign) | `Refused: <pos> <slot> is taken by <who>; unassign it first.` |
| `TAKEN` (remove) | `Refused: <who> is on <pos> <slot>; unassign it first.` |
| `BAD_TIME` | `Refused: the shift must end after it starts and lie within a day of the event.` |
| `BAD_PAY` | `Refused: pay must be from 0 to 1000000 cents.` |
| `BAD_TEXT` | `Refused: the text is not allowed.` |
| `NAME_TAKEN` | `Refused: a position with that name exists already.` |
| `BAD_DEFAULTS` | `Refused: a default set holds at most 12 shifts in 12 lines.` |
| `MALFORMED` | `Refused: the command was malformed.` |

### 10.4 The tools

Flags are those of T201 (`R` read-only, `D` destructive, `I` idempotent). Shared schema parts, written inline in
each schema below as `EV`, `DT`, `POS`, `SLOT`, `PERSON`, `TIME`, `PAY`, `NOTE`:

```
EV     "event_id":{"type":"string","description":"Event id (UUID) from list_shifts."}
DT     "date":{"type":"string","description":"Night as YYYY-MM-DD, the local date the night starts."}
POS    "position":{"type":"string","description":"Position name from list_positions; case does not matter."}
SLOT   "slot":{"type":"integer","minimum":1,"maximum":255,"description":"Number after the position in list_shifts."}
PERSON "person":{"type":["integer","string"],"description":"Person id (the number after #) or email."}
TIME   "start":{"type":"string","description":"Local time HH:MM; before 12:00 means the next morning."} (and "end")
PAY    "pay_cents":{"type":["integer","null"],"minimum":0,"maximum":1000000,"description":"Pay for this shift in euro cents; null for none."}
NOTE   "note":{"type":"string","description":"Short note, at most 52 bytes; empty clears it."}
```

Every schema is `{"type":"object","properties":{...},"additionalProperties":false}` with the properties in the
order listed; `required` only where stated.

#### `list_shifts` — "List shifts" — `R`

Description: `Lists the staff shifts of club events, one block per event: night date, local start and end, event
name, series and event id, then one line per shift with position and slot number, local times, the person or OPEN,
pay and note. Give event_id, or date (one night), or from and to (at most 31 nights), or person (an id or email:
alone it lists that person's upcoming shifts, with date or from and to their shifts in those nights). With no
arguments it lists tonight and the next 6 nights. Times are the club's local time. Changes nothing.`

Properties: `EV`, `DT`, `"from":{"type":"string","description":"First night YYYY-MM-DD."}`,
`"to":{"type":"string","description":"Last night YYYY-MM-DD, at most 30 nights after from."}`, `PERSON`.
Commands: none.

First line: event mode `1 event, <S> shifts, <O> open.`; date mode `<N> events on <date>, <S> shifts, <O> open.`;
range mode (also the default) `<N> events from <from> to <to>, <S> shifts, <O> open.`; then the blocks. Person
modes: `<N> upcoming shifts of <who>.` (`end_utc > now`), `<N> shifts of <who> on <date>.`,
`<N> shifts of <who> from <from> to <to>.`, then person lines; person alone adds, when there are any,
`<k> more on events no longer in the calendar:` and their person lines. Range window:
`[eutime_night_start_utc(from), eutime_night_start_utc(to + 1))`; the default range is
`from = eutime_night(now)`, `to = from + 6`.

```
2 events from 2026-12-03 to 2026-12-09, 9 shifts, 3 open.
2026-12-04 Fri 22:00-05:00 | Velvet Friday | series Velvet Nights | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33
  barman 1 | 21:00-06:00 | Alex Example (#12) | EUR 70.00
  barman 2 | 21:00-06:00 | OPEN | EUR 70.00
  host 1 | 21:30-05:00 | Sam Sample (#7) | EUR 65.00 | note: brings the guest list
  security 1 | 21:45-05:00 | OPEN | no pay
  dj 1 | 21:00-05:00 | Jo Placeholder (#21) | EUR 90.00 | added
2026-12-06 Sun 18:00-22:00 | Quiet Sunday | series none | event 0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00
  barman 1 | 17:30-22:30 | Alex Example (#12) | EUR 70.00
  host 1 | 17:30-22:00 | OPEN | EUR 65.00 | added
  door 1 | 17:45-22:00 | Sam Sample (#7) | EUR 60.00 | added
  cleaner 1 | 22:00-23:00 | Kim Sample (#30) | EUR 35.00 | added
```

#### `my_shifts` — "List my shifts" — `R`

Description: `Lists the upcoming shifts of the person calling, soonest first: night date, local times, position
and slot, event name and id, pay and note. A shift that overlaps another of yours is marked "overlaps". Takes no
arguments. Changes nothing.`

Properties: none. Output: `<N> upcoming shifts for <who>.`, person lines of `shifts_of_person(caller, now,
INT64_MAX)`, then the orphan part as in `list_shifts`. Commands: none.

```
2 upcoming shifts for Alex Example (#12).
2026-12-04 Fri 21:00-06:00 | barman 1 | Velvet Friday | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33 | EUR 70.00
2026-12-06 Sun 17:30-22:30 | barman 1 | Quiet Sunday | event 0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00 | EUR 70.00
```

#### `assign_shift` — "Assign a shift" — `I`

Description: `Puts a person on one shift of one event. Give event_id (or date when that night has one event),
position, person (id or email) and optionally slot (the number after the position in list_shifts; default: the
first OPEN one). Optional start and end (local HH:MM), pay_cents and note change this shift only. Refused when
another person is on the shift or the person already has a shift on this event. A person on another event at
overlapping times is allowed; the answer lists the overlap. Immediate; no outside system is involved.`

Properties: `EV`, `DT`, `POS`, `SLOT`, `PERSON`, `TIME` start, `TIME` end, `PAY`, `NOTE`; required `position`,
`person`. Commands: `shifts.assign`, then `shifts.put_note` when `note` is given and the assign was not refused.
Output: `Assigned <who> to <pos> <slot>.` or `Unchanged: <who> is already on <pos> <slot>.`; then `Note set.`,
`Note cleared.` or the refusal line prefixed `Note ` (`Note refused: ...`) when a note command changed or was
refused; then the event block; then per overlapping shift of the person on another event
`Overlap: <who> is also on <pos> <slot> <hm>-<hm> at <ename> on <date> (event <uuid>).`

```
Assigned Sam Sample (#7) to barman 2.
2026-12-04 Fri 22:00-05:00 | Velvet Friday | series Velvet Nights | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33
  barman 1 | 21:00-06:00 | Alex Example (#12) | EUR 70.00
  barman 2 | 21:00-06:00 | Sam Sample (#7) | EUR 70.00
  host 1 | 21:30-05:00 | OPEN | EUR 65.00
  security 1 | 21:45-05:00 | OPEN | no pay
Overlap: Sam Sample (#7) is also on door 1 23:00-03:00 at Late Lounge on 2026-12-04 (event 3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99).
```

#### `unassign_shift` — "Unassign a shift" — `D`, `I`

Description: `Takes a person off one shift of one event; the shift stays, OPEN. Give event_id (or date) and either
person, or position and slot. Immediate; no outside system is involved.`

Properties: `EV`, `DT`, `PERSON`, `POS`, `SLOT`. Commands: `shifts.unassign`. Output:
`Unassigned <who> from <pos> <slot>.` or `Unchanged: <pos> <slot> was already open.`, then the event block.

```
Unassigned Alex Example (#12) from barman 1.
2026-12-04 Fri 22:00-05:00 | Velvet Friday | series Velvet Nights | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33
  barman 1 | 21:00-06:00 | OPEN | EUR 70.00
  barman 2 | 21:00-06:00 | OPEN | EUR 70.00
```

#### `add_shift` — "Add a shift" — none

Description: `Adds one shift to one event only, beyond its series defaults. Give event_id (or date) and position;
optionally person, start and end (local HH:MM; default: the times of that position in the series defaults, else
the event's own times), pay_cents and note. The shift gets the next slot number of its position. To change every
event of a series use set_default_shifts. Immediate; no outside system is involved.`

Properties: `EV`, `DT`, `POS`, `PERSON`, `TIME` start, `TIME` end, `PAY`, `NOTE`; required `position`. Commands:
`shifts.add`, then `shifts.put_note` as for assign. Output: `Added <pos> <slot>.`, the note line, the event block,
the overlap lines.

```
Added door 1.
2026-12-06 Sun 18:00-22:00 | Quiet Sunday | series none | event 0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00
  barman 1 | 17:30-22:30 | Alex Example (#12) | EUR 70.00
  door 1 | 18:00-22:00 | OPEN | EUR 60.00 | added
```

#### `remove_shift` — "Remove a shift" — `D`

Description: `Removes one shift from one event only; the series defaults stay as they are. Give event_id (or date),
position and optionally slot (default: the highest-numbered OPEN one). Refused while a person is on it: unassign
first. Immediate; no outside system is involved.`

Properties: `EV`, `DT`, `POS`, `SLOT`; required `position`. Commands: `shifts.remove`. Output:
`Removed <pos> <slot>.`, then the event block.

```
Removed barman 2.
2026-12-04 Fri 22:00-05:00 | Velvet Friday | series Velvet Nights | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33
  barman 1 | 21:00-06:00 | Alex Example (#12) | EUR 70.00
  host 1 | 21:30-05:00 | OPEN | EUR 65.00
```

#### `list_default_shifts` — "List default shifts" — `R`

Description: `Lists the default shifts of event series: per series, lines of position, head count, start (minutes
from the event start; negative is before) and end (minutes from the event end; positive is after), with the
position's default pay. Give series, or event_id or date to see that event's series; with no arguments it lists
every series that has defaults. Changes nothing.`

Properties: `"series":{"type":"string","description":"Series id (UUID) as list_shifts or the calendar shows it."}`,
`EV`, `DT` (at most one of the three). Commands: none. Output: `<N> series with default shifts.` and the default
blocks; for one series without a set: `0 series with default shifts: <sname> (series <uuid>) has none.`

```
1 series with default shifts.
Velvet Nights | series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d | 3 lines, 4 shifts | since 2026-11-29
  barman x2 | start -60 | end +60 | EUR 70.00
  host x1 | start -30 | end +0 | EUR 65.00
  security x1 | start -15 | end +0 | no pay
```

#### `set_default_shifts` — "Set default shifts" — `D`, `I`

Description: `Replaces the whole default set of one series. Give series (or event_id or date to use that event's
series) and shifts: a list of {position, count, start, end}, start in minutes from the event start and end in
minutes from the event end (negative is before). An empty list clears the set. At most 12 lines and 12 shifts.
Events that have not started follow the new set at once and keep every person already on a shift; events that have
started keep the shifts they had. Immediate; no outside system is involved.`

Properties: `"series"` as above, `EV`, `DT`, `"shifts":{"type":"array","maxItems":12,"items":{"type":"object",
"properties":{"position":{"type":"string"},"count":{"type":"integer","minimum":1,"maximum":12,"default":1},
"start":{"type":"integer","minimum":-1440,"maximum":1440,"default":0},"end":{"type":"integer","minimum":-1440,
"maximum":1440,"default":0}},"required":["position"],"additionalProperties":false},"description":"The whole new
set, in order."}`; required `shifts`.

Commands: one `shifts.stage_defaults` per 8 lines (`first` 0, then 8), then `shifts.commit_defaults` with
`since_utc` = the call's `now_utc`; an empty list sends only the commit with `total` 0. Each command yields at most
one fact, so 12 lines cost three commands and three facts, inside every limit. A refused stage stops the call.

Output: `Set the default shifts of <sname>.`, `Unchanged: the default shifts of <sname> are already these.`,
`Cleared the default shifts of <sname>.` or `Unchanged: <sname> has no default shifts.`; then the default block (when
a set exists); then `<F> planned events of this series follow it.` (calendar events of the series starting in
`[now, now + 366 days)`, at most 64 considered); then, if any, `Kept outside the set:` and per kept shift
`  <date> | <ename> | event <uuid> | <pos> <slot> | <who>`.

```
Set the default shifts of Velvet Nights.
Velvet Nights | series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d | 2 lines, 3 shifts | since 2026-11-29
  barman x1 | start -60 | end +60 | EUR 70.00
  security x2 | start -15 | end +0 | no pay
4 planned events of this series follow it.
Kept outside the set:
  2026-12-04 | Velvet Friday | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33 | barman 2 | Sam Sample (#7)
```

#### `list_positions` — "List positions" — `R`

Description: `Lists the staff positions: id, name and default pay per shift in euro. Changes nothing.`
Properties: none. Output: `<N> positions.` and position lines by id.

```
3 positions.
  1 | barman | EUR 70.00
  2 | host | EUR 65.00
  3 | security | no pay
```

#### `set_position` — "Add or change a position" — `I`

Description: `Adds a staff position, or changes one. Give name and optionally pay_cents (default pay per shift in
euro cents; null for none): a new name adds a position, a known name changes its pay. Give id to rename that
position or change its pay. A new default pay reaches the shifts of events that have not started and have no pay of
their own. Immediate; no outside system is involved.`

Properties: `"id":{"type":"integer","minimum":1,"maximum":32,"description":"Position id from list_positions."}`,
`"name":{"type":"string","description":"Position name, 1 to 24 bytes, for example barman."}`, `PAY` (described as
default pay). Commands: `shifts.put_position`. Without `id`: a known name sends its id (with `pay_cents` absent:
`Unchanged`, no command); an unknown name sends id 0 (`pay_cents` absent: no pay). With `id`: absent fields keep the
stored value. Output: `Added position <name> (id <n>).`, `Changed position <name> (id <n>).` or
`Unchanged: position <name> (id <n>).`, then the position line.

```
Added position wardrobe (id 4).
  4 | wardrobe | EUR 50.00
```

## 11. Tests

State module (`shifts`), named after the behaviour, per wave2.md section 9:

- Layout: every payload size and offset; slice and part sizes; `shifts_types` passes `ev_table_check`; a wiring of
  `cal`, the people module and `shifts_module` passes `rxwire_validate` (depth 2, fan-out 8).
- Fold, one test per fact, including the unapplied cases and the free-on-last-row rule.
- Reactor, every command: the fact it emits, the no-change case, and each rejection reason in check order.
- Capacity: 32nd position then `FULL_POSITIONS`; 64th series then `FULL_SERIES`; 704th entry then `FULL_EVENTS`, and
  a tick that emits nothing when full; 16th row then `FULL_EVENT`, also a 16-shift view on `add`; 512th note then
  `FULL_NOTES`; 12 shifts in a set then `BAD_DEFAULTS` for 13.
- Idempotent: each state fact twice gives the same bytes as once (`defaults_set` included).
- Replay: a script of commands and ticks through the reactors and the fold; its facts fed into a zeroed slice give
  identical bytes.
- Runtime: one test through `rx` with the three modules: a tool-like command sequence and ticks.
- Behaviour: case (a) started event unchanged by a later set; planned event without rows follows; planned event
  with a person keeps them (overlay, and `KEPT` when the key leaves the set); leftover overlay and stale tombstone
  hidden; pay change reaches planned, not started. Case (b) empty view, `add` numbering. Case (c) `TWICE`; overlap
  found by `shifts_of_person`. Case (d) removal makes an orphan (no times, rows only, write refused with
  `NO_EVENT`, unassign and remove allowed, entry freed by the last remove, back when re-added); a started event stays
  listed by `shifts_events_between`; a series change follows the new set and keeps people.
- `since`: an event that started before the first set shows no defaults and is not frozen.
- Freeze: only started events in the 31-day window with a non-empty view, at most 8 per tick, never twice; frozen
  pay and times stay after later edits; notes of dropped keys go.
- View: ordering, the 16-shift cut keeps row-backed shifts; staging across two stages, restart on `first == 0`,
  commit with a missing line refused.

Tool module (`shifttool`): every argument error message; time parsing (evening, morning, both DST changes); each
mode and first line of `list_shifts`, the 31-night limit, the default week, the budget line, `OPEN`, `added`, `kept`,
cancelled and removed headers, the orphan part; `my_shifts` with no person; each write tool's normal answer,
unchanged answer and every refusal line it can produce, overlap lines, note lines, default slot choice; the
two-stage commit and the kept list of `set_default_shifts`; the full-store warning line; every tool's flags; a
`c_fuzz` target feeding arbitrary JSON arguments to every tool over a fixed set of slices.

## 12. Implementation tasks

| task | paths | depends on |
|---|---|---|
| shifts | `systems/club/staff/shifts/**` | T206 (`cal_event`, `cal_events_between`, `cal_event_series`, `cal_series_name`, the calendar's `club_module_t`); the people state module (`people_exists`, its slice and `club_module_t`, for tests); kit; `rxwire` with 256 types (T20B) only once the whole tree's types exceed 128 |
| shifttool | `systems/club/staff/shifttool/**` | shifts; T201 (tool flags, toolsets); T204 (`club_slice`, `club_submit`, `club_id_*` in kit); `lib/fmt/eutime`; people (`people_by_email`, `people_name`) |

The shifts task adds the BUCK deps on the calendar and people modules in `src` (not exported: the public header
needs only `cal.h`). Registering `shifts_module` and `shifttool_toolset` in `clubd` belongs to the task owning
`systems/club/root`.

Assumptions on other contracts: `cal_entry_t` keeps `core.id`, `core.start_utc`, `core.end_utc`, `core.status`
(3 = cancelled) and `name`; `cal_events_between` returns at least every event whose start lies in the window (the
callers here filter by start themselves); `cal_series_name` is empty for an unknown series.

## 13. Departures from `plan/wave2.md`

- A command that changes nothing produces no fact (as `cal` does); "answered by exactly one reactor" is read as
  "handled by", not "always yields a fact".
- Refusals are tool errors (`*is_error` set) with text starting `Refused: `; section 8 does not say.
- `shifts_freeze_react` emits facts from `CLUB_TICK`, a root input; allowed by rule 2, but it makes the freeze
  depend on ticks reaching domain modules.
- The slice is 247 KiB, near the guidance; until T20B every staff fact costs a copy and compare of it.

## 14. Open questions for the lead

1. **Inactive people.** The fixed selectors have only `people_exists`. Recommended: the people contract defines it
   as "exists and is active" (or adds `people_active`, which `shifts` would then call instead).
2. **Refusal as error.** Recommended: every subsystem writes refusals with `*is_error` set, as here.
3. **Retention.** 704 entries last about 4.7 years, then writes on new events are refused. Recommended: no pruning
   now; a later task adds a command that drops started events older than a given night once money no longer needs
   them.
