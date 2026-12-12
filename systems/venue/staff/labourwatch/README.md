# staff.labourwatch

The labour watch of the `staff` subsystem of the `venue` system (`plan/wave5/port.md` section 4.5, the staff rows, D13, D38 to
D41, and the T613b row of section 11.2). On every `staff` tick it raises at most one labour notification through Front's
`notify`, in the order of the old watch (`systems/club/staff/contracts/src/contracts_watch.c`), and it keeps its own book of
what it raised: a forward with an answer from another system, shape C of `port.md` 4.1. All computations are `staff.contracts`'
selectors (T613a); this module only chooses and remembers.

| Part | Content |
|---|---|
| module name | `staff.labourwatch`; descriptor `labourwatch_module` (`src/labourwatch_glue.c`) |
| handles | `staff.clock_tick` (`STAFF_CLOCK_TICK`); the routed `rt.step_refused` (kind 0); `rt.started`; `notify.opened` and `notify.rejected` (slots 1, 2); the kinds that change what the watch reads (see "The wake") |
| emits | `notify.raise` (slot 0, at most one per tick); `staff.raise_refused` (at most one per refusal); `staff.clock_wake` (at most one per step) |
| slots | 0 `notify.raise`, 1 `notify.opened`, 2 `notify.rejected` (resolved through `venue.foreign`, T616a); 3 `calendar.event_set`, 4 `calendar.event_removed`, 5 `calendar.event_series_set` (bound by Venue to the `calendar` subsystem's kinds) |
| selector | `staff.labourwatch_raises` (`labourwatch_raises`, 42,008 bytes): folds own `notify.raise`, `notify.opened`, `notify.rejected`, own `staff.raise_refused`; `rt.started`, `staff.clock_tick` and own `staff.clock_wake` for `wake_s` |
| reads | `staff.labourwatch_raises`, `staff.contracts` (T613a), `staff.roster` (`shifts`), the system-scope `venue.calendar` and `venue.money` (T614a) |
| state | `labourwatch_state`, one selector; a scratch of one `labourwatch_raises` (the book after the step's own records, for the wake) |

The module is pure: no writable data, no I/O, no allocation, no recursion, and no call into another module but the selector
functions of `contracts` and `venue.money`. It holds no deadline (D39): it compares the tick's time with data (the local day,
nights, months), as the old watch did, and it posts its own wakes (P742, below).

## The wake (P742, `perf-ticks.md` K)

`labourwatch_need(world, time)` is the need of rules M2 to M9: none when a read is missing, the pending table is full, or the
time is outside the watched range; 60 seconds when the time is unknown; 1 when the watch would raise now
(`labourwatch_next_raise`, the same choice the tick makes); else the data time to the next local midnight or the next night
start (noon), at most 3,600 seconds. The probe is `labourwatch_clock_probe` on `staff.labourwatch_raises`, `wake_s`.

- A tick raises what is owed and posts the need of the book after that raise (the scratch copy with the raise folded).
- `rt.started` posts the need.
- `notify.opened`, `notify.rejected` and the refusal answer change the book: each posts the need of the book after its own
  fold (the scratch copy), only when it is below the pending wake (M9). A rejected raise is owed again and posts 1.
- Every other kind that changes a read the need takes (ruling BM1) is bound to a handler whose only emit is a wake of 1, and
  nothing when the pending wake is already 1: `staff.contract_set`, `role_set`, `approved`, `planned_set` (the contracts book);
  `staff.position_set`, `defaults_set`, `row_set`, `row_dropped`, `event_frozen` (the roster); `calendar.event_set`,
  `event_removed`, `event_series_set` (the calendar events the roster reads); `money.sales_night_figures` and
  `books.fiscal_device_set` (the nights and devices of `venue.money`). Refusal counts, notes, names, brands and series rows
  change nothing the watch reads and are not bound.

## The watch

A tick decides only when its time is known and between 1 and 4,294,967,295 seconds (the old `now_utc` check), every read is
there, the pending table has a free slot, and both `today` (the local day) and `tonight - 14` lie in 2000-01-01..2099-12-31
(`contracts_day_ok`). Offset 7,200 seconds, as `contracts`. Then, first that raises:

| Order | Kind | Rule | Subject (16 bytes) | `night` | Title |
|---|---|---|---|---|---|
| 1 | `LABOUR_FINDING` 0x0601 | the earliest (`contracts_finding_before`) blocking finding of the nights `tonight - 14` to `tonight - 1` (`contracts_walk_all` with `blocking_only`) whose pair is free | person (4 bytes LE), Monday of the finding's week (4 bytes LE), rule (1 byte), zeros | the finding's night | `Labour rule <rule> <YYYY-MM-DD>` |
| 2 | `SCHEDULE_UNAPPROVED` 0x0602 | from the 25th of the month, the next month has no approval (`contracts_approval_of`) and its pair is free | the next month's first day (4 bytes LE), zeros | that day | `Schedule <YYYY-MM> not approved` |
| 3 | `COVERAGE` 0x0603 | the oldest night of `tonight - 14` to `tonight - 1` whose pair is free, whose `venue.money` night exists and is final, and one of whose registers fails (`contracts_staff_night`, `contracts_judge`, `contracts_verdict_fails`) | the night (4 bytes LE), zeros | the night | `Staffing <YYYY-MM-DD>` |

`amount_cents` is 0. A pair (kind, subject) is free when it is neither raised nor pending.

## The book (shape C, D13, D40)

`labourwatch_raises` holds the raised pairs (2,048, Front's `NOTIFY_CAP`: every pair Front opened takes one of its
notifications), 32 pending raises `{seq, pair, used}` and four counts. A pair is kept whole, kind and 16-byte subject, so the
raised set is exactly what the old `notify_raised(kind, subject)` answered (for T617c). A subject is a labour pair only in the
form above (bytes 9 to 15 zero for a finding, 4 to 15 for a month or a night).

| Fold | Effect |
|---|---|
| own `notify.raise` | the pair pending with the record's `seq` (its slot again if already pending); no free slot counts `n_pending_full` |
| `notify.opened` | the pair raised, whether or not it was pending (the converter delivers opened notifications for old raises, port 7.2), and its pending slot freed; a full table counts `n_raised_full` |
| `notify.rejected` | the pending slot freed: the next tick raises again while the finding holds |
| own `staff.raise_refused` | the pending slot freed |

A labour kind with a subject outside the form counts `n_ignored`; any other kind is not this module's and is ignored. Counts
saturate. A routed `rt.step_refused` with `origin_seq` not 0, `origin_system` this system, and a pending raise of that `seq`
whose pair is a labour pair is answered by one own `staff.raise_refused {kind, subject}` and nothing else (D40); every other
refusal answers nothing. A refused tick step drops the raise and its fold, so the book is as before and the next tick raises
again (`a_refused_step_leaves_the_conversation_open`).

## Values read from state (ruling T1)

`n_raised` is read through `labourwatch_raised_count`, clamped to 2,048, before it bounds a scan or an append; the pending table
is scanned by its fixed size and a slot is taken when `used` is not 0, whatever the value; a pending pair is answered only when
it is a labour pair. The only arithmetic on a stored value is the append (`count + 1` with `count` below 2,048) and the
saturating counts.

## Old cases

| Old test (`contracts_watch_test.c`) | Here |
|---|---|
| all eight cases, names kept | `labourwatch_watch_test.c`. Where the old hub put the raise into the notify slice in the same step, the new test folds Front's `notify.opened` for what was raised (`bench_open_what_was_raised`) before the next tick; `cfx_final_up_to` is the night's `final` mark in `venue.money` |

## Decisions where the contract is silent

- Two required test names are above the 64-character limit and are shortened as T645c did:
  `a_rejected_raise_is_raised_again_at_a_later_tick_while_the_finding_holds` (72) is
  `a_rejected_raise_is_raised_again_later_while_the_finding_holds`, and T4's
  `a_reply_this_module_does_not_know_still_completes_the_conversation` (66) is
  `a_reply_it_does_not_know_still_completes_the_conversation`.
- The raised set is a table of whole pairs, not bitsets (a finding's subject has a person, a week and a rule).
- Nothing is raised while the 32 pending slots are full, as `payreq`.
- `venue.people` is not read: the findings no longer take it (T613a).

## Tests

| File | Covers |
|---|---|
| `tests/labourwatch_bench.c`, `_world.c`, `_out.c` | the kit: `shifts` and `contracts` with their folds only (their tick and request handlers removed), the module, a refuser on `notify.raise`, stand-ins for `venue.calendar` and `venue.money` (preset); the kit's need hook judges every step against `labourwatch_need`, with the BM1 kinds as cross kinds |
| `tests/labourwatch_direct.c` | the real module in a plan of Venue's five subsystem catalogs with `shifts`, `contracts`, the three shared modules and `venue.foreign`; handlers called with the plan's view and a sink that checks every record against its catalog entry and emit row |
| `tests/labourwatch_module_test.c` | wiring, slots, reads, emit rows, state layout |
| `tests/labourwatch_watch_test.c` | the old cases |
| `tests/labourwatch_raise_test.c` | shape C: one per tick, pending, rejected, the routed refusal (answered, forwards nothing, the book's `seq`, a second one, one never forwarded, another system), the refused step |
| `tests/labourwatch_reply_test.c` | T4 on `notify.opened` and `notify.rejected`, a full pending table |
| `tests/labourwatch_time_test.c` | data times (D11), the seconds and day ranges, a day of ticks, a converted seed |
| `tests/labourwatch_wake_test.c` | the need (next rule at most 3,600, noon, midnight, unknown time 60, a raise owed 1), the tick, `rt.started`, opened and rejected answers, a calendar and a contract change (BM1), the probe |
| `tests/labourwatch_stored_test.c` | T1, saturation, `refold_gives_the_same_state` |
| `tests/labourwatch_direct_test.c` | the fuzz world raised in the old order, the module against the model |
| `tests/labourwatch_fuzz.c` with `labourwatch_model*.c`, `labourwatch_fuzz_input.c`, `labourwatch_fuzz_world.c` | a fixed world (two short rests, three final nights, one not final, an approved month, a night in January 2000); a preset full raised or pending table at times, then up to 12 stored folds with extreme kinds, subjects and `seq`s, then a tick at an extreme or watched time, a routed refusal or one more fold, through the direct path against a plain C model; one input in 16 folds through a kit of the module's folds, `stored` on and off. The model re-implements the book and the choice; it takes the findings, the staffing and the verdicts from `contracts`' public selectors, never from this module |
