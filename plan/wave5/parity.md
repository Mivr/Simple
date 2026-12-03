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
