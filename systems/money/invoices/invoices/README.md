# invoices.invoices

Money's invoices domain module (task T646a of `plan/wave5/port.md`, row T646a; subsystem `invoices`, slot 4 of Money). It
takes the requests of the `invoices` catalog (`systems/money/invoices/catalog`) and answers them, as the old reactor of
`systems/club/invoices/invoices` (`invoices_react*.c`) and the state checks of the old tool `invtool` did. It has no
state of its own (`.state_bytes = 0`, rule AE1): it reads three shared selectors and emits facts that the shared fold
`money.invoices` (T642d) folds.

| Reads | Module | What for |
|---|---|---|
| `money.invoices` (0) | `systems/money/shared/money_invoices` | records, checksums, text slots and pool room, the IBAN table |
| `money.ledger_shared` (1) | `systems/money/shared/money_ledger_shared` | a cash entry of a link: known, voided, direction |
| `money.bank` (2) | `systems/money/shared/money_bank` | a payment request of a link: unknown, requested, paid, cancelled |

The link of a record (`money_invoices_link`, "Notes from T642d") is built here from those two reads
(`invoices_link_of`): `request_status` from `money_bank_request_state`, `entry_live` from a ledger entry that exists and
is not voided. The list filters and `cash_candidates` of the old module serve only the replies (`invtool_list`,
`invtool_cash`), so they belong to `view_list` (T646d) and the books tasks, not to this module.

## Handlers

| Request | Emits (at most) | Answer |
|---|---|---|
| `invoices.submit_file` | `file_added` 1, `text_set` 2, `rejected` 1 | `answered_files` |
| `invoices.submit_reading` | `reading_set` 1, `rejected` 1 | `answered_files` |
| `invoices.correct` | `corrected` 1, `rejected` 1 | `answered_list` |
| `invoices.link_payment`, `invoices.unlink_payment` | `payment_set` 1, `rejected` 1 | `answered_list` |
| `invoices.mark_not_invoice` | `marked` 1, `rejected` 1 | `answered_list` |
| `invoices.set_payment` (external: `payreq`, books) | `payment_set` 1, `rejected` 1 | none (catalog README) |

A request whose `call_request` is outside the catalog's ranges (tool, caller, reserved byte, argument bytes, system,
slot) is dropped with no output, as the ledger module does. A refusal is the fact `rejected` (the old `command` ordinal:
1 add_file, 2 put_reading, 3 correct, 5 mark, 6 set_payment; the old reason; the invoice and reference as given; field
0) and then the answer with outcome `REFUSED` and `refusal` the reason. The old "nothing" (`INVOICES_NOTHING`) is
outcome `DONE` with result `UNCHANGED` and no fact; `set_payment` emits nothing then. The person is
`call.ticket.person` (`set_payment`: its `person`), the time is the head's seconds, 0 when unknown (D11); a check of
the old "decided_utc > 0" is a time of more than 0 seconds.

The checks run in the old order, the first failure wins:

- `submit_file`: BAD_FIELD (size 0, time, `modified_utc` outside 0..4,102,444,799, MIME outside 1..5, reserved bytes,
  an all-zero checksum, a path of 0 or more than 255 bytes or with a control byte or bad UTF-8, a Drive file id of 0 or
  more than 64 bytes or other than letters, digits, `-` and `_`, a tail that is not path then id), then a known checksum
  (UNCHANGED, with the known invoice), FULL (8,192 records), TEXTS_FULL (pool room for path and id).
- `submit_reading`: BAD_FIELD (the old `reading_fields_ok`: invoice 0, outcome outside 2..5, reserved bytes; for READ a
  kind outside 1..4, method above 4, flags beyond printed-paid and Claude, currency above 999, a confidence above 100,
  text and code lengths; for the other outcomes every value, length, code and confidence 0, flags only Claude, a note of
  1 to 160 bytes; texts printable UTF-8, the VAT number 4 to 14 bytes of two capitals then capitals and digits, EIK 9 or
  13 digits, BIC 8 or 11 of four capitals then capitals and digits, IBAN 15 to 34 of two capitals, two digits, then
  capitals and digits), BAD_DATE, BAD_AMOUNT, UNKNOWN, PERSON_DECIDED, UNCHANGED (the old `same_reading`), ALREADY_READ,
  TEXTS_FULL.
- `correct`: BAD_FIELD (the old `correction_fields_ok`: invoice, fields, person, time, flags beyond printed-paid,
  reserved bytes, a given field out of range, a field not given that is not 0, texts and codes as above), BAD_DATE,
  BAD_AMOUNT, UNKNOWN, REQUEST_ACTIVE (a payment field, mask 0x580A, on an invoice linked to a requested or paid
  request), UNCHANGED (the old `correction_changes_nothing`), TEXTS_FULL.
- payments (`link_payment` with `paid_by` 2 or 3 and `reference` the cash entry; `unlink_payment` with `paid_by` 0;
  `set_payment` with any `paid_by`): BAD_FIELD (the old `payment_fields_ok` plus reserved bytes and the note tail),
  UNKNOWN (invoice, cash entry or request), then for an unlink NOT_LINKED and REQUEST_ACTIVE, for a link UNCHANGED (the
  same link again, not "elsewhere"), NOT_PAYABLE (not read, or a credit note), UNUSABLE (a voided or incoming entry, a
  cancelled request), ALREADY_LINKED (the current link is live), TEXTS_FULL.
- `mark_not_invoice`: BAD_FIELD, UNKNOWN, ALREADY_MARKED, LINKED, TEXTS_FULL.

## Texts, the pool and the IBAN table (BF1, D9, D10, D12)

A request carries its texts in its tail and the fact carries them on (D10: no text parts). TEXTS_FULL is decided up
front with the pool policy of `money.invoices`: a text that fits its slot's room is written in place, a longer one takes
new pool bytes, so the room a request needs is the sum, over its non-empty texts longer than their slot's
`money_invoices_text_capacity`, of their lengths, and it must not pass `money_invoices_space_of(...).text_free`. The
fold therefore never refuses a text of a fact this module emitted.

A known file whose record lacks its path or Drive file id (`MONEY_INVOICES_MISSING_PATH`, `_DRIVE_ID`, as the
converter can leave it) gets a `text_set` for each, path first, when it fits the pool (the old tool's `send_if_waiting`);
the answer says `TOPPED_UP`, and `TEXT_INCOMPLETE` when one did not fit. The answer of `submit_file` carries the path and
the Drive file id of the request in its tail whenever the tail split held, so the view can say a copy is not recorded.

A reading or correction with an IBAN that is not in the table while the table is full (1,024 entries) is accepted
without that IBAN: the fact has `iban_len` 0 and `text_missing` `INVOICES_MISSING_IBAN`, and the answer the flag
`IBANS_FULL` (D9: one request gives the old partial outcome, where the old tool's separate IBAN part was refused). An
unchanged reading answers `TEXT_INCOMPLETE` when the record still lacks one of its reading texts and `IBANS_FULL` when
it lacks its IBAN and the request's IBAN still cannot be held.

## Answers

- `answered_files`: `invoice` (0 when above 8,192), `outcome`, `result`, `refusal`, `reading_state` (the request's
  outcome when 2..5), `flags`, `path_len` and `drive_id_len` with the texts; `offset`, `text_bytes` and
  `include_unreadable` are 0 (the ask module's).
- `answered_list`: `invoice`, `outcome`, `result`, `refusal`, `given` (the correction's field mask), `entry` (a link to
  a cash entry: the entry; an unlink: the old cash entry when the link was to one; 0 above 6,144), `pay_before` (an
  unlink: `money_invoices_pay_state` before it), `flags` (`WAS_MARKED`, `IBANS_FULL`); the rest 0.

## Limits

All from the catalog (`invoices_limits.h`): 8,192 invoices, 1,024 IBANs, a 524,288-byte pool (BF1, T642d), a path of
255 bytes, a Drive file id of 64, a supplier of 120, an invoice number of 32, a VAT number of 4 to 14, a note of 160,
amounts of +-100,000,000 cents, days 10,957..47,481 or 0, cash entries up to 6,144, requests up to 2,048 (`money.bank`).
Every count read from state is bounded before use (T1): records by `money_invoices_count`, IBANs by the table size,
pool room by `money_invoices_space_of`, a text slot's room by `money_invoices_text_capacity`, cash entries by
`money_ledger_shared_entry`, requests by `money_bank_request_state`.

## Files

| File | Content |
|---|---|
| `invoices.h` | the module and the handler's own constants |
| `src/invoices_glue.c`, `src/invoices_glue.h` | the glue of runtime.md 5.2 and the internal declarations |
| `src/invoices_file.c`, `src/invoices_reading.c`, `src/invoices_correct.c` | file, reading and correction |
| `src/invoices_payment.c`, `src/invoices_link.c`, `src/invoices_mark.c` | the payment rules; link, unlink, `set_payment`; mark |
| `src/invoices_common.c`, `src/invoices_texts.c`, `src/invoices_answer.c` | reads, call, tail, pool and link helpers; text and code shapes; answers |
| `tests/invoices_bench.*`, `invoices_build.c`, `invoices_flows.c` | the kit bench (the real `money.invoices` as a shared instance, fold-less stand-ins for `money.ledger_shared` and `money.bank` that tests preset) and builders |
| `tests/invoices_direct.*` | a direct `ev_view`/`ev_out` sink that calls the handlers and the shared folds (the fuzz's fast path) |
| `tests/invoices_model*.c`, `invoices_model.h` | a standard-C model of the old behaviour over the raw shared states; it never calls this module |
| `tests/*_test.c` | the cases below; `invoices_property_test` runs 3,000 seeded inputs through the fuzz entry |
| `tests/invoices_fuzz.c` | the fuzz entry point (`LLVMFuzzerTestOneInput`, in `invoices_fuzz` only), which calls `invoices_check_input` |
| `tests/invoices_check.c` | `invoices_check_input` (used by `invoices_fuzz` and `invoices_property_test`): stored facts with extreme values folded first, shared presets, then up to four requests compared byte for byte with the model; 1 input in 16 through the kit (with a refold check), the rest direct |

## Old cases

| Old test (`systems/club/invoices/invoices/tests`) | Here |
|---|---|
| file: `a_new_file_gets_the_next_id_and_keeps_the_rest`, `a_known_checksum_adds_nothing`, `the_first_failure_wins_over_a_known_checksum`, `a_mark_makes_a_record_not_an_invoice`, `mark_refusals_in_check_order` | `invoices_file_test`, same names; plus `the_answer_carries_the_path_and_drive_id`, `a_mark_needs_a_person_and_a_time` |
| file: `add_file_refuses_each_bad_field` | `add_file_refuses_bad_numbers`, `add_file_refuses_bad_texts`, `a_tail_that_does_not_match_is_a_bad_field`, `a_good_path_with_unknown_time_is_a_bad_field` |
| file: `other_types_and_null_arguments_produce_nothing` | `a_call_outside_its_ranges_gets_no_answer`; other kinds reach no handler (`invoices_module_test`) |
| reading: all nine | `invoices_reading_test`, same names; `a_read_reading_refuses_each_bad_field` is `..._bad_numbers`, `..._bad_ranges`, `..._bad_texts` |
| correct: all eleven | `invoices_correct_test`, same names; `a_correction_refuses_each_bad_field` is `..._bad_fields` and `..._bad_values` |
| payment: all nine | `invoices_payment_test`, same names; plus `set_payment_refuses_bad_fields_without_an_answer`, `an_unlink_with_reserved_bytes_is_a_bad_field` |
| capacity: `the_last_record_...`, `the_last_pool_bytes_...`, `every_text_declaring_command_...` | `invoices_capacity_test`, same names; plus `a_text_that_fits_its_slot_needs_no_new_bytes` (BF1) |
| capacity: `the_last_iban_entry_is_taken_and_one_more_is_full`, `a_new_iban_while_the_table_is_full_is_refused` | `the_last_iban_entry_is_taken_and_one_more_is_dropped`, `a_correction_with_a_new_iban_while_full_says_so` (D9) |
| capacity: `a_declaration_the_pool_cannot_hold_is_refused_by_the_fold` | the fold's case, `money_invoices` (T642d) |
| text: `a_cyrillic_supplier_name_arrives_in_its_parts`, `a_long_path_arrives_in_parts` | `invoices_text_test`: `a_cyrillic_supplier_name_arrives_whole`, `a_long_path_arrives_whole` (D10) |
| text: `bad_parts_are_bad_fields`, `each_code_format_is_checked`, `ibans_are_interned_across_records` | `bad_texts_are_bad_fields`, `each_code_format_is_checked`, `the_longest_codes_are_taken`, `ibans_are_interned_across_records` |
| text: `a_complete_text_sent_again_is_nothing_and_changed_is_done` | `a_known_file_tops_up_a_missing_path`, `both_missing_texts_are_topped_up_in_one_request`, `a_top_up_that_does_not_fit_is_incomplete`, `an_unchanged_reading_says_a_text_is_still_missing` |
| text: `parts_out_of_order_...`, `part_zero_restarts_...`, `a_text_not_declared_...`, `a_code_part_is_one_whole_part`, `a_code_part_not_pending_...` | not ported: texts and codes travel whole with their request (D10), so there are no parts, orders or pending codes |
| hub: `the_modules_open_in_the_hub`, `commands_through_the_hub_give_one_fact_each`, `replaying_the_logged_facts_rebuilds_every_slice` | `invoices_module_test`: `the_module_opens_in_the_kit_with_the_shared_invoices`, `commands_through_the_kit_give_their_facts`, `replaying_the_journal_rebuilds_the_invoices_state` |
| hub: the two tick cases; `invoices_tick_test`, `invoices_notify_test` | `watch` (T646b) |
| `invoices_fold_test`, `_select_test`, `_review_test`, `_layout_test`, `_replay_test`, `_list_test`, `_names_test` | the shared fold `money_invoices` (T642d) and the views (T646d, e) |

New here: `invoices_stored_test` (T1: counts past their caps, a pool past its end, garbled text references, a huge IBAN
count, stored links with huge references or a `paid_by` out of range, extreme stored readings folded before requests),
`invoices_module_test` (`the_module_declares_its_handlers_and_reads`, `direct_and_kit_give_the_same_outputs`,
`an_answer_echoes_the_call`) and `invoices_property_test`.

## Choices where the contract is open

- Texts are checked as printable (no byte below 0x20, no 0x7F, the old `invoices_printable`) and as UTF-8; the old core
  did not check UTF-8 (its texts came from JSON strings); here bad UTF-8 is BAD_FIELD.
- TEXTS_FULL counts only the bytes the pool would really take (in-place texts take none), not the old "all text bytes";
  with BF1's smaller pool this refuses exactly what the fold would have to refuse.
- A known file with a missing text is topped up in the same step; a reading is not (the catalog names `text_set` only
  for a path or Drive file id), and an unchanged reading says what is still missing.
- After an unlink of a link to a cancelled request the reply cannot name the old request: `answered_list` has no field
  for it (`entry` is a cash entry). Named for T646d.

## Fuzz and mutation

The fuzz also presets raw records (reader state, verdict, correction bits, kind, link), fits the pool to a file's
texts, sends clean readings and prefers single payment fields, so that deep guards are reached in 200,000 runs.
Sixteen guard mutants (the `if` conditions of the file, reading, correction, payment, mark and call checks, the
slot room and the tail split) each fail at least one directed test and the fuzz (`-seed=1 -runs=200000`).
