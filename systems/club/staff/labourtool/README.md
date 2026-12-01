# labourtool: the `labour` tool family

Contracts, roles, the labour report, staffing coverage, schedule approval and the schedule export, built only from
the shifts as recorded. No action creates, moves or edits a shift; the only commands it submits are the four of
`contracts` (`put`, `put_role`, `put_planned`, `approve`). The contract is `plan/wave4/labour.md` section 5.

## Tools (index = `CLUB_CALLED.tool`)

| # | tool | action | answers |
|---|---|---|---|
| 0 | `list_contracts` | `contracts` | `Contracts: <n>.`, line K per contract, line P |
| 1 | `set_contract` | `set_contract` | `Added contract`, `Changed contract`, `Unchanged.` then line K |
| 2 | `set_role` | `set_role` | role set, cleared or unchanged, then line P |
| 3 | `get_labour_report` | `report` | head, schedule per month, person blocks (weeks, periods, findings), not declared |
| 4 | `get_staff_coverage` | `coverage` | one night in detail, or a range of at most 31 nights (failing first) |
| 5 | `approve_schedule` | `approve_schedule` | stages the month's rows two per `put_planned`, then `approve` |
| 6 | `export_schedule` | `export` | CSV: `schedule` (approved rows) or `hours` (recorded shifts, then periods) |

Slices: `CONTRACTS_SLICE`, `SHIFTS_SLICE`, `CLUB_SLICE_PEOPLE` are required (`the labour tools are not
available.`); `CLUB_SLICE_CALENDAR`, `SALES_SLICE` and `FISCAL_SLICE` are read when present (no calendar: no shifts;
no sales: no receipts; no fiscal slice: every register `incomplete`).

## Limits

The whole answer stays within 24,000 bytes: the report pages its lines after the first, coverage its nights, the
export its data rows (`offset`, `<k> more [rows ]not shown; call again with offset <n>.`). The context holds one
`contracts_coverage_t`, 512 findings and 256 schedule rows; a month with more than 256 planned rows of declared
people is refused with the `FULL` words. Shifts are read through `shifts_of_person`, three at a time, in the order
(start, position, slot, event); every stack frame stays under 512 bytes.

## Decisions where the contract is silent

- Rule 13 is shown only for nights before tonight; rules 5 and 6 only for periods that ended before today (the
  report and the export's `findings` column). `approve_schedule` judges every blocking finding of the month,
  including rule 5 on the plan.
- `approve_schedule` counts distinct rules in `breaks <n> rule[s]` and lists every blocking finding; a period finding
  reads `- <RULE> <person> period <from> to <to> (rule <n>)`. The rows are those of declared people whose night is
  in the month, sorted (start, person, position, slot); a count that differs from `contracts_fingerprint` answers
  `Not approved: the shifts changed while approving; call again.`.
- Report with `person`: its `Findings:` line also holds the month findings (rules 12, 14, 15, printed
  `<RULE> <YYYY-MM> (rule <n>)`); without `person` the schedule lines carry them. The head names the latest kind
  1..3 contract of the person overlapping the range (`no daily hours` for the owner). Counted nouns are singular
  for 1 (`1 declared person`, `1 receipt`, `1 shift`).
- Rest before a shift is measured from the end of the person's previous recorded shift, however old. Week totals
  sum the declared shifts whose night falls in that week, also outside the range; the longest rest counts the
  neighbouring weeks' shifts, as rule 3 does.
- Periods (report and export) are shown for part-time and full-time contracts with summarised time; `<from>` and
  `<to>` are the whole reference period and `<d>` is norm ÷ daily minutes.
- `set_contract`: a person id must be held by `people`; changing `kind` to owner or civil without `daily_hours` or
  `reference_months` clears them, and `reference_months` 0 without `period_start` clears the period start, so a
  change can always be made valid. Integer and email persons only (`"12"` as text is refused).
- Coverage: a register that both fails and is incomplete reads `fails`; an incomplete register names the unmirrored
  devices active that night, or `a fiscal device this system cannot see` without the fiscal slice; a bar night with
  receipts and no declared bar minutes prints `none (0:00 declared hours): above 300.00 EUR.`; the range counts a
  night `incomplete` only when it does not fail.
- Export: `date` is the night of the shift (for approved rows, `eutime_night` of the start); `contract` is the
  contract covering that night (empty when none).

## Layout

`src/labourtool_toolset.c` the table, descriptions and schemas; `labourtool_serve.c` the slices and the call;
`labourtool_args.c`, `labourtool_contract_args.c` arguments; `labourtool_text.c`, `labourtool_page.c`,
`labourtool_words.c`, `labourtool_lines.c` texts, paging, refusals and lines K and P; `labourtool_submit.c` commands
and facts; `labourtool_shifts.c` the shift reader; `labourtool_contract.c`, `labourtool_role.c` the writing tools;
`labourtool_report*.c`, `labourtool_findings.c`, `labourtool_sums.c` the report; `labourtool_coverage*.c`,
`labourtool_cover_text.c` coverage; `labourtool_approve.c`; `labourtool_export*.c`. Tests run through `tests/ltfx.*`,
a hub with the calendar, people, shifts, sales, alerts and contracts modules and a folded fiscal slice;
`labourtool_fuzz` calls every tool with mutated arguments.
