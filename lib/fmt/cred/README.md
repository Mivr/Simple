# lib/fmt/cred: credential templates and capture rules

A pure module that calls an outside service never holds a secret. It writes a **template** that says where the
secrets go and how they are combined; the HTTPS driver, the only code that sees secret values, **fills** it through a
lookup bound to the request's host, sends the result and zeroes it. A secret that arrives in an answer (a session
value, an access token) is **captured** by rule, so that the answer's body is never stored anywhere; the same rules
name the few **plain fields** of that answer the codec may read. Codec modules build templates and rules with the
**writer**. Host design: `plan/wave5/host.md` section 4.11, rulings J2, J12, J13.

The module is pure: no writable static data, no allocation, no recursion, no I/O. It depends on `lib/fmt/hmac`
(HMAC-SHA256 over the gate's mbedTLS SHA-256), `lib/fmt/pct` (percent-encoding), `lib/fmt/jpull` (the JSON tokenizer
under capture) and `lib/fmt/jutf8` (the UTF-8 check of JSON escaping).

## Limits

| Name | Value | Meaning |
|---|---|---|
| `CRED_SEGMENTS` | 32 | segments in one template, operation headers included |
| `CRED_DEPTH` | 8 | operations open at once: an operation in the top-level run has depth 1 |
| `CRED_VALUE_MAX` | 4,096 | bytes of a looked-up value and of a captured secret |
| `CRED_AUTHORIZATION_MAX` | 8,192 | the `most` the driver passes for the authorization value |
| `CRED_PATH_MAX` | 2,048 | the `most` for the path |
| `CRED_BODY_MAX` | 16,384 | the `most` for the body; also the largest literal, the largest `TRUNCATE` and the largest `most` |
| `CRED_RULES` | 4 | secret capture rules (`TAKEN`) in one run |
| `CRED_PLAIN_MAX` | 4 | plain capture rules (`PLAIN_NUMBER`, `PLAIN_TEXT`) in one run |
| `CRED_PLAIN_TEXT_MAX` | 256 | the largest `most` of a `PLAIN_TEXT` rule |
| `CRED_RULE_NAME_MAX` | 64 | bytes of a name or path |
| `CRED_ECHO_MIN`, `CRED_ECHO_HEX_MIN`, `CRED_ECHO_DIGITS_MIN` | 8, 10, 12 | the shortest secret a plain value is searched for: any secret, one of hex digits only, one of decimal digits only |

## Wire form

A template is a run of segments laid end to end with no padding. The run itself concatenates: a template of one
`LITERAL` is a plain value, and a body can be `LITERAL`, `JSON_STRING(...)`, `LITERAL` with no `GROUP` around it. An
empty run is a valid template whose value is empty. Each segment starts with a 4-byte header, the layout of
`cred_segment`: `kind` (1 to 14; any other value is malformed), `operands` (how many following segments are this
operation's operands, 0 for a leaf) and `bytes` (little-endian `uint16_t`: the payload length of a leaf, the length of
`TRUNCATE`, else 0).

| Kind | Value | `operands` | `bytes` | Payload | Value |
|---|---|---|---|---|---|
| `LITERAL` | 1 | 0 | 0 to 16,384 | the text, any byte values | the text |
| `SECRET` | 2 | 0 | 1 to 64 | a name | the configured secret of that name bound to the request's host |
| `TAKEN` | 3 | 0 | 1 to 64 | a name (in rules: a path) | the value captured under that name from the request's host |
| `GROUP` | 4 | 1 or more | 0 | none | its operands concatenated |
| `HMAC_SHA256` | 5 | 2 | 0 | none | the 32-byte HMAC-SHA256 with the first operand as key, the second as message |
| `BASE64` | 6 | 1 | 0 | none | RFC 4648 section 4, with `=` padding |
| `BASE64URL` | 7 | 1 | 0 | none | RFC 4648 section 5, without padding |
| `HEX_DECODE` | 8 | 1 | 0 | none | the bytes of an even run of hex digits of either case |
| `HEX_UPPER` | 9 | 1 | 0 | none | two upper-case hex digits per byte |
| `TRUNCATE` | 10 | 1 | 1 to 16,384 | none | the first `bytes` bytes of its operand (all of it when shorter) |
| `JSON_STRING` | 11 | 1 | 0 | none | a quoted JSON string, byte for byte as `json_w_string` of `lib/fmt/jw` writes it: `"` and `\` escaped with a backslash, every byte below 0x20 as `\u00xx` with lower-case digits, everything else verbatim; the operand must be valid UTF-8 |
| `PERCENT` | 12 | 1 | 0 | none | `url_pct_encode` of `lib/fmt/pct`: `A-Z a-z 0-9 - . _ ~` kept, every other byte `%XX` upper case |
| `PLAIN_NUMBER` | 13 | 0 | 4 + name | little-endian `uint32_t most`, then a path | capture rules only |
| `PLAIN_TEXT` | 14 | 0 | 4 + name | little-endian `uint32_t most` (1 to 256), then a path | capture rules only |
| `IDENTITY` | 15 | 0 | 1 to 64 | a name | as `SECRET`, through `cred_source.identity` when set (else `lookup` with `taken` false): an identifier the service itself returns, such as an account id (ruling CW5). Alone it is not a secret form and adds no span |

A name is 1 to 64 bytes of `A-Z a-z 0-9 _ - .`. A path is a name with at most one `.`, not first or last: `key` or
`parent.key`. Operations take their operands in prefix order. `cred_check` accepts templates only: a plain segment in a
template is malformed, and so is an operation or literal in capture rules.

## Result codes

| Code | `cred_check`, `cred_fill` | `cred_capture` |
|---|---|---|
| `CRED_OK` | the template is sound; filled: the value was appended | every secret rule met (also when there are none) |
| `CRED_MALFORMED` | a truncated header or payload, an unknown kind, a leaf with operands, a bad name, wrong `operands` or `bytes`, a plain segment, missing operands at the end, more than 32 segments, a ninth open operation, a NULL pointer with a length; filling: a NULL `filled`, `out`, `source` or `lookup`, `most` 0 or above 16,384, a `HEX_DECODE` operand that is not an even run of hex digits, a `JSON_STRING` operand that is not UTF-8 | bad rules (empty, an operation or literal, a bad path, a repeated name, a name both secret and plain, more than 4 of a kind, a `PLAIN_TEXT` most outside 1 to 256, truncated); a NULL `captured`; a body that is not exactly one JSON object; a secret field that is not a string, is empty, holds an escape or a byte outside 0x21 to 0x7E; a key on a secret path written with an escape |
| `CRED_NO_SECRET` | filling only: the lookup gave no value (missing, not bound to the request's host, or empty) | |
| `CRED_TOO_LONG` | a literal above 16,384 bytes; filling: a literal, intermediate or the value above `most`, a looked-up value above 4,096, the output buffer too small for the output and the work, or already overflowed | a secret value above 4,096 bytes |
| `CRED_NOT_FOUND` | | a secret path names no key |
| `CRED_TWICE` | | a secret path, or its parent key, appears twice |

`cred_fill` first runs `cred_check` and calls the lookup only for a sound template; it asks for names in template order
and stops at the first one missing. The HTTPS driver maps every fill failure to `NO_SECRET` and every capture failure
to `captured` 0; result codes never enter an event.

## Filling, spans and zeroing

`cred_fill(template, source, filled)` appends the value to `filled->out` after its current content. `filled->most` is
the limit of this output (the driver passes `CRED_PATH_MAX`, `CRED_AUTHORIZATION_MAX` or `CRED_BODY_MAX`). The free
capacity of `out` is also the work area: operands are laid there end to end and each operation replaces its operands
with its result, so a template needs room for its output plus its largest intermediate state. A shortage is
`CRED_TOO_LONG`.

On success `filled` lists up to 32 **spans** (`span_start` from the start of the value, `span_bytes`, `spans`): one for
each `SECRET` or `TAKEN` leaf and each operation with such a leaf beneath it whose every enclosing operation is a
`GROUP` (or that sits in the top-level run), so its bytes lie unchanged and contiguous in the value. A template has at
most 32 segments, so no span is ever dropped. `cred_fill_forms` also marks which spans are secret forms; the driver's
echo check indexes those (below). A span is never empty. On failure `spans` and both lists are zero.

On every return, every byte of `out`'s storage from the end of the content to its capacity is zero. On success the
content is the earlier content plus the value; on failure it is the earlier content alone. Looked-up values are read
where the lookup points; encoders wipe the one to three bytes they hold. Outside this module, `hmac_sha256` of
`lib/fmt/hmac` leaves its padded key block on its stack and `url_pct_encode` of `lib/fmt/pct` its last `%XX` triple
(T538c). The caller zeroes `out` after the exchange.

## Capture rules and plain fields

Rules use the wire form: 0 to 4 `TAKEN` segments (secret fields) and 0 to 4 `PLAIN_NUMBER` or `PLAIN_TEXT` segments
(plain fields), at least one rule, each path used once. A path `key` names a key of the top-level object; `parent.key`
names a key of the object that is the value of the top-level key `parent` (icash's `data.session_id`). Keys deeper than
that, keys inside arrays and keys holding `.` are never matched.

`cred_capture` reads the body with `jpull` and no string scratch, so no byte of it is copied, and zeroes the parser
state before it returns. The body must be one JSON object (strict UTF-8, nested at most 64 deep, nothing after it);
otherwise the result is `CRED_MALFORMED` and nothing is returned. A secret field is met when its path names a key
exactly once (its parent key also once), written without escapes, whose value is a string of 1 to 4,096 bytes of 0x21
to 0x7E with no backslash. Only when every secret field is met does `names[i]`/`values[i]` point into the rules and
body, in rule order; otherwise `count` is 0 and every secret pointer is zero (J2).

Plain fields are read whenever the body is one JSON object, whether or not the secret fields were met, into
`plain_names`, `plain_state`, `plain_number` and `plain_text` in rule order (`plain_count` is the number of plain
rules):

- `PLAIN_NUMBER`: a JSON number or string whose text is 1 to 20 ASCII digits, fits 64 bits and is at most `most`:
  `GIVEN` with `plain_number`.
- `PLAIN_TEXT`: a JSON string as the bytes between its quotes with escapes as written, or a number as its literal:
  `GIVEN`, or `CUT` when longer than `most`, cut back so that no UTF-8 sequence, no `\` escape and no `\uD8xx\uDCxx`
  pair is split. `plain_text` points into the body.
- `ABSENT`: no such key. `REFUSED`: a repeated key (or parent), a key written with an escape, another JSON type, a
  number outside its rule, or a value matching a secret. A refused or absent field has no value.

A plain value matches a secret when, after decoding its escapes, the whole value or the returned (cut) text equals the
secret, or **the returned text shares a run of bytes with the secret** (ruling X1, T538e): any run of consecutive bytes
that occurs in both and is at least the echo minimum of its own class long. The class is that of the run, not of the
whole text or secret:

| Run made of | Shortest run refused |
|---|---|
| decimal digits only | 12 (`CRED_ECHO_DIGITS_MIN`) |
| hex digits only (`0-9 a-f A-F`), not all decimal | 10 (`CRED_ECHO_HEX_MIN`) |
| any other bytes | 8 (`CRED_ECHO_MIN`) |

So a run of 8 bytes that holds one byte outside the hex digits is enough; a run of 11 digits is not. This one rule
covers a plain text that holds a whole secret, a plain text that is a piece of a secret, and a plain text that holds
part of a secret beside other bytes (`bad token FakeTok3n-not-real`). The comparison is byte exact (no case folding).
A secret shorter than its own minimum is not searched (host design 4.3, "Short secrets"): no run inside it can reach the
minimum of its class, so the rule gives the same answer either way; a plain value equal to it is still refused.

The value is compared with every string or number seen on a secret path, also when the secret rule failed (for
example twice or with a space), and every plain field is refused when a secret path appears more than twice or holds a
value longer than `CRED_VALUE_MAX` (4,096 bytes, the longest secret any store holds; this keeps the search bounded). The
module never sees configured secrets or values captured from earlier answers: the HTTPS driver's echo check searches
everything it would store for those with `cred_index` (below), by the same rule with hex case folded. A number is judged by its digits as written: a `PLAIN_NUMBER` is at most 4,294,967,295,
10 digits, so only a string padded with zeros to 12 or more digits can share a run of digits. The whole body is read
before any field is judged, so the order of the secret and plain fields in the body does not matter.

What the checks leave, by design: **a secret split over several fields in pieces each shorter than the minimum** (two
plain fields of 7 bytes each, say) is returned, because no one field shares a run long enough.

Cost: the search walks every alignment of the decoded text against the secret once, one diagonal at a time, keeping
the length of the current common run and of its trailing runs of hex digits and of decimal digits; a run is refused at
the first byte where a window ending there reaches the minimum of its class. It copies no byte of the text: the decoded
text is reached through a table of up to 256 one-byte offsets into the body, wiped before return. A text of P symbols
against a secret of S bytes takes exactly P x S symbol comparisons. At the caps (4 plain fields of 256 bytes, 4 secret
rules seen twice each, values of 4,096 bytes) that is at most 4 x 8 x 256 x 4,096 = 33,554,432 comparisons for one
answer, plus one pass over each value to find its class.

## One text against one held secret: `cred_text_shares`

`cred_text_shares(text, secret)` (T538g, ruling X2) applies the same rule to one text and one secret that `cred_capture`
never sees: the secrets configured for a host and the values captured from earlier answers. Since rulings AB the HTTPS
driver no longer calls it: it searches with `cred_index` (below), and `cred_text_shares` stays as the one-text form of
the rule and as an oracle of the index's tests.

`text` is read as `plain_text` holds it (escapes decoded, as above); `secret` is raw bytes. `true` when the decoded
text equals the secret (also a secret shorter than its minimum) or shares with it a run at least the minimum of the
run's class (the table above). It is the comparison `cred_capture` runs for each secret of the same answer, on the same
internal code (`cred_piece_read`, `cred_piece_holds`), so for a secret written without escapes on a secret path the
answer equals that field's `REFUSED`. Failing closed, it is `true` for a text above 256 bytes, a secret above 4,096
bytes, or a NULL view with a length; these come before anything else, so an over-long text is `true` even against an
empty secret; otherwise an empty secret is `false`. An escape decodes to its byte only when that byte is 0x21 to 0x7E
(`\"`, `\\`, `\/` and `\u00XX`); any other escape (`\n`, `\u0020`, `\u00e9`, a surrogate) matches no byte of a secret
that holds no NUL, as in `cred_capture`. Pure: it takes two views, reads only inside them, writes
nothing but its own stack and wipes its table of offsets before it returns. Cost: the run search compares at most 256 x
4,096 = 1,048,576 symbol pairs, plus at most 2 x 256 in the two equality checks (they stop at the first difference).
For texts and secrets without a backslash and both of at most 256 bytes the answer is symmetric.

## Secret forms: `cred_fill_forms`

`cred_fill_forms(template, source, filled, forms)` is `cred_fill` that also sets `*forms`: bit `i` is set when span `i`
is a **secret form** (ruling AB2), the bytes the driver sent that derive from a secret and must not come back:

| Span | Form |
|---|---|
| a `SECRET` or `TAKEN` leaf | yes |
| the result of `BASE64`, `BASE64URL`, `HEX_DECODE`, `HEX_UPPER`, `JSON_STRING`, `PERCENT` or `TRUNCATE` with a secret leaf beneath it that no `HMAC_SHA256` encloses | yes |
| a `GROUP` | no: each operand that carries a secret is a span of its own, and its literals are public text (`Basic `, `Bearer `) |
| `HMAC_SHA256`, or any operation whose every secret leaf lies inside an `HMAC_SHA256` | no: a MAC is not a secret form |

The mask is set during the fill, so it numbers the spans exactly as `filled` does. For the club's templates: viva
Basic marks its `BASE64` span, a bearer its leaf, the icash body each `PERCENT` (not the signature), the icash signature
and the d1 manage token nothing. `cred_fill` is this call with a mask of its own that it drops; its behaviour is
unchanged. On failure `*forms` and `spans` are 0; a NULL `forms` is `CRED_MALFORMED` (the lookup is not called, the
output's free storage is zeroed as on every failure).

## The echo index: `cred_index`

The HTTPS driver must not store any byte an outside service echoes of a secret it holds for that host, nor of a form
it sent (rulings AB1 to AB4, `plan/wave5/host.md` 4.3 "Echo check"). The pairwise search above is too slow for a body of
1 MiB, so each turn the driver builds an index of the held values and marked forms and looks up every position of
everything it would store. The index is the rule of this module on another structure: it finds exactly what the
shared-run rule finds, with `A` to `F` folded to `a` to `f` on both sides.

**The rule.** A text and a value share a run when some run of consecutive bytes occurs in both and is at least the
minimum of its own class: 12 when all decimal digits, 10 when all hex digits and not all decimal, 8 otherwise.

**The windows.** A run reaches its minimum exactly when it holds one of three windows, and each window is its own key:

| Window | Key | Region |
|---|---|---|
| 8 bytes, at least one not a hex digit | the 8 folded bytes as a little-endian `uint64_t` | `windows[0 .. mixed)`, written from the front |
| 10 hex digits, at least one of `a` to `f` | bit 63, and the 10 digits as 40 bits (first digit highest) | `windows[CRED_INDEX_WINDOWS - digits ..)`, written from the back |
| 12 decimal digits | bit 62, and the value of the 12 digits (below 10^12 < 2^40) | the same back region |

Why exactly: a qualifying run with a byte that is not a hex digit holds the 8-window around that byte; else (all hex)
with a letter it holds the 10-window around the letter; else it is all decimal and at least 12 long. Conversely each
window is itself a qualifying run. So a value shorter than its own minimum adds no window, as the rule skips it.

Why no two windows share a key: the two regions are searched separately. In the front region the key is the 8 bytes
themselves. In the back region a hex key has bit 63 set and bit 62 clear (40 bits of digits), a decimal key bit 62 set
and bit 63 clear; 10 hex digits map one to one onto 40 bits, and 12 decimal digits (leading zeros included) one to one
onto 0 to 10^12 - 1. A found key needs no second comparison.

At each byte of a value or text at most one window ends: an 8-window with a byte that is not a hex digit; else a
10-window of hex digits with a letter (its last 8 bytes are hex, so no 8-window applies); else a 12-window of decimal
digits (its last 10 bytes are decimal, so no 10-window applies). The search keeps, per stream, the last 8 folded
bytes, the last 10 hex digits and the last 12 decimal digits as rolling keys and the counts of trailing hex and
decimal digits, and looks up the one window that ends at each byte.

**Two streams.** `cred_index_finds` reads the text once and feeds two streams: the bytes as stored, and their
unescaped text, decoded on the fly: `\"`, `\\`, `\/`, `\b`, `\f`, `\n`, `\r`, `\t`, `\uXXXX` (either case) as UTF-8,
and a high surrogate escape directly followed by a low one as one 4-byte sequence. Every other backslash is kept as it
is with the bytes after it: a malformed escape (`\x`, `\u12G4`, a short `\u00` at the end, a lone `\` at the end) and a
lone surrogate (`\ud83d` not followed by a low surrogate escape, or a lone `\udc00`). It is lexical: no JSON parse, so a
body that is not JSON is searched whole in both forms. Until the first backslash the two streams are equal, so the
unescaped stream is looked up only from the first backslash on; a text without one costs one stream. The stream state
(the rolling keys and the at most 4 decoded bytes of one escape) is wiped before return; the look-ahead of an escape
reads the caller's view and copies nothing.

**Capacity.** `CRED_INDEX_WINDOWS` (163,840) keys, 1,310,736 bytes, in the caller's memory (the driver's object). A
byte adds at most one window, so the driver's worst case, 32 values of 4,096 bytes and forms inside outputs of 2,048 +
8,192 + 16,384 bytes, is at most 157,696. A window past `mixed + digits == CRED_INDEX_WINDOWS` makes the index
`CRED_INDEX_FAILED`, and so does an add to a sealed or failed index, a NULL view with a length, or counts that do not
fit the array. A failed or unsealed index **fails closed**: `cred_index_finds` is `true` for every text, the empty one
included, so a driver that could not index everything refuses the answer. `cred_index_finds` is also `true` for a NULL
index or a NULL view with a length; it is `false` for an empty text and, without reading the text, for a sealed index
with no key.

**Build.** A zeroed index is empty and open. `cred_index_add` adds the windows of one value (any length; one shorter
than 8 adds nothing). `cred_index_seal` heapsorts each region in place (bottom-up sift: about n log2 n comparisons),
drops repeated keys, zeroes the slots they leave and sets `CRED_INDEX_SEALED`; sealing again changes nothing.

**Bounds, measured** (`cred_index_cost_test`, counted by the module's own code): the build of 32 values of 4,096 bytes
and forms of 26,624 bytes (157,451 distinct keys) takes 2,935,288 key comparisons, a full index of 163,840 keys
3,064,127, both below 6 million. A lookup is a binary search of at most 18 comparisons (2^17 < 163,840 < 2^18), one
per byte and stream: a 1 MiB text with escapes took 35,351,019 comparisons (33.7 a byte, bound 36), one without
17.3 a byte (bound 18).

**Wipe.** `cred_index_wipe` zeroes every byte of the index through `cred_wipe`; the index is then empty and open. The
driver calls it at the end of every turn that built one. Neither the build nor the search leaves a window on the
stack (`cred_index_wipe_test`, a probe with its control).

**What it does not cover** (stated in rulings X1, X3, AB): a held value shorter than its class minimum (it adds no
window; for a secret of the same answer `cred_capture` still refuses a plain field equal to it); a secret returned in
pieces each below the minimum, in one text (`FakeTok`, `3n-not-` in two fields) or over several texts or answers; and a
secret the service transformed in a way the driver did not send (its own base64, percent or HTML-entity form): only
JSON escapes and the case of hex letters are undone.

## Writer

A codec builds a template into its emit tail with a zeroed `cred_writer` whose `out` holds nothing but this template:

- `cred_put_literal`, `cred_put_name` (`SECRET` with a name, `TAKEN` with a path) and `cred_put_plain` (`PLAIN_NUMBER`
  or `PLAIN_TEXT` with `most`, only outside every operation) append a leaf;
- `cred_open(kind, bytes)` appends an operation header (`bytes` only for `TRUNCATE`, 1 to 16,384) and records its
  offset in `open[depth]`; `cred_close` ends the innermost open operation, writes a `GROUP`'s operand count (0 while
  open) and clears its `open` slot. `depth` counts open operations, `segments` the segments written;
- every misuse (a bad name, path or kind, a literal above 16,384 bytes, an operand too many, a close of an operation
  that lacks operands or of an empty group, a ninth open operation, a 33rd segment, a buffer that does not hold a
  template) sets `out`'s overflow flag and `depth` to 255; every later call does nothing. A template is finished when
  `out` has not overflowed and `depth` is 0; it then passes `cred_check`. Rules are written the same way.

## Real credential forms (invented values)

| Form | Template or rules | Value |
|---|---|---|
| viva Basic for the token call | `GROUP(LITERAL "Basic ", BASE64(GROUP(SECRET VIVA_ACCOUNT_CLIENT_ID, LITERAL ":", SECRET VIVA_ACCOUNT_CLIENT_SECRET)))` | `fake-client-7` and `n0t-a-real-s3cret`: `Basic ZmFrZS1jbGllbnQtNzpuMHQtYS1yZWFsLXMzY3JldA==` |
| viva Basic for the other calls | the same with `SECRET VIVA_MERCHANT_ID`, `SECRET VIVA_API_KEY` | as `viva_basic_auth` |
| viva token | rules `TAKEN access_token`, `PLAIN_NUMBER expires_in` (most 86,400); then `GROUP(LITERAL "Bearer ", TAKEN access_token)` | a 4,096-byte token fills to 4,103 bytes under `CRED_AUTHORIZATION_MAX` |
| icash signature | `HEX_UPPER(HMAC_SHA256(SECRET ICASH_SECRET, GROUP(LITERAL "<nonce>", SECRET ICASH_WAREHOUSE, SECRET ICASH_KEY)))` | `s3cret`, `1764964800`, `4711`, `k3y`: `AA8BF8891293D62535A8B39B3327EE7643E8CC60CEB0657F5F07D5EA8E72EE8A`, as `icash_sign` |
| icash body | `LITERAL "api_key="`, `PERCENT(SECRET ICASH_KEY)`, `LITERAL "&nonce=<nonce>&signature="`, the signature, then for the login `LITERAL "&WareHouseID="`, `PERCENT(SECRET ICASH_WAREHOUSE)`, `LITERAL "&UserID="`, `PERCENT(SECRET ICASH_USER)`, or for another call `ses` as `PERCENT(TAKEN data.session_id)` | as today's form writer |
| icash session | rules `TAKEN data.session_id`, `PLAIN_TEXT status` (most 8), `PLAIN_TEXT error_message` (most 256) | |
| d1 bearer | `GROUP(LITERAL "Bearer ", SECRET D1_TOKEN)` | `Bearer fake-d1-token-0123456789` |
| d1 manage token | `JSON_STRING(BASE64URL(TRUNCATE 18(HMAC_SHA256(HEX_DECODE(SECRET D1_MANAGE_KEY), LITERAL "<uuid>"))))` | `00112233445566778899aabbccddeeff` twice and `2b7e1516-28ae-4d2a-9f15-88094f3c4a01`: the fixed 24-letter base64url vector of `cred_forms_test`, as `d1wire_manage_token` |

## Tests

`cred_check_test`, `cred_encode_test`, `cred_json_test` (all 256 bytes against `json_w_string`), `cred_fill_test`
(each output limit at and one over), `cred_zero_test` (storage zero after every path), `cred_forms_test` (every form
above), `cred_span_test` (two secret sets differing in every byte: every differing output byte lies in a span, every
span holds one; exact spans of each form), `cred_capture_test` (secret fields and paths), `cred_plain_test` (plain
fields), `cred_piece_test` (a piece of a secret in a plain field, and a stack probe after a refusal), `cred_run_test` (a run shared with a secret, each class at and below its minimum) and
`cred_writer_test`; for `cred_text_shares`: `cred_shares_test` (each class at and one below its minimum, a run at the start,
middle and end of each side, a run whose class changes in the middle, empty text and secret, short and equal secrets,
escapes, the caps, the largest text against the largest secret), `cred_shares_pair_test` (6,000 generated pairs, a
slice of one copied into the other: agrees with `cred_capture`, with a plain quadratic search, and is symmetric without
escapes) and `cred_shares_wipe_test` (read-only inputs whose neighbouring bytes would share if read, and a stack probe
with its control after a hit and a miss); fuzz targets `cred_fill_fuzz`, `cred_capture_fuzz` (no plain text handed out equals a captured
secret or shares a run with one at its class minimum, checked by a plain quadratic search; a quarter of the inputs splice
a slice of the secret into the text, and for those the state must be `REFUSED` exactly when the search finds a run) and `cred_writer_fuzz` (writer then fill, with the same span check on
two secret sets) and `cred_text_shares_fuzz` (generated pairs, a slice of one copied into the other, against the plain
quadratic search of `tests/credpair.c` and against `cred_capture`; raw byte pairs against the same search and the caps).

For the index and the forms (T538h): `cred_index_test` (each class at its minimum and one byte below, at every position
of the secret and at the start, middle and end of the text; a run judged by its own class; runs where the classes meet;
hex case folded; at most one window per byte; agreement with `cred_text_shares` on 4,000 generated pairs; pieces below
the minimum are missed), `cred_index_escape_test` (every escape form, surrogate pairs, an escaped letter or digit that
completes a run, lone surrogates, malformed escapes, JSON and text that is not JSON), `cred_index_state_test` (fails
closed when unsealed, failed, full or corrupt, an add after the seal, the capacity at its limit and one past in each
region, the seal drops repeats and leaves zero, the wipe leaves zero), `cred_index_cost_test` (white box: comparisons
of the build and of a 1 MiB search against the bounds, with wall times on stderr), `cred_index_wipe_test` (stack probes
with their control after the build, a hit, an escaped hit and a miss), `cred_fill_forms_test` (every club template and
every encoder kind: which spans are forms; an answer echoing each form, whole and in part, is found; agreement with
`cred_fill` on 3,000 generated templates; a NULL mask); fuzz targets `cred_index_fuzz` (generated values and texts, most
built from slices of a value copied raw, escaped byte by byte or by code point, case-changed and split into pieces,
with malformed escapes between them, against an independent quadratic search over both streams written in the target)
and `cred_fill_forms_fuzz` (the input format of `cred_fill_fuzz`: output, spans and result equal to `cred_fill`).
