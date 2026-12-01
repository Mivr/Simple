# recon: matches of money and what explains it

Keeps matches: balanced groups of money (bank lines, cash ledger entries) and explanations (invoices, payment
requests, reasons), with every allocation in euro cents. Pure: one reactor checks the three commands and emits one
fact each, one fold keeps the slice. The reactor reads `RECON_SLICE`, `BANKBOOK_SLICE`, `LEDGER_SLICE`,
`INVOICES_SLICE`, `PAYREQ_SLICE` and `MONTHEND_SLICE`. The contract is `plan/wave4/books.md` sections 5 and 6.

## Slice

| slice id | struct | bytes |
|---|---|---|
| `RECON_SLICE` (57) | `recon_slice_t`: `matches[16384]` (32), `members[40960]` (40), allocations and unbalanced counts per subject, `months[240]`, text references, `pool[512 KiB]`, eight u32 | 3,245,984 |

Match ids are positions plus one and never reused. A match's members are a list in member order (`first`, `next`,
`last`). The allocation of a subject is the sum of its members in live matches; its unbalanced count is the number
of live unbalanced matches that hold it, so `recon_line_matched` and `recon_cash_matched` are O(1). Month rows are
kept ascending and count the live unbalanced matches of each month.

## Commands and their refusals

Checks run in the contract's order (books.md 6.1); the first failure emits `recon.rejected`.

- `add_member`: `BAD_FIELD`, `NO_MONEY`, `UNKNOWN`, `DISSOLVED`, `MATCH_FULL`, `TWICE`, `NOT_USABLE`, `SIGN`, `OVER`,
  `SPAN`, `CLOSED`, `FULL`, `TEXTS_FULL`, else `recon.member_added` (a new match gets `n_matches + 1`).
- `dissolve`: `BAD_FIELD`, `UNKNOWN`, `DISSOLVED`, `CLOSED`, `TEXTS_FULL`, else `recon.dissolved`.
- `put_text`: one part of the note (field 1, declared by a member's `note_len`) or of the dissolve reason (field 2,
  declared by the dissolve); part 0 of an incomplete text restarts it.

A line counts in euro through `bankbook_line_euro` (the fixed BGN rate and its rounding); a line in a currency
`invoices_to_euro` refuses is `NOT_USABLE`, so it is never matched. Partial payments are allocations below the
amount: an invoice is settled only when its allocations reach its euro gross.

## Limits and failure cases

`FULL` at 16,384 matches, 40,960 members, or a subject held by 255 live matches; `MATCH_FULL` at 32 members;
`TEXTS_FULL` when the pool has fewer free bytes than a note or a dissolve reason. The fold counts facts it cannot
place in `n_rejected` and text parts and texts it cannot store in `n_refused`. Every state fact applied twice equals
once (a member already in its match is not added again), and a replay into a zero slice gives the same bytes.

## Decisions where the contract is silent

- **The money day travels in the fact.** The fold sees only its own slice, so `recon.member_added` for a line or a
  cash entry carries the money's day in `night` (the line's `booked_day`, the entry's night); the command must
  still send 0 there. The fold takes the month of a new match from it, and the member record keeps it, so `SPAN` and
  `CLOSED` read stored days.
- `BAD_FIELD` also refuses an allocation above 10,000,000,000 cents in size, so match and subject sums cannot
  overflow; a required `night` is a day 10957..47481; `SALARY` takes an optional night and payee.
- An invoice's sign is the sign of `invoices_gross_cents` (negative for a credit note); a request's bound is its
  amount; a cash entry must have a direction and a positive amount to be usable.
- `COUNT_DIFFERENCE` is `NOT_USABLE` unless every money member of its match is a cash entry of kind correction; money
  added to a match that holds one must be such an entry too.
- `recon_transit`: a candidate is a live balanced match of the month with exactly one money member, a non-zero sum of
  `own_transfer` allocations and no invoice or request. Candidates of the month before, the month and the month after
  are paired by opposite `own_transfer` sums in id order; the unpaired ones of the month count, and `euro_cents` is the
  signed sum of their money. `bankbook` and `ledger` are only checked for NULL.
- `recon_month_open_money` counts unmatched, not voided lines booked in the month (their absolute euro amount; a line
  without a euro value counts with 0) and unmatched, not voided `LEDGER_OUT` entries of the month's nights; `first_*`
  is the lowest id.
- `recon_reason_sum` refuses a class other than `ALL` for a reason other than `undocumented`.
- `recon_members` and `recon_matches_of` return how many they wrote (`recon_matches_of` keeps the lowest ids).
- A month row is made when a match first becomes unbalanced; when all 240 rows are used, a new month is not counted.

## Layout

`src/recon_module.c` types and wiring; `src/recon_check.c` field checks; `src/recon_subject.c` what the other slices
say about a subject; `src/recon_react*.c` the reactor; `src/recon_fold*.c` the fold; `src/recon_select.c`,
`src/recon_money.c`, `src/recon_transit.c`, `src/recon_names.c` the selectors. Tests use the `rcfx` fixture
(`tests/rcfx*.c`): bank lines and voids go through `bankbook`, months close through `monthend`, and cash entries,
invoices and requests are written into their slices directly.
