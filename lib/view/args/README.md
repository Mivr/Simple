# args: the argument reader of an `ask` module

`args` reads the arguments object of a tool call (the `call.asked` tail) for the `ask` module of a tool group
(ruling K, `plan/wave5/host.md` section 4.9). It parses the tail, refuses the first unknown key with today's
text of the tool module, reads members as required or optional, reads booleans, integer literals and strings,
and builds the error texts. An `ask` is a straight sequence of reader calls in the old order and one
`args_failing` check at the end. `args.h` is a byte-for-byte copy of the header in section 4.9.

The module is pure: no writable static data, no I/O, no allocation. The DOM lives in the arena the caller
passes to `args_open` (`lib/fmt/jdom`, default limits); the text goes into the caller's `core_buf_t`.

Files: `src/args_open.c` (open, value, fail, failing), `src/args_keys.c` (the key walk), `src/args_fields.c`
(presence and the plain readers), `src/args_shown.c` (the six echo rules).

## Opening

`args_open` parses the tail with `json_parse` and `json_limits_default`. It returns false, and leaves the reader
failing with no text, when the tail is not JSON (a duplicate key, invalid UTF-8 and a too small arena included),
when the root is not an object, or when the reader, arena or text is missing. The tail was written by
`json_write` from an object `mcp_handle` accepted, so a false return is a defect: the `ask` answers its own
internal-failure text. `today` starts at 0; the `ask` sets it before a reader that needs it.

## Unknown keys

`args_known` walks the members in source order before any value is read. The first key that is not in
`names` (exact bytes) fails the reader and writes `before`, then the key shown by `echo`, then `after`; later
keys are not looked at. `args_known_in` does the same in a nested object with a prefix: prefix and key are
joined and cut to 127 bytes (`ARGS_PREFIXED_MAX`), then shown by `echo`. A value that is not an object has no
keys and passes.

Every rule first cuts a value longer than 64 bytes (`ARGS_SHOWN_MAX`) to 64 and then back over UTF-8
continuation bytes (`10xxxxxx`). Examples with the module's own words (failure texts end with `\n` in the
modules that add one; the view adds it):

| Echo | Tool modules | Rule | Arguments | Text |
|---|---|---|---|---|
| `ARGS_ECHO_NONE` | people, calendar, pos | no key; `before` then `after` | `{"person":1,"name":"x"}` | `unknown argument; the argument is person` |
| `ARGS_ECHO_RAW` | sync | the cut bytes, unchanged | `{"force":true}` | `Bad argument force: sync_now takes only system.` |
| `ARGS_ECHO_MARK_CUT` | feedback | bytes below 0x20 and 0x7F as `?`; `...` when cut | `{"a\nb":1}` | `unknown argument a?b; the arguments are status, kind, mine and offset` |
| `ARGS_ECHO_KEEP_CONTROL` | money, cash | the cut bytes, control bytes kept | `{"a\u0001b":1}` | `unknown argument: a<0x01>b.` |
| `ARGS_ECHO_QUESTION` | notifications, bank, invoices, books, monthend, labour, shifts | bytes below 0x20 and 0x7F as `?`; no mark | `{"line\u0007":1}` | `unknown argument: line?.` |
| `ARGS_ECHO_SPACE_DASH` | reservations | bytes below 0x20 as a space, 0x7F kept; nothing shown as `-`; `...` when cut | `{"":1}` | `unknown argument -` |

`RAW` and `KEEP_CONTROL` write the same bytes (today's sync and money copies are equal); both names are kept as
the header declares them. An `echo` outside the six values shows nothing. Books' items:
`args_known_in(reader, item, &keys, "lines[0].")` on `{"amount":1,"note":2}` gives
`unknown argument: lines[0].note.`.

`args_put_shown` applies the same rule to any value a text echoes, for example sync's unknown system name.
sync's `sync_now` checks the value of a leading `system` member before a later unknown key; its `ask` does that
with `args_value` and the reader's `root` before `args_known`.

## Presence and the plain readers

| Call | Absent, `missing` NULL | Absent, `missing` set | Wrong JSON type | Outside the format or range |
|---|---|---|---|---|
| `args_presence` | `ARGS_ABSENT` | writes `missing`, `ARGS_FAILED` | (any type is given) | |
| `args_bool` (rule 55) | `ARGS_ABSENT` | `missing` | not a boolean: `wrong` | |
| `args_u64` (rule 6) | `ARGS_ABSENT` | `missing` | not a number: `wrong` | not an integer literal without sign, or outside `low..high`: `bad`, `wrong` when `bad` is NULL |
| `args_i64` (rule 7) | `ARGS_ABSENT` | `missing` | not a number: `wrong` | not an integer literal, or outside `low..high`: `bad` or `wrong` |
| `args_string` | `ARGS_ABSENT` | `missing` | not a string: `wrong` | |

- A member whose value is `null` is given: the format reader sees its type (shifts' `pay_cents` reads `null` as
  "no pay"; every other reader refuses it as a wrong type).
- On `ARGS_ABSENT` and `ARGS_FAILED` the value is left as it was, so it keeps the `ask`'s default.
- A field that takes two JSON types (rules 12, 36, 37, 51) is read with `args_presence` and the format
  reader switches on `json_type`.
- The range is always checked: `low = INT64_MIN, high = INT64_MAX` takes any 64-bit integer, `high < 0` takes no
  `u64`. `args_string` and `args_bool` ignore the range.
- Once the reader is failing, every reader returns `ARGS_FAILED` and writes nothing; `args_fail` and
  `args_fail_named` (`name` then `rest`) also do nothing, so the first failure is the answer. A reader writes
  nothing when it passes. A NULL field, field name or value pointer fails the reader with no text.
- `args_value` returns the member of that exact name or NULL, failing or not.

## Bounds

Every length and count comes from the DOM or the call: the key walk is bounded by `json_len`, the name lookup by
`count` (at most 255), the shown text by 64 bytes plus `...`, the joined prefix by a 127-byte stack array.
`tests/args_fuzz.c` drives the key walk, presence, the readers and `args_put_shown` over arbitrary tails and
bytes, with seeds for an empty key, control bytes, a duplicate key, a cut key, a `null` member and nested lines.

## Built on this library

`lib/view/argday` (rules 1 to 4, 20, 21), `argnum` (8 to 12, 47, 48), `argtext` (5, 13 to 19, 36, 37, 39, 40,
45, 46), `argcode` (22 to 32, 44) and `argpick` (33 to 35, 38, 41 to 43, 49 to 54, 56 to 62). Each reader has
the shape `args_rc <reader>(args_reader *reader, const args_field *field, <value> *value)`, starts with
`args_presence`, and fails with `args_fail` or `args_fail_named`; `argpick_records` checks each record with
`args_known_in`.
