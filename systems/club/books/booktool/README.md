# booktool: the `books` tool family

Bank accounts, statements and statement lines in, for the papers reader and for people: toolset `books`, exposed by
the root as the actions of the `books` family (`plan/wave4.md` 11; the family layer strips `action`, so each parser
refuses it like any unknown argument). The contract is `plan/wave4/books.md` section 7. This module holds the submit
and list actions (7.1 to 7.5, task T401-booktool-in) and the matching and void actions (7.6 to 7.11, task
T401-booktool-match). Nothing here moves money or calls a bank: the commands are `bankbook.put_account`,
`put_statement`, `put_line`, `put_text`, `void`; `recon.add_member`, `dissolve`, `put_text`; and the wave 3 side
effects `invoices.set_payment`, `invoices.put_note` and `payreq.mark_paid`.

| # | tool | action | flags | does |
|---|---|---|---|---|
| 0 | `list_bank_accounts` | `accounts` | read-only | accounts, last balance, coverage of three months (or `month`), space warnings |
| 1 | `set_bank_account` | `set_account` | 0 | adds an account, or changes its label, opened and closed days |
| 2 | `submit_bank_statement` | `submit_statement` | idempotent | records a statement, or attaches its file |
| 3 | `submit_bank_lines` | `submit_lines` | idempotent | records up to 50 lines of a statement and their texts |
| 4 | `list_bank_lines` | `lines` | read-only | bank lines or cash entries of a month or range with their match state |
| 5 | `suggest_matches` | `suggest` | read-only | candidates of rules R1 to R9 per unmatched item, certain or maybe |
| 6 | `apply_certain_matches` | `apply_suggestions` | 0 | makes every certain suggestion of a month (at most 200) |
| 7 | `match_money` | `match` | 0 | one match (or one per money item with `each`) and its payment links |
| 8 | `dissolve_match` | `unmatch` | destructive | dissolves a match and removes the payment links it made |
| 9 | `void_bank_entry` | `void` | destructive | voids a line or a statement with its lines |

## Context and slices

`booktool_ctx_t` holds the bound `club_env_t`, `invoice_requests` (bound like `banktool`'s: its status wraps
`payreq_status`, its context is the payreq slice set at each call) and the working memory of one call. The slices are
read at call time with `club_slice`. Without `BANKBOOK_SLICE` every tool answers `the bank books are not available.`
(`is_error` true) before reading its arguments. Without `MONTHEND_SLICE` a `CLOSED` refusal names the first day's
month; without `INVOICES_SLICE` every `file_id` is `no file`.

## Arguments

Checked before anything is submitted, one error line each: `arguments: give a JSON object.`; `unknown argument:
<name>.` (cut to 64 bytes on a character boundary, a control byte shown as `?`); then each argument in schema order
with the texts of books.md 7.1; then the combination rules in the order of each tool's steps.

- Amounts and balances are JSON numbers with at most two decimals and no exponent; a line amount is not 0 and at
  most 1000000 in size, a balance at most 100000000.
- `account` is a label, or an id written in decimal digits.
- An IBAN and a party account have their spaces removed and their letters upper-cased; the raw text is at most 42
  bytes.
- `submit_statement`: with `statement_id` the statement must belong to `account` (`statement_id: no statement <n>.`),
  then `file_id: required.`, then `statement_id: give only account and file_id with statement_id.`. Without it:
  `from_date`, `to_date`, `opening`, `closing`, `line_count` each `required`, then the order of the days, then at most
  400 days (`to_date - from_date` at most 399, as the reactor counts), then `md5` against `entered`.
- `submit_lines`: `account`, then `statement_id` (held), then `account: statement <n> belongs to <label>.`, then the
  lines: `lines: give 1 to 50 lines.` for anything but an array of 1 to 50 objects. Per line, in order: unknown keys
  (`unknown argument: lines[<i>].<name>.`), the fields in schema order, the texts, then `night` with `value_date`,
  `rows` above 1 without `night`, and each of them more than 7 days from `booked_date`.
- `bank_ref`: 1 to 36 bytes without control characters; a UUID, 32 hex digits or a decimal id goes through
  `bankbook_ref_from_text`, any other text becomes the first 16 bytes of its SHA-256 (`src/booktool_ref.c`, one
  block, as the text is at most 36 bytes).

## Choices where the contract leaves room

- The last balance of an account is the closing of its not voided statement with the latest `to_day`; on a tie the
  statement recorded last.
- `statement <s> incomplete (<k> of <n> lines, <sum> of <expected> <code>)` and the completeness line of
  `submit_lines` print sums in the account's currency with its code (`EUR` for a euro account, as in the examples).
- `set_account`: for `HAS_LINES` the date is the first held, not voided line or statement day outside the new days
  (a statement counts from its first day outside them); when only voided ones are outside, the first of those. An
  add answered by no fact prints `Unchanged.` alone.
- `submit_statement`: a statement answered by no fact without an equal held one, a fact that cannot be read and a
  failed submit all read `Not recorded: the change could not be recorded.`.
- A `value_date` equal to `booked_date` is stored as 0 (the booked day), so a re-import with or without it is equal.
- `submit_lines`: a line whose submit fails, or whose fact cannot be read, is refused with `could not be recorded`;
  a text part answered by nothing or by a failed submit stops the line's texts with `could not be recorded`. The
  outcome of each line is kept in `lines[]` of the context (one word each) between submitting and writing the answer.
- A rejection reason the tables do not hold reads `the change is not valid (reason <code>)`.
- Without `RECON_SLICE`, `suggest`, `apply_suggestions`, `match` and `unmatch` answer `matching is not available
  yet.`; `lines` and `void` work and every state reads `match state not available`.
- `match`: allocations are computed from the slices right before each member is submitted; a reason takes what
  balances the match. A reason that would take 0 is refused (`reason <word> has nothing to balance`); `note` without
  a reason is `note: not without a reason.`; a match of money only is `explained by each other`. Payment links follow
  only a match that completes the invoice: one cash entry links the invoice to it, bank money marks it paid elsewhere
  with a note naming the first line and the match; an invoice already linked is left alone. A request is marked paid
  (`WALLET` with the line's `bank_ref` for an acquirer wallet, else `PERSON`) on its first line's booked day.
- `suggest`: R1 is certain only when the two lines are each other's only candidate (a line with two counterparts
  makes both maybe). R3 is certain for every line of kind `fee` (invoices carry no class or provider) and only takes
  negative lines. Lines of a candidate are ordered as `lines` orders them (booked day, then id). With `source` `cash`
  the items are the entries taken out; `account` with `cash` is refused as in `lines`.
- `apply_suggestions`: without `account` bank lines then cash entries; with it bank lines only. Notes and warnings
  are those of the first noted document of each match.
- `void`: a statement is refused when any of its lines is in a live match (the first in id order is named).
- Working memory: `lines[0..31]` hold a match's plan (one word per member), `lines[32..255]` the outcomes of `each`
  and `apply_suggestions`, `matches[]` the candidates of `apply_suggestions` and the matches of one item.

## Layout

`src/booktool_toolset.c` the tool table, descriptions, schemas and binding; `src/booktool_serve.c` the call wrapper;
`src/booktool_text.c` money, dates, months, labels; `src/booktool_args.c` and `src/booktool_lookup.c` shared argument
parsing; `src/booktool_submit.c` submitting and reading facts, text parts; `src/booktool_words.c` the reason words and
refusals; `src/booktool_accounts.c` the account line and `accounts`; `src/booktool_account*.c` and
`src/booktool_outside.c` `set_account`; `src/booktool_statement*.c` `submit_statement`; `src/booktool_line*.c`,
`src/booktool_lines*.c` and `src/booktool_ref.c` `submit_lines`. Matching (`src/booktool_match.h`):
`booktool_range.c` months, ranges and the cut; `booktool_list.c` `lines`; `booktool_view.c` the L, C, I, request and
reason lines; `booktool_match_args.c` and `booktool_why_args.c` the arguments of `match`; `booktool_plan.c`
allocations; `booktool_check.c` and `booktool_fail_words.c` the checks and their refusals; `booktool_commit.c`
submitting a match and its payment links; `booktool_match.c` `match`; `booktool_rules*.c`, `booktool_candidate.c`,
`booktool_transit.c` and `booktool_suggest.c` `suggest`; `booktool_apply.c` `apply_suggestions`;
`booktool_unmatch.c` and `booktool_void.c` the destructive two.

Tests run `monthend`, `bankbook`, `invoices` and the modules they read through the real hub with the fixture
`tests/btfx.c` (hub, a fake sink that counts, fails, forges or silences commands) and `tests/btfx_world.c` (invented
accounts, statements, lines, invoice files, month closes and voids) and `tests/btfx_docs.c` (lines with texts, card
nights, matches, cash entries, invoices, payment links and requests). `booktool_fuzz` feeds argument JSON to all ten
tools.
