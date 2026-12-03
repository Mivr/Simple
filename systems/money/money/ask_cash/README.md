# money.ask_cash

The argument module of Money's cash tools (`plan/wave5/port.md` 4.1, 4.5 and the T643e row; `plan/wave5/arguments.md`
"cash (tool module `systems/club/money/ledgertool`)" its order and texts). It reads the raw arguments of a `call.asked`
with `lib/view/args`, `argday`, `argnum`, `argtext` and `argpick` in the order and with the texts of the old
`ledgertool`, looks up what the old tool looked up before it wrote (an entry by id, a replaced entry's fields, the POS
night of `book_till_cash`), and closes every call with one record: an answer for a read or a refusal, a typed request
for a write. Money's other tools (`get_night_income`, `list_income`, `set_night_forecast`) are `ask_money`'s (T643d);
both modules take the same `call.asked`, and this one emits nothing for a tool it does not own.

| Part | Content |
|---|---|
| module name | `money.ask_cash`; descriptor `ask_cash_module` (`src/ask_cash_glue.c`) |
| handles | `call.asked` (`MONEY_CALL_ASKED`, with its tail: the arguments object) |
| emits | at most one of `money.ledger_add`, `money.ledger_void`, `money.ledger_count`, `money.answered_cash_books`, `money.answered_cash_write` |
| reads | `money.ledger_shared` (the cash ledger) and `money.sales_shared` (the POS nights) |
| state | none; scratch `ask_cash_scratch` (arena 262,144 and text 4,096 bytes, 266,240) |
| tool index | `call.ticket.tool` is the row of `money_table`: 3 `list_cash_ledger`, 4 `get_cash_balance`, 5 `get_cash_summary`, 6 `list_cash_counts`, 7 `add_cash_entry`, 8 `void_cash_entry`, 9 `record_cash_count`, 10 `book_till_cash` |

## Order of checks

1. A `call.asked` whose fixed part is outside the ranges the answers accept (`ticket.tool` above 159, a caller outside
   1..3, a non-zero reserved byte, a system outside 1..16, a slot outside 1..5, `args_bytes` above 65,472) is dropped
   without a record, as `calendar.ask`. A tool outside 3..10 is dropped too: it is `ask_money`'s or no tool at all.
2. A missing selector, no scratch or a smaller one, a tail not as long as `args_bytes`, or arguments that are not a
   JSON object (not JSON, a duplicate key, invalid UTF-8, another JSON type): `BROKEN` with the old internal-failure
   text `the cash ledger is not available.` (the old tool's text before any argument check). Read tools answer
   `money.answered_cash_books`, write tools `money.answered_cash_write`.
3. `unknown argument: <key>.` for the first key the tool does not take (`args_known`, the key cut to 64 bytes on a
   character, control bytes kept).
4. The arguments in `ledgertool`'s order; the first failure is `BAD_ARGUMENTS` with the text as its tail and no
   newline (the view adds it):

| Tool | Order |
|---|---|
| `list_cash_ledger` | `from_date`, `to_date` (listing nights 2000-01-01..2099-12-31; defaults: `to_date` the current night, `from_date` 6 nights before it, both clamped), the order and the 366-night length; `kind`, `category`, `direction`; `offset` 0..6656 |
| `get_cash_balance` | `date` (listing night) |
| `get_cash_summary` | `from_date`, `to_date` (both required), order and length; `offset` 0..366 |
| `list_cash_counts` | as the list with a default of 365 nights; `offset` 0..512 |
| `add_cash_entry` | `replaces_entry_id` first (1..6144, must exist; its night, direction, amount, kind, category, till, counterparty cut to 32 bytes and a complete note of at most 768 bytes are copied); `direction`, `amount` (0.01..20000), `counterparty` (1..32 bytes), `note` (1..768 bytes), all required unless replacing; `date` (format; the bound comes last); `kind`, `category`, `till`; `before_count`; then the combination: default kind (expense for out, else income), default category, `kind: not a known kind.` (a copied kind of 7 or more), the kind's direction, the kind's categories, a till only on income, the default night, the bound of the night |
| `void_cash_entry` | `entry_id` (required, 1..6144, must exist), `reason` (required, 1..52 bytes), `before_count` |
| `record_cash_count` | `date` (absent: the current night), its bound; `pieces` (denomination 500..1 to 0..9999), `coins`, `total` (0..100000), `book_difference` (default true), `note` (0..768 bytes); then `give pieces, coins or total.`, the 100000.00 sum and the total that does not match |
| `book_till_cash` | `date` (required) and its bound, `before_count`; then the POS checks below |

A write night is refused with `date: give a night as YYYY-MM-DD between 2000-01-01 and the current night, <night>.`
both for its format and for a night after the current one. The current night is the night (it starts at 12:00
local time, UTC+2 base) of the call's admission time, `head->time_us`; an unknown time (`INT64_MIN`) counts as the
first second of 1970, so every write night is refused (the text names 1970-01-01) and the listing defaults clamp to
2000-01-01.

`book_till_cash` then checks, in the old order, the night of `money.sales_shared` and the ledger: no receipts (or no
night record) `MONEY_TILL_NO_RECEIPTS`; imported night totals only `ONLY_TOTALS`; cash of 0 or less `NO_CASH`; a till
income entry of that night not voided `ALREADY_BOOKED` (its id is the subject); cash above 20000.00 `TOO_MUCH`. Each is
`money.answered_cash_write {NOT_BOOKED}` with the reason, the night and the old text (no newline). The view decides
`isError` from the reason (the old tool answered `NO_RECEIPTS` and `NO_CASH` without an error).

## Outputs

Every record starts with the `call.asked` fixed part copied whole; reserved bytes are zero.

| Record | Fields | Tail |
|---|---|---|
| `money.answered_cash_books {READ}` (1) | list: `first_night`, `last_night`, `kind`, `category`, `direction` (0 when not given), `offset`; balance: `night` and `night_given` 1 when `date` was given; summary and counts: `first_night`, `last_night`, `offset` | none |
| `money.answered_cash_books {BAD_ARGUMENTS}` (2), `{BROKEN}` (3) | nothing else | the text |
| `money.answered_cash_write {NOT_BOOKED}` (3) | `reason`, `night`, `subject` | the text |
| `money.answered_cash_write {BAD_ARGUMENTS}` (4), `{BROKEN}` (5) | nothing else | the text |
| `money.ledger_add` | night, amount, replaces, direction, kind, category, till, `flags` `BEFORE_COUNT` (2) when asked; for `book_till_cash` the POS cash as income/operations, till both, counterparty `POS cash` and the old note (`Cash of N POS receipt(s) of night D, refunds subtracted, tips recorded at the POS included.`, and ` Night not final: receipts taken in up to <local time>.` while the night is not final) | counterparty then note |
| `money.ledger_void` | `entry`, `flags` | reason |
| `money.ledger_count` | `night`, `counted_cents`, `coins_cents`, `pieces`, `flags` (`HAS_PIECES` 1 when counted from pieces or coins, `SETTLE` 2 unless `book_difference` is false) | note |

What the ledger refuses (a replaced entry not voided or replaced twice, an opening that is not first, a line before
a count, a full table, a count before a later line) is the ledger's to judge: the request goes out and the answer
comes from the module that applies it.

## Values from state (T1, D41)

Every stored value is checked before it is used as an index, a size or a count and before arithmetic. A copied kind
is checked against the 7 kinds before it indexes the rule table (`kind: not a known kind.`, text #252, reached only
through a stored entry; `a_replaced_entry_of_an_unknown_kind_is_refused`). A copied counterparty is cut to 32 bytes
and a copied note is dropped above 768 bytes or when incomplete; the text selectors bound the pool offsets. A copied
night is checked by the write bound; a copied amount, direction or till goes to the ledger, which judges it. The POS
cash is compared as 64 bits before it is cast to an entry amount; receipt counts add in 64 bits; dates and times are
clamped before they are printed. The fuzz target folds stored facts with extreme values first (entries with any
night, amount, direction, kind, category, till and text lengths; receipts and marks at the 64-bit ends), then
ordinary facts, and then sometimes writes extremes straight into the states (kinds, nights, amounts, text references,
entry counts, POS cash, receipt counts, sources, the taken-in mark) before it delivers.

## Files

| File | Content |
|---|---|
| `ask_cash.h` | `ask_cash_scratch`, the tool range, the limits and the descriptor |
| `src/ask_cash_on.c` | the handler: envelope, tool range, selectors, scratch, tail, the reader; the answers |
| `src/ask_cash_books.c` | the four read tools |
| `src/ask_cash_entry.c`, `src/ask_cash_rules.c` | `add_cash_entry`: replacement, fields, the kind rules and the combination |
| `src/ask_cash_void.c`, `src/ask_cash_count.c`, `src/ask_cash_till.c` | the other write tools |
| `src/ask_cash_args.c`, `src/ask_cash_words.c` | ranges, entry ids, write nights, flags; the word arguments |
| `src/ask_cash_text.c`, `src/ask_cash_send.c` | dates, amounts and local times in texts; the three requests |
| `src/ask_cash_glue.h`, `src/ask_cash_glue.c` | the glue of `runtime.md` 5.2 |
| `tests/ask_cash_bench.c`, `_seed.c`, `.h` | the bench: the money catalog with this instance and the real `money.ledger_shared` and `money.sales_shared` as shared instances on the kit; seed states built by their own folds and preset before each call; a direct harness |
| `tests/ask_cash_args_test.c` | every case of the old `ledgertool_args_test.c`, under its old name |
| `tests/ask_cash_amount_test.c` | the argument cases of the old `ledgertool_amount_test.c` |
| `tests/ask_cash_till_test.c` | the POS checks and the booking request of the old `ledgertool_till_test.c` |
| `tests/ask_cash_entry_test.c`, `tests/ask_cash_count_test.c` | the requests of the old entry, count, void and example cases |
| `tests/ask_cash_books_test.c` | the fields of the read answers: defaults, filters, clamps, the start of a night |
| `tests/ask_cash_call_test.c` | broken and dropped calls, tools of `ask_money`, the call prefix, one record per call, unknown time |
| `tests/ask_cash_stored_test.c` | stored extremes (T1) and text #252 |
| `tests/ask_cash_model*.c`, `.h`, `tests/ask_cash_fuzz.c` | structured arguments over states of stored extremes against a model in plain C written from the old tool, and arbitrary fixed parts and tails; the inputs that ask for the kit go through it on every fourth call (the fuzzer favours them), the rest straight to the handler |

## Old cases not ported here

- Reply cases (the lines of the list, the balance, the summary, the counts, `Added entry`, `Booked entry`, the count
  verdicts, the paging, the warnings, the imported lines, the examples) are the cash view's and the ledger handler's
  (T643c, T643g, T643h); here the answers and requests they print from are pinned. Ledger refusals (opening not first,
  not voided, already replaced, before a count, a full ledger, a count before a later line, a difference above one
  entry, full lists) are the ledger module's: this module sends the request
  (`an_opening_balance_is_sent_for_the_ledger_to_judge`, `an_entry_not_voided_is_sent_for_the_ledger_to_judge`,
  `a_count_of_an_earlier_night_is_sent_for_the_ledger`, `a_difference_larger_than_an_entry_is_sent_for_the_ledger`).
- `every_tool_refuses_arguments_that_are_not_an_object` keeps its name and now answers `BROKEN` with the
  internal-failure text, not `arguments: give a JSON object.` (`arguments.md` 1: unreachable through the families;
  `args_open` refuses a non-object, as in `calendar.ask` and `people.ask`). Calls the old tests made with no
  arguments send `{}`. `without_the_ledger_every_tool_says_so` runs the handler without its selectors.
- The old `"amount":1.` case was skipped by the old test as not JSON; here it is `BROKEN`.
- Fake, bind, table and schema cases (`ledgertool_fake_test.c`, `ledgertool_meta_test.c`) have no counterpart: a
  failed submit cannot happen (the host stores first), the selectors are the runtime's view, and the tool rows are
  the catalog's (T601a).

## Mutation check

| Guard | Mutant | Killed by |
|---|---|---|
| `ask_cash_rules.c` kind against the 7 kinds | `>=` to `>` | `ask_cash_stored_test`; fuzz (UBSan, run 34,872) |
| `ask_cash_entry.c` copied counterparty cut to 32 bytes | `> 32` to `> 800` | `ask_cash_stored_test`; fuzz (run 49,740) |
| `ask_cash_till.c` POS cash at most 20000.00 | `<=` to `<` | `ask_cash_till_test`; fuzz (run 32,463) |
| `ask_cash_on.c` tool below the table size | `<` to `<=` | `ask_cash_call_test`; fuzz (run 27,613) |
| `ask_cash_on.c` tail exactly `args_bytes` | `!=` to `>` | `ask_cash_call_test`; fuzz (run 5,089) |
| `ask_cash_args.c` write night not after the current one | bound dropped | `ask_cash_args_test`, `_call_test`, `_stored_test`; fuzz (run 5,580) |

Each mutant was built and run with `toolchains//:linux_san` and the fuzz `-seed=1 -runs=200000`; the clean fuzz ends
200,000 runs in 38 seconds.
