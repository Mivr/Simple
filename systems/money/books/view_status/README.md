# books view_status

A pure, stateless view module. It turns the answers of the month-end status tools into the old closetool reply texts, byte for byte.
It holds no state and takes no tick. It reads the eight selectors `books.book`, `books.months`, `books.matches`, `books.fiscal`,
`money.ledger_shared`, `money.invoices`, `money.sales_shared` and `money.venue`, plus scratch, and emits one `call.reply` per answer.
The checklist and the stored figures come from `monthcheck_check`, `monthcheck_figures` and `monthcheck_first_month`; no rule of
another module is copied.

## What is mine

- `books.answered_status` for the four tools of `ask_close` that print month-end state:
  - 10 `status`: outcome READ. The month line and nine item lines.
  - 11 `confirm`: outcomes DONE (confirmed, waived or withdrew), UNCHANGED and REFUSED, followed by the item line.
  - 19 `close`: outcomes DONE (figures stored from the month row) and REFUSED (already closed, before the books, too early,
    not ready with the open items, store full, bad field).
  - 20 `reopen`: outcomes DONE (the reopen count, the note and the stale-package line) and REFUSED.
- Text outcomes (BAD_ARGUMENTS, BROKEN) of those four tools: the tail plus a newline, as an error; an empty tail gives
  "the month-end tools are not available.".
- Tools 12 to 15 (`view_devices`), 16 and 17 (`view_pnl`) and 18 (`view_export`) belong to T649d to T649f, and every other tool to the
  other views. A tool outside {10, 11, 19, 20} is answered with nothing; `view_status_text_test` checks it.

## Choices

- Every selector and scratch are required, else the broken text. `text_bytes` must equal the tail length, else the broken text.
- An outcome a tool never gives (for example READ for `confirm`) is the broken text. A note longer than its limit (48 for a mark,
  56 for a reopen) is the broken text. A DONE close without a month row is the broken text.
- The BAD_MONTH refusal of a close says "is before the books" when `ready_day` is set, else "has not started yet"; the answer carries no
  other signal.
- A close answered with a text outcome and an empty tail recomputes the checklist and the figures: it prints "Refused: the checklist
  could not be computed." or "Refused: the figures could not be computed; nothing changed." (not reachable end to end).
- The status of a month whose checklist cannot be computed is the error "Refused: the checklist could not be computed.". A confirm
  whose checklist cannot be computed prints no item line.
- "Today" is the local day of the event time (offset 7200 s), 1970-01-01 when the time is unknown or before one second.
- The refusal ending is ". Nothing changed." when the words hold a semicolon, else "; nothing changed.".
- Stored values are clamped: days to 1970-01-01..2199-12-31, clocks the same, label lengths to their room, counts to their arrays.
- Since T649f the account, device and person names, the kind word and the waiver text come from `books_labels` (closetool form:
  an empty account label prints "account N"), with the facts `bankbook_account_label` and `fiscal_device_label`.
- The text of the old `UNKNOWN` state names the module (bankbook, fiscal, invoices, recon, shifts, monthend) by item; this table is private to the view.
- Nothing in this set is padded: `aligned_lines_follow_the_column` (month_test) checks that no line carries leading or doubled spaces,
  so the `rows_column + 10` rule has no row to apply to here; `view_export` has none either (T649f).

## Tests and fuzz

Directed tests are in `tests/`; each is a c_test target (status, month, gap, confirm, close, text, stored). `tests/view_status_model*.c`
is a plain-C model of the old replies that never calls the module and produces the full reply text for every outcome. The fuzz
`view_status_fuzz` builds random books, marks, closed months and answers, and compares the module with the model: one input in 64 goes
through the event kit, one in 5 renders an injected random checklist, the rest call the handler directly. Repeat a run with:

    setarch -R <binary> -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048

(about 75 seconds). `tests/mutate.sh <worktree>` applies twelve guard mutations (ownership range, text_bytes check, refusal error flag,
semicolon ending, not-ready bit, before-the-books rule, steps open, closing hint, changed figures, unknown module, confirmed-by,
gap dispatch) one at a time, runs the tests and the fuzz, restores `src/` and prints `git status`.
Set `ONLY=<regexp>` to run some. The noun and day-clamp mutants left with the formatters (T701a): `lib/view/words/tests/mutate.sh`
covers them as `noun one for two` and `date not held at the top`. The waiver-subject mutant left with the waiver text (T649f):
`books_labels/tests/mutate.sh` covers it as `subject_none`.
