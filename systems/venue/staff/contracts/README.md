# staff.contracts

The labour contracts of the `staff` subsystem of the `venue` system (`plan/wave5/port.md` section 4.5, the staff row, and the
T613a row of section 11.2). It keeps the labour contracts of the people who work shifts, the role (bar, door or none) of each
shift position and the approved schedule of each month; it decides the three requests that write them, and it holds the
computations that the labour tools and the labour watch need: findings by rule, the fingerprint of a month, the staffing of
a night, public holidays and the norm of a reference period. It replaces `systems/club/staff/contracts` except the watch
(`contracts_watch.c`), which is `labourwatch` (T613b).

| Part | Content |
|---|---|
| module name | `staff.contracts`; descriptor `contracts_module` (`src/contracts_glue.c`) |
| handles | `staff.contracts_put`, `staff.contracts_put_role`, `staff.contracts_approve` |
| emits | `staff.contracts_contract_set`, `staff.contracts_role_set`, `staff.contracts_planned_set` (at most 32 per step), `staff.contracts_approved`, `staff.contracts_rejected`, `staff.answered_records` |
| folds | the five facts above (not `answered_records`) into `staff.contracts` |
| selector | `staff.contracts`, one part `contracts_book` (281,824 bytes), state `contracts_state` |
| reads | `staff.contracts`, `staff.roster` (of `shifts`) and the system-scope `venue.people` |

The module is pure: no writable data, no I/O, no allocation, no recursion. It holds no conversation over ticks (an approval
is one request and one step, shape A of `port.md` 4.1), no deadline and no reply from another system, so rulings AE1, AE2, T3
and T4 have nothing to apply to. It reads the step's time only to decide whether an approval is late (a data time, D39).

## The book

64 contracts, 32 roles (by position), 240 approvals ascending by month with the local day each was approved on
(`approved_on`, T613f), 8,192 approved rows, a staging area of 256 rows and
seven counts (`staging_month`, `n_staged`, `n_contracts`, `n_approvals`, `n_rows`, `n_rejected`, `n_approvals_made`). A month's approved rows are kept in month order: they start at the sum of `shifts` of the approvals before.
The old slice held a 72-byte contract and a 40-byte approval with `decided_utc`; the catalog's records are 40 and 32 bytes
(`since`, `decided_utc` and the reserved tails left the payloads, D11).

| Fact | Effect | Counted in `n_rejected` |
|---|---|---|
| `contract_set` | the contract takes place `contract - 1` (a new one at the count plus one) | the same checks as the request (kind, hours, reference period, break, flags, reserved, days, person 0), an id of 0, above the count plus one or above 64 |
| `role_set` | the role of the position | position 0 or above 32, role above 2, reserved bytes |
| `planned_set` | a batch of at most 8 rows joins the staging; `index` 0 restarts it for the month | rows not 1 to 8 or not the tail, a month that is not a first day, `index` plus rows above 256, a row with no position, a time before 0, a length of 0 or above a day, a reserved field; a batch that does not continue the staging and is not already in it |
| `approved` | the staged rows replace the month's approved rows and the staging empties; the approval keeps the local day of its head time (0 for an unknown or non-positive time, D49); the same approval on the same day again changes nothing, on another day it is placed again | person 0, `late` above 1, a month that is not a first day, reserved bytes, a staging of another month or another count, no room (240 approvals, 8,192 rows) |
| `rejected` | `n_rejected` up | never |

Counts saturate. A value from a fact is checked before it indexes, sizes or counts anything (T1, D41): the row offset of a
month is a sum of stored `shifts`, and the selector reads a row only inside the array and below `n_rows`.

## Requests

Each request starts with the 32-byte `call_request`; a request whose call is outside its catalog ranges is dropped with no
answer (ruling AF2). Every other request ends with exactly one `staff.answered_records`, emitted last, which copies the call
whole. A refusal emits `staff.contracts_rejected` first (`subject`, `command` 1 put, 2 put_role, 3 approve, the reason and
the person).

| Request | Rules, in the order of the old reactor |
|---|---|
| `put` (contract, kind, reference months, person, days, hours, break, flags, position) | `BAD_FIELD` (kind 1 to 4, daily minutes by kind, reference months 0 to 4 with a first-of-month period start only for employed kinds, break at most 60, flags 0 or 1, reserved bytes), `BAD_DATE`, `UNKNOWN` (person not in `venue.people`, a contract number that is not held, a position that is not set), `FIXED` (the person of a held contract changes), `OVERLAP` (another employed or owner contract of the person shares a day), the same contract again: `UNCHANGED`, `FULL` (64 contracts and a new one). Else `contract_set` (the held number, or the count plus one) and `CHANGED` |
| `put_role` (position, role) | `BAD_FIELD` (role above 2, reserved bytes), `UNKNOWN` (position 0 or not set in `staff.roster`), the role held again: `UNCHANGED`. Else `role_set` and `CHANGED` |
| `approve` (month, fingerprint, minutes, late, rows) | `BAD_FIELD` (the person of the call is 0, the step's time is unknown or not above 0, `late` is not the step's local day against the month, a reserved byte, a tail that is not `row_count` rows, a row with no position, an end not after its start, a length above a day, a start before 0 or a reserved field), `FULL` (above 256 rows), `BAD_DATE` (a month that is not a first day), `UNKNOWN` (a person of a row not in `venue.people`), `STAGING` (no rows, `shifts` not the row count, a row not strictly after the one before it by start, person, position and slot, or an FNV-1a hash of the rows that is not `hash`), `FULL` (240 approvals, or no room among 8,192 rows). Else `planned_set` batches of at most 8 (`index` 0, 8, 16, ...), then `approved`, and `CHANGED` |

`approve_emits_planned_rows_then_approved`: the request carries the month's rows as its tail (supplied by `ask_labour` from the
shifts selector, decisions note of T610a), so the old `put_planned` command and the staging round trips are one step.
The fold of the batches and of `approved` is the old fold; the staging is only ever filled and emptied by these two facts.

### What `answered_records` carries (for `view_records`)

| Field | `put` | `put_role` | `approve` |
|---|---|---|---|
| `call` | the request's | the request's | the request's |
| `outcome` | `CHANGED`, `UNCHANGED`, `REFUSED` | the same | `CHANGED`, `REFUSED` |
| `reason` | the reason of a refusal, else 0 | the same | the same |
| `person` | the person of the contract | 0 | the approver (`call.ticket.person`) |
| `contract` | the number set or held, the number asked for when refused | 0 | 0 |
| `shifts` | 1 when the contract is new, else 0; for `OVERLAP` the number of the other contract | 0 | the rows approved |
| `position`, `role` | 0 | the position and its role (0 when the asked role is not 0 to 2) | 0 |
| `month_day` | 0; for `OVERLAP` the first day the two contracts share | 0 | the request's month |
| `minutes`, `late` | 0 | 0 | the request's minutes and `late` |
| every other field | 0 | 0 | 0 |

The view prints the contract line, the role line or the approval line from `staff.contracts` after the step, as the old tool did.

## Selectors (for `ask_labour`, `labourwatch`, `view_report`, `view_records`)

Pure functions over `const contracts_book *` and, where shifts are needed, a `contracts_world` (the book and the `shifts_reader`
of `shifts.h`: the roster and the calendar). A NULL pointer or NULL output gives nothing.

| Function | Old | Returns |
|---|---|---|
| `contracts_get`, `contracts_list`, `contracts_of`, `contracts_declared` | the same names | a contract by number, the list, the contract in force for a person on a day (an employed or owner contract before a civil one), whether it is employed or owner |
| `contracts_role_of`, `contracts_approval_of`, `contracts_approved_rows` | `contracts_role`, `contracts_approval`, `contracts_approved_rows` | the role of a position, the approval of a month, a page of its rows (`contracts_rows_page`) |
| `contracts_approved_on` | the local day of `decided_utc` | the local day a month was approved on, 0 when none is held or the time was unknown |
| `contracts_public_holiday`, `contracts_shift_minutes`, `contracts_norm_minutes`, `contracts_period` | the same names | holidays of КТ art. 154 with the moved days, worked, night and converted minutes of a shift, the norm of a period, the reference period of a day |
| `contracts_fingerprint` | the same | the count, minutes and FNV-1a hash of the declared shifts of a month |
| `contracts_findings` | the same | findings by rule in the order of the old module, the first `cap` and the total (`contracts_found`) |
| `contracts_walk_all`, `contracts_blocking`, `contracts_finding_before` | `contracts_walk` | the walk with a visitor that the watch uses (`contracts_walk`), the blocking rules, the finding order |
| `contracts_staff_night`, `contracts_judge`, `contracts_verdict_fails`, `contracts_coverage` | `contracts_staffing`, `contracts_judge`, `contracts_coverage` | the staffing of a night by hour, a register judged against the night figures, the coverage record of both registers |

The computations take the night figures and the fiscal devices from `venue.money` (`venue_money_money`) instead of the old sales
and fiscal slices; a missing copy (`NULL`) is refused, where the old function answered "every register incomplete" for a missing
fiscal slice (production never lacked it). The findings no longer take the people slice (the old code did not read it). Times
that overflow in a stored shift are clamped, a row of a schedule that starts before 0 is refused, and the arithmetic on stored
values is saturating or checked first.

## Decisions where the contract is silent

- `contracts_findings` takes a `contracts_world`, a `contracts_range` and a `contracts_found` because of the limit of four
  parameters; `contracts_pick` does the same for a person's shift window.
- `approve` refuses a step of unknown time as `BAD_FIELD` (the old command had `decided_utc <= 0`): the module decides nothing
  that needs a time it does not have.
- A repeated `approve` whose approval equals the held one emits its batches and `approved` again; the fold changes nothing and
  leaves the staging filled, as the old fold did; the next `index` 0 batch restarts it.
- The refusal for more than 256 rows is `FULL` as the old staging overflow was; the catalog's tail bound makes such a request
  unreachable through the runtime, so only a direct call reaches the check.

## T613f

`approved_on` cost 960 bytes of the book and fourteen code lines with the named overlap; they were paid for in
`src/contracts_valid.c` without a change of behaviour: the field checks of a contract and of its dates are one condition
each, the overlap test reads the two day bounds in two lines, and the call check joins its first three conditions. The
module is at 1,999 of 2,000 code lines. A re-approval on another day now counts in `n_approvals_made` (the old fold compared
`decided_utc` too).

## Files

| File | Content |
|---|---|
| `contracts.h` | types, limits, the descriptor and the selectors |
| `src/contracts_glue.h`, `src/contracts_glue.c` | the glue of runtime 5.2 (thunks, tables, descriptor, accessors, emits) and the internal declarations |
| `src/contracts_state.c`, `contracts_valid.c`, `contracts_emit.c` | the state selectors and the scene, the field checks, the answers |
| `src/contracts_put.c`, `contracts_approve.c` | the three handlers |
| `src/contracts_fold.c`, `contracts_fold_plan.c` | the five folds |
| `src/contracts_civil.c`, `contracts_holiday.c`, `contracts_time.c`, `contracts_hash.c` | dates, holidays, shift minutes, norms and periods, the row order and the hash |
| `src/contracts_reader.c`, `contracts_peek.c`, `contracts_rules.c`, `contracts_shift_rules.c`, `contracts_week.c`, `contracts_period_rules.c`, `contracts_month.c` | the shift reader, the findings and the fingerprint |
| `src/contracts_cover.c`, `contracts_coverage.c` | the staffing and the coverage |
| `tests/contracts_bench*.c`, `.h` | the bench on the kit (shifts, contracts, a stand-in `venue.calendar` and `venue.people`) with a direct path for requests the catalog refuses |
| `tests/contracts_*_test.c` | put, approve, approved_on, stage, capacity, replay, module, stored, time, week, findings, month, coverage |
| `tests/contracts_fuzz*.c` | the fuzz target: stored facts with extreme fields first, then requests, each checked against a plain-C model |
