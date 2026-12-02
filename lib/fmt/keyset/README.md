# keyset

The sign-in keys of an identity issuer: the stored key record, reading a key-set document (a JWK list) into records,
finding a key by its id, checking the form of a key id, taking the issuer's host from its address, and the request
and answer rules of one key fetch. Pure: no clock, no I/O, no allocation, no recursion, no writable static data.

Contract: `plan/wave5/host.md` section 2.3 (the `lib/fmt/keyset` row), D28, 3.7 and 4.13; ruling P Q12.

**This module is a copy of `systems/club/access/keywire` (D28) and must stay equal to it, input for input, until
`keywire` is deleted, except for damaged records (see "Where keyset differs from keywire").** The old code is the
oracle: `keyset_differential_test` and `keyset_differential_fuzz` feed the same inputs to both and compare every
output byte for byte. They are the only targets here that depend on `systems/club`; delete them with `keywire`.

## The key record (a stored format)

Events carry key records by `memcpy` (`signin.keys_fetched` in `host.md` 3.7: a multiple of 656 bytes, at most 4).
The layout is pinned by static assertions in `keyset.h` and by `keyset_record_lock_test`; it never changes.
Little-endian, alignment 4, no implicit padding:

| Offset | Bytes | Field | Meaning |
|---|---|---|---|
| 0 | 1 | `kid_len` | length of the key id, 1 to 128 in a record `keyset_parse_doc` wrote |
| 1 | 7 | `reserved` | zero |
| 8 | 128 | `kid` | the key id, `kid_len` bytes of 0x21 to 0x7E, the rest zero |
| 136 | 2 | `key.n_len` | modulus length, 256 to 512 |
| 138 | 2 | `key.reserved` | zero |
| 140 | 4 | `key.e` | public exponent |
| 144 | 512 | `key.n` | modulus, big-endian, `n_len` bytes, the rest zero |

`keyset_store_t` (2,640 bytes) is `n_keys` u32, `reserved` u32, `fetched_utc` i64, then 4 records from offset 16.
`keyset_session_t` is the store.

## Key document

`keyset_parse_doc(body, scratch, out, stats)` reads one JSON object whose member `keys` is an array of JWK objects;
every other member is validated as JSON and ignored. One pass of `lib/fmt/jpull` (depth at most 16, strict UTF-8,
`skip_overlong`, so a certificate of any size is checked and skipped). The whole document is always read, so a JSON
error anywhere wins over a shape error, and a shape error over a duplicate kid. First match wins:

| Result | When |
|---|---|
| `KEYSET_E_ARG` | `out` or `stats` NULL; `scratch.bytes` NULL or `scratch.cap < KEYSET_SCRATCH_BYTES`; `body.ptr` NULL with `len > 0` |
| `KEYSET_E_TOO_LARGE` | `body.len > KEYSET_DOC_MAX` (65,536) |
| `KEYSET_E_JSON` | not exactly one JSON value, or nested deeper than 16 |
| `KEYSET_E_SHAPE` | not an object; no top-level `keys` or two; `keys` not an array; an element not an object; a JWK with `kid`, `kty`, `alg`, `use`, `n` or `e` twice |
| `KEYSET_E_DUPLICATE_KID` | two kept keys with the same `kid` |
| `KEYSET_E_NO_KEYS` | no usable key |
| `KEYSET_OK` | `out` holds the usable keys in document order, unused slots zero, `fetched_utc` 0 |

A JWK is usable when `kty` is `"RSA"`, `alg` is absent or `"RS256"`, `use` is absent or `"sig"`, `kid` passes
`keyset_kid_ok`, and `n` and `e` are unpadded base64url (`claims_decode`) that `rs256_key_set` takes: `n` 256 to 512
bytes, odd, no leading zero; `e` 1 to 4 bytes, odd, at least 3. A JWK that is not usable is skipped. Usable keys
after the fourth are dropped and are not compared for duplicates. `stats.usable` counts the kept keys, `skipped` and
`dropped` saturate at 255. `out` and `stats` are unspecified on failure.

The scratch is `KEYSET_SCRATCH_BYTES` (2,048):

| Bytes | Use |
|---|---|
| 0 .. 1024 | jpull's string scratch; between two tokens, the trial key that checks a key after the fourth |
| 1024 .. 1536 | the decoded `n` of the current JWK |
| 1536 .. 1540 | the decoded `e` |
| 1540 .. 1668 | the `kid` |

## Keys, ids and hosts

- `keyset_kid_ok(kid)`: 1 to 128 bytes of 0x21 to 0x7E.
- `keyset_find(store, kid)`: the key whose `kid` is byte for byte equal among `key[0 .. n_keys)`; NULL for a NULL
  store, an empty or NULL kid, no match, or `n_keys > 4`. A record whose `kid_len` is above 128 or whose
  `key.n_len` is above 512 is damaged: it never matches, and the search goes on with the other records.
- `keyset_store(session)`: the store inside a session, NULL for NULL.
- `keyset_issuer_host(issuer, host)`: accepts `https://` followed by 1 to 253 bytes of `a-z 0-9 . -`, neither first
  nor last `.` or `-`; no port, path, query, user or trailing `/`. The host view points into the issuer.

## One key fetch

`keyset_build(config, wanted, scratch, request)` reads the configuration key `ACCESS_ISSUER` and nothing else. It is
false, writing nothing to `request`, when a pointer (or `config->get`) is NULL, `wanted->operation` is not
`KEYSET_OP_FETCH`, the issuer is missing or refused by `keyset_issuer_host`, or the host and its NUL do not fit the
scratch. Otherwise the host is appended to the scratch and the request is `GET` of `/cdn-cgi/access/certs` on that
host, with empty `content_type`, `authorization` and `body`.

`keyset_parse(session, answer, arena, done_arg)` zeroes `done_arg` (a `keyset_done_t`) first:

| Case | Outcome | Session |
|---|---|---|
| `done_arg` NULL | `KEYSET_NET_REFUSED` (nothing written) | unchanged |
| `session`, `answer`, `answer->wanted` or `arena` NULL, or the operation not `KEYSET_OP_FETCH` | `KEYSET_NET_REFUSED` | unchanged |
| status 401 or 403 | `KEYSET_NET_UNAUTHORIZED` | unchanged |
| status 429 | `KEYSET_NET_LIMITED` | unchanged |
| any other status but 200 | `KEYSET_NET_REFUSED` | unchanged |
| 200; the arena has no room for a store and the scratch (2,640 + 2,048 bytes) | `KEYSET_NET_BAD_ANSWER`, `doc_rc` 0 | unchanged |
| 200; the document is refused | `KEYSET_NET_BAD_ANSWER`, `doc_rc` | unchanged |
| 200; the document is read | `KEYSET_NET_OK`, `n_keys`, `n_skipped`, `n_dropped` | store replaced whole, `fetched_utc` from `keyset_fetch_arg_t` |

A bad fetch never wipes good keys; replacing the store whole drops a key the issuer withdrew. The outcome numbers are
those of the old `club_net_outcome_t`, the argument sizes those of its net arguments (56 and 48 bytes).

## Where keyset differs from keywire: damaged records

`keywire_find` trusts the length fields of the records it searches: a record with `kid_len` above 128 is compared
over bytes past its `kid` array (into its key), and a record with `key.n_len` above 512 is returned to a caller who
will read its modulus past the `n` array. In `keyset` the records arrive inside events (`signin.keys_fetched`), so a
length field is input, and wave 5 binds every value used as an index, a size or a count to a bounds check in code
even when a catalog range covers it (`plan/wave5/rulings.md` M3). `keyset_find` therefore treats a record whose
`kid_len` exceeds `KEYSET_KID_BYTES` or whose `key.n_len` exceeds `RS256_MODULUS_MAX_BYTES` as not usable: it never
matches (the existing "not found", NULL, when no other record matches) and nothing past its arrays is read; a store
whose `n_keys` exceeds 4 finds nothing, as in `keywire`. The record carries no exponent length (`e` is a value).
The lengths `keyset_parse_doc` uses (`kid`, `n`, `e` of the JWK being read, the count of kept keys) are set by
`keyset` itself from checked input and stay as in `keywire`.

This is the only behaviour that differs, and only for damaged records: `keyset_differential_test` and
`keyset_differential_fuzz` compare the two libraries byte for byte whenever every length field is in bounds, and
for a damaged record assert `keyset`'s NULL without comparing. `keyset_find_bounds_test` puts the damaged record last
in a store that ends its buffer, so a read past the store is reported under the sanitizers. A `kid_len` of at most
255 can only reach bytes inside the same record, which no sanitizer sees; there the test searches with the record's
own bytes, so any comparison past the `kid` array would match, and it must not.

## Differences in the shape of the calls

Never in what a call does (wave 5 allows 4 parameters):

- `keyset_parse_doc` takes the scratch and its capacity as one `keyset_scratch_t`.
- `keyset_build` has no session and no slices (keywire checked them for NULL and never read them).
- `keyset_parse` takes the operation, status and body as one `keyset_answer_t` and has no command sink (keywire
  checked it for NULL and never called it).
- The club types it needed are copied: `keyset_config_t`, `keyset_request_t`, `keyset_outcome_t`, and
  `keyset_wanted_t`, which keeps only the operation and the argument bytes of `club_net_wanted_t`.

## Layout

- `src/keyset_keys.c`: `keyset_issuer_host`, `keyset_kid_ok`, `keyset_find`, `keyset_store`.
- `src/keyset_doc.c`: `keyset_parse_doc`, a token walk with a place (root, top, keys, JWK) and a skip depth.
- `src/keyset_wire.c`: `keyset_build`, `keyset_parse`.
- `tests/keyset_fixture.c` (base64url encoder, JWK builders), `tests/keyset_moduli.c` (the public moduli of
  `lib/io/rs256/tests/vectors.c`, no private key), `tests/keyset_seeds.c` (the ten fuzz seeds with their results).
- The twins of keywire's tests: `keyset_doc_test`, `keyset_skip_test`, `keyset_host_test`, `keyset_build_test`,
  `keyset_parse_test`; and `keyset_record_lock_test` (the stored layout), `keyset_find_bounds_test` (damaged
  records), `keyset_differential_test`.
- `keyset_fuzz`: byte 0 even, the rest is the document (up to 70,000 bytes); odd, one of ten seeds edited by 4-byte
  groups (overwrite, insert, delete, truncate). Seeds: the example, four key sizes with extras, escapes, a duplicate
  kid, two truncated documents, an oversized and an overlong modulus beside a good key, a duplicate kid after a
  skipped key, nesting at 16 and at 17. Each input goes through `keyset_parse_doc` (a known code, at most 4 keys,
  each kept key `rs256_key_ok` with a good unique kid, canaries after scratch and store) and `keyset_parse` over a
  session holding good keys (unchanged on failure, the parsed keys on success); an unedited seed gives its result.
- `keyset_differential_fuzz`: the same inputs through `keyset` and `keywire`, every output compared; then the first
  record's `kid_len` and `key.n_len` are set from the input: in bounds, both `find`s must agree; out of bounds,
  `keyset_find` must give NULL.
