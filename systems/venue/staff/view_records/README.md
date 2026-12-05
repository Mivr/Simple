# staff.view_records

The view module of Venue's labour record tools (`plan/wave5/port.md` 4.1, 4.5 and the T613e row of 11.2; `host.md` 5.2 to 5.4
for its shape; D35, D43): it turns the one closing record `staff.answered_records` into the bytes a client gets, as one
`call.reply` of rows (`lib/view/rows`), with every reply text of the old `labourtool` that is not a report or a coverage
(`systems/club/staff/labourtool`: `labourtool_role.c`, `_contract.c`, `_approve.c`, `_export*.c`, `_text.c`, `_words.c`,
`_lines.c`, `_page.c`). `view_report` (T613d) answers `get_labour_report` and `get_staff_coverage`.

| Part | Content |
|---|---|
| module name | `staff.view_records`; descriptor `view_records_module` (`src/view_records_glue.c`) |
| handles | `staff.answered_records` (`STAFF_ANSWERED_RECORDS`, with its tail: the argument error text) |
| emits | `call.reply` (`STAFF_CALL_REPLY`), exactly one per answer, `conn` the answer's `call.ticket.conn` |
| reads | `staff.contracts`, `staff.roster`, `venue.calendar`, `venue.people` |
| state, selector | none; the module is pure |
| scratch | `view_records_scratch` (about 81 KB): 512 findings, the 704 shifts of one person with their order |

The tool is `call.ticket.tool`: `list_contracts` (10), `set_contract` (11), `set_role` (12), `approve_schedule` (15),
`export_schedule` (16). Any other tool is answered with the broken text (below). "Now" is the answer's admission time,
`head->time_us` in whole seconds; an unknown time (`INT64_MIN`) counts as the epoch.

## What the answer carries

`contracts` (T613a) emits the answers of `put`, `put_role` and `approve` as its README says. `ask_labour` (T613c) emits the
answers of the reads, of the argument errors and of the refusals it decides itself. The view reads:

| Field | list_contracts | set_contract | set_role | approve_schedule | export_schedule |
|---|---|---|---|---|---|
| `outcome` | `READ` | `CHANGED`, `UNCHANGED`, `REFUSED` | the same | `CHANGED`, `REFUSED` | `READ` |
| tail | with `BAD_ARGUMENTS` (any of the five tools) the error text of the ask, without a line end: written as a masked text (rule `ROWS_MASK_QUESTION`: each byte below 0x20 and 0x7F is a `?`) and `\n` | | | | |
| `contract` | | the number set or held | | | |
| `shifts` | | 1 when the contract is new; for a refusal `OVERLAP` the number of the contract in the way (0 when not named) | | the rows approved | |
| `month_day` | | for `OVERLAP` the first day the two contracts share | | the month (a first day) | the month (a first day) |
| `position`, `role` | | | the position and the role asked for | | |
| `minutes`, `late` | | | | the planned minutes, 1 when approved after the month started | |
| `part`, `offset` | | | | | 1 schedule or 2 hours; the offset of the page |
| `person` | | the person of the contract (`OVERLAP`: the person who has the other one) | | | |
| `reason` | | `STAFF_CONTRACT_REASON_*` of a refusal | the same | the same; **0 means a state refusal** the ask decided (see below) | |

### The refusals of `approve_schedule` with reason 0

`ask_labour` decides three refusals before it sends a request. It answers `REFUSED` with reason 0 and the month; the view finds
out which one holds from the state it reads (the same state the ask read, in the same step). For the rule findings the ask
also gives the count of blocking findings in `shifts` and of broken rules in `minutes`; the list does not fit an answer, so the
view recomputes both from state and the chain test pins that they agree:

1. blocking findings in the month (`contracts_findings` kept by `contracts_blocking`): text 528,
   `Refused: the schedule of <YYYY-MM> breaks <n> rule(s); nothing approved.` and one `- <RULE> <person> <when>` line each;
2. else no planned shift of a declared person (`contracts_fingerprint` counts 0): `Refused: <YYYY-MM> has no planned shift of a declared person; nothing approved.`;
3. else `Not approved: the shifts changed while approving; call again.` (as for reason `STAGING`, 7).

If the fingerprint cannot be computed the text is `Not approved: the change could not be recorded.`

## Texts

Every text is written as the old tool wrote it: the contract line (`Contract <n> | <person> | <kind> | <hours> a day |
<summarised> | <start> to <end> | register ... | medical ... | night worker | position <name> | break <n> min`), the
`Positions:` line, the heads (`Added contract`, `Changed contract`, `Unchanged.`, `Shifts of ... now count as ...`, `Approved the
schedule of ...`), the refusal frame (`Refused: <words>` and `; nothing <done>.` or, when the words hold a `;`, `. Nothing
<done>.`) and the closing line of a page. Names of people and positions are written as they are (`rows_text`), as `labourtool`
wrote them; only the argument error text goes through the masked cell (`user_texts_are_written_as_labourtool_wrote_them`).
A refusal is an error answer; so are argument errors and the broken text; the others are not.

The export is CSV with `;` as the separator; a name with `;`, `"`, a line feed or a carriage return is quoted with its quotes
doubled. The page is `24,000 - 128` bytes (`VIEW_RECORDS_TEXT_BUDGET`, `VIEW_RECORDS_NOT_SHOWN_RESERVE`): a row that brings the text
above 23,872 bytes is dropped (`rows_restore`) and so is every row after it; the closing line is `<n> more rows not shown; call
again with offset <offset + rows shown>.` The rows of the hours part and of the periods part share one count; the periods
header is written only when no row was dropped and the header line still fits (`the_budget_line_appears_at_the_old_place`:
`a_long_schedule_is_cut_before_the_budget_with_a_closing_line`, `a_schedule_that_fills_the_budget_exactly_is_shown_whole`).

What is broken: a `text_bytes` unlike the tail's length; a tool the view does not answer; an outcome a tool cannot give;
`BAD_ARGUMENTS` with no tail; a `set_contract` for a number the book does not hold; a `set_role` with a role above 2 or a
position outside 1 to 32; an `approve_schedule` or `export_schedule` for a month that is not a first day of 2000 to 2099, an
export part other than 1 or 2; a missing selector or scratch. These come only from a stored record (ruling T3); the reply is
still given so the call ends: `the labour tools are not available.` for `list_contracts`, `export_schedule` and every other
tool, `Not changed: the change could not be recorded.` for `set_contract` and `set_role`, `Not approved: the change could
not be recorded.` for `approve_schedule` (accepted differences 1 and 2 of `port.md` 6.4).

Values from state and from the answer are checked before use (T1, D41): days are clamped to 0 to 84,005 for text, times to the
same range in seconds, the counts of the contracts are read through `contracts_used`, offsets are compared as unsigned and the
differences of minutes are made in 64 bits.

## Decisions where the contract is silent

- **`approved_on`** (T613f). The old export wrote the local day of `decided_utc` in the last column of the schedule part.
  `staff_approval` has no time (D11); `contracts` keeps the local day of the approval's head time and the view reads it with
  `contracts_approved_on`. A day of 0 (an approval of unknown time) leaves the column empty, and the row ends with `;`.
- **The overlap text** names the other contract (`shifts`) and the first shared day (`month_day`); both producers fill them
  (`ask_labour` and the `contracts` handler, T613f). An overlap answer with `shifts` 0 reads
  `the change is not valid (reason 4)`.
- **A stored time outside 0 to 84,005 days** is clamped for the text (the old code printed the remainder of the raw value).
- The hours part walks the persons that have a declared contract in the month, in order, instead of every person of the roster;
  a person without a contract was never in the old rows.

## Files

| File | Content |
|---|---|
| `view_records.h` | shapes, keys, limits, the scratch type, the descriptor |
| `src/view_records_on.c` | the handler, the plan (which fill, broken or not) |
| `src/view_records_text.c`, `src/view_records_refuse.c` | dates, hours, names, the refusal words, the argument and broken replies |
| `src/view_records_contract.c`, `src/view_records_approve.c`, `src/view_records_when.c` | the contract line, the three tools, the findings |
| `src/view_records_export.c`, `src/view_records_hours.c`, `src/view_records_walk.c` | the page, the CSV, the three parts of the export, the shifts of a person |
| `src/view_records_glue.h`, `src/view_records_glue.c` | the glue of `runtime.md` 5.2: thunk, handler row, read rows, descriptor, emit function |
| `tests/view_records_bench*.c`, `.h` | the bench: the kit with `contracts` and `shifts` as owners, stand-ins for `venue.calendar` and `venue.people`, staged states, a direct harness |
| `tests/view_records_*_test.c` | list, contract, role, approve, export, page and budget, text, every byte of an argument error, broken, reply and descriptor |
| `tests/view_records_chain_test.c` | the chain (T613f): one kit with `contracts`, `shifts`, `ask_labour` and the view, a call stepped through the producer and the view, the old texts byte for byte (an overlap refused by the ask and by the handler, text 528, an approval and its export with `approved_on`) |
| `tests/view_records_model*.c`, `.h`, `tests/view_records_fuzz.c` | the model in standard C and the fuzz target (below) |

## Old cases not ported here

The argument cases (`labourtool_args_test`, `_contract_args_test`), the table cases and the context cases belong to
`ask_labour` and the catalog. The report and coverage cases are `view_report`'s. The replay cases are the converter's (T617a).

## The fuzz target

`view_records_fuzz` builds people, positions, a calendar, shift rows (extreme fields folded as stored records), contracts
(kinds, days and counts past the arrays), roles and approvals with extreme rows, then an answer with any tool, outcome,
reason, month, offset, part and a tail whose length may disagree. Three inputs in four call the handler directly; one in four
also goes through the kit. Every reply is compared byte for byte with `tests/view_records_model*.c`, a model in standard C
written from the old behaviour with its own text builder, its own paging and its own walk of the persons of the roster. The
model does not call the module under test; it reads the derived data of the other modules (`contracts_*`, `shifts_of_person`,
the selectors of `venue.people`), which `contracts` and `shifts` prove with their own tests and fuzz.
