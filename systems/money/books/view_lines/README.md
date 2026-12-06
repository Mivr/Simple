# books view_lines

A pure, stateless view module. It turns the answers of the `ask_lines` tools into the old booktool reply texts, byte for byte.
It holds no state and takes no tick. It reads the selectors `books.book`, `books.matches` and `money.ledger_shared` and scratch,
and emits one `call.reply` per answer.

## What is mine

- `books.answered_lines` for tools 0 to 4 (`list_bank_accounts`, `set_account`, `submit_statement`, `lines`; tool 3 `submit_lines`
  is answered through `books.answered_batch`, and a `books.answered_lines` for it is the broken text) and for tools 21 and above, which only occur with the BROKEN text outcome.
- `books.answered_batch` for tool 3 (submit lines).
- Text outcomes (BAD_ARGUMENTS, BROKEN): the tail plus a newline, as an error; an empty tail gives
  "the bank books are not available.".
- A tool outside this set (5 to 20, which belong to T649b to T649f: `ask_match` 5 to 9, `ask_close` 10 to 20) is answered with
  nothing, for both events. `broken_test` checks it.

## Choices

- Since T649f the account label comes from `books_labels` (booktool form: a held account with an empty label prints
  nothing, an absent one "account N"), with the fact `bankbook_account_label`.
- All three selectors and scratch are required for the READ outcomes; a missing one gives the broken text.
- `text_bytes` must equal the tail length, else the broken text.
- Tool 4 checks its query (source, status, account, window under 62 days, offset) and gives the broken text when it is invalid.
- Sums saturate (`view_lines_sum`, `view_lines_sub`, `view_lines_magnitude`).
- The refusal ending is ". Nothing changed." when the words hold a semicolon, else "; nothing changed.".
- The listing sorts in a scratch array with its own heapsort; the 24000-byte text budget cuts a row and prints the "more not shown" line.
- In-transit is private to this module (walk cap 32, same month window, pairing before opposite).
- A stopped field above 3 prints an empty name.

## Tests and fuzz

Directed tests are in `tests/`; each is a c_test target. `tests/view_lines_model*.c` is a plain-C model of the old replies that never
calls the module. The fuzz `view_lines_fuzz` builds random books and answers, and compares the module with the model: one input in 64
goes through the event kit, the rest call the handlers directly. Repeat a run with:

    setarch -R <binary> -seed=1 -runs=200000 -reload=0

(about 30 seconds). `tests/mutate.sh <worktree>` applies six guard mutations (ownership range, text_bytes check, budget cut,
semicolon ending, voided rule, saturating sum) one at a time, runs the tests and the fuzz, restores `src/` and prints `git status`.
