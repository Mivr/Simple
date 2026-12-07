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

## Tests

`books_invoices_test` (13), `books_books_test` (22: one test per old books kind, amounts, texts cut or alone),
`books_claims_test` (3), `books_checks_test` (8: bytes past an old payload, a reading with a person, a correction with a
note, a text short of its length, the three pools). Out-of-range stored values (for example an invoice amount past
100,000,000 cents, which the catalog bounds) stop the conversion with `CONVERT_RANGE`; they are never clamped.

## Fuzz

`tests/books_fuzz.c`, generator `tests/books_fuzz_gen.c` and checks `tests/books_fuzz_checks.c` (plain C written from the old
behaviour; they never call the module). Up to 40 old records: invoice readings (each after its file), files, marks, bank
lines (after an account and a statement), recon members with notes and dissolutions, month closes, fiscal reports, month
rejections, broken records the converter must refuse (bytes past an old payload, a reading with a person), and raw records of
any claimed kind with any bytes. A reading may announce an EIK and a BIC (its `codes` bits) and then send their text or leave it
out; one left out must stop (`eik_never_arrived`, `bic_never_arrived`), and so must one sent in a shape the old app refuses
(lower-case letters of any length) instead of the old shape (EIK 9 or 13 digits, BIC 8 or 11 upper-case letters). Texts are whole, cut (longer than one part, one part logged) or declared longer than they
are. One of three pools is preset near its capacity for a quarter of the inputs. One input in eight runs the whole frame, the
others call the mapping directly. Checks: only expected results; a shaped log converts, or stops only on a pool that was
preset; a broken record stops; no module refused a text; every written tail has the length its head declares and the letters
the generator wrote; the EIK and BIC of a reading carry the characters the generator sent in the old shape; the total tail bytes and the number of `text_missing` bits equal the model's; the wrapping sum of all
amounts and the sum of the month-rejection requests equal the model's; the counts of every generated kind equal the model's.

Fuzz group (ruling CJ3). The fuzz converts into a group of `KIT_FUZZ_GROUP_BYTES` (256 KiB) instead of the kit's own
4 MiB `GROUP_BYTES` (CH4), so each input clears less memory; the directed tests keep the kit's group
(`the_fuzz_group_is_only_for_the_fuzz`). The
bound, in `tests/books_kit.h`: a fuzz output has at most `KIT_FUZZ_EVENTS` (160) events and deliveries, each payload at
most `KIT_FUZZ_EVENT_BYTES` (1,024 bytes), so it needs at most 160 × `rawfile_event_bytes(RAWFILE_RECEIVED, 1024)` bytes,
and `the_fuzz_group_holds_its_most_events` checks that this fits the group: no group splits, the output is the one the
kit's 4 MiB group gives. Every fuzz run checks the bound (`convert_books_kit_fuzz_fits` in `tests/books_bound.c`: events plus deliveries, and
the payload of every written record) and fails past it; `an_output_past_the_bound_is_seen` shows the check refuses one
event too many and one byte too many, and `an_output_past_the_group_is_refused` that a direct output larger than its
group stops with `CONVERT_FULL`, which the fuzz never accepts. Largest seen over the 200,000 standard runs and the corpus:
83 events and deliveries, a 259-byte payload.

```
buck2 build //tools/convert/books:books_fuzz__bin --target-platforms toolchains//:linux_fuzz --show-full-output
<binary> -seed=1 -runs=200000 -rss_limit_mb=2048
setarch -R <binary> -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048
```

## Mutation check

`tests/mutate.sh` applies each mutant to `src/`, builds the tests (release) and the fuzz, runs the repeatable fuzz, and restores
`src/` with `git checkout` (`git status` is clean for `src/` at its end). Every mutant fails a directed test and stops the
fuzz (standard command, `-seed=1 -runs=200000`), after ruling CJ6 at runs 1,930, 429, 503, 1,315, 439, 601, 789 and 456
in the order of the table. Before ruling CJ4 this was not true of the second: the fuzz never stopped "EIK or BIC announced, never arrived"
in 200,000 runs. The generator never set a reading's `codes`, so no reading announced an EIK or a BIC, and a raw record
reaches that stop only with the code bits set, every other field valid and no code text, which random bytes do not
find. The generator now announces codes and sometimes leaves their text out or sends it in a refused shape
(`must_stop`). `fuzz_valid_bytes`, the input of the pinned digest and of `books_invoices_direct_test`, sends every
announced code in the old shape (ruling CJ6); the digest is unchanged and the invoices differential agrees.

| Guard | Mutant | Directed test that fails |
|---|---|---|
| pool check (BF1), `books_convert_emit.c` | a refusal of any cause names the pool field | `a_line_past_the_bankbook_pool_stops`, `a_reading_past_the_invoices_pool_stops`, `a_note_past_the_recon_pool_stops`, `a_refusal_of_another_cause_is_not_a_pool_stop` |
| EIK or BIC announced, never arrived, `books_convert_invoices.c` | not stopped | `an_announced_eik_that_never_came_stops`, `an_announced_bic_that_never_came_stops` |
| zero bytes past an old payload, `books_convert.c` | not checked | `bytes_past_the_old_payload_stop` |
| month rejection request, `books_convert.c` | 0x1033 gives 10 | `month_rejected_maps_each_command` |
| a text is whole only at its declared length, `books_convert_text.c` | any whole text counts | `a_text_short_of_its_length_is_missing` |
| a code text arrives only in the old shape (CJ6), `books_convert_text.c` | any one-part code text arrives | `a_lower_case_bic_never_arrives`, `an_eik_of_another_shape_never_arrives` |
| reading `person` must be 0, `books_convert_invoices.c` | not checked | `a_reading_with_a_person_stops` |
| time field of a close, `books_convert_plain.c` | at 4 instead of 8 | `month_closed_keeps_every_figure`, `month_reopened_carries_its_note` |

## Ambiguities and choices

- The pool check: after each written record it is folded into shadow copies of the real modules. A rise of `n_refused`
  stops the conversion; it names the pool field only when the rise equals the prediction from the pool's free room (cap minus
  used, before the put) and the text length. Any other rise stops with the field `text_refused` (for example a text for a
  record the module does not hold). A lone text (a later group) is accepted only when the module holds the record.
- An EIK or BIC announced (declared length above 0) and not whole is no longer turned into length 0: the converter stops with
  the field `eik_never_arrived` or `bic_never_arrived` at the record's position, and the conversion report counts it as a stop
  (ruling O: the data is never altered). The new catalog has no field for a pending code (only a length), so there was nothing
  to use instead. The IBAN keeps its `INVOICES_MISSING_IBAN` bit.
- A code text arrives only as the old fold takes it (ruling CJ6): one part (`n_parts` 1) and the old app's code format, else
  it counts as not arrived (the stop above; for the IBAN, the missing bit). The old fold (`fold_text` and `code_part_ok` in
  `systems/club/invoices/invoices/src/invoices_fold.c`) rejects any other code text and leaves the code pending, so the old
  app shows the invoice incomplete; the converter used to copy such a text into the reading and the new module dropped it,
  losing the pending state (seed 7, invoice 1 of the differential with codes sent: problems 100 old, 36 new). The format is a
  by-value port of `invoices_code_format_ok` (`systems/club/invoices/invoices/src/invoices_codes.c`) in
  `src/books_convert_code.c`: EIK 9 or 13 digits; BIC 8 or 11 characters, the first 4 upper-case letters, the rest
  upper-case letters or digits; IBAN 15 to 34 characters, 2 upper-case letters, 2 digits, then upper-case letters or digits.
  The check digits are not part of the format (the old app reports them as `EIK_CHECK` and `IBAN_CHECK`). A wrong code text
  followed by a right one, which the old fold would take second, stops on the second part (`part`). Tests
  (`books_codes_test`, by value, old side and new side): BIC `abcd` and `deutdeff` stop with `bic_never_arrived` and the
  old app's problems are 68 (missing, incomplete); `DEUTDEFF` and `DEUTDEFF500` arrive, problems 4 on both sides, views
  equal; EIK `abcd`, `1234567890` and `12121212a` stop with `eik_never_arrived` (old problems 68); `121212121` arrives
  (4 on both sides).
  Over the 200,000 standard runs of `books_fuzz` (`-seed=1`), a check build that folds every converted output with the old
  `invoices` library and the new `money_invoices` (the views of `books_invoices_direct_test`) compared 121,637 invoices
  in 77,448 converted runs and found none that differ.
- Recon notes: only the member with `note_len` above 0 receives the note.
- A text cut off inside a group (fewer parts than declared) is not an error: the record is written with the text missing. Only
  a lone text cut at the end of the log stops.
- Differential test against the old code (120 seeds of the fuzz generator in a valid mode: small fiscal amounts, earlier months, a
  fiscal device logged first):
  - invoices: direct. The old `invoices` library and the new `money_invoices` link into one binary (`books_invoices_direct_test`;
    two translation units, because the two headers clash on enumerators). Every invoice that exists on either side is compared:
    state, gross, date, due day, found day, IBAN, twin, check fields, problems and seven text fields. Invoices that exist on
    neither side are skipped: the old code keeps a text for an invoice it does not hold, the new accessor returns empty.
  - bankbook, recon, fiscal, monthend: pinned digest (the method of T651a), because the old and new libraries define the same
    global names and cannot link. `books_old_digest_test` links the old libraries, folds the old log and checks an FNV digest
    (lines, matches, closed months, fiscal reports, with counts of what was seen) against `tests/books_pinned.c`;
    `books_new_digest_test` converts the same logs, folds with the new libraries and checks the same constant.
