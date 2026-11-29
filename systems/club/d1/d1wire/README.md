# d1wire

Wire module of the adapter `d1`. Its contract is `plan/wave2/d1.md` (T200-d1a), read together with `plan/wave2.md`
sections 2, 3, 4 ("Adapters"), 5 and 11. Where they differ, section 11 wins. The module builds the one HTTP request
of each call to the website's D1 database and reads the answer into `cal` and `resv` commands. It is pure: no clock,
no I/O, no allocation outside the caller's arena, no recursion and no mutable static data.

The `club_adapter_t` row `d1_adapter` lives in `d1sync`, because it needs the sync status. Its `build` and `parse`
are `d1wire_build` and `d1wire_parse`, and `sizeof(d1wire_session_t)` (712) is its `session_bytes`.

## Request

`d1wire_build` reads the upper-case keys `D1_ACCOUNT`, `D1_DATABASE`, `D1_TOKEN`, `D1_MANAGE_KEY` and `D1_BRAND_1` to
`D1_BRAND_8`. It returns false, leaves `request` unwritten and the scratch as it found it, when:

- an argument is NULL;
- the scratch has already overflowed;
- the wanted call is not a `d1` call, or a reserved byte is set;
- a key breaks its rule;
- the body does not fit.

Otherwise it writes the request and loads the brands into the session.

| Field | Value |
|---|---|
| `method` | `POST` |
| `host` | `api.cloudflare.com` |
| `path` | `/client/v4/accounts/<account>/d1/database/<database>/query`, in the scratch |
| `content_type` | `application/json` |
| `authorization` | `Bearer <token>`, in the scratch |
| `body` | `{"sql":"<fixed statement>","params":[...]}`, written with `jw`, in the scratch |

There are ten statements, all of them constant strings in `src/d1wire_sql.c`. Every value reaches the database only
as a bound parameter. The token and the manage key exist only in the request scratch. The manage token is
`base64url(HMAC-SHA256(manage key, reservation id)[0..18))`. The decoded key, the MAC and the token are wiped after
use.

- **Booking.** A booking inserts the delivery flags as set (section 11).
- **Mirrored text.** A mirrored text is always sent whole, from part 0.
- **Missing ids.** `D1_OP_RESV_MISSING` binds one JSON array of mirror ids, taken from `resv_record_ids` in
  `(after, upto]`, at most `D1_MISSING_PAGE`. The array is written into the scratch between the authorization and
  the body.
- **Change calls.** A change call is built only when its argument equals `d1wire_change_arg` of the waiting change,
  so a stale argument is refused rather than sent.

## Response

`d1wire_parse` takes `D1_PARSE_ARENA_BYTES` from the arena and streams the body once through `jpull`. Limits: depth
`D1_PARSE_DEPTH` and an 8 KiB scratch. The walk is a bounded loop over a fixed set of places (root, top, errors,
results, meta, rows, row), and skips any unknown member.

- **Rows.** A row that is missing a selected column, repeats one, nests one, or breaks a rule that `cal` or `resv`
  checks is skipped and counted (`skipped`). A skipped row is never fatal to the page.
  - Events become `CAL_PUT_EVENT` and series, with a gap after each row and a final gap when the page is short.
  - Series become `CAL_PUT_SERIES` and series gaps.
  - Reservations become `RESV_PUT`, `RESV_PUT_TEXT` and `RESV_PUT_CANCELLED`.
  - Missing ids become `RESV_DROP`, at most `D1_MISSING_DROP_MAX`; beyond that the done argument says `refused`.
- **Malformed document.** A malformed or truncated document, or `success:false`, is one `CLUB_NET_BAD_ANSWER`. In
  that case `done_arg` is all zero, and no `RESV_APPLY` or `RESV_FAIL` is issued.
- **Check.** `D1_OP_CHECK` judges the one row whose id is the change's reservation. The result is applied, not yet
  applied, or failed; it fails after `D1_PUSH_ROUNDS_MAX` rounds.
- **Push.** `D1_OP_PUSH` is applied when `meta.changes >= 1` and unsure when it is 0. A database error maps through a
  fixed table to a short reason (`website: table taken`, ...). Any other 4xx gives `website: refused (code N)`. An
  unreadable 5xx is `CLUB_NET_UNREACHABLE`.
- **Guest text.** No reason and no done byte ever holds guest text, or the database's message text.
- **Status codes.** 401 and 403 are unauthorized and 429 is limited; their bodies are not read. Any other non-2xx
  status, apart from the push errors above, is refused.

## Layout

| File | Holds |
|---|---|
| `src/d1wire_build.c`, `src/d1wire_body.c`, `src/d1wire_push.c` | request, body, write parameters, missing list |
| `src/d1wire_config.c` | key reads, rules, brands, session load |
| `src/d1wire_sql.c` | the ten statements |
| `src/d1wire_parse.c`, `src/d1wire_walk.c`, `src/d1wire_rows.c` | envelope, place machine, column decoders |
| `src/d1wire_issue.c`, `src/d1wire_resv.c`, `src/d1wire_finish.c` | commands, gaps, judging, done arguments |
| `src/d1wire_time.c`, `src/d1wire_text.c`, `src/d1wire_error.c` | times, slugs, e-mail, token, error table |

## Tests

There is one `c_test` per area, plus two fuzz targets:

- `d1wire_parse_fuzz` feeds each call type arbitrary bytes and seeded documents with edits.
- `d1wire_build_fuzz` builds from arbitrary wanted arguments and configuration values.

The tests compare whole request bytes and whole command records. The commands go through the real `cal` and `resv`
reactions, and every test checks there was no rejection.

The expected statements in `tests/d1fx_sql.c` are copied from the contract text, not from `src`. One test fills
every text field with quotes, semicolons and SQL keywords, and checks that the statement bytes are unchanged.

All fixture values are invented:

- the names;
- phones of the form `+000 000 ...`;
- addresses at `@example.com`;
- the account and database ids;
- the token.

## Decisions within the contract

- Every column a statement selects is required in its row.
- A cancelled time must be after the epoch.
- A change argument whose kind is outside 1 to 4 is refused by both `build` and `parse`.
- Duplicate missing ids are dropped once.
- The done argument is all zero unless the outcome is `CLUB_NET_OK`.
- A 4xx push answer with no `errors` member is read as `website: refused`.
