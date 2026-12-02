# argtext: the text and identifier readers of an `ask` module

`argtext` reads the texts and identifiers of a tool call's arguments (ruling K, `plan/wave5/host.md` section 4.9):
one reader per accepted-value rule of `plan/wave5/arguments.md` section 3.3, each a byte-for-byte copy of what
today's helper accepts, rewrites and answers. It is built on `lib/view/args` and follows its conventions: every
reader has the shape `args_rc <reader>(args_reader *reader, const args_field *field, <value> *value)`, starts with
`args_presence` (through `args_string` for the readers that take only a string), does nothing and returns
`ARGS_FAILED` once the reader is failing, writes no text when it passes, leaves the value as it was on
`ARGS_ABSENT` and `ARGS_FAILED`, and fails with no text for a NULL field, field name or value pointer.

The module is pure: no writable static data, no I/O, no allocation of its own (rule 14 and 15 put a value
without `\r` into the reader's arena). Files: `src/argtext_uuid.c` (5), `src/argtext_printable.c` (13, 16),
`src/argtext_feedback.c` (14, 15), `src/argtext_people.c` (17, 18, 19), `src/argtext_ids.c` (36, 37),
`src/argtext_refs.c` (39, 40), `src/argtext_tags.c` (45, 46), `src/argtext_common.c` (shared checks).

## Texts

The field carries the texts that are constants of the `ask` module: `missing` (NULL: optional), `wrong` for a JSON
type the rule does not take, `bad` for a value outside the rule (`wrong` when NULL). Today's callers use one text
for all three in most rules; the `ask` then sets the same text in `missing` and `wrong` and leaves `bad` NULL.
Texts that today's helper builds from the argument's name and a number of the rule are built by the reader from
`field->name`, as today: rule 14 and 15 (`<name> must not be empty`, `<name> is too long: ...`) and rule 17 and 18
(`<name> must be 1 to 64 bytes (about 32 Cyrillic letters)`, `<name> must be at most 64 bytes`). A module that ends
its failures with `\n` adds it in its view.

## Readers

| Rule | Reader | Value | Accepts | Rewrites | Limits | Texts | Families (old helper) |
|---|---|---|---|---|---|---|---|
| 5 | `argtext_uuid` | 16 bytes | a string of 36 bytes, `-` at 8, 13, 18, 23, hex digits of either case elsewhere | hex to bytes | exactly 36, no trim | `wrong` for a non-string, `bad` for a string | money, reservations, shifts (`club_id_from_uuid_text`) |
| 13 | `argtext_printable` | `core_str_t` | a string of valid UTF-8 with no byte below 0x20 and no 0x7F | nothing, untrimmed | `low..high` bytes from the field | `wrong`; `bad` | notifications, cash, bank, invoices, books, monthend (`alerttool_arg_note`, `ledgertool_arg_text`, `banktool_printable`, `invtool_text_ok`, `booktool_printable`, `closetool_text_ok`) |
| 14 | `argtext_feedback_line` | `core_str_t` | a string; trimmed (space, 0x09 to 0x0D); then no control byte (0x7F included) other than `\r` | trimmed, every `\r` dropped (value in the arena when one was dropped) | `low` 1: empty refused; at most `high` bytes counted without `\r` | `bad` for a control byte, then `<name> must not be empty`, then `<name> is too long: ...` | feedback title and note (`reqtool_arg_text`, one-line rules) |
| 15 | `argtext_feedback_lines` | `core_str_t` | as rule 14, and `\t` and `\n` are allowed | as rule 14 | as rule 14 | as rule 14 | feedback body and comment text (`reqtool_arg_text`, multiline rules) |
| 16 | `argtext_bytes` | `core_str_t` | any string, control bytes included | nothing | `low..high` raw bytes | `wrong`; `bad` | reservations table, guest_name, phone, email, notes, reason (`resvtool_arg_text`) |
| 17 | `argtext_person_name` | `core_str_t` | a string; trimmed; then valid UTF-8 without a byte below 0x20 or 0x7F and no space at either end | trimmed | 1 to 64 bytes after trim | `<name> must be 1 to 64 bytes (about 32 Cyrillic letters)`, then `bad` | people add, update (`peopletool_read_name`, `people_name_ok`) |
| 18 | `argtext_person_email` | `core_str_t` | a string; trimmed; empty after trim is given and empty (clear); else bytes 0x21 to 0x7E with exactly one `@`, not first or last | trimmed | 3 to 64 bytes, or 0 | `<name> must be at most 64 bytes`, then `bad` | people add, update (`peopletool_read_email`, `people_email_ok`) |
| 19 | `argtext_position_name` | `core_str_t` | a string without a byte below 0x20 or 0x7F, without `\|`, without a space at either end | nothing, untrimmed | 1 to 24 bytes | `wrong`; `bad` | shifts set_position (`shifttool_position.c` `read_name`) |
| 36 | `argtext_request_id` | `uint64_t` | a string: trimmed, optional `R-` or `r-`, then 1 or more ASCII digits (leading zeros allowed) of value 1 to 4294967295; or a number that is an integer literal 1 to 4294967295 | the id | 1 to 4294967295 | `wrong` for another JSON type, `bad` for a string or number outside | feedback get, comment, edit, withdraw, set_status (`reqtool_arg_request`) |
| 37 | `argtext_product_id` | `uint64_t` | a string: optional `new-` (case-sensitive), then 1 to 10 ASCII digits, no leading `0`, value 1 to 4294967295, no trim; or a number 1 to 4294967295 | the number; a `new-` key adds `ARGTEXT_PRODUCT_KEY` (2^32) | 1 to 4294967295 | as rule 36 | pos update_product, remove_product, restore_product, check_changes (`postool_parse_product_id`) |
| 39 | `argtext_wallet_id` | `core_str_t` | a string: a UUID (36 bytes as rule 5), or 32 hex digits, or 1 to 19 ASCII digits without a leading `0` | nothing | as said | `wrong`; `bad` | bank request_payment beneficiary_id (`wallet_id_from_text`) |
| 39 | `argtext_wallet_id_valid` | `bool` | the same set on a plain text | | | | for modules other than `ask`, today `vivawire_ids.c` |
| 40 | `argtext_bank_ref` | `core_str_t` | a string of valid UTF-8 without a byte below 0x20 or 0x7F | nothing | 1 to 36 bytes | `wrong`; `bad` | books submit_lines bank_ref (`booktool_printable`, `booktool_ref_of`) |
| 45 | `argtext_language` | `core_str_t` | a string of exactly two bytes `a` to `z` | nothing | 2 bytes | `wrong`; `bad` | reservations book; absent keeps the `ask`'s default `en` (`resvtool_arg_language`) |
| 46 | `argtext_drive_id` | `core_str_t` | a string of `A-Z a-z 0-9 - _` | nothing | 1 to 64 bytes | `wrong`; `bad` | invoices submit_file (`invtool_file.c` `drive_id_ok`) |

Where two copies of one idea differ, each is its own reader, and the tests show an input the two treat
differently: rule 13 and 16 (`"line one\nline two"`), rule 17 and 19 (`" Bar"`, `"Bar|Door"`), rule 36 and 37
(`" 17"`, `"0017"`), rule 39 and 40 (`"Ref 1"`, `"0"`), rule 14 and 15 (`\t`, `\n`).

What the `ask` keeps: the 16-byte line reference of rule 40 (today `booktool_ref_of`: a UUID, 32 hex digits or a
decimal parsed by `bankbook_ref_from_text`, else the first 16 bytes of SHA-256 of the text) and the 16-byte account
of rule 39 are derived from the returned text by the module that stores them; books' line `name` and `reference`
are read by rule 13 with `high` `INT64_MAX` and cut to 140 bytes at a UTF-8 boundary by the `ask`, as
`booktool_line_texts` does; the existence checks of rules 5, 36, 37 and 39 are state lookups of the `ask`.

## Bounds

Every length is checked in code before a byte is read: UUID, hex and decimal parsers check the exact length
first, the printable walk uses `json_utf8_seq_len` with the bytes left, the request digits stop above
4294967295, the product digits at 10. The built texts use a 320-byte stack buffer; a field name too long for it
fails the reader with no text. `tests/argtext_fuzz.c` drives every reader over arbitrary tails and seeded
arguments and `argtext_wallet_id_valid` over arbitrary bytes.
