# staff.ask_labour

The argument module of Venue's labour tools (`plan/wave5/port.md` 4.5, row T613c; `plan/wave5/host.md` 5.1 its shape,
5.4 its order). It handles tools 10 to 16 of `call.asked`, which `staff.ask_shifts` leaves to it. It reads the raw
arguments with `lib/view/args`, `lib/view/argday`, `lib/view/argnum` and `lib/view/argpick` in the order and with the
texts of the old `labourtool` (`systems/club/staff/labourtool`), looks up what the old tool looked up before it
submitted (the person by number or email, the position by name, the held contract, the overlapping contract, the
month's findings, fingerprint and rows), and turns the call into one typed request or one closing answer.

| Part | Content |
|---|---|
| module name | `staff.ask_labour`; descriptor `ask_labour_module` (`src/ask_labour_glue.c`) |
| handles | `call.asked` (`STAFF_CALL_ASKED`, with its tail: the arguments object) |
| emits | `staff.contracts_put`, `staff.contracts_put_role`, `staff.contracts_approve`, `staff.answered_report`, `staff.answered_records` (each at most 1, one record per call) |
| reads | `staff.contracts` (`contracts_get`, `contracts_declared`, `contracts_findings`, `contracts_blocking`, `contracts_fingerprint`), `staff.roster` (`shifts_event_of`, `shifts_view`, `shifts_position_by_name`), `venue.calendar` (through the shifts selectors), `venue.people` (`venue_people_exists`, `venue_people_by_email`) |
| state | none; scratch `ask_labour_scratch` (arena 262,144, text 4,096: 266,240 bytes); approve takes 512 findings, 256 rows and 16 shifts from the arena |
| tool index | `call.ticket.tool`: 10 list_contracts, 11 set_contract, 12 set_role, 13 get_labour_report, 14 get_staff_coverage, 15 approve_schedule, 16 export_schedule (`STAFF_TOOL_*`) |

## Order of checks

1. A `call.asked` whose fixed part is outside the ranges of the answers is dropped without an answer (ruling AQ1).
2. Tools 0 to 9 and 17 or more: nothing is emitted (the shift tools are `ask_shifts`'s).
3. No contracts, roster, calendar or people selector, no scratch or a smaller one, a tail not as long as
   `args_bytes`, or arguments that are not a JSON object: `{REFUSED, reason 0}` with the internal-failure text
   `the labour tools are not available.` as its tail (report for 13 and 14, records otherwise).
4. The unknown-key check, `unknown argument: <key>.` (`ARGS_ECHO_QUESTION`).
5. The arguments in `labourtool`'s order; the first failure is `{BAD_ARGUMENTS}` with the text in its tail and no
   newline.

| Tool | Order |
|---|---|
| list_contracts | no arguments |
| set_contract | `contract` (known); `person` (id or email); `kind`; `daily_hours`; `start_date`; `end_date` (`""` clears); `reference_months`; `period_start`; `break_minutes`; `register_date`, `medical_date` (`""` clears); `night_worker`; `position`; the required ones of an addition; merged with the held contract: hours, reference and period; the person of a contract cannot change; the first overlapping declared contract of the person |
| set_role | `position` (required, known); `role` (required: none, bar, door) |
| get_labour_report | `month`, `to_month`, `person`, `offset`; a month is needed (the step's local month by default); `to_month` not before `month`; at most four months |
| get_staff_coverage | `date`, `from_date`, `to_date`, `offset`; date or both of the range; the range in order and at most 31 nights |
| approve_schedule | `month` (required); blocking findings; the fingerprint; `no planned shift`; the rows (at most 256); rows against the fingerprint |
| export_schedule | `month` (required), `part` (required: schedule, hours), `offset` |

## Outputs

The fields the view (T613e) reads:

- list_contracts: `staff.answered_records {READ}`.
- get_labour_report: `staff.answered_report {READ, from_day = first day of month, to_day = last day of to_month,
  person (0 for the team), offset}`.
- get_staff_coverage: `staff.answered_report {READ, from_day, to_day, offset}`: one night is `{date, 0}`, a range
  `{from, to}`, the default `{0, 0}` (the view takes the last seven nights from the step).
- export_schedule: `staff.answered_records {READ, month_day, part 1 (schedule) or 2 (hours), offset}`.
- approve_schedule refused by blocking findings: `staff.answered_records {REFUSED, reason 0, month_day, shifts = the
  blocking findings, minutes = the rules they break}` without text; the view lists them.
- set_contract refused by an overlap (T613f): `staff.answered_records {REFUSED, reason OVERLAP, person = the person,
  contract = the number asked for (0 for an addition), shifts = the other contract, month_day = the first shared day}`
  without text, the same fields `contracts` gives when its handler refuses an overlap; the view writes the old text.
- set_contract: `staff.contracts_put` with the merged contract (`contract` 0 adds one).
- set_role: `staff.contracts_put_role {position, role}`.
- approve_schedule: `staff.contracts_approve {hash, month_day, shifts, minutes, row_count, late}` with the month's
  declared rows as its tail, sorted by start, person, position and slot, ties by the event's identity bytes as the
  fingerprint orders them; `late` is 1 when the step's local day is in or after the month. A person booked twice at
  the same start, position and slot gives tied rows, which the handler refuses (its rows must strictly increase).

Every request carries the `call.asked` fixed part whole. The answer to a request is the handler's (T613a).

## Files

| File | Content |
|---|---|
| `ask_labour.h` | the scratch type, the limits and the descriptor |
| `src/ask_labour_on.c` | the handler: envelope, scratch, tool and tail checks, the reader, the answers |
| `src/ask_labour_args.c`, `_text.c` | shared fields and texts |
| `src/ask_labour_contract.c`, `_merge.c` | set_contract's reading, merge and checks |
| `src/ask_labour_tools.c`, `_ranges.c` | list, set_contract, set_role, export; report and coverage |
| `src/ask_labour_approve.c`, `_rows.c` | approve and the month's rows |
| `src/ask_labour_glue.h`, `src/ask_labour_glue.c` | the glue of `runtime.md` 5.2 |
| `tests/ask_labour_bench.c`, `_seed.c`, `.h` | the bench: shifts and contracts on the kit, stand-ins of `venue.calendar` and `venue.people`, the old scene seeded by folding records, and a direct harness |
| `tests/ask_labour_args_test.c` | every case of the old `labourtool_args_test.c` with its text |
| `tests/ask_labour_contract_test.c`, `_approve_test.c`, `_read_test.c` | the contract, role, schedule and example calls; the read answers |
| `tests/ask_labour_call_test.c` | broken calls, dropped envelopes, silent tools, the call prefix, one record per call |
| `tests/ask_labour_stored_test.c` | stored extremes (T1) |
| `tests/ask_labour_model*.c`, `tests/ask_labour_fuzz*.c`, `.h` | up to 10 stored records with extreme fields folded first, then arbitrary fixed parts and tails, and structured arguments against a model of the old order, a quarter of `set_contract` calls aimed at a held contract of persons 2 and 3 to check the overlap fields; a quarter through the kit, the rest straight to the handler |

## Old cases not ported here

The texts of the old report, coverage, table, schedule export and contract rejection tests are the view's and the
handler's (T613a, T613e); where such a test makes a call, its arguments are ported as the request or the READ answer
they now give. `rejections_print_their_words`, `role_refusals_and_failures`, `a_failed_submit_*`,
`refusals_while_approving_print_their_words` forge handler rejections or failed submits: the handler answers now.
`an_approval_by_nobody_is_refused_by_the_reactor` sends the request (the handler refuses caller 0).

## Differences

- Arguments that are not a JSON object take the broken path; `arguments: give a JSON object.` is gone (host 4.9).
- The rule-findings refusal of approve_schedule is a REFUSED answer without text (the list does not fit 4,096 bytes).
- approve_schedule sends the rows in one request; at most 256 rows, more is refused with the store-full text.
- A step time outside 2000 to 2099 (or unknown) gives no default month: the report asks for `month`.
- Overlaps compare the stored contract numbers 1 to 64, as `labourtool` did.
- The overlap refusal is a REFUSED answer with fields (T613f), not argument text: the view writes the person's name as
  it is, as `labourtool` did (argument text is masked).
