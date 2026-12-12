# staff.shifts

The shifts state of the `staff` subsystem of the `venue` system (`plan/wave5/port.md` section 4.5, the staff row, and
the T612a row of section 11.2). It keeps the positions, the default shifts of a calendar series and, per event, the
rows that change that set (a person on a shift, fixed times or pay, a shift added by hand, a default shift removed,
a note). It decides the two requests that write positions and defaults and freezes the shifts of an event when the
event has started. It replaces `systems/club/staff/shifts` except the row and note commands, which are `assign`
(T612b).

| Part | Content |
|---|---|
| module name | `staff.shifts`; descriptor `shifts_module` (`src/shifts_glue.c`) |
| handles | `staff.shifts_put_position`, `staff.shifts_put_defaults`, `clock.tick`, `rt.started`, `staff.answered_shifts`, and through two slots the calendar's `calendar.event_set` and `calendar.event_series_set` (bound by the venue system, ruling BM1) |
| emits | `staff.shifts_position_set`, `staff.shifts_defaults_set`, `staff.shifts_rejected`, `staff.answered_shifts`, `staff.shifts_event_frozen` (at most 2 a tick), `staff.clock.wake` (at most 1 a handler call) |
| folds | the seven facts of its own and of `assign`: `position_set`, `defaults_set`, `row_set`, `row_dropped`, `note_set`, `event_frozen`, `rejected`; and `rt.started`, `clock.tick`, `clock.wake` into `wake_s` |
| selector | `staff.roster`, one part `shifts_roster` (252,952 bytes; `wake_s` takes the old reserved word), state `shifts_state` |
| reads | `staff.roster` and the system-scope `venue.calendar` |

The module is pure: no writable data, no I/O, no allocation, no recursion, and no call into another module but the
selector functions of `venue.calendar`. It holds no conversation of its own over ticks except the freeze (shape B of
`port.md` 4.1), and no deadline: it counts no seconds, so ruling AE2 has nothing to count here.

## The roster

32 positions, 64 series with a set of default shifts (12 lines and 12 shifts each), 704 event entries (16 rows and 16
shown shifts each), 512 notes (52 bytes), five counts (`n_events`, `n_series`, `n_notes`, `n_rejected`,
`n_unapplied`). The old slice had a staging area of 96 bytes; a set is now one fact with its lines as the tail
(D10), so the staging and `defaults_staged` are gone.

- Before an event starts (*planned*) its shifts are derived: the set of its series, expanded line by line and
  numbered per position, overlaid by its rows. A set applies only to events that start at or after its `since_utc`.
- When the event has started, `clock.tick` emits `staff.shifts_event_frozen`; its fold copies the view into the
  rows with times and pay fixed (*started*) and drops the notes of keys that left the view.
- An event the calendar no longer has, with rows and not started, is an *orphan*: rows only, no times.
- A row whose key left the defaults stays visible only when it was added by hand or holds a person.

## Folds

A value from a record is checked before it is used as an index, a size or a count (D41, T1); counts saturate or
floor. A fact the fold cannot apply counts in `n_unapplied`. Applying a state fact twice gives the bytes of once.

| Fact | Effect | Counted as unapplied |
|---|---|---|
| `position_set` | slot `position - 1` takes number, pay and name | position 0 or above 32 |
| `defaults_set` | lines 0: the series is cleared; else the lines (the tail) replace the set of that series; `since_utc` is set from the head time when the series is new (`INT64_MIN` when the time is unknown, so the set applies from the beginning) and kept afterwards | more than 12 lines or a tail shorter than its lines; no shift or more than 12 in all; no free series |
| `row_set` | the row of that key replaces its row in the entry of the event (a new entry in the first free place), or is appended; a row with `REMOVED` drops the note of its key | position or slot 0; 16 rows; no free entry |
| `row_dropped` | the row leaves the entry in order, with its note; an open entry without rows is freed with its notes | never |
| `note_set` | the note of that key is set; 0 bytes or a text that begins with a NUL clears it | position 0; more than 52 bytes or than the tail; no free note |
| `event_frozen` | the entry takes the shown shifts of the event with times and pay fixed (state `FROZEN`), sorted by position then slot; an entry already frozen is left alone | no free entry |
| `rejected` | `n_rejected` up | never |

## Requests

Each request starts with the 32-byte `call_request`; a request whose call is outside its catalog ranges is dropped
with no answer (ruling AF2). Every other request ends with exactly one `staff.answered_shifts`, emitted last, which
copies the request's `call` whole. The module answers no reply of another system, so rulings T3 and T4 do not apply.

| Request | Rules, in order of the old reactor |
|---|---|
| `put_position` (position, pay, name) | the position above 32, or not set when given: `NO_POSITION`; the name not 1 to 24 bytes of text without control byte or bar, with no space at either end, or with a byte after its NUL: `BAD_TEXT`; the pay not -1 or 0 to 1,000,000: `BAD_PAY`; another position holds the name (ASCII case ignored): `NAME_TAKEN`; no number and none free: `FULL_POSITIONS`. Else the same bytes again: nothing but `UNCHANGED`; else `position_set` (the lowest free number for 0) and `CHANGED` |
| `put_defaults` (series, lines) | a tail that is not its lines, or above 12 lines: `MALFORMED`; a line with a position not set: `NO_POSITION` (with the position), then a count 0 or above 12: `BAD_DEFAULTS`, then an offset beyond 1,440 minutes: `BAD_TIME`, each over all lines; for 1 or more lines: more than 12 shifts in all: `BAD_DEFAULTS`, a series the calendar does not know: `NO_SERIES`, a new series and none free: `FULL_SERIES`. Else the same lines again, or none where there are none: `UNCHANGED`; else `defaults_set` with the lines and `CHANGED` (0 lines clear) |

A refusal emits `staff.shifts_rejected` (the position asked for in `subject[0]`, or the series, the command 1 or 2,
the reason, the position of the offending line) and then `answered_shifts` with outcome `REFUSED`.

### What `answered_shifts` carries (for `view_shifts`)

| Field | `put_position` | `put_defaults` |
|---|---|---|
| `call` | the request's | the request's |
| `outcome` | `CHANGED`, `UNCHANGED`, `REFUSED` | the same |
| `reason` | the reason of a refusal, else 0 | the same |
| `position` | the number set, or the number asked for when refused | the position of the line a `NO_POSITION` names, else 0 |
| `holder` | 1 for a `CHANGED` that makes a new position (the request named none), else 0 | 0 |
| `series` | zero | the series of the request |
| every other field | 0 | 0 |

The view prints the position or the set from `staff.roster` after the step, as the old tool printed its state.

## The freeze (shape B)

At every `clock.tick` whose time is known the handler scans the calendar for events with a core that started in
the last 31 days (data: the tick's second against the event's start) and emits `staff.shifts_event_frozen` for at
most two of them in start order: those not frozen yet that have a shift (a default of their series, or a row) and
for which an entry is free. The fold of the fact, an own record, opens the entry; nothing else changes. So a refused
step drops the fact and the next tick emits the same two again (`a_refused_step_leaves_the_conversation_open`). A
tick of unknown time emits nothing but its wake of 60 (`a_step_of_unknown_time_decides_nothing_that_needs_it`); a tick older than the
last is handled like any other (`a_step_older_than_the_last_is_handled`), since nothing is compared with an earlier
tick. All time arithmetic saturates, so no stored start or end overflows.

## The wake (P741, `plan/wave5/perf-ticks.md` K, M2 to M9)

`shifts_need` (`src/shifts_wake.c`, probe `shifts_clock_probe`) is the seconds until the tick handler would act:
1 while a started event of the last 31 days is freezable (more than two of them included); else the data time to the
next start in the coming hour (`clockwake_data`, at most 3,600; 3,600 when none starts in it); 60 while the time is
unknown; none without the roster or the calendar. The tick handler posts it from the tick's `at_s`; `rt.started`
posts it from 0. Requests change the roster only through facts of their own step, so the handler of
`staff.answered_shifts`, which runs after those facts are folded (the answer is the step's last record, for
`assign` as for `shifts`), posts M9's wake (1 when need exists and is below the pending wake). The put handlers
post themselves only when the call does not hold and no answer follows. The calendar is another subsystem's state:
the handlers of `calendar.event_set` (an event added, moved or its start changed) and `calendar.event_series_set`
(the link that gives an event its defaults) see the calendar before the fold, so they post a wake of 1 unless the
pending wake is 1 already, and the next tick posts the true need. A removed event or series can only raise the
need, so those kinds are not bound. Tests: `tests/shifts_wake_test.c` and the kit's need hook in every test file
(`cross_kinds` lists the two calendar kinds).

## Selectors (for `assign`, `ask_shifts`, `view_shifts`, `contracts`, `labourwatch`)

Pure functions over `const shifts_roster *` and, where the calendar is needed, a `shifts_reader`; a NULL pointer or
a NULL output gives nothing. Lists keep the first `cap` entries in order and return the whole count.

| Function | Old | Returns |
|---|---|---|
| `shifts_position_of`, `shifts_position_by_name` | `shifts_position`, `shifts_position_by_name` | a position by number, or the number of the first one with a name (ASCII case ignored) |
| `shifts_defaults_of`, `shifts_default_series` | `shifts_defaults`, `shifts_default_series` | the set of a series; the sets by `since_utc` then series id |
| `shifts_event_of` | `shifts_event` | planned, started or orphan, with times and the calendar entry |
| `shifts_events_between` | `shifts_events_between` | events by start then id; at most 64 calendar events considered, in windows of 48 |
| `shifts_orphans`, `shifts_of_person` | `shifts_orphans`, `shifts_of_person` | orphans; the shifts of a person that overlap a span |
| `shifts_view` | `shifts_view` | the shifts of an event by position then slot, rows first, at most 16 |
| `shifts_note_of`, `shifts_store_full` | `shifts_note`, `shifts_store_full` | a note; whether the 704 entries are taken |
| `shifts_scope_for`, `shifts_find_shift`, `shifts_count_shifts`, `shifts_other_holder`, `shifts_top_slot`, `shifts_takes_work`, `shifts_room_problem`, `shifts_row_for`, `shifts_row_index`, `shifts_note_has_room`, `shifts_text_ok` | the helpers of `shifts_command.h` and `shifts_text.c` | what the row and note handlers of `assign` need to decide as the old reactor did |

A calendar entry is *known* when it has a core (a brand). Five-argument signatures take a `shifts_reader`, a
`venue_calendar_span`, a `shifts_query` or a `shifts_place` (the limit of four parameters).

## Decisions and deviations from the old module

- The staged defaults are one request and one fact with a tail (D10); `since_utc` is the head time (D11), and the
  old `defaults_staged` and `stage_defaults` cases have no counterpart (the staging is gone).
- The old `put_note` command and the assign cases belong to `assign` (T612b); the old `shifts_replay` and `rx`
  cases are covered by `refold_gives_the_same_state` and the kit.
- A set whose `since_utc` is unknown is stored with `INT64_MIN`, so it applies to every event.
- `shifts_store_full` is true from 704 entries on (the old test was equality), so a stored count past the limit
  reads as full.
- The shifts of an event at the edge of time clamp their times instead of overflowing.
- The page of the calendar scan is 48 entries, as before; a window shorter than a day is read once.

## Files

| File | Content |
|---|---|
| `shifts.h` | types, limits, the descriptor and the selectors |
| `src/shifts_glue.h`, `src/shifts_glue.c` | the glue of runtime 5.2 and the internal declarations |
| `src/shifts_find.c`, `shifts_text.c` | lookups, text and number rules |
| `src/shifts_fold.c`, `shifts_fold_rows.c`, `shifts_fold_series.c`, `shifts_fold_freeze.c` | the folds |
| `src/shifts_walk.c`, `shifts_view.c`, `shifts_range.c`, `shifts_scan.c`, `shifts_select.c`, `shifts_help.c` | the selectors |
| `src/shifts_position.c`, `shifts_defaults.c`, `shifts_answer.c`, `shifts_freeze.c` | the handlers |
| `src/shifts_wake.c` | the need, the probe and the handlers that only post a wake |
| `tests/shifts_bench.*`, `shifts_direct.*` | the bench on the kit (a refusing instance, a stand-in `venue.calendar`) and a direct harness |
| `tests/shifts_*_test.c` | fold, frozen, select, cases, position, defaults, freeze, wake, capacity, scope, stored, module |
| `tests/shifts_fuzz*.c` | the fuzz target: stored records with extreme fields first, then requests and ticks, each checked against a model |
