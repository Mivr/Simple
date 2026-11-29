# keywire

Wire module of the adapter `access` (contract: `plan/wave2/access.md` section 2, with `plan/wave2.md` sections 2 to 4
and rulings 25 to 28). It builds the one request of the adapter, reads the sign-in proxy's key document (a JWK list)
and keeps the RSA keys in the adapter session that the root owns. Pure: no clock, no I/O, no allocation, no
recursion, no mutable static data. Nothing it reads or keeps ever enters an event.

The `club_adapter_t` row `access_adapter` lives in `keysync` (it needs `keysync_status`); `keywire_build` and
`keywire_parse` are its `build` and `parse`, and `sizeof(keywire_session_t)` (2,640) is its `session_bytes`.

## Request

`keywire_build` reads the configuration key `ACCESS_ISSUER` (upper case, ruling 25) and nothing else. It is false,
writing nothing to `request`, when any pointer (or `config->get`) is NULL, `wanted->op` is not `KEYWIRE_OP_FETCH`,
the issuer is missing or refused by `keywire_issuer_host`, or the host does not fit the scratch (a `core_buf_t`, so
`cap` must hold the host and its NUL). Otherwise the host is appended to the scratch and the request is:

| Field | Value |
|---|---|
| `method` | `GET` |
| `host` | the issuer's host, viewed in the scratch |
| `path` | `/cdn-cgi/access/certs` |
| `content_type`, `authorization`, `body` | empty |

`session` and `slices` are not read. A missing issuer is a defence only: the root refuses to start without it.

`keywire_issuer_host` accepts `https://` followed by 1 to 253 bytes of `a-z 0-9 . -`, neither first nor last `.` or
`-`; no port, path, query, user or trailing `/`. The host view points into the issuer.

## Response

`keywire_parse` issues no command. `done_arg` is zeroed first, then holds a `keywire_done_t`.

| Case | Outcome | Session |
|---|---|---|
| a pointer NULL, or `wanted->op` not `KEYWIRE_OP_FETCH` | `CLUB_NET_REFUSED` | unchanged |
| status 401 or 403 | `CLUB_NET_UNAUTHORIZED` | unchanged |
| status 429 | `CLUB_NET_LIMITED` | unchanged |
| any other status but 200 | `CLUB_NET_REFUSED` | unchanged |
| 200; the arena has no room for a `keywire_store_t` and `KEYWIRE_SCRATCH_BYTES` (4,688 bytes) | `CLUB_NET_BAD_ANSWER` | unchanged |
| 200; the document is refused | `CLUB_NET_BAD_ANSWER`, `doc_rc` | unchanged |
| 200; the document is read | `CLUB_NET_OK`, `n_keys`, `n_skipped`, `n_dropped` | store replaced whole, `fetched_utc` from `keywire_fetch_arg_t` |

The new store is parsed into the arena and copied over the session only on success, so a bad fetch never wipes good
keys, and replacing the store whole drops a key the proxy withdrew. The root resets the arena after `parse`.

## Key document

`keywire_parse_doc` reads one JSON object whose member `keys` is an array of JWK objects; every other member is
validated as JSON and ignored. One pass of `lib/fmt/jpull` (depth at most 16, strict UTF-8, `skip_overlong`, so a
certificate of any size is checked and skipped). The whole document is always read, so a JSON error anywhere wins
over a shape error, and a shape error over a duplicate kid. First match wins:

| Result | When |
|---|---|
| `KEYWIRE_E_ARG` | `out` or `stats` NULL; `scratch` NULL or `scratch_cap < KEYWIRE_SCRATCH_BYTES`; `body.ptr` NULL with `len > 0` |
| `KEYWIRE_E_TOO_LARGE` | `body.len > KEYWIRE_DOC_MAX` (65,536) |
| `KEYWIRE_E_JSON` | not exactly one JSON value, or nested deeper than 16 |
| `KEYWIRE_E_SHAPE` | not an object; no top-level `keys` or two; `keys` not an array; an element not an object; a JWK with `kid`, `kty`, `alg`, `use`, `n` or `e` twice |
| `KEYWIRE_E_DUPLICATE_KID` | two kept keys with the same `kid` |
| `KEYWIRE_E_NO_KEYS` | no usable key |
| `KEYWIRE_OK` | `out` holds the usable keys in document order, unused slots zero, `fetched_utc` 0 |

A JWK is usable when `kty` is `"RSA"`, `alg` is absent or `"RS256"`, `use` is absent or `"sig"`, `kid` is 1 to 128
bytes of 0x21 to 0x7E (`keywire_kid_ok`), and `n` and `e` are unpadded base64url (`claims_decode`) that
`rs256_key_set` takes: `n` 256 to 512 bytes, odd, no leading zero; `e` 1 to 4 bytes, odd, at least 3. A JWK that is
not usable is skipped. Usable keys after the fourth are dropped and are not compared for duplicates. `stats.usable`
counts the kept keys, `skipped` and `dropped` saturate at 255. `out` and `stats` are unspecified on failure.

Scratch layout (`KEYWIRE_SCRATCH_BYTES`, 2,048):

| Bytes | Use |
|---|---|
| 0 .. 1024 | jpull's string scratch; between two tokens, the trial key that checks a key after the fourth |
| 1024 .. 1536 | the decoded `n` of the current JWK |
| 1536 .. 1540 | the decoded `e` |
| 1540 .. 1668 | the `kid` |

`keywire_find(store, kid)` returns the key whose `kid` is byte for byte equal among `key[0 .. n_keys)`, NULL for a
NULL store, an empty or NULL kid, no match, or `n_keys > 4`. `keywire_store(session)` is the store inside a session.

## Layout

- `src/keywire.c`: `keywire_issuer_host`, `keywire_kid_ok`, `keywire_find`, `keywire_store`.
- `src/doc.c`: `keywire_parse_doc`, a token walk with a place (root, top, keys, JWK) and a skip depth.
- `src/wire.c`: `keywire_build`, `keywire_parse`.
- `tests/kwfx.c`: a base64url encoder and JWK document builders; `tests/kwfx_moduli.c`: the public moduli of
  `lib/io/rs256/tests/vectors.c` (2048, a second 2048, 3072, 4096 bits), no private key.
- `tests/doc_test.c` (each result row), `tests/skip_test.c` (each reason to skip, dropping, counts),
  `tests/host_test.c` (issuer, kid, find, store), `tests/build_test.c` (the request, each refusal, the adapter row),
  `tests/parse_test.c` (each outcome row, the session untouched on failure, a withdrawn key).
- `tests/keywire_fuzz.c`: byte 0 even, the rest is the document (up to 70,000 bytes); odd, one of four valid seed
  documents edited by 4-byte groups (overwrite, insert, delete, truncate). Each input goes through `keywire_parse_doc`
  (a known code, at most 4 keys, every kept key `rs256_key_ok` with a good unique kid, canaries after scratch and
  store) and through `keywire_parse` over a session holding good keys (unchanged byte for byte on failure, the parsed
  keys on success); an unedited seed must give its known result.
