# money.invoices

The system-scope selector of Money that folds the facts of the `invoices` subsystem into the records, the IBAN table and
the texts of the old `invoices` slice (`plan/wave5/port.md` section 2.1, 4.1, 4.5, D5, D12, D15, D36, D49, D50 and the
T642d row of section 11.4; rulings T1, AD1, AE4, BF1; `decisions.md`, "Notes from T640d"). It is fold-only: no handler, no
read, no slot, no scratch. It replaces the two states and the selectors of `systems/club/invoices/invoices`
(`invoices_slice_t`, `invoices_texts_t`, `invoices_fold`, `invoices_texts_fold` and the selectors `invoices_record`,
`_exists`, `_by_checksum`, `_state`, `_gross_cents`, `_iban`, `_code`, `_text`, `_date`, `_due_day`, `_found_day`, `_twin`,
`_check_fields`, `_problems`, `_notify_dates_hold`, `_pay_state`, `_waiting`, `_of_request`, `_of_ledger_entry`,
`_space`). The modules `invoices`, `watch`, `invoices_ask`, `view_list` and `view_files` of the invoices subsystem, the
bank (`payreq`, `bank_ask`), the books and the money views read it.

| Part | Content |
|---|---|
| module name | `money.invoices`; descriptor `money_invoices_module`; C prefix `money_invoices` (D50) |
| selector | `money.invoices` (`money_invoices_slice`, 2,134,048 bytes: 8,192 records of 192 bytes, 1,024 IBAN entries of 36 bytes, five counters, a text pool of 524,288 bytes), the one member of `money_invoices_state` |
| folds | `invoices.file_added`, `invoices.reading_set`, `invoices.corrected`, `invoices.text_set`, `invoices.marked`, `invoices.payment_set`, `invoices.rejected` (catalog `systems/money/invoices/catalog`, all external) |
| reads | none |

## Pools (BF1)

The old state was two slices: 8,192 records of 136 bytes with an IBAN table of 1,024 entries (1,150,992 bytes) and a text
slice of 2,031,632 bytes (seven slots of 8 bytes for each of the 8,192 invoices and a pool of 1,572,864 bytes), 3,182,624
bytes together. The counts stay (BF1): 8,192 records and 1,024 IBANs. The seven text slots of each invoice (supplier, VAT
number, invoice number, path, Drive file id, reader's note, person's note) are now eight-byte references in the record
(`money_invoices_text`: offset, length, capacity) into one pool of **524,288 bytes** (old: 1,572,864); the record is the old
136 bytes (the old `pending` mask is now `text_missing`) followed by the 56 bytes of references. A text that does not fit
is refused where the old module refused only at its counts: the fold leaves the slot empty, counts it in `n_refused` and
sets its bit in `text_missing`, and the handler (T646a) refuses a request whose texts do not fit with `TEXTS_FULL`, as the
old handler did, deciding it from `money_invoices_space_of` and `money_invoices_text_capacity`. This is an accepted
difference of kind "capacity" (BF1); the converter (T651b) stops with the kind and the sizes if the texts of a log do not
fit. A step of a Money module that reads this part digests 2.1 MB (AW4); the old state would have been 3.2 MB.

A text is stored with the policy of the pool, which the model of the fuzz repeats: an empty text clears the slot (its
reserved room stays); a text no longer than the room the slot already has (`capacity`) is written in place; any other text
takes the next bytes of the pool (`text_used` rises by its length, the old room is not reused); a text that fits neither
way empties the slot and is counted in `n_refused`. A fact applied twice therefore gives the same bytes as applied once.

## Fold rules

The old facts carried texts as `textparts` sequences and the codes as parts; the catalog (T640d) carries the texts as the tail
of the fact and the three codes inline, so the old `codes` mask and `pending` mask are gone: a code is present when its
length is above 0, and a correction with a code bit in `fields` and length 0 clears it, as the old fold did.

| Fact | Effect | Counted in `n_rejected` and nothing else changed |
|---|---|---|
| `invoices.file_added` | an invoice that is known (1 to `n_records`) changes nothing and is not counted; the next invoice (`n_records + 1`) gets a new record: state NEW, size, checksum, MIME, `modified_utc`, `seen_utc` from the head, path and Drive file id from the tail | an invoice that is not the next, 8,192 held, `path_len` above 255, `drive_id_len` above 64, a tail that is not path plus Drive file id |
| `invoices.reading_set` | the values of the old `copy_reading` replace those of the record (reading state, days, amounts, currency, kind, method, flags, review, confidence); the four texts (supplier, number, VAT number, reader's note) are replaced from the tail, a length 0 clearing the slot; the three codes are replaced from the inline arrays, a length 0 clearing the code; the verdict, the person layer and the payment link stay | an unknown invoice, a text length above its limit (120, 32, 14, 160), a code length above its array (13, 11, 34), a tail that is not the four texts |
| `invoices.corrected` | the numbers of the fields in `fields` (bits 7 to 16, bit `field - 1`) are copied; the texts and codes of the fields in `fields` are replaced (supplier, number, VAT number; EIK, IBAN, BIC), a length 0 clearing; `corrected` gets the bits of `fields`, `review` loses them, the verdict is "invoice", `decided_by` the person, `decided_utc` the head's time; a kind still 0 becomes "invoice" unless the correction set it | an unknown invoice, a length above its limit, a tail that is not the three texts |
| `invoices.text_set` | the text of the slot of `field` (1, 3, 6, 17 to 20) is replaced; a text that fits clears the slot's `text_missing` bit | an unknown invoice, a field that has no slot, `text_bytes` 0 or above its limit, a tail that is not the text |
| `invoices.marked` | the verdict is "not an invoice", `decided_by` and `decided_utc` are set; the person's note is replaced from the tail (a length 0 clearing it) | an unknown invoice, `note_len` above 160, a tail that is not the note |
| `invoices.payment_set` | `paid_by` and `paid_ref` are set; for "paid elsewhere" the person's note is replaced from the tail, for any other `paid_by` the note and its tail are not read | an unknown invoice, `note_len` above 160, a tail that is not the note |
| `invoices.rejected` | nothing but the count | never |

A code that is not of the shape of its kind (EIK: 9 or 13 digits; IBAN: 15 to 34 characters, two capital letters, two digits,
capitals and digits; BIC: 8 or 11, four capital letters, capitals and digits) is not stored: the fold clears the code, counts
it in `n_rejected` and applies the rest of the fact. The same happens to an IBAN when the table holds 1,024 entries and the
IBAN is new; the bit `MONEY_INVOICES_MISSING_IBAN` is then set. An IBAN is stored once in the table (entries are shared by
the records that name it) and a record keeps the index of its entry.

`text_missing` of a record (bits `MONEY_INVOICES_MISSING_*`: one bit for each of the seven text slots and 128 for the IBAN) is
the old "text incomplete" condition: the fold sets the bits the fact carries in its own `text_missing` (D12) and the bit of
every text or IBAN it could not store, and clears the bit of a slot or code a fact stored. `money_invoices_problems` reports
`MONEY_INVOICES_PROBLEM_INCOMPLETE` while any bit is set.

Times are the head's: `seen_utc` of a new record and `decided_utc` of a correction and of a mark are `time_us / 1,000,000`,
0 when the time is unknown (D11); a payment sets no time, as before.

Every counter saturates at `UINT32_MAX`. A stored `n_records` or `n_ibans` above its array never indexes past it (the used
count is the smaller of the two), a stored `text_used` above the pool leaves no room, a stored text reference past the pool is
never read or written (it is treated as empty and its room as zero), a stored IBAN entry length is cut to the array, the
sums of days and amounts are made in 64 bits and cut (T1), and the time functions clamp.

A fact applied twice gives the same bytes as applied once (a known `file_added`, the equal texts, the same links); a replay of
the facts into a zero part gives the same bytes (`refold_gives_the_same_state`, `replaying_every_fact_rebuilds_the_slice`). A
copy folds the fact of a refused step like any input (AE4): `a_refused_step_still_copies_the_fact` and one test for each of
the other six entries.

## Selectors

All take `const money_invoices_slice *` and treat NULL as an empty part. Pointers and strings point into the part and are valid
until it is next folded.

| Function | Old | Returns |
|---|---|---|
| `money_invoices_record_of`, `_exists`, `_count` | `invoices_record`, `invoices_exists`, `invoices_used` | the record of an invoice (NULL when none), whether it exists, `n_records` cut to 8,192 |
| `money_invoices_by_checksum` | `invoices_by_checksum` | the lowest invoice with that MD5 (0 when none) |
| `money_invoices_state_of` | `invoices_state` | the effective state: the person's verdict first, a correction makes "read", else the reader's state |
| `money_invoices_gross_cents` | `invoices_gross_cents` | the gross in euro cents of a read invoice (0 for another currency than euro or lev, negative for a credit note) |
| `money_invoices_code`, `_iban_of` | `invoices_code`, `invoices_iban` | an EIK, BIC or IBAN as stored; the IBAN of a read invoice when its check digits are right |
| `money_invoices_text_of`, `_text_capacity` | `invoices_text` | the text of a slot by its field number; the room a slot has in the pool |
| `money_invoices_found_day`, `_date`, `_due_day` | the same names | the local day of `seen_utc`; the printed issue day or the found day; the printed due day or the issue day plus 14 (cut at the range) |
| `money_invoices_twin`, `_check_fields`, `_problems` | `invoices_twin`, `invoices_check_fields`, `invoices_problems` | the lowest other read invoice with the same EIK and number; the review bits plus the missing key fields; the problem bits |
| `money_invoices_notify_dates_hold`, `_should_notify` | `invoices_notify_dates_hold`, `invoices_should_notify` | the date rules of the unpaid notification (the 14 and 60 days, the day the file arrived); with the pay state |
| `money_invoices_pay_state`, `_link_live` | `invoices_pay_state`, `invoices_link_live` | the pay state and the liveness of the link of an invoice; the status of the request and of the cash entry are given by the caller in a `money_invoices_link` (this module reads neither the bank nor the ledger) |
| `money_invoices_waiting`, `_of_request`, `_of_ledger_entry` | `invoices_waiting`, `invoices_of_request`, `invoices_of_ledger_entry` | files waiting to be read (a `money_invoices_page` carries the buffer, the skip and the matched count), invoices linked to a request or a cash entry |
| `money_invoices_space_of` | `invoices_space` | the free records, IBAN entries and pool bytes |

## Files

| File | Content |
|---|---|
| `money_invoices.h` | state types, constants, selector functions, `money_invoices_module` |
| `src/money_invoices_glue.h`, `.c` | the glue of runtime 5.2 (seven fold thunks, tables, descriptor) |
| `src/money_invoices_fold.c`, `money_invoices_fold_reading.c`, `money_invoices_fold_correct.c` | the seven folds |
| `src/money_invoices_texts.c`, `money_invoices_codes.c`, `money_invoices_find.c`, `money_invoices_part.h` | the pool, the codes and the IBAN table, the helpers |
| `src/money_invoices_select.c`, `money_invoices_review.c`, `money_invoices_pay.c` | the selectors |
| `tests/money_invoices_bench.c`, `.h` | the bench (a test kit): Money's `invoices` subsystem with the catalog, a test-only refuser and this module; fact builders |
| `tests/money_invoices_module_test.c` | the descriptor, the layout, the pools |
| `tests/money_invoices_fold_test.c` | the old `invoices_fold` cases and one test per entry |
| `tests/money_invoices_refused_test.c` | `a_refused_step_still_copies_the_fact` for each of the seven entries |
| `tests/money_invoices_select_test.c` | the old `invoices_select` cases |
| `tests/money_invoices_review_test.c` | the old `invoices_review` cases |
| `tests/money_invoices_notify_test.c` | the old `invoices_notify` cases (the date and pay rules) |
| `tests/money_invoices_list_test.c` | the old `invoices_list` cases that read this state only, texts and space |
| `tests/money_invoices_capacity_test.c` | the old `invoices_capacity` cases as facts: 8,192 records, the pool, 1,024 IBANs |
| `tests/money_invoices_codes_test.c` | the old `invoices_text` cases of the codes: formats, interning |
| `tests/money_invoices_replay_test.c` | the old `invoices_replay` cases: the facts of a mixed history, byte by byte |
| `tests/money_invoices_range_test.c` | every layout a fact can break |
| `tests/money_invoices_stored_test.c` | counts, references, sums and times of a stored part past their limits |
| `tests/money_invoices_model.c`, `.h` | the model of the fuzz: plain C, written from the old behaviour and the pool policy, on its own copy of the part |
| `tests/money_invoices_fuzz.c` | up to 64 stored facts with extreme values (a tail one byte too long or too short in 1 of 20 direct calls) against the model, on one of ten preset parts (empty, standard, pool nearly full, counters at their limits, a stored count past the array, a full table, a full IBAN table, garbled references); the part is compared byte for byte and the selectors `state_of`, `due_day`, `gross_cents`, `pay_state`, `should_notify` and the totals bit of `problems` for invoices 0 to 5; 15 of 16 inputs call the folds directly, one in 16 goes through the kit and then refolds |

## Changed against the old cases

The old fold cases kept their names where the behaviour held: `file_added_appends_in_order_and_counts_a_gap`,
`a_correction_applies_the_person_layer`, `marks_and_payments_fold`, `rejections_count_and_saturate`,
`records_are_found_by_id_and_checksum` and the rest of the select, review, notify, list, capacity and replay cases listed in the
files. Renamed because the behaviour changed with the catalog: `a_reading_replaces_values_and_expects_its_codes` is
`a_reading_replaces_values_and_its_codes` (no pending codes), `a_code_part_is_stored_once_while_pending` is
`a_code_bit_with_length_zero_clears_the_code` and `a_code_without_its_bit_is_left_alone`, `text_declarations_follow_the_fold_rules`
is `a_longer_text_takes_new_room_and_a_shorter_one_none`, `text_parts_already_applied_change_nothing` is
`a_correction_applied_twice_gives_the_same_bytes`, `other_types_versions_and_null_arguments_change_nothing` is
`kinds_the_module_does_not_fold_change_nothing` (the runtime has no versions and no NULL arguments),
`replaying_every_fact_rebuilds_both_slices` is `replaying_every_fact_rebuilds_the_slice`,
`the_history_ends_where_the_commands_left_it` is `the_history_ends_where_the_facts_left_it`,
`the_last_pool_bytes_take_a_file_and_one_less_does_not` and `every_text_declaring_command_needs_its_pool_bytes` keep their
meaning as folds (`every_text_fact_needs_its_pool_bytes`), `a_declaration_the_pool_cannot_hold_is_refused_by_the_fold` is
`a_text_the_pool_cannot_hold_leaves_the_slot_empty`, and the checks of the old tests that read a refusal (`FULL`, `TEXTS_FULL`,
`IBANS_FULL`) assert what the fold does with the same facts: it counts them in `n_rejected` or `n_refused`.

## Old cases not ported here

The cases of the reactors belong to the invoices handlers (T646a, T646b), the argument cases to `invoices_ask` (T646c) and the
name, format and euro helpers to the libraries (D15, `lib/fmt/euro`, `lib/view/argcode`): `invoices_file`, `invoices_reading`,
`invoices_correct`, `invoices_payment`, `invoices_hub`, `invoices_tick`, `invoices_names`, `invoices_layout`. Not ported from the
files that are: `invoices_text`'s textparts cases (order, restart, repeat, owner: the facts carry whole texts), the
`invoices_select` and `invoices_list` cases that need the cash ledger or the payment requests as objects (this module takes
their answer in `money_invoices_link`; the list with its filters and `cash_candidates` read the ledger and the bank and are
built by `invoices_ask`, `view_list` and the books from these selectors), and `the_pay_state_is_asked_only_after_the_date_rules`
(it counts calls of a request callback; the module has none).

## Kind names (T705a, ruling BU2)

`money_invoices_kind_name(kind)` holds the names of the invoice kinds once ("invoice", "credit_note", "debit_note", "proforma"
for 1 to 4); kind 0 and any kind past the table give a NULL pointer and length 0. `invoices_lines_kind_name` returns it as it is;
`books_labels_invoice_kind_word` turns the empty answer into an empty text with a non-NULL pointer, as before. Tests:
`money_invoices_kinds_test` (every kind 0 to 255). `tests/mutate.sh <worktree>` mutates the bound check and the kind-0 check of
`src/money_invoices_kinds.c`; each must fail a directed test (there is no fuzz case: the function reads no state).

## Checks run

- Tests: 99 in 12 test targets, release and sanitizers (module 6, fold 14, refused 10, select 9, review 7, notify 8, list 5,
  capacity 8, replay 3, codes 7, range 9, stored 13). The whole tree: 1,860 result files and 15,387 tests in each mode, all
  pass (baseline 1,848 and 15,288 plus this package).
- Fuzz `money_invoices_fuzz`, `-seed=1 -runs=200000`: the standard target ran clean on the farm; the built binary alone ran
  clean in 148 s.
- Mutation check, 28 mutants of the guards (the record bound, a known invoice, 8,192 records, the tail sum of a file, the room of
  a text, the free pool bytes, a reference past the pool, the saturation of `n_refused`, the full IBAN table, the EIK shape, the
  held IBAN count, the IBAN missing bit, the default kind, the review bits of a correction, the bit that gives a code, the verdict of
  a mark, the note of a payment, the due-day cut, the window of the notification, a live request link, the totals tolerance,
  an unknown time, the used count, the sign of a credit note, the verdict of a correction, a text of 0 bytes, the free pool
  with a stored count, the count of a rejection): each fails at least one directed test and the fuzz. Eight of them survived
  the first fuzz (8,192 records, the tail sum, the full IBAN table, the notification window, the totals tolerance, the due-day
  cut, the live link and the credit-note sign: states the first presets did not reach or selectors the first fuzz did not
  read); the skewed tails, the two full presets, the edge days and the selector probes were added and each is now caught. A
  ninth, the length guard inside the pool writer, survived every test because every fold checks its lengths first; it was
  removed as dead code.
