# staff.view_report

The view module of Venue's two labour read tools, `get_labour_report` and `get_staff_coverage` (`plan/wave5/port.md` 4.1, 4.5 and
the T613d row of 11.2; D35, D43): it turns the closing record `staff.answered_report` into the bytes a client gets, as one
`call.reply` of rows (`lib/view/rows`), with every text of the old `labourtool` report and coverage
(`systems/club/staff/labourtool`, `labourtool_report*.c`, `labourtool_coverage*.c`, `labourtool_cover_text.c`,
`labourtool_findings.c`, `labourtool_sums.c`). The computations are `contracts`' (T613a): findings, fingerprint, staffing,
coverage, norms and periods; this module only reads them and prints.

| Part | Content |
|---|---|
| module name | `staff.view_report`; descriptor `view_report_module` (`src/view_report_glue.c`) |
| handles | `staff.answered_report` (`STAFF_ANSWERED_REPORT`, with its tail: the argument error text) |
| emits | `call.reply` (`STAFF_CALL_REPLY`), exactly one per answer, `conn` the answer's `call.ticket.conn` |
| reads | `staff.contracts` (`contracts_book`), `staff.roster` (`shifts_roster`), `venue.calendar`, `venue.people`, `venue.money` |
| state, selector | none; the module is pure |
| scratch | `view_report_scratch` (about 148 KB): 512 findings, one night's coverage, the fingerprint, 31 night marks and two buffers of 704 shifts of one person |

The tool is `call.ticket.tool` (`STAFF_TOOL_GET_LABOUR_REPORT` or `STAFF_TOOL_GET_STAFF_COVERAGE`, the two rows 13 and 14 of
`staff_tool_table`). "Now" is the answer's admission time, `head->time_us` in whole seconds, clamped to 1970 to 2199 (D11, 4.10); an
unknown time (`INT64_MIN`) counts as the epoch. "Today" is its local day and "tonight" its night. The module counts no deadline.

## What the answer carries (the reading of `staff.answered_report`)

The catalog gives names and ranges only; `ask_labour` (T613c) must send what this view reads.

| Field | `get_labour_report` | `get_staff_coverage` |
|---|---|---|
| `outcome` | `READ`, or `BAD_ARGUMENTS` | the same |
| tail | with `BAD_ARGUMENTS` the error text of the ask, without a line end: the view writes it as a masked text (tag 8, rule `ROWS_MASK_QUESTION`: each byte below 0x20 and 0x7F is a `?`, `labourtool_put_arg_name`) and adds `\n` | the same |
| `from_day`, `to_day` | the first day of the first month and the last day of the last month (`to_month` or `month`), at most four months, whole months inside 2000-01-01 to 2099-12-31; both 0 for "no month given": the month of today | `from_day` and `to_day` the range of `from_date` and `to_date` (to not before from, at most 31 nights, inside the same days); `to_day` 0 with `from_day` set: the `date` argument, one night in detail; both 0: the last seven nights before tonight |
| `person` | the person asked for (0: the whole team) | not used |
| `offset` | the page of lines to skip (0 to 8192) | the same, for a range |

A reply is broken when the tool is not one of the two, `text_bytes` is not the tail's length, the outcome is not `READ` or
`BAD_ARGUMENTS` (or `BAD_ARGUMENTS` has no tail), or the range does not hold: it says `the labour tools are not available.` as an
error, which was the old text for a tool that could not open its slices (accepted difference 2 of `port.md` 6.4). A missing
selector or scratch is broken the same way. These come only from a stored record (ruling T3); the reply is still given so the call
ends. A `venue.money` that is not read is not broken: no night counts (below).

## Texts

Every text of the old tools is written as it was: the report head, the schedule line per month, the person block (the week
lines with worked, night and converted time and the rest before the shift, the week total with the longest rest, the period lines
with the norm), the findings line, the not-declared lines, the coverage head, the night detail per register and hour, the
turnover line, the clock-change line and the range lines, failing nights first. Names of people, positions and fiscal device labels
are written as they are (`rows_text`), as `labourtool` wrote them; only the argument error text goes through the masked cell
(`user_texts_are_written_as_labourtool_wrote_them`). Counted nouns are singular for 1.

Budget: 24,000 bytes less 128 (`LABOURTOOL_NOT_SHOWN_RESERVE`): a line that brings the text above 23,872 bytes is dropped
(`rows_restore`), and so is every line after it; the closing line says how many lines are left and the offset to ask for. The
report pages every line after its head; the coverage range every night line after its head; one night's detail is not paged.

## Changed readings (the old text, the new one, why)

- **The schedule line has no date.** Old: `Schedule 2026-11: approved 2026-10-28 by Ana Petrova; unchanged since.` New:
  `Schedule 2026-11: approved by Ana Petrova; unchanged since.` The approval record of the catalog (`staff_approval`) has no
  `decided_utc` (D11, T610a), so the date cannot be printed. A parity case that approves a schedule and then reports it needs an
  accepted difference or a catalog field; reported to the lead.
- **A missing money copy counts no night.** Old: no fiscal slice, every register `incomplete` and the text `a fiscal device this system
  cannot see`. New: `contracts_coverage` refuses a missing copy (T613a), so the night reads `no receipts.` and a range does not count
  it. With a copy, an incomplete register names the unmirrored devices active that night by label; the old fallback text stays for
  an incomplete register that no device explains.
- **A person's shifts are fetched once.** The old code read three shifts at a time (`shifts_of_person` with 3); this view reads up
  to 704 of one person's shifts in one call and orders ties by position, slot and event as the old code did. A stored roster that
  holds more than 704 shifts of one person shows the first 704.

## Files

| File | Content |
|---|---|
| `view_report.h` | shapes, keys, limits, the scratch type, the descriptor |
| `src/view_report_on.c` | the handler, the plan (which fill, error or not), the ranges that must hold, the broken and error fills |
| `src/view_report_text.c`, `src/view_report_words.c`, `src/view_report_page.c` | dates, times, money, names, the rule and kind words, the budget paging |
| `src/view_report_shifts.c`, `src/view_report_week.c` | the declared people, a person's shifts in order, week totals, period sums |
| `src/view_report_report.c`, `src/view_report_person.c`, `src/view_report_findings.c` | the report: head, schedule lines, person blocks, findings, people without a contract |
| `src/view_report_coverage.c`, `src/view_report_cover_text.c` | coverage: one night, a range, registers, hours, devices |
| `src/view_report_glue.h`, `src/view_report_glue.c` | the glue of `runtime.md` 5.2: thunk, handler row, read rows, descriptor, emit function |
| `tests/view_report_bench*.c`, `.h` | the bench: the kit with `shifts` and `contracts` as owners, stand-ins for `venue.calendar`, `venue.people` and `venue.money`, a direct harness |
| `tests/view_report_*_test.c` | the ported cases of `labourtool_report_test`, `_coverage_test`, `_examples_test` (the report and coverage examples) and the approval lines of `_schedule_test`, the broken answers, the masked error text, the descriptor, the budget and the offsets |
| `tests/view_report_fuzz*.c`, `.h` | the fuzz target (below) |

## Old cases not ported here

The argument cases (`labourtool_args_test`), the table cases (`labourtool_table_test`: the catalog's rows, T610a), the contract
and role tool cases, the approval, export and schedule-export cases (`ask_labour`, `view_records`, `contracts`) belong to the other
tasks of the family. The coverage case `without_the_fiscal_records_every_register_is_incomplete` is
`without_the_money_copy_no_night_counts` (see the changed readings).

## The fuzz target

`view_report_fuzz` builds a world from the input (people with odd names, positions, roles, contracts, shifts, figures, devices and
an approval) and in one input in three overwrites the stored state with extreme values (counts past their arrays, days at both
ends of the range, `INT64_MIN` and `INT64_MAX` event times, 65,535 receipts, a device label length of 255), then an answer with any
tool, outcome, range, person, offset, a tail and a text length that may disagree. It checks, with a small model in standard C of the
rules above (it never calls the module under test and reads no other module): one `call.reply` is reserved and committed, it
renders, a masked error text is the tail masked, a broken answer says the broken text as an error, a valid read starts with the
head of its tool and is not an error, and the reply is byte for byte the same when the handler runs twice and when it runs through
the kit. There is no model of the whole text: the text is proven by the ported cases of the old tools.
