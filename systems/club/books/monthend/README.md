# monthend: what people state about a month, and its close

The leaf state module of the `books` subsystem: confirmations and waivers of checklist items, the close and reopen of
a month with the fingerprint of its figures, and the expense class of each supplier. It reads only its own slice and
depends on nothing else in `books`, so `bankbook`, `recon` and `fiscal` call `monthend_month_closed`. The contract is
`plan/wave4/close.md` sections 5.1 to 5.3 and 5.6.

## Slice

| slice id | struct | bytes |
|---|---|---|
| `MONTHEND_SLICE` (59) | `monthend_slice_t`: `months[240]` (96), `marks[2048]` (72), `classes[512]` (24), four counters | 182,800 |

- `months`: one row per month that was ever closed, ascending by `month_day`; `state` is `MONTHEND_STATE_OPEN` 1 or
  `MONTHEND_STATE_CLOSED` 2, with `closes`, `reopens` (both stop at 255), who and when, and the figures of the last
  close.
- `marks`: one row per (month, item, subject, report), in the order first marked; a later mark of the same key
  replaces the row. A withdraw keeps the row with action `MONTHEND_WITHDRAW`, which `monthend_mark` reads as no mark,
  and a later mark of the key reuses it.
- `classes`: one row per EIK, ascending by the NUL padded EIK bytes; class 0 keeps the row as removed.

## Reactor `monthend_react` (at most one fact per command)

The checks run in this order; the first that fails gives `monthend.rejected` with that reason, the command type, the
month (0 for `put_class`) and the item (marks only).

- `mark`: `BAD_FIELD` (item 1..9; action 1..3; confirm only items 7..9; waive only items 1..6; a subject only on a
  waiver or withdraw of `statements` (1..16) or `fiscal` (1..8); a report kind (1 payments, 2 VAT) only with a device
  subject of `fiscal`; note 1..48 bytes to waive, 0..48 to confirm, empty to withdraw, valid UTF-8 without a control
  byte and zero padded; `person` not 0; `decided_utc` > 0; `reserved2` 0), `BAD_MONTH`, `CLOSED` (any item but
  `package_sent` on a closed month), `NOT_CLOSED` (`package_sent` on a month that is not closed), `NOT_MARKED`
  (withdraw with no live mark of the key), nothing when the live mark has the same action and note, `FULL`.
- `close`: `BAD_FIELD` (`person`, `decided_utc`), `BAD_MONTH`, `ALREADY`, `TOO_EARLY` (the local day of
  `decided_utc` is before the 8th of the next month), `FULL`. Readiness is the tool's check, not this reactor's.
- `reopen`: `BAD_FIELD` (`person`, `decided_utc`, note 1..56 bytes as above), `BAD_MONTH`, `NOT_CLOSED`.
- `put_class`: `BAD_FIELD` (9 or 13 digits passing `invoices_eik_valid`, NUL padded; class 0..9; `person` not 0;
  reserved 0), nothing when the EIK already has that class (an unknown EIK has class 0), `FULL`.

`BAD_MONTH`: `month_day` is not the first day of a month in 2000-01..2099-12, or is after the month of the local day
of `decided_utc`. Local time is `eutime` with `CLUB_UTC_OFFSET_S` (EET, EEST in summer). `UNKNOWN` is never emitted
here: the tool refuses an unknown account or device before submitting.

## Fold `monthend_fold`

Applies the facts as above. The same fact folded again changes nothing, and replaying a log into a zero slice gives
the same bytes. A fact the reactor would not have emitted (bad fields, a second close with other figures, a reopen of
an open month, a withdraw of a key never marked, no room) is counted in `n_rejected` and changes nothing else, like
`monthend.rejected`.

## Decisions where the contract is silent

- Texts (`note`, `eik`) are `char` arrays; the contract's `u8[n]` is the same bytes.
- A month row exists only after its first close.
- A waiver's `report` uses `MONTHEND_REPORT_BOTH` 0, `PAYMENTS` 1, `VAT` 2 (equal to `fiscal`'s report kinds).
- A withdraw names the same (item, subject, report) as the mark it withdraws, so it may carry a subject and report.
- `monthend_class(slice, eik)` takes the EIK as text; word lookups return `bool` and write the value only on success.
- Class 0 has the word `none` (the tool's word for removing a class); item 0 has no word.
