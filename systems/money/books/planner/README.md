# books.planner

The pure module of Money's books that answers the four matching requests of the old `booktool`: `apply_suggestions`,
`match`, `unmatch` and `void`. It has no state of its own. Each handler reads, in this order, `books.book`,
`books.matches`, `books.months`, `money.ledger_shared`, `money.invoices` and `money.bank`, decides with the planning
functions of `rules`, `recon_member_check` / `recon_dissolve_check` of `recon` and the void rules of `bankbook`, and
emits the facts the owners would have written, then `books.answered_match` last. Its scratch is `planner_scratch`.

| request | emits (most) |
| --- | --- |
| `books.apply_suggestions` | `recon_member_added`, `recon_rejected`, `invoices.set_payment`, `bank.payreq_payment_marked`, `bank.payreq_rejected` (64 each), answer |
| `books.match` | `recon_member_added` (64), `recon_rejected` (1), the three link facts (32 each), answer |
| `books.unmatch` | `recon_dissolved`, `recon_rejected` (1 each), `invoices.set_payment` (32), answer |
| `books.void` | `bankbook_voided`, `bankbook_rejected` (1 each), answer |

A request whose call or fields do not hold (a bad ticket, a reserved byte, a tail of the wrong length, more than 32
members) is dropped without an answer; with a read missing the answer is `BROKEN`.

## The answer

`refusal` carries the failure: `PLANNER_FAIL_*` 0 to 16 are the old `BOOKTOOL_FAIL_*`, then 17 `IN_MATCH`,
18 `ALREADY_VOIDED`, 19 `DISSOLVED`, 31 `SKIPPED`. `item` is the failing member, `reopens` the owner's reject reason,
`match`, `count`, `month_day`, `from_day`, `money_cents`, `explained_cents`, `amount_cents` (for `OVER`), `item_kind`
and `subject` the rest of the old words; in `each` mode `status` is 1, `added` says the checks passed and `offset`
is the position reached.

- apply: the tail is one 18-byte line `XXXXXXXX YYYYYYYY\n` per processed item: the item word (`planner_item_word`,
  read back with `planner_item_of`) and the outcome word (`planner_outcome_of`).
- match and unmatch: one 9-byte line per member, the note (`PLANNER_NOTE_*`) and the owner's code
  (`planner_note_line`).

## Decisions

- Apply stops when the next match would take the `recon_member_added` records of one step past 64 (`EV_MAX_MOST`); the
  answer's `item` says where, and the next call goes on from there. The old cap of 200 attempts is kept, but a call
  makes at most 32 matches (a match is at least two members). Ruling BP: a failure takes no room from members, so
  failing items never stop a call; `recon_rejected` is stored while fewer than 64 were stored in the step, and a later
  failure is answered in its outcome word only. `most` is unchanged, so the apply step bound stays 47,872 bytes
  (`the_step_bound_of_apply_is_unchanged`). Links need no room of their own: at most one per invoice or request member of a made match.
- The planner adds the reason member of a match itself (the request carries the reason, not a member), and the note
  travels on that member, as `recon` requires.
- Payment links and paid marks are predicted with copies of the owners' rules (`planner_predict.c`); a link the owner
  would refuse is still sent, so the owner stores its rejection, and the member is marked `WARNED`.
- Argument rules of the old tool (each needs a reason, a match needs money) belong to `ask_match`; the planner answers
  an `each` match without money `DONE` with count 0.

## Tests

The test world is Money's plan in bench mode with the owners' folds; requests go straight to the handlers with a sink
that checks every record against its catalog entry and `most`, and the records are then folded. One void also runs
through the `evtest` kit. `planner_room_test` presets a book at its caps by folds (255 live matches on a line, 16,384
matches, 40,959 members) to show that refused items no longer stop an apply. `planner_fuzz` compares fee matches,
voids, unmatches and applies of fee lines (with the per-kind room and the unstored rejection) with a plain-C model of
the old tool, and folds stored records with extreme values before it delivers wild requests. Its repeatable run, used
for mutation checks: `setarch -R <planner_fuzz__bin> -seed=1 -runs=200000 -reload=0`.
