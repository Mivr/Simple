# argcode: the code readers of an `ask` module

`argcode` reads the codes of a tool call's arguments (ruling K, `plan/wave5/host.md` section 4.9): bank account
numbers, company numbers, VAT numbers, bank codes, device codes, labels and currency codes. One reader per
accepted-value rule 22 to 32 and 44 of `plan/wave5/arguments.md` section 3.3, each accepting exactly what today's
helper accepts and answering today's text. It is built on `lib/view/args` and follows its conventions: every reader
has the shape `args_rc <reader>(args_reader *reader, const args_field *field, core_str_t *value)`, starts with
`args_string` (presence, `missing`, `wrong` for any JSON type but a string, `null` included), does nothing and
returns `ARGS_FAILED` once the reader is failing, writes no text when it passes, leaves the value as it was on
`ARGS_ABSENT` and `ARGS_FAILED`, and fails with no text for a NULL reader, field, field name or value pointer.

The module is pure: no writable static data, no I/O, no allocation of its own, no recursion. A reader that
rewrites the code (spaces removed, upper-cased) returns the given text itself when nothing changed, else a copy in
the reader's arena (at most 34 bytes); a full arena fails the reader with no text. Files: `src/argcode_iban.c`
(22, 23, 24 and `argcode_iban_valid`), `src/argcode_eik.c` (26, 27 and `argcode_eik_valid`), `src/argcode_codes.c`
(25, 28, 29, 30), `src/argcode_labels.c` (31, 32, 44), `src/argcode_compact.c` (the two compactions),
`src/argcode_common.c` (member, refusal, copy).

## Texts and the echo rule

No refusal echoes the value: every text is a constant of the `ask` module. Today one text covers the wrong type,
the wrong spelling and every length in each copy, so an `ask` sets `wrong` (and `missing` when the member is
required; NULL makes it optional); `bad`, when set, replaces `wrong` for a string outside the rule. The texts below
are the ones today's tools answer (failures end with `\n` in those modules; the view adds it). Books' line texts
start with `lines[<i>].`; the `ask` builds that text and passes it in the field.

## Readers

| Rule | Reader | Accepts (the decoded JSON string) | Value | Field | Refusal text today | Tools (today's helper) |
|---|---|---|---|---|---|---|
| 22 | `argcode_iban_checked` | bytes 0x20 removed, `a`-`z` upper-cased, at most 34 kept; then 15 to 34 bytes, `A`-`Z` twice, two digits, then `A`-`Z` `0`-`9`; mod 97 of the rotated text is 1 | the compacted IBAN | | `iban: give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.` | bank request_payment `iban` (`banktool_request_args.c` `iban_copied`, `wallet_iban_ok`) |
| 23 | `argcode_iban_shape` | the same compaction and layout, no mod 97 | the compacted IBAN; empty for a clear | `low` 0: an empty code (`""`, only spaces) is given and empty | the same text as rule 22 | invoices submit_reading (`low` 1) and correct (`low` 0) `iban` (`invtool_codes.c`) |
| 24 | `argcode_compact_account` | at most 42 raw bytes; `a`-`z` upper-cased, 0x20 dropped, every other byte `A`-`Z` `0`-`9`, at most 34 kept; no layout | the compacted text | `low`..`high`: kept length (iban 15..34, party_account 1..34) | `iban: give 15 to 34 letters and digits; spaces are removed.`; `lines[<i>].party_account: give 1 to 34 letters and digits; spaces are removed.` | books set_account `iban`, submit_lines `party_account` (`booktool_compact`) |
| 25 | `argcode_md5` | exactly 32 hex digits of either case | the given text | | `md5: give the file's MD5 checksum as 32 hexadecimal digits.` (invoices); `md5: give 32 hex digits.` (books) | invoices submit_file, get (`invtool_md5_of`); books submit_statement (`md5_from`) |
| 26 | `argcode_eik_shape` | rule 23's compaction; then 9 or 13 digits | the compacted EIK; empty for a clear | `low` as rule 23 | `supplier_eik: give 9 or 13 digits.` | invoices submit_reading, correct `supplier_eik` (`invtool_codes.c`) |
| 27 | `argcode_eik_checked` | exactly 9 or 13 digits, no compaction; the check digit of the first 8 digits (weights 1 to 8, mod 11; a remainder of 10 retries with weights 3 to 10, mod 11, mod 10); for 13 digits also the check digit of digits 9 to 12 (weights 2 7 3 5, retry 4 9 5 7) | the given text | | `eik: give 9 or 13 digits of a valid EIK.` | monthend set_supplier_class `eik` (`closetool_class.c`, `invoices_eik_valid`) |
| 28 | `argcode_vat` | rule 23's compaction; 4 to 14 bytes, `A`-`Z` twice, then `A`-`Z` `0`-`9` | the compacted number; empty for a clear | `low` as rule 23 | `supplier_vat_number: give 4 to 14 letters and digits starting with two letters, for example BG204123454.` | invoices submit_reading, correct (`invtool_codes.c`) |
| 29 | `argcode_bic` | rule 23's compaction; 8 or 11 bytes, `A`-`Z` four times, then `A`-`Z` `0`-`9` | the compacted code; empty for a clear | `low` as rule 23 | `bic: give 8 or 11 letters and digits starting with four letters.` | invoices submit_reading, correct (`invtool_codes.c`) |
| 30 | `argcode_device_code` | at most 16 bytes, each `A`-`Z` `a`-`z` `0`-`9` (no space removal) | upper-cased | `low` 0: `""` is given (fiscal_memory); `low` 1 refuses it (serial) | `serial: give 1 to 16 letters and digits.`; `fiscal_memory: give 1 to 16 letters and digits.` | monthend set_device (`closetool_device_args.c` `read_code`) |
| 31 | `argcode_account_label` | 1 to 20 bytes, `a`-`z` first, then `a`-`z` `0`-`9` `-` | the given text | | `label: give 1 to 20 lower-case letters, digits or '-', starting with a letter.` | books set_account (`booktool_account_args.c` `label_ok`) |
| 32 | `argcode_device_label` | 1 to 16 bytes, the same alphabet | the given text | | `label: give 1 to 16 lower-case letters, digits or '-', starting with a letter.` | monthend set_device (`closetool_device_args.c` `label_ok`) |
| 44 | `argcode_currency` | exactly one of `EUR BGN USD GBP CHF RON PLN CZK HUF SEK DKK NOK TRY` | the given text | | `currency: give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY.` | invoices submit_reading, correct; books set_account (`invoices_currency_from_code`) |

Every rule takes a string only; a number, `null`, a boolean, an array or an object gets `wrong`.

## The validity functions

| Function | Accepts | Same as today | Agreement with the reader |
|---|---|---|---|
| `argcode_iban_valid(core_str_t)` | rule 22 after compaction: 15 to 34 bytes, layout, mod 97; NULL or a lower-case or spaced text is refused | `wallet_iban_ok` (`bank/wallet`), called by `wallet_check`, `payreq_check`, `vivawire_ids` | `argcode_iban_checked` gives a text exactly when this holds for the compacted text, and its value always passes |
| `argcode_eik_valid(core_str_t)` | rule 27 | `invoices_eik_valid`, called by `invoices_review`, `monthend_check`, `closetool_class` | `argcode_eik_checked` gives a text exactly when this holds for it |

`invoices_iban_valid` (also a BG IBAN must have 22 bytes) is a third IBAN check, used only after reading
(`invoices_review`, `invoices_select`, `invtool_line`); it is no argument rule and not here.

## Where today's copies differ

- IBAN, three copies: bank (22) checks mod 97; invoices (23) checks only the layout and lets correct clear it;
  books (24) refuses a raw text longer than 42 bytes and any byte that is not a letter, digit or space, and checks
  no layout (`12345678901234567` passes). Bank and invoices take any number of spaces.
- EIK, two copies: invoices (26) removes spaces and checks 9 or 13 digits; monthend (27) removes nothing and checks
  both check digits.
- Compaction: invoices and bank remove 0x20 and keep any other byte for the layout to refuse; books refuses during
  compaction; monthend's device code (30) removes nothing.
- Labels: books 1 to 20, monthend 1 to 16, one alphabet.
- MD5: the two copies accept the same set; only the texts differ.

## Bounds and arithmetic

Every length is checked before a byte is read for the rule: compaction stops at 34 kept bytes, books at 42 raw
bytes, device codes at 16; the validity functions refuse any length outside 15..34 or 9 and 13 before the loop,
so `SIZE_MAX` is refused without a read. The mod 97 keeps the remainder below 97 after every character, so the
largest intermediate is 96 × 100 + 35 for any length; the EIK sums are at most 9 × 52 = 468. Tests pin the
longest accepted and the first refused length of every rule and a text of 20,000 spaces.

## Proof

- `tests/argcode_iban_test.c`, `argcode_eik_test.c`, `argcode_codes_test.c`, `argcode_labels_test.c`: one table
  per rule with every refusal text byte for byte, the empty clear, case, spaces, tab, no-break space, `-`, non-ASCII,
  every other JSON type; the inputs that split the copies; the validity functions against every table row.
- `tests/argcode_order_test.c`: the `args` conventions; `tests/argcode_limits_test.c`: lengths, arithmetic, a full
  arena.
- `tests/argcode_fuzz.c`: every reader with real texts over arbitrary bytes as a string, as raw JSON and as a whole
  tail: a defined result, a refusal text from the field, no text on a pass, a value of the rule's alphabet, and the
  validity functions agreeing with their readers.
- A comparison test that linked today's parsers (`banktool_request_args`, `invtool_code_parse`, `invtool_md5_of`,
  `invtool_value_parse`, `booktool_account_args`, `booktool_line_texts`, `booktool_statement_args`,
  `closetool_set_class`, `closetool_read_device_args`, `wallet_iban_ok`, `invoices_eik_valid`) ran in release and
  san over 828,581 generated reader inputs and 123,000 validity texts and found no difference in result, text or
  value. A library under
  `lib/view` may not depend on `systems/club`, so it is not committed.
