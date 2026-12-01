# Wave 4 contract: labour records (`contracts`, `labourtool`)

*2026-12-01 · T400-design · binds `systems/club/staff/contracts`, `systems/club/staff/labourtool`, T402-registry*

[wave4.md](../wave4.md) (sections 9 and 14, ruling 10 in particular) binds this file. Every example value is
invented; real names and contract details are in the private notes only. The legal statements are from public
sources (wave4.md 13) and are context for the design, not legal advice: the accountant, who runs the payroll,
confirms them (wave4 question 13).

## 1. Purpose and scope

`contracts` keeps the labour contracts of the people who work shifts (part-time, full-time), the owner's own record,
which shift positions count as bar or door staff, and the approval of each month's schedule. `labourtool` computes,
from the shifts the team records (`staff/shifts`, wave 2), the labour report per person and week, the staffing of
each night against its turnover, and the CSV of the named schedule and hours for the accountant.

Out of scope: payroll and pay slips (the accountant's); the Employment Register (the accountant files it; `clubd`
keeps the day of the entry); changing shifts (the shift tools do); any record that differs from the recorded shifts
(wave4 ruling 10: the software flags, it never rewrites who worked or when).

## 2. Words

- **Shift**: a row of `shifts` with a person, a position and a time (`shifts_view`, `start_utc`..`end_utc`). Its
  **night** is the night of its event. Times fixed by a person (`SHIFTS_ROW_TIMES_FIXED`) are the attendance; times
  from the defaults are the plan.
- **Declared person** on a day: a person with a contract of kind part-time, full-time or owner whose days include the
  day. **Not declared**: a person on a shift with no such contract that day.
- **Worked minutes** of a shift: its length, less `break_minutes` of the contract when the shift is longer than 6 h.
  **Night minutes**: the part between 22:00 and 06:00 local. **Converted minutes** under summarised time:
  worked + night × 1/7 when the shift has at least 240 night minutes (НРВПО art. 9а(4): night hours × 8/7), else
  worked.
- **Norm** of a reference period: working days (Monday to Friday, not a public holiday, inside the contract) ×
  `daily_minutes` (НРВПО art. 9б).
- **Week**: Monday 00:00 to Sunday 24:00 local (`eutime_week_monday`).

## 3. Event types and payloads

Type base `CLUB_BASE_STAFF` (0x0600); `shifts` uses 0x0600..0x0607 and 0x0640..0x0647. Version 1.

| id | name | kind | payload (bytes) | emitted by | consumed by |
|---|---|---|---|---|---|
| 0x0610 | `contracts.put` | command | `contracts_contract_t` (72) | `labourtool` | `contracts_react` |
| 0x0611 | `contracts.put_role` | command | `contracts_role_t` (8) | `labourtool` | `contracts_react` |
| 0x0612 | `contracts.approve` | command | `contracts_approval_t` (40) | `labourtool` | `contracts_react` |
| 0x0650 | `contracts.contract_set` | fact | `contracts_contract_t` | `contracts_react` | `contracts_fold` |
| 0x0651 | `contracts.role_set` | fact | `contracts_role_t` | `contracts_react` | `contracts_fold` |
| 0x0652 | `contracts.approved` | fact | `contracts_approval_t` | `contracts_react` | `contracts_fold` |
| 0x0653 | `contracts.rejected` | fact | `contracts_rejected_t` (16) | `contracts_react` | `contracts_fold` |
| 0x0B80 | `NOTIFY_RAISE` (notify's) | signal | wave 3 section 3 | `contracts_watch` | notify's reactor |

**`contracts_contract_t`** (72): `contract` u16 @0 (0 adds; the new id 1..64 in the fact), `kind` u8 @2
(`CONTRACTS_PART_TIME` 1, `FULL_TIME` 2, `OWNER` 3, `CIVIL` 4), `reference_months` u8 @3 (summarised working time:
1..4 months; 0 = none), `person` u32 @4, `start_day` i32 @8, `end_day` i32 @12 (0 = open), `daily_minutes` u16 @16
(part-time 60..479, full-time 480; 0 for owner and civil), `break_minutes` u8 @18 (0..60), `flags` u8 @19
(`CONTRACTS_NIGHT_WORKER` 1), `register_day` i32 @20 (the day of the Employment Register entry; 0 = not yet),
`medical_day` i32 @24 (the last medical check for night work; 0 none), `period_start_day` i32 @28 (a month's first
day: the first reference period starts here and periods follow every `reference_months`; 0 when
`reference_months` is 0), `position` u8 @32 (the shift position the contract is for; 0 any), `reserved` u8[39] @33.

**`contracts_role_t`** (8): `position` u8 @0 (a `shifts` position id), `role` u8 @1 (`CONTRACTS_ROLE_NONE` 0, `BAR`
1, `DOOR` 2), `reserved` u8[6] @2.

**`contracts_approval_t`** (40): `month_day` i32 @0, `person` u32 @4 (who approved), `decided_utc` i64 @8, `shifts`
u32 @16 (planned shifts of declared people in the month), `minutes` u32 @20 (their worked minutes), `hash` u64 @24
(FNV-1a 64 over the shifts sorted by (`start_utc`, person, position, slot), each as `start_utc` i64, `end_utc` i64,
person u32, position u8, slot u8, little-endian), `late` u8 @32 (1 when `decided_utc` is on or after the month's first
day, local), `reserved` u8[7] @33.

**`contracts_rejected_t`** (16): `id` u32 @0 (contract, position or month as received), `command` u16 @4, `reason` u8
@6, `reserved` u8 @7, `person` u32 @8, `reserved2` u32 @12.

`contracts_reject_t`: 1 `BAD_FIELD`, 2 `BAD_DATE`, 3 `UNKNOWN` (a person `people_exists` denies, a contract or
position not held), 4 `OVERLAP` (two contracts of one person of kinds 1..3 share a day), 5 `FIXED` (an update that
changes `person`), 6 `FULL` (64 contracts, 240 approvals).

## 4. `contracts`

### 4.1 Reactor `contracts_react` (reads `CONTRACTS_SLICE`, `SHIFTS_SLICE`, `CLUB_SLICE_PEOPLE`; at most 1 fact)

- **`put`**: `BAD_FIELD` (kind 1..4; `daily_minutes` by kind; `reference_months` > 4, or not 0 for owner and civil;
  `break_minutes` > 60; flags; `period_start_day` not a month's first day when `reference_months` > 0, or not 0
  otherwise; reserved); `BAD_DATE` (days out of range; `end_day` before `start_day`; `register_day` or `medical_day`
  out of range); `UNKNOWN` (person, contract, or a position other than 0 that `shifts_position` does not hold);
  `FIXED`; `OVERLAP`; equal to the held record: nothing; `FULL`; else `contracts.contract_set`.
- **`put_role`**: `BAD_FIELD` (role > 2, reserved); `UNKNOWN` (position); equal: nothing; else
  `contracts.role_set`.
- **`approve`**: `BAD_FIELD` (`person` 0, `decided_utc <= 0`, `late` not equal to its rule, reserved); `BAD_DATE`
  (`month_day` not a month's first day, or out of range); `FULL`; else `contracts.approved` (an approval of a month
  already approved is a new approval that replaces it; the earlier stays in the log).

### 4.2 Fold, slice

`contracts_fold`: `contract_set` writes record `contract - 1` (a new id appends); `role_set` writes `roles[position -
1]`; `approved` replaces or inserts the month's approval (ascending), keeping a count of approvals; `rejected` counts.
Idempotent; replay gives the same bytes.

`CONTRACTS_SLICE` (`CLUB_SLICE_STAFF + 1` = 21), 14,480 bytes: `contracts[64]` (4,608), `roles[SHIFTS_POSITIONS_CAP =
32]` of `contracts_role_t` (256), `approvals[240]` (9,600), counters (16). Five people work shifts today; 64 contracts
hold years of changes (a new contract per change of terms).

### 4.3 Public holidays

`contracts_public_holiday(day)`: КТ art. 154(1): 1 January, 3 March, 1 May, 6 May, 24 May, 6 September, 22
September, 24, 25 and 26 December, and Good Friday, Holy Saturday, Easter Sunday and Monday of the Orthodox Easter
(Julian computus, + 13 days for 1900..2099). Art. 154(2): a holiday other than the Easter days that falls on a
Saturday or Sunday makes the next working day that is not already a holiday a rest day (one per such holiday, in date
order). The government's yearly exchanged working days are not modelled (question 3). Tests check the public
holiday calendars of 2026 and 2027 as published (public dates, not private data).

### 4.4 Shift arithmetic

```c
typedef struct { int32_t worked, night, converted, reserved; } contracts_minutes_t;
bool contracts_shift_minutes(int64_t start_utc, int64_t end_utc, uint8_t break_minutes, contracts_minutes_t *out);
int32_t contracts_norm_minutes(const contracts_contract_t *contract, int32_t from_day, int32_t to_day);
bool contracts_period(const contracts_contract_t *contract, int32_t day, int32_t *from_day, int32_t *to_day);
```

Night windows use `eutime_local_to_utc` for 22:00 and 06:00 of each local day the shift touches (clock changes
included). A shift longer than 24 h or with `end_utc <= start_utc` gives false. `contracts_period`: the reference
period holding `day` (from `period_start_day`, every `reference_months`; without summarised time, the week).

### 4.5 Selectors

| function | returns | bad input |
|---|---|---|
| `contracts_get(slice, contract)`, `contracts_list(slice, out, cap)` | records | NULL / 0 |
| `contracts_of(slice, person, day)` | the contract of kind 1..3 covering the day, else the civil one, else NULL | NULL |
| `contracts_declared(slice, person, day)` | `contracts_of` gives kind 1..3 | false |
| `contracts_role(slice, position)` | the role, 0 when none | 0 |
| `contracts_approval(slice, month_day)` | the record or NULL | NULL |
| `contracts_fingerprint(slice, shifts, cal, month_day, out)` | the `shifts`, `minutes`, `hash` of 3 for the month as the shifts are now | false |
| `contracts_findings(slice, shifts, cal, people, from_day, to_day, out, cap, matched)` | findings of 4.6 for shifts of nights in the range, ordered by (night, person, rule) | 0 |
| `contracts_coverage(slice, shifts, cal, sales, night, out)` | `contracts_coverage_t` of 4.7 | false |

### 4.6 Findings (`contracts_rule_t`)

| # | rule | applies to | blocking | basis |
|---|---|---|---|---|
| 1 | `SHIFT_TOO_LONG`: worked > 720 min with summarised time; > `daily_minutes` without | part-time, full-time | yes | КТ art. 142(6); art. 138 |
| 2 | `REST_SHORT`: < 12 h from the end of one shift to the start of the next | part-time, full-time | yes | КТ art. 152 |
| 3 | `WEEKLY_REST_SHORT`: no 36 h without a shift (48 h without summarised time) inside a week, shifts of the neighbouring weeks counted | part-time, full-time | yes | КТ art. 153 |
| 4 | `WEEK_TOO_LONG`: converted > 56 h with summarised time; > 5 × `daily_minutes` without | part-time, full-time | yes | КТ art. 142(6) |
| 5 | `ABOVE_NORM`: converted minutes of a reference period > its norm (checked when the period has ended, and for an approval on the plan) | part-time, full-time | yes | НРВПО art. 9г; КТ art. 138(4) |
| 6 | `BELOW_NORM`: converted < norm at the end of the period (idle time to pay) | part-time, full-time | no | НРВПО art. 9в |
| 7 | `OUTSIDE_CONTRACT`: a shift on a day outside the contract | declared people | yes | - |
| 8 | `NO_MEDICAL`: a shift with night minutes by a person whose contract has no `medical_day` | part-time, full-time | yes | КТ art. 140а |
| 9 | `NOT_REGISTERED`: a shift on or before the `register_day`, or with `register_day` 0 | part-time, full-time | yes | КТ art. 62(3), 63 |
| 10 | `NOT_DECLARED`: a shift by a person with no contract of kind 1..3 that day | everyone else | no (shown; coverage counts without them) | КТ art. 414(3) |
| 11 | `CIVIL_ON_SHIFT`: a shift by a person whose only contract that day is civil | civil | no (shown) | - |
| 12 | `NOT_APPROVED` / `APPROVED_LATE` / `CHANGED_SINCE_APPROVAL`: the month's schedule | the month | no | НРВПО art. 9а |

`contracts_finding_t` (24): `night` i32, `person` u32, `rule` u8, reserved u8[3], `value` i32 (minutes, or the
count), `event_first` u32 (the first 4 bytes of the event id, for display), `position` u8, `slot` u8, reserved u16.

### 4.7 Coverage (wave4.md 9.3; constants the owner sets)

`CONTRACTS_LOAD_RECEIPTS_PER_HOUR` = 45, `CONTRACTS_TURNOVER_PER_HOUR_CENTS` = 30000. For a night: hours 0..23 (S4,
hour 0 = 12:00); for each register (bar, door) and hour with receipts, `staff` = declared people on a shift whose
position has that role and which covers at least 30 minutes of the hour. Rules: `PRESENCE` (staff ≥ 1), `LOAD` (staff
≥ ⌈receipts / 45⌉), `TURNOVER` (night bar turnover ÷ declared bar staff-hours ≤ 300.00 EUR). `contracts_coverage_t`
holds per register the 24 hours (receipts, cents, declared staff, not-declared staff), the first failing hour per
rule, the turnover per staff-hour, and `ok`. Not-declared staff is counted and shown, never used for the rules.
S4 holds only the receipts `clubd` mirrors (the Daisy tills through I-Cash). Hours whose sales were rung on a Datecs
device are invisible to these rules until a later wave mirrors Datecs receipts (wave4 question 14); `labour.coverage`
says "Datecs receipts not counted" for a night of a month in which a Datecs device of that register was active
(`fiscal_active`), so a reader does not take a quiet hour for a fact.

### 4.8 The watch `contracts_watch`

Reactor `contracts.watch`, rank domain, `in` {`CLUB_TICK`}, `reads` {`CONTRACTS_SLICE`, `SHIFTS_SLICE`,
`CLUB_SLICE_CALENDAR`, `SALES_SLICE`, `CLUB_SLICE_PEOPLE`, `NOTIFY_SLICE`}, `emits` {`NOTIFY_RAISE`}, `max_emit` 1.
With `today` and `tonight` from the tick, the first due and not yet raised:

1. A blocking finding (rules 1–5, 7–9) on a night from `tonight - 14` to `tonight - 1`: `NOTIFY_KIND_LABOUR_FINDING`,
   subject bytes 0..3 person, 4..7 the week's Monday, byte 8 the rule; title `Labour rule <rule> <YYYY-MM-DD>`.
2. From the 25th of a month, the next month without an approval: `NOTIFY_KIND_SCHEDULE_UNAPPROVED`, subject bytes
   0..3 the month; title `Schedule <YYYY-MM> not approved`.
3. A night from `tonight - 14` to `tonight - 1` that `sales_night_final` and whose coverage is not ok:
   `NOTIFY_KIND_COVERAGE`, subject bytes 0..3 the night; title `Staffing <YYYY-MM-DD>`.

### 4.9 Wiring (`contracts_module`)

Fold `contracts_fold`; reactors `contracts_react` (rank domain, `max_emit` 1) and `contracts.watch`.

## 5. `labourtool` (family `labour`)

### 5.1 Common rules

As books.md 7.1. Toolset name `labour`. Slices: `CONTRACTS_SLICE`, `SHIFTS_SLICE`, `CLUB_SLICE_CALENDAR`,
`SALES_SLICE`, `CLUB_SLICE_PEOPLE`, and `FISCAL_SLICE` when present (only for the "Datecs receipts not counted"
note; absent, no note). Missing: `the labour tools are not available.`. People by name and id. Hours as
`H:MM`. Extra argument errors: `person: give a person id or name from people.`, `kind: give part_time, full_time, owner
or civil.`, `role: give bar, door or none.`, `daily_hours: give hours from 1 to 8 in quarter hours.`,
`reference_months: give 0 to 4.`, `part: give schedule or hours.`. A range is at most 4 months (`report`) or 31 nights
(`coverage`).

### 5.2 `list_contracts` (action `contracts`)

Title `List labour contracts`. Read-only. Description (exact):

> Lists the labour contracts and the owner's own record: person, kind (part_time, full_time, owner, civil), daily
> hours, summarised working time and its reference period, start and end, the Employment Register entry day, the
> night-work medical check, and which shift positions count as bar or door staff. Reads only.

Output: `Contracts: <n>.` then `Contract <id> | <person> (<pid>) | <kind> | <h:mm> a day | summarised <n> months
from <YYYY-MM>|no summarised time | <start> to <end|open> | register <date|not yet> | medical <date|none>[ | night
worker]`, then `Positions: bar <names>; door <names>; others not counted.`

### 5.3 `set_contract` (action `set_contract`)

Title `Add or change a labour contract`. Flags 0. Description (exact):

> Records a person's labour contract as signed, or the owner's own record: person, kind (part_time, full_time,
> owner, civil), daily_hours (part-time: for example 4), start_date, and optionally end_date, reference_months
> (summarised working time, 1 to 4) with period_start (YYYY-MM), break_minutes (deducted from shifts over 6 hours),
> register_date (the Employment Register entry), medical_date (night work check) and night_worker. Give contract to
> change one; the person cannot change. Two employment or owner records of one person cannot overlap. This records
> what was signed; it does not file anything. The change is immediate.

### 5.4 `set_role` (action `set_role`)

Title `Count a shift position as bar or door staff`. Flags `MCP_TOOL_IDEMPOTENT`. Description: `Sets whether shifts of
a staff position count as bar staff, door staff or neither for the staffing of a night. The change is immediate.`
Schema: `position` (name or id), `role`.

### 5.5 `get_labour_report` (action `report`)

Title `Show the labour report`. Read-only. Description (exact):

> For a month (default the current one) or a range of at most four months, and optionally one person: per declared
> person and week, each shift with start, end, worked hours, night hours and converted hours, the rest before it, and
> the week's totals; per reference period the norm, the hours worked and the difference (idle time or excess); every
> labour finding with the rule it breaks; the schedule approval of each month; and, apart, the shifts by people
> without a labour contract (not declared), which the staffing rule does not count. Built only from the recorded
> shifts. Reads only.

Example (invented), `{"month":"2026-11","person":"Bar A"}`:

```
Labour report 2026-11, Bar A (12): part_time 4:00 a day, summarised 1 month from 2026-11.
Schedule 2026-11: approved 2026-10-28 by Owner; unchanged since.
Week 2026-11-02:
  Fri 2026-11-06 22:00-06:00 | worked 7:30 | night 7:30 | converted 8:34 | rest before 72:00
  Sat 2026-11-07 22:00-06:00 | worked 7:30 | night 7:30 | converted 8:34 | rest before 16:00
  week: 15:00 worked, 17:08 converted; longest rest 64:00
...
Period 2026-11-01 to 2026-11-30: norm 80:00 (20 working days x 4:00), converted 77:08, below the norm by 2:52 (idle time).
Findings: none.
Not declared in 2026-11 (shifts by people without a labour contract): 6 shifts, 41:30 worked; nights 2026-11-06, 2026-11-07, 2026-11-13, 2026-11-14, 2026-11-20, 2026-11-21.
```

### 5.6 `get_staff_coverage` (action `coverage`)

Title `Compare staffing with turnover`. Read-only. Description (exact):

> For one night (date) or a range of at most 31 nights: the bar and door turnover and receipts per hour, the
> declared staff on shift per hour (people with a labour contract, and the owner), the people on shift without a
> contract shown apart and not counted, and the staffing rule: at least one declared person in every hour with
> receipts, one declared person per 45 receipts in an hour, and at most 300.00 EUR of bar turnover per declared
> staff-hour. Nights that fail are listed first, with the hour and rule. Reads only.

Example (invented), `{"date":"2026-11-07"}`:

```
Night 2026-11-07 (Saturday): bar 1840.00 EUR in 212 receipts, door 960.00 EUR in 96 receipts. Fails: load at 01:00.
Bar  | 22:00 18 rc 140.00 | 1 declared | ok
Bar  | 23:00 39 rc 310.50 | 1 declared | ok
Bar  | 00:00 44 rc 402.00 | 1 declared | ok
Bar  | 01:00 52 rc 455.50 | 1 declared, 1 not declared | load: needs 2 declared
...
Bar turnover per declared staff-hour: 245.33 EUR (7:30 declared hours): ok.
Door | 22:00..03:00 | 1 declared each hour | ok
```

### 5.7 `approve_schedule` (action `approve_schedule`)

Title `Approve a month's schedule`. Flags 0. Description (exact):

> Approves the named schedule of a month as the shifts of declared people now stand (normally before the month
> starts, as summarised working time requires), recording who approved it, when, and a fingerprint so later changes
> show. Refused while the planned shifts break a blocking rule (shift length, rest, weekly hours, the norm,
> contract days, medical check, register entry); the answer lists them. Show the schedule to the staff after
> approving. The change is immediate.

Steps: compute findings for the month on the shifts as they stand; refuse (`Refused: the schedule of 2026-12 breaks
3 rules; nothing approved.` then the findings) when any is blocking; else submit `contracts.approve` with
`contracts_fingerprint` and `late`. Output `Approved the schedule of <YYYY-MM>: <n> shifts, <h:mm> planned.` and a
line `Approved after the month started.` when late.

### 5.8 `export_schedule` (action `export`)

Title `Export the schedule and hours`. Read-only. Description (exact):

> For the accountant's package and for an inspection: the named schedule (part schedule) or the worked hours (part
> hours) of a month for declared people only, as CSV (UTF-8, ';' separated, dates YYYY-MM-DD). Hours include night
> hours and converted hours per person and the reference-period totals. People without a labour contract are not in
> it: it is the record of the employment contracts. Reads only.

Columns: `schedule`: `person;contract;date;start;end;position;worked;night;converted`; `hours`:
`person;contract;period_from;period_to;norm;worked;night;converted;difference;findings`. Paging with `offset` (rows).

## 6. Tests the implementers write

**contracts**: layouts; each rejection; overlap at the edges (end day = next start day − 1 accepted, equal refused);
holidays of 2026 and 2027 against the published lists, holidays on weekends moved; `contracts_shift_minutes` across
midnight, across a clock change, with breaks, with 239 and 240 night minutes; the norm with holidays and a contract
starting mid-period; every rule of 4.6 with one passing and one failing case; coverage with half-hour shift edges, a
not-declared person, a register without receipts; the watch's three raises once each, at most one per tick; replay;
through `hub` with `shifts_module`, `cal_module`, `sales_module`.

**labourtool**: examples byte for byte; argument errors; `approve_schedule` refusal and success, `late`; the report's
not-declared section; export CSV of both parts and that no not-declared person appears in it; a `c_fuzz` target.

## 7. Implementation tasks

| task | paths | depends on |
|---|---|---|
| T403-contracts | `systems/club/staff/contracts/**` | T401-caps, T401-eutime, T400-sales (S4), T402-alerts, `shifts`, `cal`, `people` |
| T403-labourtool | `systems/club/staff/labourtool/**` | T403-contracts |

## 8. Open questions

1. **Summarised working time for the barmen** (wave4 question 13). *Recommendation:* a 1-month reference period
   starting on the 1st; the report and the approval then work month by month, like the books.
2. **Breaks.** Is a 30-minute meal break deducted from bar shifts? *Recommendation:* `break_minutes` 30 for shifts over
   6 h, as the internal rules say; the accountant confirms.
3. **Exchanged working days** decreed each year (a Saturday worked for a bridge day off). *Recommendation:* add a small
   table to `contracts` when the first one affects a norm; until then the report states "government day exchanges are
   not counted".
4. **The owner on shift.** The owner counts as declared staff for coverage (`OWNER` record). *Recommendation:* keep,
   and the accountant confirms the owner's insurance covers the work.
5. **Civil contracts** (for example performers). *Recommendation:* shown apart and not counted for the bar or door
   rule; a barman needs an employment contract.
