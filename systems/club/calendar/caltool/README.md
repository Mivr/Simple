# caltool: the MCP tool of the club calendar

One tool, `list_upcoming_events`, over a `cal_slice_t`. `caltool_tools[0]` is the tool and `caltool_n_tools` is 1.
Pure: no malloc, no globals, no recursion, no I/O, no clock. It reads `caltool_ctx_t`, which the composition root
fills before each request: `cal` (the slice) and `now_utc` (Unix seconds).

## Arguments

An object, or none. Both are optional.

| name    | type    | meaning                                                                           |
|---------|---------|-----------------------------------------------------------------------------------|
| `limit` | integer | 1 to 50, default 20. A fraction, a string, null, a bool or a value out of range is an error. |
| `brand` | string  | a brand name of the slice, ASCII case-insensitive (bytes of 0x80 and above match exactly). Selects events the brand organizes or co-organizes. |

The input schema in the table says the same as JSON Schema, with `additionalProperties` false.

## Result

A JSON object, written with `jw`:

`{"now_utc":"2026-12-05T20:00:00Z","count":1,"events":[{"name":"...","start_utc":"...","end_utc":"...","brand":"...","kind":"party","sold_out":false,"url":"..."}]}`

- Events are the `cal_upcoming` result for `now_utc`, the brand and the limit, in its order: published, not ended
  (`end_utc >= now_utc`), by start time then id. `count` is the length of `events`.
- Times are ISO 8601 UTC with a trailing `Z`, converted by a pure function from Unix seconds. Years 1970 to 9999
  are supported; a time outside them is shown as the nearest supported second (1970-01-01T00:00:00Z or
  9999-12-31T23:59:59Z). Leap years follow the Gregorian rule.
- `brand` is the organizer's brand name, an empty string when that brand slot is not set.
- `kind` is `none`, `party`, `social` or `education`; any other stored value shows as `none`.
- `sold_out` is a JSON boolean (flag bit 0).
- `url` is the brand's `url_base` followed by the slug. It is omitted when either is empty or the brand is unset.
- Names, slugs and brand names are NUL-padded fields: each ends at its first NUL, and a full field has no
  terminator. Text is escaped by `jw`.

## Failures

A tool error sets `*is_error` and writes a one-line plain-text message; `call` still returns true.

| cause                                                  | message                                                |
|--------------------------------------------------------|--------------------------------------------------------|
| `args` not an object (including JSON null)             | `arguments must be an object`                          |
| an argument other than `limit` and `brand`             | `unknown argument; the arguments are limit and brand`  |
| bad `limit`                                            | `limit must be an integer from 1 to 50`                |
| `brand` not a string                                   | `brand must be a string`                               |
| `brand` matches no brand name in the slice             | `unknown brand`                                        |
| NULL context or NULL slice                             | `the calendar is not available`                        |
| a name, slug or brand holds invalid UTF-8              | `the calendar holds text that is not valid UTF-8`      |

Checks run in that order. `call` returns false only when `text` overflowed (also for an error message that does
not fit); the content of `text` is then unspecified. The largest result is about 50 events of about 330 bytes.

## Layout

- `caltool.h`: `caltool_ctx_t` and the table.
- `src/caltool.c`: the table and `call`; `src/caltool_args.c`: argument checks and brand lookup;
  `src/caltool_out.c`: the JSON result; `src/caltool_time.c`: the time conversion; `src/caltool_impl.h`: the
  internal declarations.
- `tests/`: `caltool_time_test`, `caltool_list_test`, `caltool_args_test`, `caltool_text_test`, sharing the fixture
  `ctfx.c` (builds the slice with `cal_fold` and parses every result back with `jdom`).
