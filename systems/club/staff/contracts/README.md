# contracts: labour contracts, position roles and approved schedules

Keeps the labour contracts of the people who work shifts, which shift positions count as bar or door staff, and the
approved schedule of each month; computes labour findings and the staffing of a night from the recorded shifts, and
raises labour notifications on `CLUB_TICK`. The contract is `plan/wave4/labour.md` sections 3 and 4. Pure: no
allocation, no globals, no recursion, no I/O.

The module only reads shifts. It never creates, moves or edits a shift, and it never calls a register `ok` when a
fiscal device it cannot see was in use.

## Slice

| slice id | struct | bytes |
|---|---|---|
| `CONTRACTS_SLICE` (21) | `contracts_slice_t`: `contracts[64]` (72), `roles[32]` (8), `approvals[240]` (40), `approved_rows[8192]` (32), `staging[256]` (32), twelve u32 | 284,848 |

Contracts sit at `contract - 1`, roles at `position - 1`. Approvals are kept ascending by month; `approved_rows` holds
each approved month's rows in the same month order, so a month's rows start at the sum of `shifts` of the approvals
before it. The scalar tail is `staging_month`, `n_staged`, `n_contracts`, `n_approvals`, `n_approved_rows`,
`n_rejected`, `approvals_made` and five reserved u32.

## Commands and refusals

`contracts_react` (reads contracts, shifts, people) answers each command with at most one fact, in the refusal order of
the contract: `put` (`BAD_FIELD`, `BAD_DATE`, `UNKNOWN`, `FIXED`, `OVERLAP`, equal: nothing, `FULL`), `put_role`
(`BAD_FIELD`, `UNKNOWN`, same role: nothing), `put_planned` (`BAD_FIELD`, `BAD_DATE`, `UNKNOWN`, `STAGING`, `FULL`),
`approve` (`BAD_FIELD`, `BAD_DATE`, `STAGING`, `FULL`). A refusal carries the contract, position or month as received
and the person of the command (the first row's person for `put_planned`).

## Fold

Never fails. A fact it cannot apply (an id out of range, a staging that does not continue, an approval that does not
match the staging, no room) counts in `n_rejected`, as does every `contracts.rejected`. State facts applied twice give
the bytes of once: a `planned_set` whose rows are already staged and an `approved` equal to the held approval change
nothing. Removing a month's rows zeroes the freed tail, so a replay gives identical bytes.

## Computation

- **Shifts** are read only through `shifts_of_person`, four at a time on the stack (the frame limit is 512 bytes), in
  the order (start, position, slot, event). People are the person ids of the shift rows. When more than four shifts of
  one person run at one instant, the reader skips past that overlap; those shifts already break rule 2.
- **Night** of a shift: the night of its event's start. A shift with fixed times carries `SHIFTS_ROW_TIMES_FIXED`.
- **Minutes**: worked = length less the contract's break when longer than 6 h; night = the part in 22:00..06:00 local
  (from `eutime_local_to_utc`, so a clock-change night has 7 or 9 hours), at most the worked minutes; converted adds
  night / 7 rounded to the nearest minute when night is 240 or more.
- **Summarised time** is in force from `period_start_day`; before it, and without it, the reference period is the
  week.
- **Holidays**: the fixed days of КТ art. 154(1), the four Orthodox Easter days (Julian computus + 13), and for each
  fixed holiday on a weekend the next working day that is not a holiday or an earlier moved day.

## Findings (`contracts_findings`)

Ordered by night, person, rule, then event, position, slot and value; the first `cap` are written and `matched` is the
total. Shift findings (rules 1, 2, 7 to 11, 13) belong to the shift's night. Rules 3 and 4 are judged per person and
week (Monday 00:00 to Monday 00:00 local, shifts of the neighbouring weeks block rest) and carry the night, event,
position and slot of the week's last shift of a part-time or full-time contract. Rules 5 and 6 apply to contracts with
summarised time and are reported on the last day of the period (or of the contract, if it ends inside it). Month
findings carry the month's first day and person 0 for every month the range touches.

| rule | value |
|---|---|
| 1, 7, 9, 10, 11, 13 | worked minutes of the shift |
| 2 | minutes from the end of the previous shift (negative when they overlap) |
| 3 | longest rest of the week in minutes |
| 4 | converted minutes of the week |
| 5, 6 | converted minus norm |
| 8 | night minutes |
| 12, 15 | planned shifts of declared people in the month now |
| 14 | shifts of the approval |

## Decisions where the contract is silent

- `contracts_findings` has no clock. Rule 13 marks every shift in the range whose times are not fixed; callers drop
  nights from tonight on. The freeze of `shifts` fixes the times of every started event, so rule 13 sees only events
  that were never frozen.
- A shift on a day with no contract of kind 1..3: rule 11 when a civil contract covers it, rule 7 when the person has
  a kind 1..3 contract on another day, else rule 10. The owner's shifts get rule 13 only.
- Rule 8 checks `medical_day` 0, as written; rule 9 passes on the register day.
- Rules 5 and 6 need summarised time; without it the weekly limits of rule 4 apply. The norm counts the days of the
  period inside the contract; the converted minutes count the shifts whose night falls in the period under that
  contract.
- Rule 12 is raised only for a month with at least one planned shift of a declared person; rule 15 compares the
  shift count and the hash, not the minutes (a changed break is not a changed schedule).
- `people` is required by `contracts_findings` but not otherwise read.
- Coverage: an hour counts a person once whatever their number of shifts; declared staff-minutes are the worked
  minutes of declared people's shifts of that role whose event is on the night. With no declared bar minutes and bar
  receipts, `turnover_per_staff_hour_cents` is -1 and `TURNOVER` fails at the first bar hour with receipts. The door
  has no turnover rule. A device is outside the mirror of a register when its `mirror` is `NONE` and its
  `register_kind` is that register's sales register.
- `contracts_fingerprint` hashes in the order (start, person, position, slot), then event id for an exact tie.
- The watch raises with `amount_cents` 0, `night` the finding's night, the month's first day or the night.

## Layout

`src/contracts_module.c` types and wiring; `contracts_valid.c` field checks; `contracts_react*.c` the reactor;
`contracts_fold*.c` the fold; `contracts_select.c` the records; `contracts_civil.c`, `contracts_holiday.c`,
`contracts_time.c` dates, holidays and shift arithmetic; `contracts_hash.c` row order and FNV-1a; `contracts_reader.c`
the shift reader; `contracts_shift_rules.c`, `contracts_week.c`, `contracts_period_rules.c`, `contracts_month.c`,
`contracts_rules.c` the findings and the fingerprint; `contracts_coverage.c`, `contracts_cover.c` the staffing;
`contracts_watch.c` the watch. Tests run through `tests/cfx.*`, a hub with the calendar, people, shifts, sales, alerts
and contracts modules.
