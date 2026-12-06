# money.invoices invoices_ask

The `invoices.ask` module of the `invoices` subsystem of Money: the old `invtool` argument checks, over the merged
`money.invoices` selector (T646a) and the shared cash ledger `money.ledger_shared`. Contract: `plan/wave5/port.md` row T646c
("`invtool` argument cases"), D8, D49, D50 and T1.

## Contract (D8)

The module handles one kind, `call.asked`, and reads two selectors, `money.invoices` and `money.ledger_shared`. It holds no
state; its scratch is `invoices_ask_scratch` (a 256 KiB arena for the argument reader and a 4 KiB text buffer). Each call ends
in exactly one output:

| Tool | Read or refused | Accepted write |
|---|---|---|
| 0 `submit_file` | `invoices.answered_files` | `invoices.submit_file` (tail: path, Drive id) |
| 1 `list_files` | `invoices.answered_files` (`READ`, flag and offset) | - |
| 2 `submit_reading` | `invoices.answered_files` | `invoices.submit_reading` (tail: supplier, number, VAT number, reason) |
| 3 `list` | `invoices.answered_list` (`READ`, filters, tail: supplier) | - |
| 4 `get` | `invoices.answered_list` (`READ`, invoice or md5) | - |
| 5 `correct` | `invoices.answered_list` | `invoices.correct` (tail: supplier, number, VAT number) |
| 6 `link_payment` | `invoices.answered_list` | `invoices.link_payment` (tail: note) |
| 7 `unlink_payment` | `invoices.answered_list` | `invoices.unlink_payment` |
| 8 `mark_not_invoice` | `invoices.answered_list` | `invoices.mark_not_invoice` (tail: reason) |

A refused call answers `BAD_ARGUMENTS` with the old error text (without its line break) in the tail.

## Order of checks

1. An envelope out of range (tool above `CALL_TOOL_MAX`, a reserved byte, a caller, system or slot out of range, `args_bytes`
   above `CALL_ARGS_MAX`) is dropped with no output.
2. A missing or short scratch, a tool from `INVOICES_TOOLS` up, a tail whose length is not `args_bytes`, or arguments that are
   not one JSON object answer `BROKEN` with "the invoice list is not available.". Tools 0 to 2 answer on `answered_files`, the
   rest on `answered_list`.
3. Unknown argument names: "unknown argument: NAME.", the name cut on a character boundary.
4. Each field in the old schema order: presence, type and range first, then the rules that join fields (`reason` unless the
   outcome is `read`, reading fields only with `read`, `to_date` not before `from_date`, either `invoice_id` or `md5`, at
   least one field to correct, either `cash_entry_id` or `paid_elsewhere`), then the lookups: "invoice_id: no invoice N." against
   `money.invoices` and "cash_entry_id: no entry N in the cash ledger." against `money.ledger_shared`.
5. Only then a missing selector answers `BROKEN`, as the old tool answered "not available" after its argument checks.

## Fields

- Codes are normalised by `lib/view/argcode`: EIK 9 or 13 digits (spaces removed), VAT number and BIC upper-cased, IBAN
  upper-cased with spaces removed (shape only), md5 32 hex digits of either case.
- Dates 2000-01-01 to 2099-12-31 as days since 1970; amounts -1,000,000 to 1,000,000 with two decimals, in cents.
- `currency` one of 13 codes, stored as the ISO number. `payment_method` and `document_kind` exact words, stored as 1 to 4.
- `mime_type` any text up to 255 bytes, stored as a kind by the old rule (pdf, image, sheet, document, other).
- `correct` takes the 16 reading fields; an empty text, code or date clears the field, and `fields` has one bit per field
  given. `submit_reading` with outcome `read` and no `document_kind` stores `invoice`.
- `confidence` maps field names to 0..100; `needs_review` lists field names as bits; `extractors` `local_and_claude` sets
  `INVOICES_FLAG_CLAUDE`.

## Decisions

- Arguments that are not an object (`[]`) take the `BROKEN` path, as the reader cannot open them. The old tool answered
  "arguments: give a JSON object."; the ported case expects `BROKEN`.
- A reader that fails without a text (an exhausted arena) answers `BROKEN`.
- A tool number from `INVOICES_TOOLS` to `CALL_TOOL_MAX` answers `BROKEN` on `answered_list`.
- `get` by md5 is resolved here (the first invoice holding that checksum, 0 if none) and carried with `by_md5` and the
  checksum. The list filters are carried as given; the listing, the status texts and the cash candidates belong to the view
  (T646d), which reads the same selectors.

## Old cases not ported

The reply cases of the old `invtool` tests (the texts of a stored reading, link, mark or correction; request status lines;
cash candidates; IBAN table and text-part retries) check the answer that follows the write and belong to the module that
handles the request and to the view. The table, bind, example and fixture cases check the tool table and the old process;
they belong to the catalog golden rows and have no counterpart here.

## Files

| File | Holds |
|---|---|
| `invoices_ask.h` | The scratch, the tool numbers and `invoices_ask_module` |
| `src/invoices_ask_glue.c`, `src/invoices_ask_glue.h` | The module descriptor, emits and the two reads |
| `src/invoices_ask_on.c` | The envelope checks, the tool table and the answers |
| `src/invoices_ask_args.c` | Unknown names, `invoice_id`, `offset`, the md5 decoder |
| `src/invoices_ask_values.c` | The 16 reading fields shared by `submit_reading` and `correct` |
| `src/invoices_ask_file.c`, `src/invoices_ask_mime.c` | `submit_file`, `list_files` and the MIME kinds |
| `src/invoices_ask_reading.c`, `src/invoices_ask_list.c`, `src/invoices_ask_change.c` | The other tools |

## Tests

Five `c_test` targets (`args`, `call`, `request`, `values`, `stored`) run the module in the evtest kit beside the merged
`money.invoices` and a fold-less stand-in for `money.ledger_shared`, with images preset per case. The `call` tests use a direct
harness for the paths the kit refuses (a tail of the wrong length, a missing scratch, missing selectors). The `stored` tests
(T1) preset counts past the caps (`UINT32_MAX`, cap + 1) and below an id.

## Fuzz

`invoices_ask_fuzz` presets the record and entry counts at extremes (0, small, cap - 1, cap, cap + 1, `0x80000000`,
`UINT32_MAX`, random) and folds up to 6 stored `money.invoices` records with extreme values through the module's own folds
before it sends a call of structured or raw arguments. A plain C model (`tests/invoices_ask_model*.c`) writes the expected
record for each structured call, also with the selectors missing, and the output must match it byte for byte. Every output is
checked with `evcat_layout` and `evcat_values`. One input in 16 goes through the kit, the rest straight to the handler.

## Mutation check

Twelve guards were mutated one at a time (`src/` restored after each, `git status` clean). Each failed at least one directed
test and the fuzz (`-seed=1 -runs=200000`, run locally on the fuzz-mode binary):

| Guard | Mutant | Directed test that fails |
|---|---|---|
| `invoices_ask_bound` | `&&` to `\|\|` | `unbound_tools_answer_not_available_after_the_argument_checks` |
| invoice lookup | the lookup inverted | `stored_counts_below_the_id_refuse_it` and 17 more |
| ledger entry lookup | the lookup inverted | `a_link_is_to_a_cash_entry_or_elsewhere` and 4 more |
| tail length | `!=` to `>` | `a_tail_unlike_its_length_is_broken` |
| tool range | `>=` to `>` | `a_tool_past_the_table_is_broken` |
| dates in order | `<` to `<=` | `the_list_carries_its_filters` |
| `get` either | `==` to `&&` | `the_other_tools_fail_in_schema_order` |
| kind default | `== 0` to `!= 2` | `kind_flags_and_signed_amounts_are_read` |
| clearing | low 0 to 1 | `empty_values_clear_fields`, `a_correction_clears_codes_and_dates` |
| reading fields only with `read` | words only | `reading_arguments_fail_in_schema_order` |
| `reason` rule | `!= read` to `> unreadable` | `reading_arguments_fail_in_schema_order` |
| refused or broken | text length `> 0` to `> 40` | the three schema-order tests and more |

## Kind words (T705a)

The kind words are not held here: `invoices_ask_kind` collects `money_invoices_kind_name(k)` for k = 1 up to the first kind with no name (at most 8) and lets `argpick_exact_word` choose among them, so the spellings are exactly the table's (exact case, no alias; as before). `tests/mutate.sh <worktree>` (`ONLY=<regex>`) applies two mutants of that loop (stops early, starts late); each fails a directed test and the fuzz (`setarch -R <fuzz binary> -seed=1 -runs=200000 -reload=0`).
