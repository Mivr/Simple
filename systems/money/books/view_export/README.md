# books view_export

A pure, stateless view module. It turns the answers of the month-end export tool into the old closetool export texts, byte for
byte. It holds no state and takes no tick. It reads the eight selectors `books.months`, `books.book`, `books.matches`,
`books.fiscal`, `money.ledger_shared`, `money.invoices`, `money.sales_shared` and `money.venue`, plus scratch, and emits one
`call.reply` per answer.

The facts come from the modules that own them: `monthcheck_invoice_counted` (which purchases count), `monthend_month_closed`,
`monthend_month_of`, `monthend_class_held`, `monthend_fiscal_waived`, `bankbook_statements_of`, `bankbook_active`,
`bankbook_account_label`, `bankbook_line_euro`, `fiscal_reports_held`, `fiscal_active`, `fiscal_expected_of`, `recon_matches_of`,
`recon_members_of`, `recon_line_matched`, `recon_transit` and `money_invoices_gross_cents`. Names and labels come from
`books_labels` (closetool form: an empty account label prints "account N"). No rule of another module is copied.

## What is mine

- `books.answered_export` for tool 18 `export_month` of `ask_close`, and only that tool. Every other tool is answered with
  nothing; `only_the_export_tool_is_answered` (basic_test) checks it. Tools 10, 11, 19 and 20 are `view_status`, 12 to 15
  `view_devices`, 16 and 17 `view_pnl`.
- Outcome READ: part manifest (text) or one of the CSV parts files, bank_lines, fiscal, purchases, cash, with offset paging.
- Outcome REFUSED with reason NOT_CLOSED: "Refused: YYYY-MM is not closed; close it first.", as an error.
- Text outcomes (BAD_ARGUMENTS, BROKEN): the tail plus a newline, as an error; an empty tail gives
  "the month-end tools are not available.".

## Closetool's own logic, kept here

Two rules have no owner module and stay in the view, as closetool had them:

- Cash without documents: the net of the undocumented reasons of live, balanced matches whose first member is a cash entry of
  the month. A cash out entry is exported only when a live match documents it (an invoice or a reason other than undocumented);
  cash in is always exported.
- The own-transfer pairing: an own-transfer reason on a bank line names the other account when a line of another account, not
  void, booked within 7 days, with the opposite euro amount, also holds an own-transfer match (among its first 4 matches); else
  "in transit". A cash subject is always "in transit".

## Choices

- Every selector and scratch are required, else the broken text. `text_bytes` must equal the tail length, else the broken text.
- READ for a month that is not closed (no closed month row) is the broken text: the tool answers READ only for closed months.
- A month that is not the first day of a month, a part outside 1..6, or a reason other than NOT_CLOSED on a refusal is the
  broken text. Any offset is accepted; an offset past the end shows the header only (the cash part then still ends with its
  totals row when the offset is short of it).
- Paging is the old one: a budget of 24000 - 128 shown characters; the header is not a row; once a row does not fit, no later row
  is shown; the cut line says how many rows were left and the next offset.
- The explanation of one row is built in a 2048-byte scratch buffer with the old sticky overflow.
- The scratch (`view_export_scratch`, 2688 bytes) holds the explanation and the match and member lists, so no stack frame passes
  512 bytes.
- The both-held glue of the manifest's device lines (`fiscal_reports_held` to `books_labels_put_held`) is the same 25 lines as in
  `view_devices`; a shared home would be `books_labels`, which may not read `fiscal`.
- The purchase kind word comes from `books_labels_invoice_kind_word`; the same table lives in the invoices subsystem helper
  `invoices_lines`, which the books may not use.
- Nothing in the export is padded: `aligned_lines_follow_the_column` (month_test) checks that no line of any part carries leading
  or doubled spaces.
- A manifest past the rows text limit (32767 characters, thousands of waivers) replies with the overflow flag and no text; the old
  text buffer behaved differently there. Not reachable with real books; not tested.

## Size

The port budget was 780 lines; `src/` and the header are 1410 lines (1255 not blank), 630 over. The old export is about 1000
lines on its own (`closetool_export*.c` and `closetool_page.c`) and leaned on closetool's shared words and labels. The port adds
the handler, plan and reads (about 200 lines), writes each value as its own rows call instead of one buffer append, and splits
functions to the 20-line limit.

## Tests and fuzz

Directed tests are in `tests/`; each is a c_test target (basic, month, bank, cash, purchases). The worked examples of the old
tests (the manifest, the fiscal part, the bank line of match 240, the cash rows, the paging line and the refusal) are copied byte
for byte. `tests/view_export_model*.c` is a plain-C model of the old texts that never calls the module (it reads the same facts)
and produces the full reply text. The fuzz `view_export_fuzz` builds random accounts, statements, lines, matches, cash, counts,
invoices, devices, reports, receipts, waivers and closed months (one input in 24 with 450 lines, to page), and compares the module
with the model: one input in 64 goes through the event kit, the rest call the handler directly. Repeat a run with:

    setarch -R <binary> -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048

(about 75 seconds). `tests/mutate.sh <worktree>` applies 54 mutations one at a time, runs the tests and the fuzz, restores `src/`
and prints `git status`. Set `ONLY=<regexp>` to run some.
