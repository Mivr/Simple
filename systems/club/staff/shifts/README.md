# shifts: the staff shifts of club events

The state module of the `staff` subsystem: positions, a default set of shifts per calendar series, and per event the
rows that change that set (a person on a shift, fixed times or pay, a shift added by hand, a default shift removed, a
note). Pure: no allocation, no globals, no recursion, no I/O. The contract is `plan/wave2/staff.md` with the rulings
of `plan/wave2.md` section 11; the public header `shifts.h` is fixed by it.

## Model

- Before an event starts (*planned*) its shifts are derived: the current default set of its current series, expanded
  line by line and numbered per position, overlaid by the event's rows. Defaults apply only when the set's
  `since_utc` (the commit that first gave the series a set) is at or before the event start.
- When an event has started, `shifts_freeze_react` emits `shifts.event_frozen` on `CLUB_TICK`; its fold copies the
  view into the rows with times and pay fixed (*started*). Later default or pay edits no longer reach it.
- An event the calendar no longer has, with rows and not started, is an *orphan*: rows only, no times, no new shifts.
- A shift is `(event, position, slot)`. A row whose key left the defaults stays visible only when it was added by
  hand (`ADDED`) or has a person (`KEPT`); otherwise it is hidden, and it reappears if the key comes back.

## Limits

| part | cap | full |
|---|---|---|
| positions | `SHIFTS_POSITIONS_CAP` 32 | `FULL_POSITIONS` |
| series with a set | `SHIFTS_SERIES_CAP` 64, 12 lines and 12 shifts each | `FULL_SERIES`, `BAD_DEFAULTS` |
| event entries | `SHIFTS_EVENTS_CAP` 704, 16 rows and 16 shown shifts each | `FULL_EVENTS`, `FULL_EVENT`; the freeze skips |
| notes | `SHIFTS_NOTES_CAP` 512, 52 bytes each | `FULL_NOTES` |
| slots | 1..255 per position | `FULL_EVENT` |
| freeze | `SHIFTS_FREEZE_PER_TICK` 2 events per tick, events that started in the last 31 days | waits for later ticks |

One `shifts_slice_t` is 253,048 bytes; zero bytes are the empty state. Every reactor and selector call is linear in
the entries, rows and notes it scans.

## Events

Commands `0x0600..0x0607` (ephemeral), facts `0x0640..0x0647` (durable), version 1, payloads pinned in `shifts.h`.
`shifts_react` (rank domain, reads staff, calendar and people) answers each command with at most 2 facts, nothing
when nothing would change, or one `shifts.rejected` with the first failing reason in the order of `staff.md`
section 6. A person is taken for new work only when `people_active`; an event is known when `cal_event` returns an
entry with a core; a series is known when `cal_series` returns it. `shifts.rejected` carries the event id (shift
commands), the series id (default commands) or the position id in `id[0]` (`put_position`, `position` 0).

Two small choices the contract leaves open: removing a default shift that also carries `ADDED` clears `ADDED` in
the tombstone, so it cannot come back as an added shift; `stage_defaults` checks positions, then counts, then
offsets, each over all lines.

## Fold

`shifts_fold` never fails. A fact it cannot apply (an id out of range, no room, a staging that does not match a
commit) counts in `n_unapplied`. State facts applied twice give the bytes of once; a drop of an unknown row or note
changes nothing. The fold reads only the staff slice, so a replay of the log gives identical bytes whatever the tick
times were; `shifts.event_frozen` carries the series, start and end the freeze used.

## Reading the calendar

`cal_events_between` fills a caller array and the stack frame limit is 512 bytes, so the freeze and
`shifts_events_between` read the calendar in windows of at most 48 entries, halving a window that comes back full
down to one day. Events come in start order; a night with more than 48 events shows only its first 48.
`shifts_events_between` considers at most `SHIFTS_RANGE_CAP` calendar events in start order, plus started events the
calendar no longer has.

## Layout

- `shifts.h`: the public interface. `src/shifts_internal.h`, `src/shifts_command.h`: shared internals.
- `src/shifts_types.c`: type table and module export. `src/shifts_text.c`: text rules.
- `src/shifts_find.c`, `src/shifts_walk.c`: lookups and the view walk shared by reactors, folds and selectors.
- `src/shifts_react*.c`, `src/shifts_freeze.c`: the reactors. `src/shifts_fold*.c`: the fold.
- `src/shifts_select.c`, `src/shifts_view.c`, `src/shifts_range.c`, `src/shifts_scan.c`: selectors.
- `tests/`: `sfx*.c` build real calendar and people slices through their own reactors and folds; one test binary per
  area, including the runtime test through `lib/rt/rx` with the calendar, people and shifts modules in one wiring.
