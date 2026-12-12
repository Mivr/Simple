# Wave 5: accepted differences and unreachable texts of the parity proof

Created by T608b (`tools/parity/cases/reservations`). One line per accepted entry of `tools/parity/accepted/<family>.txt`
(`plan/wave5/port.md` 6.4): the case, the place (a transcript step, or `dump` with the selector and the line of that dump),
the reason, and the initials of the lead with the date of the commit that wrote the entry. The lead countersigns at merge.
Every other T608b case passes with no entry. Other families add their lines below their own heading.

## reservations

Entries of `tools/parity/accepted/reservations.txt` (a case id is the case file's name, dashes for underscores, then the seed
it runs from). Difference kinds: D10 (T604b, decisions.md "Notes from T604b"): texts that do not fit refuse before any change,
where the old tool sent them after the request and the tick failed the change; and a `last_change` at 4,294,967,295 refuses
`CHANGES_FULL` where the old code wrapped to change 0, which its fold never stores.

| Case | Place | Reason | Initials, date |
|---|---|---|---|
| `texts-do-not-fit-pool` | step 1 | D10: a 1,024-byte note does not fit the full text pool. Both sides answer `Refused: the notes could not be stored (code 3); ...`, but the old reservation block shows the waiting change whose text was lost (its `notes: -`, one more change in the history), the new side stored nothing | lead 2026-12-03 |
| `texts-do-not-fit-pool` | step 2 | D10: `get` after it: the old history holds the change, which the tick has failed as `texts incomplete` (one more line, a count of 14 changes against 13) | lead 2026-12-03 |
| `texts-do-not-fit-pool` | step 4 | D10: the next update is change 257 on the old side (the lost change took 256) and 256 on the new side | lead 2026-12-03 |
| `texts-do-not-fit-pool` | step 5 | D10: `get` after it: the same change number in the history | lead 2026-12-03 |
| `texts-do-not-fit-pool` | dump, `reservations.change` | D10: the last change entry carries number 257 against 256 (the old list was full, forgot its failed change and went on) | lead 2026-12-03 |
| `texts-do-not-fit-pool` | dump, `reservations.counts` | D10: `last_change` 257 against 256 | lead 2026-12-03 |
| `last-change-at-the-top-top` | step 1 | D10: an update with `last_change` at the top is accepted by the old code (change 0, never stored) and refused `too many changes are waiting` by the new | lead 2026-12-03 |
| `last-change-at-the-top-top` | step 4 | D10: a cancel: the old code stores its reason against change 0 and refuses it as `the reason could not be stored (code 11)`; the new side refuses the change itself | lead 2026-12-03 |
| `last-change-at-the-top-top` | step 5 | D10: a booking, the same: `the guest name could not be stored (code 11)` against `too many changes are waiting` | lead 2026-12-03 |
| `last-change-at-the-top-top` | dump, `reservations.counts` | D10: `rejected` 2 against 3 (the new side counts the refusal of step 1 as a rejection; the old code accepted it) | lead 2026-12-03 |

The seed of `last-change-at-the-top-top` is the typical seed with one stored `requested` fact for change 4,294,967,295
(`cases_seed_top`), which is the only way to reach that number: 2^32 changes cannot be made through the tools.

## Texts of `port.md` 6.3 that no end-to-end case reaches in phase 3

Each is proved by module tests that feed the state or the answer directly (T604c and T604d), and has no line in the accepted file.

| Row | Text | Why no case reaches it |
|---|---|---|
| 480 | `Refused: no room left for texts.` | the old tool and the new view print it only for a `TEXTS_FULL` refusal without a text field; both sides always name the field (`the notes could not be stored (code 3); ...`), so a full pool is reached end to end with the text of the field, not with this one (case `texts-do-not-fit-pool`) |
| 481 | `Refused: no such reservation.` | the tool checks that the reservation exists before the request and the call is the only writer, so the module never refuses `UNKNOWN` for a reservation the tool just found; a booking the website refused needs Outside, which phase 3 has not |
| 496 | `Refused: the change is not valid (code <n>).` | every reason the tools can produce has its own line; the text appears only for a reason the table does not know, which only a stored record can carry (ruling T1) |
| 20 | `<name>: 1 to <max> bytes` | reached: case `argument-checks` (`table`, `reason`, `guest_name`) |
| 527 | `Refused: the reservation store is full.` | reached: case `store-full` (the 49th booking from the full seed) |

The old tool's `the reservations are not available` (not reachable in production) and the new view's two fallback texts
(`the reservations are not available`, `the change could not be recorded`: accepted differences 1 and 2 of 6.4, only for a
stored answer that makes no sense) are unreachable end to end for the same reason as 496: only a stored record produces them.

### Old `resvtool` tests settled by a note (ruling BB1)

Each has a `# resvtool_<suite>/<name> unreachable <reason>` note in `cases/blocks/resvtool_blocks.case` of `tools/parity/cases/reservations`,
which `reservations_coverage_test` checks. Seven old names; no accepted entry. Three more settle by a case block for the strings the
runtime can reach (`two_queued_changes_show_together_and_settle_in_order`, `history_names_who_asked_when_and_each_outcome`,
`cyrillic_notes_in_several_parts_round_trip`): their remaining strings (a change applied or failed by the website, a record in sync after it)
need Outside's answer, which phase 3 has not.

| Old test | Reason | Initials, date |
|---|---|---|
| `resvtool_list/a_busy_night_is_cut_under_the_budget_and_continues_by_offset` | needs a night of eight events with sixty reservations each; the seed has at most two events a night and no tool makes events (paging by offset is case `paging-and-seed-records-full`) | lead 2026-12-03 |
| `resvtool_book/an_applied_booking_is_in_sync_and_a_refused_one_is_not_booked` | the website's answer (applied or refused) comes from Outside | lead 2026-12-03 |
| `resvtool_cancel/an_applied_cancellation_can_be_reinstated` | the website's answer comes from Outside | lead 2026-12-03 |
| `resvtool_update/an_applied_update_is_in_sync_and_a_failed_one_is_marked` | the website's answer comes from Outside | lead 2026-12-03 |
| `resvtool_submit/a_refused_text_part_names_the_field_and_the_code` | after D10 the new side refuses before any change, so the record block of the reply differs from the old one (accepted entries of `texts-do-not-fit-pool`); the first line is equal | lead 2026-12-03 |
| `resvtool_submit/a_request_that_cannot_be_submitted_is_not_recorded` | a failing log write is accepted difference 1 of 6.4; no scripted case makes the host's write fail | lead 2026-12-03 |
| `resvtool_args/missing_slices_and_bind_problems_are_reported` | the test calls the toolset's `bind` and an app with a missing slice, which the new runtime cannot have | lead 2026-12-03 |

## people (T608a: `tools/parity/cases/people`, its README)

No accepted entry. Unreachable end to end (the module tests of T603a to T603c hold them):

| Item | Reason | Initials, date |
|---|---|---|
| 6.3 rows 498, 504 and 518 (`peopletool_refusal`) | the old test scripts a reactor that gives a refusal the real module never gives (`the change was not understood`, an unknown reason, an add or a change answered with no fact); end to end the module cannot be made to answer so | lead 2026-12-03 |
| `no_context_is_not_available`, `bind_*`, `missing_text_or_error_flag_fails_the_call`, `a_text_buffer_that_overflows_fails_the_call` | the old tests call the tool function directly | lead 2026-12-03 |
| `a_command_that_cannot_be_logged_is_a_tool_error` (the full-log case) | fills the old log; accepted difference 1 of 6.4 | lead 2026-12-03 |

## books (T652f: `tools/parity/cases/books`, its README)

Entries of `tools/parity/accepted/books.txt` (ruling CL).

| Case | Place | Reason | Initials, date |
|---|---|---|---|
| `close-refused-empty` | dump, `monthend.counts` | CL: the old tool refused the close before submitting (nothing stored); the new `ask_close` submits and the month-end module refuses and stores `monthend.rejected` (`rejected=0` against `rejected=1`); every reply and every read after it equal (CL1) | lead 2026-12-07, entry sint 2026-12-11 |

## monthend (T652g: `tools/parity/cases/monthend`, its README)

Entries of `tools/parity/accepted/monthend.txt` (rulings CL, CO).

| Case | Place | Reason | Initials, date |
|---|---|---|---|
| `close-refusals-ledger` | dump, `monthend.counts` | CL, CO1: two refused closes (not ready; already closed) stored as `monthend.rejected` on the new side (`rejected=0` against `rejected=2`); every reply, the reads after each refusal and the probe equal | sint for the lead 2026-12-11 |

## icash

Entries of `tools/parity/accepted/icash.txt` (T677a, `tools/parity/cases/icash`). Every entry is kind 5 of port.md 6.4: the
new side parses a listing one slice a tick, so the receipt listings after a pull go out a few seconds later than the old
ones and their window start (`OperationCompleteDateFrom` or `OperationCreateDateFrom`, now minus the overlap) differs by
those seconds; method, session, paging and every other field are equal. The comparison drops the nonce and signature,
which follow the clock (`parity_outside_mask`).

| Case | Place | Reason | Initials, date |
|---|---|---|---|
| `icash-limited` | dump exchange (2 lines) | kind 5: receipt listing window start seconds apart | lead, 2026-12-11 (D1, on the window condition) |
| `icash-pull-menu` | dump exchange (2 lines) | kind 5: receipt listing window start seconds apart | lead, 2026-12-11 (D1, on the window condition) |
| `icash-push-add` | dump exchange (2 lines) | kind 5: receipt listing window start seconds apart | lead, 2026-12-11 (D1, on the window condition) |
| `icash-push-add-restart` | dump exchange (2 lines) | kind 5: receipt listing window start seconds apart | lead, 2026-12-11 (D1, on the window condition) |
| `icash-push-add-unknown` | dump exchange (2 lines) | kind 5: receipt listing window start seconds apart | lead, 2026-12-11 (D1, on the window condition) |
| `icash-push-refused` | dump exchange (2 lines) | kind 5: receipt listing window start seconds apart | lead, 2026-12-11 (D1, on the window condition) |
| `icash-restart-want` | dump exchange (2 lines) | kind 5: receipt listing window start seconds apart | lead, 2026-12-11 (D1, on the window condition) |
| `icash-session-expired` | dump exchange (1 line) | kind 5: receipt listing window start seconds apart | lead, 2026-12-11 (D1, on the window condition) |
| `icash-receipt-in-the-drift` | dump exchange (4 lines) | kind 5: receipt listing window start seconds apart | lead, 2026-12-11 (D1, on the window condition) |
| `icash-receipt-in-the-drift` | dump money.sales_counts, notify.record (1 line each) | the same seconds move the pass end: `taken_up_to` and a notice raised 5 to 6 s later (runner clock, P751) | lead, 2026-12-11 |
| `icash-push-add-landed` | dump exchange (2 lines) | kind 5: receipt listing window start seconds apart | lead, 2026-12-11 (D1, on the window condition) |

The lead's condition on D1 (2026-12-11): consecutive listing windows overlap or touch on the new side. `iccase_windows_check`
reads every receipt listing of the new side's exchange log and requires each window start to be at or before the
local time of the previous listing of the same status (its nonce); `icash_new_test` checks it in every case and
`icash_idle_test` over the quarter hour, and `iccase_idle` prints it for the idle day. The completed window starts at
the stored taken mark less 1,800 s (or now less 7 days), the deleted one at now less one day, so the overlap is
large; `icash-receipt-in-the-drift` puts a receipt between the two sides' first window starts: its detail is fetched once
and Money keeps it once on both sides.

Crash in flight (ruling of 2026-12-11): new side only, `icash_crash_test` (`tools/parity/cases/icash` README), one exchange per
class of port.md 4.7 crashed at every write point from 15 before to 8 after its sending. Old side: not testable (the old
app has no crash point inside an exchange); this is no gap in the new code.
The open-call count in that test (`open_calls == 0`) has a surviving mutant (the count forced to 0): no reachable run ends with
an open call, because the runner settles before it stops; the check stays as a guard (lead, 2026-12-11). The `again` flag (a
request delivered again after a restart is never sent) is covered by the session secret for iCash: a mutant that ignores
`again` survives `icash_crash_test`, because the redelivered request has no session to sign with after the restart. D1 cases
must test it alone (lead, 2026-12-11).

The first-pass window (lead, 2026-12-11): the window difference above is accepted because the cutover never does a first pass.
The converter carries the stored taken mark (`sales.taken_up_to`, through the Money mapping), so the new side's first start
after conversion lists completed receipts from the mark less 1,800 s, as the old side does after a restart.
`icash_convert_old_test` proves the seed (`data/convert_prep.dlog`, the old log of `cases/convert_prep.case`, two passes so
the mark is stored) and that the old side, restarted an hour later (`convert_whole`), starts at 01:28:03; `icash_convert_new_test`
converts the seed and runs `convert_after`: the new side's first listing starts at 01:28:03 too, and 7 days back without the seed.

## d1

`tools/parity/accepted/d1.txt` has no entry (T677b, `tools/parity/cases/d1`, its README): every case's transcript and
dump are equal. The website inputs of the reservations catalog that phase 3 reached only through the bench kit
(`port.md` 6.3: `resv.put`, `put_cancelled`, `drop`, `apply`, `fail`) run end to end with the d1 connector: `website_change`
(put, put_cancelled), `website_missing` (drop), `push_update`, `push_book`, `push_cancel`, `push_unsure`, `push_limited`
(apply) and `push_failed` (fail).

Crash in flight: new side only, `d1_crash_test`, one exchange per class of port.md 4.7 (the change read, the check, the
update, the booking insert) crashed at every write point from 15 before to 8 after its sending. D1 has no session, so the
https driver's `again` flag is the only guard against sending a redelivered write after a restart; the test requires that
no update or insert is sent twice byte for byte (`watched_repeats`, counted by the runner for the watched operation
only), and a mutant that ignores `again` fails it. `want_restart` (both sides): a staff change waiting out a 429 when the
host restarts is checked and written once after the restart.

## viva

Entries of `tools/parity/accepted/viva.txt` (T677c, `tools/parity/cases/viva`, its README). Every entry is kind 5 of
port.md 6.4: the end of a time window that is "now" (the account search's `DateTo`, the sales read's `dateTo`) differs by
a few seconds, since the new side sends a read one tick after the one before it and its runner clock drifts from the old
one's (P751); every other byte of the request is equal. Under the asked clock (P751 switch, ruling CU1) the new lines are the asked side's, and
two cases also accept one swapped pair of reads; `casecmp_read` refuses a pair of two different exchanges unless both are
GET reads.

| Case | Place | Reason | Initials, date |
|---|---|---|---|
| `viva-pull-cold` | dump exchange (1 line) | kind 5: window end seconds apart | pending (sb1 for the lead, 2026-12-11) |
| `viva-restart-want` | dump exchange (1 line) | kind 5: window end seconds apart | pending (sb1 for the lead, 2026-12-11) |
| `viva-limited` | dump exchange (1 line) | kind 5: window end seconds apart | pending (sb1 for the lead, 2026-12-11) |
| `viva-refused` | dump exchange (1 line) | kind 5: window end seconds apart | pending (sb1 for the lead, 2026-12-11) |
| `viva-token-again` | dump exchange (2 lines) | kind 5: window end seconds apart | pending (sb1 for the lead, 2026-12-11) |
| `viva-sales-next` | dump exchange (4 lines) | kind 5: window end seconds apart; under the asked clock the wallets and sales reads at about 1,804 s swap (two GET reads, ruling CU1) | lead, 2026-12-12 (CU1) |
| `viva-token-restart` | dump exchange (6 lines) | kind 5: window end seconds apart; the same swap of two GET reads (CU1) | lead, 2026-12-12 (CU1) |

Crash in flight: new side only, `viva_crash_test`, the sales read and the token crashed at every write point from 15
before to 8 after their sending. Viva has no write. Open defect V1 (new side): a crash around an account search turns
the account transactions off for 6 hours (the README of the kit; package `systems/outside/viva/viva_sync`).

## sync

Entries of `tools/parity/accepted/sync.txt` (T677d, `tools/parity/cases/sync`, its README): 20 lines in four cases, all
kind 5 of port.md 6.4, the same timing as the connector kits' entries (a receipt listing's window start, `money.sales_counts`
`taken_up_to` of the pass, a Viva window end that is "now", a few seconds apart); pending (sb1 for the lead, 2026-12-11).
The kit writes exchange lines grouped by service, since the two sides interleave the three connectors differently. The
Outside border check (`tools/evborders.py` in `tools/wave5-check.sh`) reports no dependency across Outside's border other
than external events.
