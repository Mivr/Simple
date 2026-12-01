# bankbook: bank accounts, statements and statement lines

Keeps the venue's bank and payment accounts (with the days each was active and its currency), the statements
imported for them and every statement line with its three texts. Pure: one reactor checks the five commands and
emits one fact each, one fold keeps the slice. The reactor reads `BANKBOOK_SLICE` and `MONTHEND_SLICE` and refuses
changes to a closed month through `monthend_month_closed`. The contract is `plan/wave4/books.md` sections 3 and 4.

## Slice

| slice id | struct | bytes |
|---|---|---|
| `BANKBOOK_SLICE` (56) | `bankbook_slice_t`: `accounts[16]` (72), `statements[1024]` (64), `lines[16384]` (96), `pool[2 MiB]`, eight u32 | 3,736,736 |

Ids are positions plus one and never reused: account 1..16, statement 1..1,024, line 1..16,384. A line's three
texts (name, reference, party account) are declared by the line's lengths and take that many bytes of the pool,
in line order; they arrive later as `textparts` parts.

## Commands and their refusals

Checks run in the contract's order; the first failure emits `bankbook.rejected` with the reason.

- `put_account`: a new account (`account` 0) or a change of label and days. Kind, currency and IBAN are `FIXED`; a
  change that leaves a held line or statement outside the active days is `HAS_LINES`.
- `put_statement`: a new statement, a retry of a held one (nothing), or an update that only changes `file` (allowed
  in a closed month). A range touching a closed month is `CLOSED`.
- `put_line`: a new line; one with a held `(account, bank_ref, AGGREGATE bit)` makes nothing when its content is
  equal (a re-import, also from an overlapping statement), else `CHANGED`.
- `put_text`: one part of a declared text, in order; part 0 of an incomplete text restarts it.
- `void`: a line, or a statement and every line of it, taken out of the books with a reason. A voided item stays
  listed and counts nowhere: not in coverage, `bankbook_statement_done`, sums or matching.

## Limits and failure cases

`FULL` at 16 accounts, 1,024 statements or 16,384 lines; `TEXTS_FULL` when the pool has fewer free bytes than the
line declares. The fold counts facts it cannot place in `n_rejected` (bad or skipped ids) and text parts it cannot
apply in `n_refused`; every state fact applied twice equals once, and a replay into a zero slice gives the same bytes.

## Decisions where the contract is silent

- `iban` and `label` are `char` arrays; limits above `INT_MAX` (`BANKBOOK_BALANCE_MAX_CENTS`, `BANKBOOK_NO_BALANCE`)
  are `static const int64_t`.
- Word lookups return `bool` and write the value (`bankbook_kind_from_name`), because kind 0 `unknown` is a word.
- `bankbook_space_t` holds used and free counts of accounts, statements, lines and pool bytes.
- An account update whose label is another account's label is `BAD_FIELD`, as for a new account.
- `HAS_LINES` counts every held line and statement of the account, voided ones included.
- A statement retry (step 7) and a line re-import (step 6) also match voided records: they make nothing.
- A text owner that does not decode to a line number is `BAD_FIELD`; a number with no held line is `UNKNOWN`.
- `bankbook_statements_of` and `bankbook_lines_between` list voided records too; coverage skips them.
- Coverage: a balance break is a statement in the range with a statement of the account ending the day before whose
  closing differs from its opening; `closing_cents` is the closing of the last statement, by (`from_day`, id), that
  covers `needed_to`; `bankbook_coverage` returns false (with `ok` 1 and `needed_from` 0) for a month with no active
  day, an unknown account or a day outside 2000..2099.
- `bankbook_ref_from_text` refuses a text that gives an all-zero ref (for example `0`); `bankbook_ref_to_text`
  writes a terminating zero and needs `cap` above the length.

## Layout

`src/bankbook_module.c` types and wiring; `src/bankbook_check.c` field checks; `src/bankbook_react*.c` the reactor
by command; `src/bankbook_fold*.c` the fold; `src/bankbook_select.c`, `src/bankbook_coverage.c`,
`src/bankbook_lines.c`, `src/bankbook_names.c` the selectors. Tests use the `bbfx` fixture (`tests/bbfx*.c`), which
runs commands through the reactor and the fold and closes months through `monthend`.
