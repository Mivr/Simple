# argpick

The last shared argument readers of the club tools (`plan/wave5/host.md` 4.9, rules 33 to 35, 38, 41 to 43, 49 to
54 and 56 to 62 of `plan/wave5/arguments.md` 3.3). It is a pure view library: no writable data, no I/O, no
allocation outside the reader's arena and no recursion. It depends only on `core`, `jdom` and `args`.

Every reader has the shape `args_rc <reader>(args_reader *reader, const args_field *field, <value> *value)` and
follows the order of `args`: once the reader has failed it does nothing; a missing pointer or field name fails it
with no text; a missing member is `ABSENT`, or `FAILED` with `field->missing` when that text is set. A refusal writes
`field->bad` (or `field->wrong` when `bad` is NULL). A value of the wrong JSON type writes `field->wrong`. On a
refusal the value is left untouched.

A reference reader reads state from nothing (ruling K5). It returns an `args_ref`, and the ask looks it up:
`by_name = 1` means `name` holds the text to look up, `by_name = 0` means `number` holds the id. The ask writes
today's not-found text (with today's echo) when the lookup finds nothing.

## Readers

| Rule | Reader | Accepts | Value | Refusal texts | Echo | Tools |
|---|---|---|---|---|---|---|
| 33 | `argpick_shift_person` | an integer literal within `low..high`, or a string holding `@` | `number`, or `name` | `bad`: another number, a string without `@`; `wrong`: other types | none (the ask's not-found text echoes the email with `QUESTION`) | shifts |
| 34 | `argpick_labour_person` | the same as rule 33 | the same | the same | none | labour |
| 35 | `argpick_payee` | a non-empty string, or a number of 1 to 9 digits within `low..high` | `name`, or `number` | `bad`: `""`, a number of another shape or out of range; `wrong`: other types | none | books |
| 38 | `argpick_category` | any string | `name` always; `number` = `ARGPICK_CATEGORY_KEY + key` for `new-<key>`, the id for plain digits, else 0 | `wrong`: not a string | none | pos |
| 41 | `argpick_account` | a string of 1 to 20 bytes: all digits is an id within `low..high`, anything else a label | `number`, or `name` | `bad`: empty, longer than 20, or digits beyond `UINT32_MAX` or the range; `wrong`: not a string | none | books |
| 42 | `argpick_close_account` | any string: 1 to 3 digits above 0 is an id within `low..high`, anything else (`""` and `"0"` too) a label | `number`, or `name` | `bad`: an id out of range; `wrong`: not a string | none | monthend |
| 43 | `argpick_device` | the same as rule 42 | the same | the same | none | monthend |
| 49 | `argpick_position` | a non-empty string | `name` | `bad`: `""`; `wrong`: not a string | none (the shifts ask echoes the name with `QUESTION`) | shifts, labour |
| 50 | `argpick_brand` | any string | `name` | `wrong`: not a string | none | calendar |
| 51 | `argpick_series` | any string: a UUID (36 bytes, either case) is an id, anything else a name | `by_name = 0` with the 16 bytes in the arena as `name`, or `name` | `wrong`: not a string; arena full: no text | none | calendar |
| 52 | `argpick_folded_word` | a string equal to a table word after `A-Z` to `a-z` and space or `-` to `_` (the given side only) | `choice`, the first match | `wrong`: not a string; no match: the table's text, else `bad` | the table's | feedback |
| 53 | `argpick_ascii_word` | a string equal to a table word ignoring ASCII case | `choice` | `wrong`: not a string; no match: `before` + echo + `after` + the table's words joined by `, ` + `closing` | the table's (`RAW` for sync) | sync |
| 54 | `argpick_exact_word` | a string equal to a table word | `choice` | `wrong`: not a string; no match: the table's text, else `bad` | the table's | books, monthend, labour, alerts |
| 56 | `argpick_pieces` | an object whose keys are table words and whose values are whole numbers of 1 to 9 digits within `low..high` | `pairs` in key order | `wrong`: not an object; a key or value refused: `bad` | none | cash |
| 57 | `argpick_amounts` | an object whose keys are table words, or a table word ending in `:` followed by an id of 1 to 9 digits without a leading 0, and whose values are cents (optional `-`, 1 to 9 unit digits, up to 2 decimals) within `low..high` | `pairs` with `number` set to the id | `wrong`: not an object; else `bad` | none | books |
| 58 | `argpick_figures` | an object of table words; keys from `rates_from` take a rate text `D.DD` or `DD.DD` up to 25.00, the others signed cents within `low..high` | `pairs` (a rate in hundredths) | `wrong`: not an object; an unknown key: the table's text; a value: `before` + key + `amount_text` or `rate_text` | the table's (`QUESTION`) | monthend |
| 59 | `argpick_confidence` | an object of table words to whole numbers of 1 to 19 digits within `low..high` | `pairs` | `wrong`: not an object; an unknown key: the table's text; a value: `bad` | the table's (`QUESTION`) | invoices |
| 60 | `argpick_distinct_ids` | an array of `least..most` different whole numbers of 1 to 9 digits within `low..high` | `ids` in the arena | `wrong`: not an array; else `bad`; arena full: no text | none | bank, books |
| 61 | `argpick_records` | an array of `least..most` objects, each with table keys only; one record per call | `record` (NULL after the last), `next`, `count` | `wrong`: not an array; a count: `bad`; not an object or an unknown key: `<name>[<i>]` + `record_text` when set, else `args_known_in` with the prefix `<name>[<i>].` | the table's (`QUESTION` for books) | books, shifts |
| 62 | `argpick_names` | an array of at most `most` strings from the table, different when `distinct` | `chosen` indexes in the arena | `wrong`: not an array; not a string, too many or a repeat: `bad`; an unknown name: the table's text, else `bad` | the table's | invoices, monthend |

A table's text is `before` + the given text shown with the table's `echo` + `after`, written only when `before` is
set.

## Tables

A word or key table is a `const args_keys *` inside the reader's value (`argpick_choice.words`, `argpick_map.keys`,
`argpick_walk.keys`, `argpick_list.words`). `count` is a `uint8_t`, so a table holds at most 255 words; a NULL word
is skipped; a match returns the word's index. A missing table fails the reader with no text before anything is
read. Rule 53's list of names is the table itself, closed by `argpick_choice.closing`.

## Sizes (ruling T1)

Every count is checked against `least..most` and every value is checked before the arena is asked for room; the
request size is a checked product. Arena exhaustion only happens for input that today accepts, and it fails the
reader with no text, the args library's result: no today text exists for it.

## Differences from today

One, ruled: the books account id (rule 41) was read into a `uint32_t` that wrapped (`"4294967297"` named account
1). The reader now refuses digits beyond `UINT32_MAX` with today's not-found text. No other reader wraps.
