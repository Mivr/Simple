# claims: one member of a compact JWT

`claims` reads one top-level member of the header or the payload of a compact JWT (`header.payload.signature`, each
segment base64url without padding, header and payload each one JSON object) into caller storage: a string, an
integer, or whether a string or list of strings holds a given value. Pure and generic:
no allocation, no recursion, no state between calls, no I/O.

It does **not** check the signature, the algorithm, `exp`, `aud` or `iss`. A value it returns is what the token
says, not something anyone vouched for.

Dependencies: `//lib/base/core:core` (exported), `//lib/fmt/jpull:jpull` (private, the JSON reading).

## Limits

| Constant | Value | Meaning |
|---|---|---|
| `CLAIMS_TOKEN_MAX` | 8192 | longest token; one byte more is `CLAIMS_E_TOO_LONG` |
| `CLAIMS_SEGMENT_MAX` | 6144 | longest decoded segment (3/4 of the token limit) |
| `CLAIMS_SCRATCH_BYTES` | 12288 | scratch each member reader needs: the decoded segment, then the string scratch of `jpull` |

A token of 8192 bytes carries at most 6140 decoded bytes in one segment (the two dots and the other segment take
room), so `claims_string` never meets a segment above `CLAIMS_SEGMENT_MAX`. `claims_decode` itself takes any length.

## Functions

`claims_split(token, parts)` views the three segments in place. Results, first match wins:

| Result | When |
|---|---|
| `CLAIMS_E_ARG` | `parts` NULL; `token.ptr` NULL with `len > 0` |
| `CLAIMS_E_TOO_LONG` | `token.len > CLAIMS_TOKEN_MAX` |
| `CLAIMS_E_SHAPE` | not exactly two `.`; header or payload empty; a byte outside `A-Z a-z 0-9 - _` in any segment (so `=` padding, `+`, `/` and spaces are shape errors) |
| `CLAIMS_OK` | `header`, `payload`, `signature` (may be empty) view the segments; `signed_part` views `token[0 .. header.len + 1 + payload.len)`, the bytes a signature covers |

`*parts` is written only on `CLAIMS_OK`.

`claims_decode(text, out, cap, len)` decodes base64url (RFC 4648 section 5) without padding:

| Result | When |
|---|---|
| `CLAIMS_E_ARG` | `len` NULL; `out` NULL with `cap > 0`; `text.ptr` NULL with `len > 0` |
| `CLAIMS_E_BASE64` | a byte outside the alphabet (`=` included); `text.len % 4 == 1`; non-zero unused bits in the last group |
| `CLAIMS_E_TOO_SMALL` | the decoded length exceeds `cap` (nothing is written) |
| `CLAIMS_OK` | `*len` decoded bytes in `out`; empty text gives 0 |

`*len` is set to 0 first whenever `len` is not NULL. The whole text is checked before the length is compared with
`cap`, so bad text is `CLAIMS_E_BASE64` whatever the capacity.

`claims_string(token, segment, name, scratch, scratch_cap, out, cap, len)` sets `*len` to 0 first whenever `len` is
not NULL, then checks in this order:

| Result | When |
|---|---|
| `CLAIMS_E_ARG` | `len`, `out` or `scratch` NULL; `cap == 0`; `scratch_cap < CLAIMS_SCRATCH_BYTES`; `segment` not `CLAIMS_HEADER` or `CLAIMS_PAYLOAD`; `name` empty or NULL |
| any `claims_split` result | the token's shape |
| `CLAIMS_E_BASE64` | the chosen segment does not decode (the other one is not decoded at all) |
| `CLAIMS_E_JSON` | the decoded bytes are not exactly one JSON object: jpull's grammar, strict UTF-8, depth at most 64 counting the root object, only whitespace after it |
| `CLAIMS_E_TWICE` | two or more top-level members have the key `name` (keys compared after unescaping; the whole object is read first) |
| `CLAIMS_E_MISSING` | no top-level member has the key (members of nested objects and strings inside arrays do not count) |
| `CLAIMS_E_NOT_STRING` | the member's value is not a string |
| `CLAIMS_E_TOO_SMALL` | the unescaped value needs more than `cap - 1` bytes |
| `CLAIMS_OK` | `out[0 .. *len)` holds the unescaped UTF-8 value and `out[*len]` is 0 |

On every failure after the argument checks `out[0]` is 0. The value may hold any Unicode, `\u0000` included: the
caller decides what it accepts. Only `scratch[0 .. CLAIMS_SCRATCH_BYTES)` and `out[0 .. cap)` are written.

Example (invented): the payload `{"email":"ana@example.org","iss":"https://team.example.org"}` with header
`{"alg":"RS256","kid":"k1"}` gives `ana@example.org` for `(CLAIMS_PAYLOAD, "email")` and `k1` for
`(CLAIMS_HEADER, "kid")`.

`claims_i64(token, segment, name, scratch, scratch_cap, out)` sets `*out` to 0 first whenever `out` is not NULL,
then checks in this order:

| Result | When |
|---|---|
| `CLAIMS_E_ARG` | `out` or `scratch` NULL; `scratch_cap < CLAIMS_SCRATCH_BYTES`; bad `segment`; `name` empty or NULL |
| any `claims_split` result, `CLAIMS_E_BASE64`, `CLAIMS_E_JSON`, `CLAIMS_E_TWICE`, `CLAIMS_E_MISSING` | as for `claims_string` |
| `CLAIMS_E_NOT_INTEGER` | the value is not a JSON number of the form `-?(0\|[1-9][0-9]*)`, or is outside `int64_t`: `1.0`, `1e3`, `"1"`, `null` and `9223372036854775808` are not integers; `-0` is 0; `01` is already `CLAIMS_E_JSON` |
| `CLAIMS_OK` | `*out` holds the value (`INT64_MIN` and `INT64_MAX` included) |

`claims_has_string(token, segment, name, value, scratch, scratch_cap, found)` sets `*found` to false first whenever
`found` is not NULL, then checks in this order:

| Result | When |
|---|---|
| `CLAIMS_E_ARG` | `found` or `scratch` NULL; `scratch_cap < CLAIMS_SCRATCH_BYTES`; bad `segment`; `name` empty or NULL; `value.ptr` NULL with `value.len > 0` |
| any `claims_split` result, `CLAIMS_E_BASE64`, `CLAIMS_E_JSON`, `CLAIMS_E_TWICE`, `CLAIMS_E_MISSING` | as for `claims_string` |
| `CLAIMS_E_NOT_STRING` | the value is neither a string nor an array whose every element is a string (an empty array is fine; a nested array, an object, a number or `null` as an element is not) |
| `CLAIMS_OK` | `*found` is true iff the string, or some element, equals `value` byte for byte after unescaping |

Neither function writes anything but `scratch[0 .. CLAIMS_SCRATCH_BYTES)` and its result. `claims_i64` never gives
`CLAIMS_E_NOT_STRING` or `CLAIMS_E_TOO_SMALL`; `claims_has_string` never gives `CLAIMS_E_TOO_SMALL` or
`CLAIMS_E_NOT_INTEGER`.

## For the signature check

The signed bytes are `claims_parts_t.signed_part`; the signature bytes come from `claims_decode(parts.signature, ...)`
(64 bytes for ES256, 256 for RS256 with a 2048-bit key); `kid` and `alg` from `claims_string(token, CLAIMS_HEADER, ...)`;
`exp` and `nbf` from `claims_i64`; `aud` from `claims_has_string`.

## Layout

- `claims.h`: the public header.
- `src/split.c`: `claims_split`. `src/decode.c`: the url alphabet and `claims_decode`. `src/claims.c`:
  `claims_string`, `claims_i64` and `claims_has_string`, one pass of jpull over the decoded segment that counts the
  top-level members named `name` and judges the first one's value (copied, converted, or compared element by
  element). `src/internal.h`: the alphabet lookup shared by split and decode.
- Scratch layout: `scratch[0 .. 6144)` the decoded segment, `scratch[6144 .. 12288)` jpull's string scratch.
- `tests/split_test.c`, `tests/decode_test.c`, `tests/string_test.c`, `tests/i64_test.c`,
  `tests/has_string_test.c`: one test per rule above. `tests/token.c`
  builds tokens with the tests' own base64url encoder.
- `tests/claims_fuzz.c` (`c_fuzz`): byte 1 mod 3 picks the function (`claims_string`, `claims_i64`,
  `claims_has_string`); byte 0 mod 4 picks (segment, name): for `claims_string` from (payload, `email`), (header,
  `kid`), (header, `alg`), (payload, `sub`), with `cap` (1 to 253) from the rest of its bits; for `claims_i64` from
  (payload, `exp`), (payload, `nbf`), (header, `kid`), (payload, `iat`); for `claims_has_string` from (payload,
  `aud`), (header, `kid`), (payload, `email`), (header, `alg`), with byte 1 / 3 mod 4 picking the value (empty,
  `aud-tag`, `ana@example.org`, `RS256`). The remaining bytes, cut at 9000, are the token. Asserts a known result
  that the function can give; for `claims_string` `*len == 0` on failure, on success `*len < cap`, `out[*len] == 0`
  and valid UTF-8, canary bytes after `out[cap)` unchanged; `*out == 0` and `*found == false` on failure; that a
  successful split's four views lie inside the token with `signed_part` ending right before the second dot, and
  that canary bytes after the scratch never change.
