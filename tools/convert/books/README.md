# tools/convert/books

The converter of the old invoices and books records (`systems/club/invoices`, `systems/club/books/{bankbook,recon,fiscal,monthend}`)
into the records of the new Money subsystems `invoices` (scope 4) and `books` (scope 5). It is a `convert_mapping` for the frame
(`tools/convert/frame`) and follows `tools/convert/money`: one system (`BOOKS_CONVERT_SYSTEM` = 1, the Money system), so the
frame writes one `money.imported_call` before the first record (ruling BT1); there is no `invoices.imported_call` and no
`books.imported_call`.

Public: `books_convert.h` (`books_convert_reset`, `books_convert_claims`, `books_convert_mapping`). The context
`books_convert` holds three shadow states (the shared invoices slice, the bankbook and the recon state, about 8 MB together):
keep it in static storage.

## Old kinds and what they become

Every stored kind of the families is claimed (25), nothing else is (test `claims_nothing_else_in_the_families`). The old
commands (0x0E00 to 0x0E05, 0x1000 to 0x1004, 0x1010 to 0x1012, 0x1020, 0x1021, 0x1030 to 0x1033) are never stored; they
reach the new code only as the `request` ordinal of a rejection.

| Old kind | New record | Notes |
|---|---|---|
| 0x0E40 invoices file_added | `invoices.file_added` | path and drive id become the tail; time = `seen_utc` (rule WHEN) |
| 0x0E41 reading_set | `invoices.reading_set` | supplier, number, vat_no, note become the tail; the code parts (EIK, BIC, IBAN) become the inline `eik`, `bic`, `iban` and their lengths; time by RULES |
| 0x0E42 corrected | `invoices.corrected` | as reading_set, time = `decided_utc` (WHEN) |
| 0x0E43 text_set | `invoices.text_set` when it stands alone (a later group), else part of the held record | |
| 0x0E44 marked | `invoices.marked` | note is the tail; time = `decided_utc` |
| 0x0E45 payment_set | `invoices.payment_set` | note is the tail; time = `decided_utc` |
| 0x0E46 rejected | `invoices.rejected` | `command` 0x0E00..0x0E05 becomes request 1..6 |
| 0x1040 bankbook account_set | `books.bankbook_account_set` | copied byte for byte |
| 0x1041 statement_set | `books.bankbook_statement_set` | copied byte for byte |
| 0x1042 line_set | `books.bankbook_line_set` | name, reference, party account become the tail |
| 0x1043 text_set | `books.bankbook_text_set` alone, else part of the line | |
| 0x1044 rejected | `books.bankbook_rejected` | 0x1000..0x1004 become requests 1, 2, 3, 3, 7 |
| 0x1045 voided | `books.bankbook_voided` | `decided_utc` moves to the head time (WHEN) |
| 0x1050 recon member_added | `books.recon_member_added` | the note (sent after all members of the match) becomes the tail of the member that declares `note_len` |
| 0x1051 dissolved | `books.recon_dissolved` | reason is the tail; time moves to the head |
| 0x1052 text_set | `books.recon_text_set` alone, else part of the held record | |
| 0x1053 rejected | `books.recon_rejected` | 0x1010 -> 5, 0x1011 -> 6, 0x1012 -> 5 (note) or 6 (dissolve reason) by the old `kind` byte |
| 0x1060 fiscal device_set | `books.fiscal_device_set` | copied |
| 0x1061 report_set | `books.fiscal_report_set` | copied; the five amounts are not touched |
| 0x1062 rejected | `books.fiscal_rejected` | 0x1020 -> 9, 0x1021 -> 10 |
| 0x1070 monthend marked | `books.monthend_marked` | `decided_utc` moves to the head time |
| 0x1071 closed | `books.monthend_closed` | the seven figures are copied; the time moves to the head |
| 0x1072 reopened | `books.monthend_reopened` | time moves to the head |
| 0x1073 class_set | `books.monthend_class_set` | copied |
| 0x1074 rejected | `books.monthend_rejected` | 0x1030 -> 8, 0x1031 -> 12, 0x1032 -> 13, 0x1033 -> 11 |

Nothing converts to nothing: every old stored kind has a new record.

## Text joins

A held record (reading, correction, file, mark, payment, line, member, dissolve) collects the text parts that follow it in
the same group, in per-field stages. At the end of the group the record is written once with its texts whole as its tail
(in declared order). A text that is not whole at the group end (fewer parts than declared, or a length other than the
declared one) is not written short: its length in the head is 0 and its bit is set in `text_missing`. A text part that
belongs to no held record becomes a lone `*.text_set` if the whole text arrives in the group; a lone text cut off at the end
of the log stops the conversion with the field `text_cut`; a part of an unknown field stops with `text_field`, one without
any owner with `text_without_record`. Rejections that arrive while a record is held are queued behind it.

Pools (BF1): the old counts stay, texts live in bounded pools (invoices 524,288 bytes, bankbook 1 MiB, recon 512 KiB).
After every written record the converter folds it into shadow copies of the real modules; when the module refused a text,
the conversion stops with the field `invoices_pool_bytes`, `bankbook_pool_bytes` or `recon_pool_bytes`, `in_tail` set and
the number of tail bytes of the record as value.

The old reading must carry `fields`, `person` and `decided_utc` 0; the old correction must carry no outcome, review,
confidence or note and a `codes` mask inside `fields & 0x1A`; any other value stops with that field named.

## Amounts

All amounts are integers in cents in both codes and are copied as integers: invoice `net_cents`, `vat_cents`,
`gross_cents` (i32), bankbook statement opening/closing, line amount and balance (i64), recon member amount (i64), fiscal
`amounts[5]` (i64), month figures (7 x i64). None is rounded, scaled or wrapped; tests `*_keep_every_amount`,
`*_are_not_wrapped` convert `INT64_MAX`/`INT64_MIN` neighbours and compare, and the fuzz adds all amounts of the log
(wrapping unsigned) and compares the sum with the sum over the written records.

## Tests, fuzz, mutation

`books_invoices_test`, `books_books_test`, `books_claims_test`; the fuzz `books_fuzz` (see below).

```
buck2 build //tools/convert/books:books_fuzz__bin --target-platforms toolchains//:linux_fuzz --show-full-output
<binary> -seed=1 -runs=200000 -rss_limit_mb=2048
setarch -R <binary> -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048
```
