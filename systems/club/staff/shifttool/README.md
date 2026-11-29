# shifttool: the staff shift tools

The tool module of the `staff` subsystem: ten MCP tools over the `shifts` slice, read together with the calendar
and people slices. The contract is `plan/wave2/staff.md` section 10 with the rulings of `plan/wave2.md` section 11,
which win where they differ (see "Departures"). Pure: no allocation, no mutable globals, no recursion, no I/O; the
clock and the caller are `env.call`.

## Binding

`shifttool_toolset`: name `shifttool`, the tools below in this order, `ctx_bytes = sizeof(shifttool_ctx_t)`. `bind`
zeroes the context and copies `*env`; it is false for a NULL argument. Every call reads `SHIFTS_SLICE`,
`CLUB_SLICE_CALENDAR` and `CLUB_SLICE_PEOPLE` through `club_slice`; a missing slice, context or `env.call` is the
tool error `the staff data is not available`.

The rest of `shifttool_ctx_t` is scratch for one call (ruling 33: frames stay under 512 bytes): the facts of the
last `club_submit` (`SHIFTTOOL_FACTS_CAP` 8), the events of a range (`SHIFTTOOL_EVENTS_CAP` 128), one view
(`SHIFTS_PER_EVENT`), the shifts of one person (`SHIFTS_EVENTS_CAP`, one per event entry), calendar entries
(`SHIFTS_RANGE_CAP`) and series (`SHIFTS_SERIES_CAP`). The header includes `shifts.h` for these types.

| tool | title | flags | commands, in order |
|---|---|---|---|
| `list_shifts` | List shifts | `MCP_TOOL_READ_ONLY` | none |
| `my_shifts` | List my shifts | `MCP_TOOL_READ_ONLY` | none |
| `assign_shift` | Assign a shift | `MCP_TOOL_IDEMPOTENT` | `shifts.assign`, then `shifts.put_note` when `note` is given and the assign was not refused |
| `unassign_shift` | Unassign a shift | `MCP_TOOL_DESTRUCTIVE`, `MCP_TOOL_IDEMPOTENT` | `shifts.unassign` |
| `add_shift` | Add a shift | 0 | `shifts.add`, then `shifts.put_note` as for assign |
| `remove_shift` | Remove a shift | `MCP_TOOL_DESTRUCTIVE` | `shifts.remove` |
| `list_default_shifts` | List default shifts | `MCP_TOOL_READ_ONLY` | none |
| `set_default_shifts` | Set default shifts | `MCP_TOOL_DESTRUCTIVE`, `MCP_TOOL_IDEMPOTENT` | one `shifts.stage_defaults` per 8 lines (`first` 0, 8), then `shifts.commit_defaults` (`since_utc` = now); an empty list sends the commit alone; a refused stage stops |
| `list_positions` | List positions | `MCP_TOOL_READ_ONLY` | none |
| `set_position` | Add or change a position | `MCP_TOOL_IDEMPOTENT` | `shifts.put_position`, none for a known name without `pay_cents` |

Every change is immediate and stays in `clubd`. Arguments are checked fully before any command. The outcome is read
from the facts: none is `Unchanged`, `shifts.rejected` is a refusal, `club_submit` other than `CLUB_SUBMIT_OK` is the
tool error `the change could not be recorded`.

## Text

Every line ends with `\n`. A tool error or refusal is one line with `is_error` set; a refusal starts `Refused: `
(`staff.md` 10.3, `<who>` and `<pos> <slot>` from the rejection fact). Times are local `HH:MM`
(`lib/fmt/eutime`, `CLUB_UTC_OFFSET_S`, summer time included); a night is `YYYY-MM-DD` and `Mon`..`Sun`; money is
`EUR <e>.<cc>` or `no pay`; a person is `OPEN`, `<name> (#<id>)` or `#<id>`. Counts take the singular for 1.

- Event header: `<date> <dow> <hm>-<hm> | <ename> | series <name> (<series uuid>) | event <uuid>`, or
  `series none`; an orphan: `(no date) | (removed from the calendar) | event <uuid>`. `<ename>` is the name, `(no
  name)`, or `(removed from the calendar)` for a started event the calendar dropped, then ` (cancelled)` for
  status 3. A series with an empty name shows `(no name)`.
- Shift line: `  <pos> <slot> | <hm>-<hm> | <who> | <money>[ | note: <note>][ | added][ | kept]` (`no times` for an
  orphan); `  no shifts` for an empty view.
- Person line: `<date> <dow> <hm>-<hm> | <pos> <slot> | <ename> | event <uuid> | <money>[ | note: <note>][ |
  overlaps]`; orphan: `(no date) | <pos> <slot> | (removed from the calendar) | event <uuid> | <money>[ | note: ...]`.
- Default block: `<name> | series <uuid> | <L> lines, <H> shifts | since <local date>`, then
  `  <pos> x<count> | start <m> | end <m> | <money>` with signed minutes.
- Outcome lines naming a series write `<name> (series <uuid>)`.
- Write tools answer with the outcome, the note line (`Note set.`, `Note cleared.`, `Note refused: ...`), the event
  block, then for assign and add one `Overlap: <who> is also on <pos> <slot> <hm>-<hm> at <ename> on <date> (event
  <uuid>).` per overlapping shift of the person on another event.
- `set_default_shifts` ends with `<F> planned events of this series follow it.` (calendar events of the series
  starting in `[now, now + 366 days)`, at most `SHIFTS_RANGE_CAP` considered) and `Kept outside the set:` with
  `  <date> | <ename> | event <uuid> | <pos> <slot> | <who>` per kept shift of those events.
- When `shifts_store_full`, every answer of `list_shifts`, `my_shifts` and the write tools that is not an error
  ends with the full-store warning of `staff.md` section 4.

## Selection

- Event argument: `event_id` (UUID text, `shifts_event` must know it) or `date` (exactly one event of
  `shifts_events_between` over that night; otherwise `no event on <date>` or `<n> events on <date>; give event_id:
  <uuid> <ename>; ...`).
- Person: an integer 1..4294967295, or a string with `@` looked up by `people_by_email` (which does not find
  removed people).
- `start_time` / `end_time` on the event's night N: at or after 12:00 is day N, earlier day N + 1
  (`eutime_local_to_utc`: a skipped hour counts as standard time, a repeated hour is its first occurrence).
  Offsets are minutes from the event start and end; outside ±1440 is `<arg> must lie within a day of the event`.
  Giving one fixes both; the other keeps the shift's current offset (for `add`, the first default line of the
  position when defaults apply, else 0).
- Default slot: `remove_shift` the highest-numbered OPEN shift of the position. `assign_shift` first looks at the
  person: a shift of that position the person already holds is the slot (the same call again is `Unchanged`, no
  fact); else the first OPEN shift of the position. With none open, a person already on another shift of the event
  gets the `TWICE` line (`Refused: <who> is already on <pos> <slot> of this event.`, a check of the tool, no fact),
  anyone else `no open <pos> shift on this event; give slot, or use add_shift`. A given slot goes to the state
  module as it is.
- `list_shifts` modes: `event_id`; `date`; `from_date` and `to_date` (at most 31 nights,
  `[night_start(from), night_start(to + 1))`); none (tonight and the next 6 nights); `person` alone (upcoming:
  `end_utc > now`, then the orphan part) or with `date` / the range (shifts of events starting in those nights).

## Budget

No answer is longer than 24,000 bytes. Listing tools write whole blocks (an event with its lines, a default block,
a person line) while the text stays within 24,000 less 256 bytes, then end with `More not shown: <n>
events|shifts|series; call again with offset <k>.` The `offset` argument of `list_shifts`, `my_shifts` and
`list_default_shifts` skips that many blocks; the counts on the first line always cover everything selected.
Overlap and kept lists end with `More not shown: <n> overlaps; list_shifts with person shows them.` and `... kept
shifts; list_shifts with from_date and to_date shows them.`

## Departures from `staff.md`

- Ruling 22 renames: `from` / `to` are `from_date` / `to_date`, `start` / `end` are `start_time` / `end_time`, the
  default line keys are `start_offset_min` / `end_offset_min`, `series` is `series_id`; error texts and
  descriptions follow. Every printed series has its id next to the name (event header and outcome lines).
- Ruling 16: `list_shifts`, `my_shifts` and `list_default_shifts` take `offset`; the budget is 24,000 bytes, not
  30,000, and the closing line names the argument. `my_shifts` therefore takes one argument.
- Ruling 12 flags; ruling 13 every refusal is an error. A tool with no arguments answers an unknown one with
  `unknown argument <x>; the tool takes no arguments`; a shown name or email is cut to 64 bytes with control bytes
  as `?`.
- `FULL_NOTES` is checked by the tool before the first command when a new note would be stored, so an assign or add
  is never half done; the line is the module's. `Note refused: ...` after a successful assign is not an error.
- `unassign_shift` with both `person` and `position`/`slot`, or `slot` without `position`, answers `give person, or
  position and slot`.
- A series with an empty name shows `(no name)`, not `none`, because its id follows.
- Refusals the tool's own checks make unreachable: `NO_POSITION`, `BAD_PAY`, `BAD_TEXT`, `BAD_DEFAULTS`,
  `MALFORMED`. Their lines are written as `staff.md` 10.3 says, and an unknown reason reads as `MALFORMED`.

## Layout

- `shifttool.h`: the public contract. `src/shifttool_impl.h`: internal declarations.
- `src/shifttool.c`: descriptions, schemas, the table, `bind`. `src/shifttool_text.c`, `src/shifttool_lines.c`:
  formats and blocks. `src/shifttool_args.c`, `src/shifttool_values.c`, `src/shifttool_lines_arg.c`: arguments.
  `src/shifttool_submit.c`: commands, facts, refusal lines. `src/shifttool_shared.c`: budget, notes, overlaps.
  `src/shifttool_list.c`, `src/shifttool_person.c`: `list_shifts`, `my_shifts`. `src/shifttool_assign.c`,
  `src/shifttool_add.c`: the four shift writes. `src/shifttool_defaults.c`, `src/shifttool_follow.c`: default sets.
  `src/shifttool_position.c`: positions.
- `tests/stfx.c`, `tests/stfx_call.c`: a `hub` over `people_module`, `cal_module` and `shifts_module` filled by
  their own commands (invented people, series, events, positions and pay), the toolset bound to its slices and
  sink, every fact kept in a list, tools called through their `mcp_tool_t` function with JSON text. One test binary
  per area compares whole texts and the facts that reached the log. `tests/shifttool_fuzz.c` (`c_fuzz`) drives all
  ten tools with raw or assembled JSON at four clocks and four callers over a restored world, and checks that every
  call succeeds, writes valid UTF-8 lines within the budget, and that a read-only tool writes no fact.
