# venue.staff catalog

The subsystem catalog of the `staff` subsystem of the `venue` system of the club application (scope 4, kinds from 16384; slot 4
of Venue, fixed from phase 3). Contract: `plan/wave5/port.md` section 4.1 (the catalog part), 4.5 (staff row), D8 to D10, D13,
D33, D34, D35, D40, D43, D50 and the T610a row of section 11.2. It declares the entries of `shifts`, `assign`, `contracts`,
`labourwatch`, `ask_shifts`, `ask_labour`, `view_shifts`, `view_report` and `view_records` and the tool rows of the 17 staff
tools; it has no instance. `call.request_1` and `endpoints.verdict` are in `venue.foreign`; `notify.raise`, `notify.opened` and
`notify.rejected` are Front's entries that Venue's foreign catalog lists (T616a), not entries of this catalog.

Entries are named `staff.<family>_<word>` (D34): the old event modules `shifts` and `contracts` give the family word, the
two views of the labour tools and the shift tools give `staff.answered_shifts`, `staff.answered_report` and
`staff.answered_records` (D35). Every request and every `answered` starts with the 32-byte `call_request`; the person who
asked (the approver, the caller) is `call.ticket.person`, so no payload carries "who" or "when" (D11).

| Index | Kind | Entry | Fixed part | Tail (most) | Border |
|---|---|---|---|---|---|
| 0 | `STAFF_SHIFTS_PUT_POSITION` 16384 | `staff.shifts_put_position` | 64 | none (name is 24 bytes inline) | internal |
| 1 | `STAFF_SHIFTS_PUT_DEFAULTS` | `staff.shifts_put_defaults` | 56 | 12 lines of 6 bytes | internal |
| 2, 4 | `STAFF_SHIFTS_ASSIGN`, `STAFF_SHIFTS_ADD` | `staff.shifts_assign`, `staff.shifts_add` | 72 | note text, 52 | internal |
| 3, 5 | `STAFF_SHIFTS_UNASSIGN`, `STAFF_SHIFTS_REMOVE` | `staff.shifts_unassign`, `staff.shifts_remove` | 56 | none | internal |
| 6 | `STAFF_CONTRACTS_PUT` | `staff.contracts_put` | 72 | none | internal |
| 7 | `STAFF_CONTRACTS_PUT_ROLE` | `staff.contracts_put_role` | 40 | none | internal |
| 8 | `STAFF_CONTRACTS_APPROVE` | `staff.contracts_approve` | 56 | 256 schedule rows of 32 bytes | internal |
| 9 | `STAFF_SHIFTS_POSITION_SET` | `staff.shifts_position_set` | 32 | none | external |
| 10 | `STAFF_SHIFTS_DEFAULTS_SET` | `staff.shifts_defaults_set` | 24 | 12 lines of 6 bytes | external |
| 11 | `STAFF_SHIFTS_ROW_SET` | `staff.shifts_row_set` | 32 | none | external |
| 12 | `STAFF_SHIFTS_ROW_DROPPED` | `staff.shifts_row_dropped` | 24 | none | external |
| 13 | `STAFF_SHIFTS_NOTE_SET` | `staff.shifts_note_set` | 24 | note text, 52 | internal |
| 14 | `STAFF_SHIFTS_EVENT_FROZEN` | `staff.shifts_event_frozen` | 48 | none | external |
| 15 | `STAFF_SHIFTS_REJECTED` | `staff.shifts_rejected` | 32 | none | internal |
| 16 | `STAFF_CONTRACTS_CONTRACT_SET` | `staff.contracts_contract_set` | 40 | none | internal |
| 17 | `STAFF_CONTRACTS_ROLE_SET` | `staff.contracts_role_set` | 8 | none | internal |
| 18 | `STAFF_CONTRACTS_APPROVED` | `staff.contracts_approved` | 32 | none | internal |
| 19 | `STAFF_CONTRACTS_PLANNED_SET` | `staff.contracts_planned_set` | 8 | 8 schedule rows of 32 bytes | internal |
| 20 | `STAFF_CONTRACTS_REJECTED` | `staff.contracts_rejected` | 16 | none | internal |
| 21 | `STAFF_RAISE_REFUSED` | `staff.raise_refused` | 24 | none | internal |
| 22 | `STAFF_ANSWERED_SHIFTS` | `staff.answered_shifts` | 96 | text, 4,096 | internal |
| 23 | `STAFF_ANSWERED_REPORT` | `staff.answered_report` | 56 | text, 4,096 | internal |
| 24 | `STAFF_ANSWERED_RECORDS` | `staff.answered_records` | 64 | text, 4,096 | internal |
| 25 to 28 | 16409 to 16412 | `clock.tick`, `call.asked`, `call.reply`, `declare.row` | library | library | external |

## What changed from the old events

- **Staged defaults are one tail (D10).** The old `stage_defaults` and `commit_defaults` commands and the `defaults_staged` fact
  are one request `staff.shifts_put_defaults` and one fact `staff.shifts_defaults_set`, each with at most 12 lines of
  `{position, count, start_offset, end_offset}` (6 bytes, 72 bytes of tail); the line count is the tail count and an empty
  list clears. The converter joins the staged rows since the last commit of a series into the fact (T617a). `since_utc` leaves
  the payload (D11): the fold reads `head->time_us`.
- **A note is part of its request.** `assign` and `add` carry `note_given` and the note as the text tail (0 to 52 bytes, empty
  clears); `shifts_put_note` is not a request kind. `staff.shifts_note_set` keeps the note as its tail. A position's name stays
  24 bytes inline (an identifier, as a reservation's `table`).
- **The approval is one request.** `staff.contracts_approve` carries the fingerprint (`shifts`, `minutes`, `hash`), `late`, and
  the planned rows of the month as its record tail (at most 256 rows, 8,192 bytes); the handler emits the rows as
  `staff.contracts_planned_set` batches of at most 8 (32 batches, within the 64 of one step) and then `staff.contracts_approved`.
  An old `planned_set` of 2 rows converts to a batch of 2. `decided_utc` leaves the payload (D11).
- **Rejections** keep the old reasons: `staff.shifts_rejected` (command 1 to 7, reason 1 to 18) and
  `staff.contracts_rejected` (command 1 to 4, reason 1 to 7); `command` names the command, not a kind, as `people.rejected` does.
- **`staff.raise_refused {kind, subject}` (D13).** `labourwatch` emits it, and nothing else, when Front's step on its
  `notify.raise` is refused and routed back; its fold ends the pending mark of the pair like `notify.rejected`. No range.

## Borders

External: the facts a Money copy needs to answer `shifts_events_between` and `shifts_view` (row, drop, frozen, and the
positions and defaults that give a row its pay and its default shifts). Port.md 2.2 row 6 names only the first three; the
view needs the other two, and an entry's border cannot change once locked, so both are external. Everything else is internal.

## Ranges (D33)

A fact is what the old reactor accepted: slot 1 to 255, position 1 to 32, offsets -1,440 to 1,440, pay -1 (none) to 1,000,000, row
flags 0 to 15, contract 1 to 64, kind 1 to 4, reference months 0 to 4, break 0 to 60, daily minutes 0 to 480, month day
10,957 to 47,481 (2000-01-01 to 2099-12-31), approval shifts 0 to 256. A request bounds only what its `ask` cannot send
otherwise (tail parts and counts, flag subsets, the call prefix); the handler refuses the rest with a rejection, as the old
reactor did. `staff.answered_*`: `outcome` 1 to 5, `reason` 0 to 18 (shifts) or 0 to 7 (records), `target` 0 to 3, `note_outcome`
0 to 4, `part` 0 to 2. Every value read by a fold or handler is still checked in code (D41).

## Tool rows

`staff_tool_table` (`declare_table`, tool rows only; the rows `staff_tool_rows`, count `STAFF_TOOLS`, ruling AT1) holds the 17
tools of the old `shifttool` (10) and `labour` (7) toolsets in that order, byte for byte; the index is the call ticket's tool
(`STAFF_TOOL_*`). `tool_rows_equal_golden` compares them with `tools/parity/golden/rows/shifts.txt` and `labour.txt`. The
families and actions are Front's table (T619a).

## `clock.wake`

`clock.wake` (`STAFF_CLOCK_WAKE` 16413, index 29) is appended after the last entry, so no kind listed before it moves;
`clock.tick` is now 16 bytes (`at_s`, `asked_s`), so its line and the head of `staff.lock` changed and the lock was
produced again with `tools/evlock.py write`. `tests/staff_wake_test.c` checks both against
`tests/staff_before_wake.lock`, this catalog's lock before the wake (`no_listed_kind_moves`,
`every_listing_lock_is_produced_again`). No module emits or folds the wake yet.

## Files

| File | Content |
|---|---|
| `staff_kinds.h` | kinds, counts, limits and the enumerations of reasons, commands, outcomes |
| `staff_catalog.h` | the layouts with their size assertions and the declarations |
| `staff_shift_requests.c`, `staff_contract_requests.c` | field rows and the nine request entries |
| `staff_shift_facts.c`, `staff_contract_facts.c` | field rows and the facts, the rejections and `staff.raise_refused` |
| `staff_answered_entries.c` | the three `answered` entries |
| `staff_catalog.c` | the entry list, the three listed libraries and the catalog |
| `staff_tools.h`, `staff_table.c` | the 17 tool rows and the table |
| `staff.lock` | produced by `python3 -I -B tools/evlock.py write systems/venue/staff/catalog` |
| `tests/staff_lock_test.c` | the layout and the lock through `lib/rt/evcat` |
| `tests/staff_catalog_test.c` | name, scope, kinds, libraries, borders, the lock's lines and head |
| `tests/staff_rows_test.c` | sizes, `staged_defaults_fit_one_tail`, the approval and planned tails, the call prefix |
| `tests/staff_edges_test.c` | every bounded field of every entry at its edges and one past |
| `tests/staff_values_test.c` | layout and value checks, the old ranges, `staff.raise_refused` |
| `tests/staff_table_test.c` | `tool_rows_equal_golden`, `declare_table_check` |
| `tests/staff_values_fuzz.c` | fuzz of `evcat_layout` and `evcat_values` on the 25 own entries against a model in standard C |
| `tests/staff_kit.c`, `tests/staff_kit_check.c` | the payload builders and the model of the tests |
