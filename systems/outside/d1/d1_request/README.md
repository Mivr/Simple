# outside.d1 request module

`d1.request` is the codec of the D1 connector (the reservations database of the booking site). For each
`outcall.go` of the d1 subsystem it writes one `outcall.request` whose path, authorization and body are
`lib/fmt/cred` templates, or, when it cannot build, one `outcall.result` `REFUSED` with `exchanged` 0. It is a
pure, stateless module of the `d1` subsystem of Outside (system 3): it reads `outside.venue`, holds no secret and
puts no secret or derived credential in any event (D47). The old `d1wire` build cases are kept as named tests.

## Contract

| Input | Handler | Emits |
|---|---|---|
| `outcall.go` (`D1_OUTCALL_GO`) | `on_go` | `outcall.request` (at most 1), or `outcall.result` `REFUSED` (at most 1) |

| Read | Bytes | Used for |
|---|---|---|
| `outside.venue` | `sizeof(outside_venue_venue)` | the mirror ids of `RESV_MISSING`; the waiting change of `CHECK` and `PUSH` with its texts |

`state_bytes` is 0. The scratch is `d1_request_scratch` (40 KiB); the work needs `sizeof(d1_request_work)`, and
less scratch refuses.

The request: method `POST`, host `api.cloudflare.com`, type `application/json`, no capture rules, and

| Part | Template |
|---|---|
| path | `/client/v4/accounts/` `SECRET D1_ACCOUNT` `/d1/database/` `SECRET D1_DATABASE` `/query` |
| authorization | `GROUP(Bearer , SECRET D1_TOKEN)` |
| body | one `LITERAL` of `{"sql":…,"params":[…]}`; a booking splices the manage token in place of its `""` |

The manage token is `JSON_STRING(BASE64URL(TRUNCATE 18(HMAC_SHA256(HEX_DECODE(SECRET D1_MANAGE_KEY), LITERAL
<uuid>))))`: 24 characters, the old `d1wire_manage_token`, computed by the driver only. `starts`, `start_by_us`
and `deadline_us` are the go's, `go_seq` is the go's seq, `budget_ms` is the go's capped at 15,000,
`answer_max` is `OUTCALL_ANSWER_MAX`, and `to_blob` is 1 for the listings (operations 1 to 5) and 0 for `CHECK` and
`PUSH`.

## Bodies

| Operation | Statement | Params |
|---|---|---|
| 1 `RESV_CHANGED` | changed since | the key twice (`YYYY-MM-DDTHH:MM:SS.mmm`, or `""` when `from_ms` ≤ 0), then `""` on page 0 or `from_id` |
| 2, 4, 5 | all reservations, events, series | `""` on page 0, else `after_row` |
| 3 `RESV_MISSING` | missing | one JSON string holding the JSON array of the mirror ids after `after` (or from the lowest) up to `upto`, at most 128 |
| 6 `CHECK` | check | the reservation id |
| 7 `PUSH` | update, cancel, reinstate or book by the change's kind | update: a flag and a value (or `null`) for table, party, arrival, notes, then the id; cancel: `at_utc` as `…Z`, the reason or `null`, the id; reinstate: the id; book: id, event, table, party, arrival, name, phone (or `manual`), e-mail and its normalized form (or `manual+<uuid>@booking.invalid` twice), the token, the two language bytes, the notes or `null` |

## Refusals

The module answers `REFUSED` when: the service is not 1; the operation is outside 1 to 7; a reserved byte of the
argument is set; a change kind is outside 1 to 4; the change is not ready in `outside.venue` (unknown, applied,
failed, behind an older waiting change of its reservation, texts incomplete) or its argument differs from the one
remade from it (`notes_hash` included); no mirror id is in the missing range; a key or `at_utc` is outside
1970–2199; an arrival is above 1,799 minutes; a text, the table or the language is not UTF-8; the filled body would
pass 16,384 bytes; the read of `outside.venue` is absent; or the scratch is too small. Only when the engine refuses
the reservation of the result itself does a go end with nothing emitted.

## Differences from the old builder

- The configuration checks of `d1wire_config` (account, database and token shapes, the 64 hex digits of the manage
  key, brands) are not here: the driver fills secrets, and a missing or malformed one fails the fill
  (`NOT_CONFIGURED` from the driver). A manage key of an even number of hex digits other than 64 is used as given.
- The service is `D1_REQUEST_SERVICE` 1, the service number of the d1 subsystem's own `outcall.queue` (host D14, 3.8; `d1_sync` sends its wants as service 1). Old adapter numbers do not carry over.
- A stored `from_ms` at or below 0 reads as the start, as the old builder did; `at_utc` comes from the time of the
  `reservations.requested` record (`outside_venue_seconds_of`, so a time of `INT64_MIN` reads as 0).

## Files

| File | Holds |
|---|---|
| `d1_request.h` | the module, its scratch and the exported helpers (`change_arg`, `notes_hash`, `key_text`, `normalized_email`) |
| `src/d1_request_on.c` | the handler: build, then request or refusal |
| `src/d1_request_args.c` | argument checks, the change argument, the notes hash |
| `src/d1_request_body.c` | the JSON body of each operation, the missing list |
| `src/d1_request_push.c` | the params of the four push kinds |
| `src/d1_request_wire.c` | the templates, the fixed part and the tail |
| `src/d1_request_text.c` | uuid, key, UTC, clock and table texts, the normalized e-mail |
| `src/d1_request_sql.c` | the ten statements |
| `tests/` | the bench (kit), the direct harness, the plain-C model and the fuzz target `d1_request_fuzz` |
