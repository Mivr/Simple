# lib/fmt/cred: credential templates and capture rules

A pure module that calls an outside service never holds a secret. It writes a **template** that says where the
secrets go and how they are combined; the HTTPS driver, the only code that sees secret values, **fills** it through a
lookup bound to the request's host, sends the result and zeroes it. A secret that arrives in an answer (a session
value, an access token) is **captured** by rule, so that the answer's body is never stored anywhere. Codec modules
build templates and rules with the **writer**. Host design: `plan/wave5/host.md` section 4.11, rulings J2, J12, J13.

The module is pure: no writable static data, no allocation, no recursion, no I/O. It depends on `lib/fmt/hmac`
(HMAC-SHA256 over the gate's mbedTLS SHA-256), `lib/fmt/pct` (percent-encoding), `lib/fmt/jpull` (the JSON tokenizer
under capture) and `lib/fmt/jutf8` (the UTF-8 check of JSON escaping).

## Limits

| Name | Value | Meaning |
|---|---|---|
| `CRED_SEGMENTS` | 32 | segments in one template, operation headers included |
| `CRED_DEPTH` | 4 | operations around an operation: the outermost operation of the run is at depth 0, so at most 5 operations are open at once |
| `CRED_OUT_MAX` | 4,096 | bytes of every value: each literal, each looked-up value, each operation's result and the whole filled run; also the largest captured value |
| `CRED_RULES` | 4 | capture rules in one run |
| `CRED_RULE_NAME_MAX` | 64 | bytes of a name (secret, taken value, capture rule) |

## Wire form of a template

A template is a run of segments laid end to end with no padding. The run itself concatenates: a template of one
`LITERAL` is a plain value, and a body can be `LITERAL`, `JSON_STRING(...)`, `LITERAL` with no `GROUP` around it. An
empty run is a valid template whose value is empty.

Each segment starts with a 4-byte header, the layout of `cred_segment`:

| Byte | Field | Meaning |
|---|---|---|
| 0 | `kind` | a `cred_kind` value, 1 to 12; any other value is malformed |
| 1 | `operands` | how many segments that follow are this operation's operands (0 for a leaf) |
| 2, 3 | `bytes` | little-endian `uint16_t`: the payload length of a leaf, the length of `TRUNCATE`, else 0 |

| Kind | Value | `operands` | `bytes` | Payload after the header | Value |
|---|---|---|---|---|---|
| `LITERAL` | 1 | 0 | 0 to 4,096 | `bytes` bytes of text, any byte values | the text |
| `SECRET` | 2 | 0 | 1 to 64 | a name | the configured secret of that name bound to the request's host |
| `TAKEN` | 3 | 0 | 1 to 64 | a name | the value captured under that name from the request's host |
| `GROUP` | 4 | 1 or more | 0 | none | its operands concatenated |
| `HMAC_SHA256` | 5 | 2 | 0 | none | the 32-byte HMAC-SHA256 with the first operand as key, the second as message |
| `BASE64` | 6 | 1 | 0 | none | RFC 4648 section 4, with `=` padding |
| `BASE64URL` | 7 | 1 | 0 | none | RFC 4648 section 5, without padding |
| `HEX_DECODE` | 8 | 1 | 0 | none | the bytes of an even run of hex digits of either case |
| `HEX_UPPER` | 9 | 1 | 0 | none | two upper-case hex digits per byte |
| `TRUNCATE` | 10 | 1 | 1 to 4,096 | none | the first `bytes` bytes of its operand (all of it when shorter) |
| `JSON_STRING` | 11 | 1 | 0 | none | a quoted JSON string, byte for byte as `json_w_string` of `lib/fmt/jw` writes it: `"` and `\` escaped with a backslash, every byte below 0x20 as `\u00xx` with lower-case digits, everything else verbatim; the operand must be valid UTF-8 |
| `PERCENT` | 12 | 1 | 0 | none | `url_pct_encode` of `lib/fmt/pct`: `A-Z a-z 0-9 - . _ ~` kept, every other byte `%XX` upper case |

A name is 1 to 64 bytes of `A-Z a-z 0-9 _ - .`. Operations take their operands in prefix order: the header, then each
operand segment with its own operands. An operation nested inside four others is the deepest allowed.

## Result codes

| Code | `cred_check`, `cred_fill` | `cred_capture` |
|---|---|---|
| `CRED_OK` | the template is sound; filled: the value was appended | every rule met; `captured` holds each value |
| `CRED_MALFORMED` | a truncated header or payload, an unknown kind, a leaf with operands, a bad name, wrong `operands` or `bytes` for the kind, an operation whose operands are missing at the end, more than 32 segments, an operation inside five others, a pointer that is NULL with a length; filling: a NULL `out`, `source` or `lookup`, a `HEX_DECODE` operand that is not an even run of hex digits, a `JSON_STRING` operand that is not UTF-8 | rules that are empty, not all `TAKEN`, a bad or repeated name, more than 4, truncated; a NULL `captured`; a body that is not exactly one JSON object; a rule's field that is not a string, is empty, holds an escape or a byte outside 0x21 to 0x7E; a top-level key naming a rule written with an escape |
| `CRED_NO_SECRET` | filling only: the lookup gave no value (missing, or not bound to the request's host, or empty) | |
| `CRED_TOO_LONG` | a literal above 4,096 bytes; filling: a looked-up value or any result above 4,096 bytes, or the output buffer too small for the output and the work (below), or already overflowed | a rule's value above 4,096 bytes |
| `CRED_NOT_FOUND` | | a rule's field is not a key of the top-level object |
| `CRED_TWICE` | | a rule's field is a key of the top-level object twice |

`cred_fill` first runs `cred_check` and calls the lookup only for a sound template; it asks for names in template
order and stops at the first one missing.

## Filling and zeroing

`cred_fill` appends the value to `out` after its current content. The free capacity of `out` is also the work area:
operands are laid there end to end and each operation replaces its operands with its result, so a template needs room
for its output plus its largest intermediate state (for `HMAC_SHA256`, both operands and 32 bytes; for an encoder, its
operand and its result). A shortage is `CRED_TOO_LONG`.

On every return, success or failure, every byte of `out`'s storage from the end of the content to its capacity is
zero. On success the content is the earlier content plus the value; on failure it is the earlier content alone, so
nothing is ever partly filled. Nothing else is written: looked-up values are read where the lookup points, no copy of
any secret or intermediate is kept in the module's own stack variables beyond the one to three bytes an encoder is
turning into symbols. One residue
is outside this module: `hmac_sha256` of `lib/fmt/hmac` leaves its padded key block on its own stack frame.

The caller (the HTTPS driver) zeroes `out` after the exchange.

## Capture rules

Rules use the template wire form: a run of 1 to 4 `TAKEN` segments, each naming one field. `cred_capture` reads the
body as JSON with `jpull` and no string scratch at all (every string is validated and skipped), so no byte of the body
is copied. A rule is met only when its name is a key of the top-level object exactly once, written without escapes,
and its value is a string of 1 to 4,096 bytes between 0x21 and 0x7E with no backslash. The whole body must be one valid
JSON object (strict UTF-8, nested at most 64 deep, nothing after it). A key that decodes to a rule's name through `\u00XX` escapes counts as that field and fails the capture;
fields inside nested objects and arrays do not count. Any rule not met fails the whole capture and nothing is
captured (J2): `captured` is then all zero. On success `names[i]` points into `rules` and `values[i]` into `body`, in
rule order; the driver stores each with `secrets_take` and then zeroes the body.

## Writer

A codec builds a template into its emit tail with a zeroed `cred_writer` whose `out` is a buffer that holds nothing
but this template (the template starts at the buffer's first byte):

- `cred_put_literal`, `cred_put_name` (kind `SECRET` or `TAKEN`) append a leaf;
- `cred_open(kind, bytes)` appends an operation header (`bytes` only for `TRUNCATE`, 1 to 4,096); `cred_close` ends the
  innermost open operation. A `GROUP` header holds 0 operands while open and its count is written at `cred_close`;
- every misuse (a bad name or kind, a literal above 4,096 bytes, an operand too many, a close of an operation that
  lacks operands or of an empty group, a sixth open operation, a 33rd segment, a buffer that does not hold a template)
  sets `out`'s overflow flag and `depth` to 255; every later call does nothing. A template is finished when `out` has
  not overflowed and `depth` is 0; it then passes `cred_check`.

The writer finds the open operations by reading back what it wrote, so `open` and `reserved` are not used and stay 0.
Capture rules are written the same way: one `cred_put_name(writer, CRED_TAKEN, name)` per rule.

## Real credential forms (invented values)

| Form | Template | Value |
|---|---|---|
| viva Basic (`VIVA_CLIENT_ID` `fake-client-7`, `VIVA_CLIENT_SECRET` `n0t-a-real-s3cret`) | `GROUP(LITERAL "Basic ", BASE64(GROUP(SECRET VIVA_CLIENT_ID, LITERAL ":", SECRET VIVA_CLIENT_SECRET)))` | `Basic ZmFrZS1jbGllbnQtNzpuMHQtYS1yZWFsLXMzY3JldA==` |
| viva token | rule `access_token` on `{"access_token":"eyJ.fake-token_1","expires_in":3600}`, then `GROUP(LITERAL "Bearer ", TAKEN access_token)` | `Bearer eyJ.fake-token_1` |
| icash signature (`ICASH_SECRET` `s3cret`, nonce `1764964800`, `ICASH_WAREHOUSE` `4711`, `ICASH_KEY` `k3y`) | `HEX_UPPER(HMAC_SHA256(SECRET ICASH_SECRET, GROUP(LITERAL "1764964800", SECRET ICASH_WAREHOUSE, SECRET ICASH_KEY)))` | `AA8BF8891293D62535A8B39B3327EE7643E8CC60CEB0657F5F07D5EA8E72EE8A`, as `icash_sign` |
| icash session | rule `ses` on `{"status":"ok","ses":"Ab12Cd34Ef"}`, then `GROUP(LITERAL "ses=", TAKEN ses)` | `ses=Ab12Cd34Ef` |
| d1 bearer (`D1_TOKEN` `fake-d1-token-0123456789`) | `GROUP(LITERAL "Bearer ", SECRET D1_TOKEN)` | `Bearer fake-d1-token-0123456789` |
| d1 manage token as today (`D1_MANAGE_KEY` `00112233445566778899aabbccddeeff` twice, uuid `2b7e1516-28ae-4d2a-9f15-88094f3c4a01`) | `JSON_STRING(BASE64URL(TRUNCATE 18(HMAC_SHA256(HEX_DECODE(SECRET D1_MANAGE_KEY), LITERAL uuid))))` | `"DtMWltMUzRDvkL4Eyy2s7RA7"`, as `d1wire_manage_token` |
| d1 manage token as host.md 4.11 writes it | `JSON_STRING(TRUNCATE 18(BASE64URL(HMAC_SHA256(...))))` | `"DtMWltMUzRDvkL4Eyy"`: the first 18 of the 24 symbols today's code sends |

Today's d1 code truncates the 32-byte MAC to 18 bytes and then encodes them (24 symbols); the order in host.md 4.11
truncates the encoded text instead. Both orders are expressible; the codec must use the first to stay compatible.
