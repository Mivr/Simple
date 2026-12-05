# money.books ask_lines

The `books.ask_lines` module of the `books` subsystem of Money: the old `booktool` argument checks for the bank lines group,
over the merged bank book selector `books.book` (T647a) and the shared file list `money.invoices`. Contract:
`plan/wave5/port.md` row T648c, D8, D24 and T1.

## Contract (D8)

The module handles one kind, `call.asked`, and reads two selectors, `books.book` and `money.invoices`. It holds no state; its
scratch is `ask_lines_scratch` (a 256 KiB arena for the argument reader, room for 50 `books_line_put` records and a 4 KiB text
buffer: 285,040 bytes). Each call of one of its tools ends in exactly one output:

| Tool | Read or refused | Accepted write |
|---|---|---|
| 0 `list_bank_accounts` | `books.answered_lines` (`READ`, month) | - |
| 1 `set_account` | `books.answered_lines` | `books.set_account` |
| 2 `submit_statement` | `books.answered_lines` | `books.submit_statement` |
| 3 `submit_lines` | `books.answered_lines` | `books.submit_lines` (tail: 1 to 50 `books_line_put`) |
| 4 `lines` | `books.answered_lines` (`READ`, range, account, source, status, offset) | - |

A refused call answers `BAD_ARGUMENTS` with the old error text (without its line break) in the tail. Two refusals the old tool
made from the book before it wrote are answered here as `REFUSED`, with no text of their own (the words belong to the view,
T649a):

- a change of kind, currency or IBAN of a held account: `reason` `BOOKS_BANKBOOK_REJECT_FIXED`, `subject` and `account` the
  account;
- a label held by another account: `refusal` `ASK_LINES_REFUSAL_LABEL_TAKEN`, `subject` the owner, the label in the tail,
  `added` 1 for a new account.

## Order of checks

1. An envelope out of range (tool above `CALL_TOOL_MAX`, a reserved byte, a caller, system or slot out of range, `args_bytes`
   above `CALL_ARGS_MAX`) is dropped with no output. Tools 5 to 20 belong to `ask_match` and `ask_close` and are dropped too.
2. A missing selector or scratch, a tool from `BOOKS_TOOLS` to `CALL_TOOL_MAX`, a tail whose length is not `args_bytes`, or
   arguments that are not one JSON object answer `BROKEN` with "the bank books are not available.". The old tool checked
   that the books were available before it read the arguments.
3. Unknown argument names: "unknown argument: NAME.", the name cut on a character boundary; inside `lines`, the name carries
   its record ("lines[0].note").
4. Each field in the old order: presence, type and range first, then the lookups (account by label or id, statement of the
   account, file in `money.invoices`), then the rules that join fields (add or change, statement or range, md5 and
   `entered`, the 62 and 400 day spans, value date or night, rows above 1). Lines are read one record at a time: every
   field of `lines[i]` and its joins come before `lines[i+1]`.
5. Then the two refusals from the book, fixed fields first.

## Fields

- Dates 2000-01-01 to 2099-12-31 as days since 1970; balances up to 100,000,000 and line amounts up to 1,000,000 (not 0),
  two decimals, in cents. A line without `balance_after` carries `BANKBOOK_NO_BALANCE`.
- `currency` one of 13 codes, stored as the ISO number. `kind`, `entered`, `source` and `status` exact words.
- A change of a held account sends kind, currency and IBAN as 0 (bankbook keeps the held values); `given` has one bit for
  label, opened and closed date. An empty `closed_date` reopens.
- A `bank_ref` of no known form (UUID, 32 hex digits, decimal id) is hashed with SHA-256 and its first 16 bytes kept, as the
  old `booktool_ref.c` did (`src/ask_lines_ref.c`, a one-block port).
- `name` and `reference` are cut to 140 bytes on a character boundary, with their cut flags; `party_account` is compacted.
- A line with `night` is an aggregate whose value day is the night; a value date equal to the booked day is stored as 0.
- Defaults from the call's time (`eutime_local_day`, UTC+2; an unknown time counts as 1970-01-01): `list_bank_accounts`
  this month, `lines` last month, both kept within 2000-01 and 2099-12.

## Decisions

- Arguments that are not an object take the `BROKEN` path, as the reader cannot open them (the old text was "arguments:
  give a JSON object."); the ported cases keep their names and expect `BROKEN`.
- A reader that fails without a text (an exhausted arena) answers `BROKEN`.
- A tool from `BOOKS_TOOLS` up answers `BROKEN` here, the only ask of the family that answers it, since the three asks share
  the tool range.
- The scratch is larger than `invoices_ask`'s because of the 50 line records; Money's scratch is sized by T650b.

## Old cases not ported

The reply cases of the old `booktool` tests (account lists, statement and line listings, the texts after a write, coverage
and closed-month answers) check the answer that follows the write and belong to bankbook and to `view_lines` (T649a). Their
request side is ported in `ask_lines_request_test.c`.

## Files

| File | Holds |
|---|---|
| `ask_lines.h` | The scratch, the tool numbers, the limits and `ask_lines_module` |
| `src/ask_lines_glue.c`, `src/ask_lines_glue.h` | The module descriptor, emits and the two reads |
| `src/ask_lines_on.c` | The envelope checks, the tool table and the answers |
| `src/ask_lines_common.c` | Field texts, account, statement and file lookups, dates, balances, months |
| `src/ask_lines_account.c` | `set_account` and its two refusals |
| `src/ask_lines_statement.c` | `submit_statement` |
| `src/ask_lines_batch.c`, `src/ask_lines_line.c` | `submit_lines` and one line record |
| `src/ask_lines_range.c` | `list_bank_accounts` and `lines` |
| `src/ask_lines_ref.c` | The bank reference and its SHA-256 |

## Tests

Four `c_test` targets (`args`, `request`, `call`, `stored`) run the module in the evtest kit beside stand-ins for `books.book`
and `money.invoices`, with images preset per case. `args` ports the seven argument suites of `booktool_args_test.c` with their
names and texts; `request` ports the request side of the account, statement and line cases. The `call` tests use a direct
harness for the paths the kit refuses (an envelope out of range, a tail of the wrong length, a missing scratch or selector, an
unknown time). The `stored` tests (T1) preset counts past the caps, a label length past its room and an unheld account.

## Fuzz

`ask_lines_fuzz` sends structured or raw calls. A structured call picks, for each argument of its tool and for each field of
up to three lines, an absent, good or wrong value from a fixed table (`tests/ask_lines_model*.c`); a plain C model of the
old order, which never calls the module, writes the expected record, and the output must match it byte for byte. Structured
calls are also sent with a tail of the wrong length, a tool past the family, a missing selector or a short scratch, which
must answer `BROKEN`. A raw call sends the input bytes as arguments, with the envelope and `args_bytes` also taken from the
input, after the held counts are set at extremes (0, 1, cap - 1, cap, cap + 1, `0x80000000`, `UINT32_MAX`, random) and up
to four accounts and statements are spoiled (label and IBAN lengths, kind, currency, days, owner); a dropped call must have
no output. Every output is checked with `evcat_layout` and `evcat_values`. A kit delivery with the 2.5 MB book costs tens of
milliseconds in the fuzz build (one input in 16 slowed the run to about 300 a second), so one input in 128 goes through the
kit and the rest straight to the handler.

The standard run (`-seed=1 -runs=200000`) ends clean in about two minutes on the fuzz-mode binary run locally; the build farm
had queued the run for more than nine minutes.

## Mutation check

Thirteen guards were mutated one at a time (`src/` restored after each, `git status` clean). Each failed at least one
directed test and the fuzz (`-seed=1 -runs=200000`, run locally on the fuzz-mode binary):

| Guard | Mutant | Directed test that fails |
|---|---|---|
| tools of the other asks | `< BOOKS_TOOLS` to `<=` | `a_tool_past_the_books_family_is_broken` |
| tail length | `!=` to `>` | `a_tail_unlike_the_arguments_is_broken` |
| scratch size | `< sizeof *scratch` to `< 1` | `missing_books_or_scratch_answer_broken` |
| statement of the account | the owner compare dropped | `submit_statement_argument_errors_in_order` and 2 more |
| statement belongs | `== batch->account` to `!= 0` | `submit_lines_argument_errors_in_order` and 2 more |
| 62 days | `>=` to `>` | `lines_range_errors_in_order` |
| 400 days | `>=` to `>` | `submit_statement_argument_errors_in_order` |
| label owner | the own-account case dropped | `a_change_keeps_what_is_not_given`, `the_same_values_again_change_nothing` |
| fixed IBAN | `== 0` to `!= 0` | `set_account_argument_errors_in_order` and 3 more |
| amount not 0 | `== 0` to `== 1` | `submit_lines_argument_errors_in_order` |
| source file | `== file` to `== 0` | `a_typed_and_a_parsed_statement_are_recorded` |
| account with cash | `CASH` to `BANK` | `lines_range_errors_in_order`, `lines_read_a_range_of_an_account` |
| 7 days | `<= 7` to `<= 8` | `line_combinations_come_after_the_fields` |
