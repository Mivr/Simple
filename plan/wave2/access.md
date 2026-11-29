# Wave 2 access: checking the sign-in proxy's identity token

*2026-11-29 · contract for parallel tasks · designer T200-access*

**Purpose.** Today `root` reads the `email` claim of the `Cf-Access-Jwt-Assertion` header without checking the
signature (`lib/fmt/claims`, [platform.md](platform.md) 2 and 4.3). This contract adds an RS256 signature check
(`lib/io/rs256`), an adapter `access` that keeps the proxy's public keys (`keywire`, `keysync`), the per-request
check (`tokencheck`) and the root's use of it, with a "log only" switch for the first deployment.

**Out of scope.** Any other algorithm than RS256 (ES256, PS256, HS256 are refused, never verified); the proxy's
`public_certs[]` PEM certificates (the JWK list is used); identity from claims other than `email` (`sub`, `custom`,
`identity_nonce`); a tool for this subsystem (status goes through `get_sync_status` of `synctool`); a cache of
verified tokens (section 6.3 explains why).

[wave2.md](../wave2.md) sections 2, 3, 4, 7, 8, 9 and its rulings 12 to 22 apply. Section 11 lists departures.

| Module | Path | Kind |
|---|---|---|
| `rs256` | `lib/io/rs256` | library: RSASSA-PKCS1-v1_5 with SHA-256, public key operation only |
| `keywire` | `systems/club/access/keywire` | wire module of the adapter: the key store, `build`, `parse`, the JWK document parser |
| `keysync` | `systems/club/access/keysync` | sync state module, `keysync_module`, `access_adapter` |
| `tokencheck` | `systems/club/access/tokencheck` | the check of one header value, pure |

The headers in the tree are the contract: names, types, constants and signatures are fixed. Every implementer also
writes the module's `README.md` (what it does, limits, failures, layouts).

---

## 1. `lib/io/rs256`: the signature check

Generic, no system types. Verifies an RSASSA-PKCS1-v1_5 signature with SHA-256 (RFC 8017 section 8.2.2, the JWS
algorithm `RS256` of RFC 7518 section 3.3) over given bytes with a public key given as modulus and exponent. Deps:
`gate//third_party/mbedtls:mbedtls` (private). Level L3. Not thread-safe (section 1.4).

### 1.1 Limits

| Constant | Value | Meaning |
|---|---|---|
| `RS256_MODULUS_MIN_BYTES` | 256 | 2048-bit keys |
| `RS256_MODULUS_MAX_BYTES` | 512 | 4096-bit keys; every length between is accepted (3072 too) |
| `RS256_EXPONENT_MAX_BYTES` | 4 | the public exponent fits `uint32_t` (the proxy uses 65537, `AQAB`) |
| `RS256_DIGEST_BYTES` | 32 | SHA-256 |
| `RS256_WORK_BYTES` | 24576 | the work memory one call may need (section 1.4): about twice the measured peak for a 4096-bit key |

### 1.2 Functions

`rs256_key_set(key, n, n_len, e, e_len)` copies a key; `n` and `e` are unsigned big-endian bytes, as a JWK carries
them after base64url decoding (RFC 7518 section 6.3.1). First match wins; on failure `*key` is unchanged.

| Result | When |
|---|---|
| `RS256_E_ARG` | `key`, `n` or `e` NULL |
| `RS256_E_KEY` | `n_len` outside 256..512; `n[0] == 0` (a leading zero byte); `n` even; `e_len` outside 1..4; `e[0] == 0`; the exponent below 3 or even |
| `RS256_OK` | `n_len`, `e` (as a number), `n[0 .. n_len)` set, `n[n_len ..)` and `reserved` zero |

`rs256_key_ok(key)`: true iff `key` is not NULL and its fields are as `rs256_key_set` leaves them on success
(the same rules, `reserved` and the bytes after `n_len` zero).

`rs256_verify(key, msg, msg_len, sig, sig_len, work, work_cap, work_used)`: `*work_used` is set to 0 first whenever
`work_used` is not NULL, and to the work bytes consumed once the RSA operation ran.

| # | Result | When |
|---|---|---|
| 1 | `RS256_E_ARG` | `key` or `sig` NULL; `msg` NULL with `msg_len > 0`; `work` NULL with `work_cap > 0` |
| 2 | `RS256_E_KEY` | `!rs256_key_ok(key)`, or mbedTLS refuses the key (import, complete, `check_pubkey`) |
| 3 | `RS256_E_LENGTH` | `sig_len != key->n_len` (RFC 8017 8.2.2 step 1) |
| 4 | `RS256_E_MEMORY` | an allocation of mbedTLS did not fit `work[0 .. work_cap)` (also `work_cap` 0) |
| 5 | `RS256_E_BAD` | the signature is not valid: as an integer it is `>= n`, or `s^e mod n` is not byte for byte `0x00 0x01 FF..FF 0x00 DigestInfo(SHA-256) H` with at least 8 `FF` bytes |
| 6 | `RS256_E_CRYPTO` | any other mbedTLS failure (a defect; never seen in tests) |
| 7 | `RS256_OK` | the signature is valid |

Any byte of `msg` is data (0x00 included); `msg_len` 0 is the empty message. The comparison is of the whole
expected encoding (mbedTLS builds it and compares in constant time), never a parse of the decrypted block, so
the forgeries against lax parsers (Bleichenbacher 2006, BER-length and trailing-garbage variants) cannot pass.

### 1.3 The mbedTLS calls, exactly

In this order, per `rs256_verify` after the checks 1 to 3:

1. `mbedtls_sha256(msg, msg_len, digest, 0)`: no allocation (the context is on the stack, as in `lib/fmt/hmac`).
2. `mbedtls_platform_set_calloc_free(rs256_calloc, rs256_free)`, after pointing the module's one static at a bump
   arena over `work` (below).
3. `mbedtls_rsa_init(&rsa)` (the context, a few hundred bytes, on the stack; padding PKCS#1 v1.5 by default).
4. `mbedtls_rsa_import_raw(&rsa, n, n_len, NULL, 0, NULL, 0, NULL, 0, e_be, e_len)` with `e` written back as
   big-endian bytes without leading zeros.
5. `mbedtls_rsa_complete(&rsa)`; `mbedtls_rsa_check_pubkey(&rsa)`.
6. `mbedtls_rsa_pkcs1_verify(&rsa, MBEDTLS_MD_SHA256, 32, digest, sig)`.
7. `mbedtls_rsa_free(&rsa)`, then the static is set to NULL: from now on `rs256_calloc` returns NULL and
   `rs256_free` does nothing, until another module installs its own hooks.

Mapping: the arena refused an allocation during steps 4 to 6 gives `RS256_E_MEMORY` whatever mbedTLS returned;
otherwise step 4 or 5 failing gives `RS256_E_KEY`; step 6 returning `MBEDTLS_ERR_RSA_VERIFY_FAILED` or a code
whose high part is `MBEDTLS_ERR_RSA_PUBLIC_FAILED` gives `RS256_E_BAD`; any other non-zero gives
`RS256_E_CRYPTO`.

No PSA call, no random generator, no clock: a public-key operation needs none.

### 1.4 Memory, and the TLS connection

mbedTLS cannot do RSA without its allocator: every `mbedtls_mpi` holds heap limbs (`library/bignum.c`), modular
exponentiation allocates its window table (`mbedtls_mpi_core_exp_mod_working_limbs`), and
`mbedtls_rsa_rsassa_pkcs1_v15_verify` allocates two buffers of the modulus length. Its allocator is one pair of
process-global function pointers (`library/platform.c`, set by `mbedtls_platform_set_calloc_free`; there is no
getter). The design uses that arrangement as it is:

- **The arena.** `work` is a bump arena: each `calloc(count, size)` takes `count * size` rounded up to 16 plus a
  16-byte header from the front (overflow refused), zeroes it and never reuses it; `free` does nothing (mbedTLS
  zeroizes what it frees). Peak per call, counted from the 3.6.7 sources: 2048-bit about 6 KiB, 4096-bit about
  12 KiB (N, E, two encodings, T, R^2 and its division temporaries, the exponentiation table). `RS256_WORK_BYTES`
  is 24 KiB; the sizing test pins `work_used <= 16384` for a 4096-bit key so a growth in mbedTLS is noticed.
- **Never while a TLS connection is open.** `lib/io/tls_stream` installs its own hooks in `tls_claim` at every
  connect, before its first mbedTLS call (`psa_crypto_init` included), and its hooks serve its own arena through
  its static `g_active`. If `rs256_verify` ran while a `tls_stream_t` is connected, the TLS frees and allocations
  after it would reach `rs256`'s hooks: memory corruption. So: **`rs256_verify` must not be called between a
  `tls_stream` connect and its close.** In `clubd` this holds by construction: one thread; `app_net_turn` connects,
  exchanges and closes inside one call (`Connection: close`, platform 5.2 and 5.3), and requests, where the check
  runs, are served only outside it. `lib/io/httpsx` must keep this (no connection kept open between exchanges);
  the T208 task is told so by the lead.
- **Before any TLS exchange.** The hooks are mbedTLS's defaults (libc `calloc` / `free`) until someone sets them.
  `rs256` sets its own on every call before the first allocation, so libc's allocator is never reached through
  `rs256`, whether a TLS exchange ever happened or not. After the call the hooks stay `rs256`'s and refuse every
  allocation until the next `tls_stream` connect replaces them, which it always does first. Nothing else in the
  process calls an allocating mbedTLS function (`lib/fmt/hmac` uses SHA-256 only).
- **The one static.** `rs256` keeps one pointer to the current arena (the hook takes no context). That is mutable
  static data in a library: the gate policy row of `//lib/io/rs256:rs256` needs `allow_mutable_data = true` with
  the reason `tls_stream` has ("the mbedTLS calloc/free hook has no context argument (third-party API)"). It is
  NULL between calls.

Time per call (estimate; mbedTLS 3.6.7 built without assembly, 64-bit limbs, `e = 65537`, so 17 Montgomery
multiplications plus one R^2 reduction): about 0.05 ms for a 2048-bit key, 0.2 ms for 4096 bits, SHA-256 of a
1 KB token included.

### 1.5 Tests (T234-rs256)

Vectors (ruling 24): generated locally with OpenSSL, an implementation independent of mbedTLS, and committed as
public keys, messages and signatures only, as C arrays in `tests/vectors.c`; the generating commands are kept
verbatim in the module's `README.md` and the private keys are deleted after use (as the gate's test PKI):

- keys of 2048, 3072 and 4096 bits with `e = 65537` (`openssl genpkey -algorithm RSA -pkeyopt
  rsa_keygen_bits:N`), and one 2048-bit key with `e = 3`; `n` and `e` taken from `openssl pkey -pubin -text`;
- per key, signatures (`openssl dgst -sha256 -sign key.pem`) of the empty message, a 1-byte message, a JWS signing
  input of about 1 KB and a 9,000-byte message: each `RS256_OK`; the same with one bit of message, signature or
  modulus flipped: `RS256_E_BAD`;
- hand-built malformed encodings, signed with OpenSSL's raw private operation (`openssl pkeyutl -sign -pkeyopt
  rsa_padding_mode:none` over a crafted block of the modulus length): the DigestInfo of SHA-1 and of SHA-384, a missing NULL
  parameter, BER long-form lengths, 7 `FF` bytes, a non-`FF` byte in the padding, block type 02, garbage after the
  hash with the hash moved left, and a correct encoding of a different digest: each `RS256_E_BAD`.

The published sets (RFC 7515 A.2, RFC 7520 4.1, NIST CAVP `SigVer15_186-3.rsp`, Project Wycheproof
`rsa_signature_*_sha256_test.json`) are a later addition (ruling 24).

By behaviour: `key_set` each refusal of 1.2 and the copy (bytes after `n_len` zero); `key_ok` false for a key with a
byte after `n_len` set; `verify` each row of 1.2 in order (NULLs, a key with `n_len` 255, `sig_len` one short and
one long, `work_cap` 1024 for a 4096-bit key is `RS256_E_MEMORY`, signature equal to `n` and to `n + 1` is
`RS256_E_BAD`, all-zero signature `RS256_E_BAD`); `work_used` 0 on early failures and at most 16384 for 4096 bits;
canary bytes after `work[work_cap)` unchanged; `msg` NULL with length 0 verifies the generated signature of the
empty message. Hooks: (a) a test installs a counting `calloc`/`free` pair
with `mbedtls_platform_set_calloc_free`, calls `rs256_verify` and asserts its pair was called 0 times; (b) after
`rs256_verify` returned, `mbedtls_mpi_grow` on a fresh `mbedtls_mpi` fails with `MBEDTLS_ERR_MPI_ALLOC_FAILED`
(no dangling arena). Both tests depend on mbedTLS directly, as `tls_stream`'s `heap_test` does.

---

## 2. Keys: the adapter `access`

Adapter id `CLUB_ADAPTER_ACCESS` (3), type base `CLUB_BASE_ACCESS` (0x0A00), slice `CLUB_SLICE_ACCESS` (36). It
pulls the proxy's key document every hour, at process start and soon after a token names an unknown key, and
keeps the keys in the root-owned adapter session.

### 2.1 Where the keys live: session memory, not facts

Decided: **in the adapter session** (`keywire_session_t`, 2,640 bytes of `APP_SESSION_BYTES`), refetched after
every start. Why:

1. **Trust follows the outside system now.** A key the proxy has withdrawn (a manual rotation after a leak) must
   stop verifying at once. Keys in facts come back on every replay and would verify tokens until the first fetch
   succeeds; keys in the session are only ever the ones the proxy published in this process's lifetime, at most
   `TOKENCHECK_KEYS_MAX_AGE_S` old.
2. **Nothing needs them across a restart.** The key document is public and one HTTPS call away; a restart costs one
   fetch (section 5.3 makes `clubd` do it before it accepts the first connection).
3. **Cost of facts.** A 4096-bit modulus is 512 bytes, 10 text parts: two keys every six weeks are about 22 facts
   per rotation plus a slice of 2.6 KB and a text-part protocol, a "removed" fact and its tests, for no gain.

Until the first fetch succeeds, a token with a well-formed RS256 header is `TOKENCHECK_E_NO_KEYS`: in enforce
mode `initialize`, `server/discover` and `tools/list` are served and every `tools/call` is refused with the
"cannot check" text of section 5.2 (HTTP 200).

### 2.2 The key document (`keywire_parse_doc`)

The body of `GET https://<issuer host>/cdn-cgi/access/certs`: one JSON object with `keys` (an array of JWK
objects), and `public_cert`, `public_certs` and anything else, which are ignored. Pure, no allocation; `scratch`
holds jpull's string scratch (`KEYWIRE_STRING_SCRATCH`, with `skip_overlong`, so a PEM certificate of any length is
validated and skipped) and the decoded `n` and `e`; the `jpull_t` is on the stack.

| # | Result | When |
|---|---|---|
| 1 | `KEYWIRE_E_ARG` | `out` or `stats` NULL; `scratch` NULL or `scratch_cap < KEYWIRE_SCRATCH_BYTES`; `body.ptr` NULL with `len > 0` |
| 2 | `KEYWIRE_E_TOO_LARGE` | `body.len > KEYWIRE_DOC_MAX` (65,536; the real document is about 4 KB) |
| 3 | `KEYWIRE_E_JSON` | not exactly one JSON value (jpull's grammar, strict UTF-8, depth at most `KEYWIRE_DEPTH_MAX` 16, nothing after it) |
| 4 | `KEYWIRE_E_SHAPE` | the value is not an object; no top-level `keys`, or two; `keys` not an array; an element of `keys` not an object; a JWK with a member `kid`, `kty`, `alg`, `use`, `n` or `e` twice |
| 5 | `KEYWIRE_E_DUPLICATE_KID` | two usable keys with the same `kid` |
| 6 | `KEYWIRE_E_NO_KEYS` | no usable key |
| 7 | `KEYWIRE_OK` | `out` holds the usable keys in document order, at most `KEYWIRE_KEYS_CAP` (4); `fetched_utc` 0 |

A JWK is **usable** when: `kty` is the string `RSA`; `alg` is absent or the string `RS256`; `use` is absent or the
string `sig`; `kid` is a string that `keywire_kid_ok` accepts (1..128 bytes, each 0x21..0x7E); `n` and `e` are
strings that `claims_decode` accepts and `rs256_key_set` takes (an `n` longer than the string scratch is
unusable). Any other JWK is skipped (`stats.skipped`, saturating at 255); members not named here are ignored, of any
type. Usable keys after the fourth are dropped (`stats.dropped`) and do not count as duplicates. `out` is
unspecified on failure (the caller parses into a temporary). Example (invented, abbreviated):

```json
{"keys":[{"kid":"5c1f0e7a","kty":"RSA","alg":"RS256","use":"sig","e":"AQAB","n":"uZ3...Q"},
         {"kid":"9d22a6b1","kty":"RSA","alg":"RS256","use":"sig","e":"AQAB","n":"xT0...k"}],
 "public_cert":{"kid":"5c1f0e7a","cert":"-----BEGIN CERTIFICATE-----\n..."},
 "public_certs":[{"kid":"5c1f0e7a","cert":"..."},{"kid":"9d22a6b1","cert":"..."}]}
```

gives two keys, `usable` 2, `skipped` 0, `dropped` 0.

Other functions:

- `keywire_issuer_host(issuer, host)`: true iff `issuer` is `https://` followed by 1..253 bytes of `a-z 0-9 . -`
  that neither start nor end with `.` or `-`, with no port, path, query or trailing `/`; `*host` views the part after
  `https://`. The proxy's issuer is its team URL, for example (invented) `https://club-team.example.net`.
- `keywire_find(store, kid)`: the key whose `kid` equals byte for byte, among `store->key[0 .. n_keys)`; NULL for
  NULL `store`, no match, or `n_keys > KEYWIRE_KEYS_CAP`.
- `keywire_store(session)`: `&((const keywire_session_t *)session)->store`; NULL for NULL.

### 2.3 `build` and `parse`

`keywire_build(session, config, slices, wanted, scratch, request)`: false when any pointer is NULL, `wanted->op !=
KEYWIRE_OP_FETCH`, `config->get("ACCESS_ISSUER")` is missing or not accepted by `keywire_issuer_host`, or the host
does not fit `scratch`. Otherwise: the host is copied into `scratch`, and `request` = method `GET`, that host, path
`/cdn-cgi/access/certs`, content type, authorization and body empty; true. `session` and `slices` are not read.

Ruling 28 (`CLUB_NET_NOT_CONFIGURED`): both modes check every token, so both need `ACCESS_ISSUER` and
`ACCESS_AUDIENCE`, and `app_open` refuses to start without them (4.1): the adapter never runs unconfigured, and no
call is ever made without its keys. `build` returning false for a missing issuer is a defence only; the root
reports a false `build` as platform 5.2 says. When `keysync` meets `CLUB_NET_NOT_CONFIGURED` in a `CLUB_NET_DONE`
(should a later root report a false `build` so) it folds it as any failure, and `get_sync_status` says "not
configured".

`keywire_parse(session, wanted, http_status, body, arena, out, done_arg)` issues no command (`out` unused) and
writes `done_arg` as `keywire_done_t` (zero first):

| Case | Outcome | Session |
|---|---|---|
| any pointer NULL, or `wanted->op != KEYWIRE_OP_FETCH` | `CLUB_NET_REFUSED` | unchanged |
| `http_status` 401 or 403 | `CLUB_NET_UNAUTHORIZED` | unchanged |
| `http_status` 429 | `CLUB_NET_LIMITED` | unchanged |
| any other status but 200 | `CLUB_NET_REFUSED` | unchanged |
| 200; the arena cannot give a `keywire_store_t` and `KEYWIRE_SCRATCH_BYTES` | `CLUB_NET_BAD_ANSWER` | unchanged |
| 200; `keywire_parse_doc` not `KEYWIRE_OK` | `CLUB_NET_BAD_ANSWER`, `doc_rc` = the code | unchanged |
| 200; `KEYWIRE_OK` | `CLUB_NET_OK`, `n_keys`, `n_skipped`, `n_dropped` | replaced whole by the new store, `fetched_utc` = `keywire_fetch_arg_t.started_utc` of `wanted->arg` |

Replacing the store whole is what removes a withdrawn key. The arena is reset by the root after `parse`.

### 2.4 Events of `keysync`

Version 1, rank 0. Payloads little-endian, no implicit padding, pinned in `keysync.h`. Ruling 26: the fetch
bookkeeping is signals (`EV_EPHEMERAL`, ids from `CLUB_SIGNALS_AT`), folded by `keysync`'s own fold and never
appended to the log; no reactor consumes them, so the runtime hands them to the root as signals after the fold has
run, and the root ignores them. Nothing of `access` is ever in the log.

| Id | Name | Kind | Payload (bytes) | Emitted by | Consumed by |
|---|---|---|---|---|---|
| `0x0A00` `KEYSYNC_WANTED` | `access.keys_wanted` | command | `keysync_wanted_t` (16): `now_utc` 0, `reason` 8 | `root` (section 5) through `keysync_make_wanted` | `keysync_react` |
| `0x0A80` `KEYSYNC_ASKED` | `access.fetch_asked` | signal | `keysync_asked_t` (8): `reason` 0 | `keysync_react` on `CLUB_SYNC_NOW` | `keysync_fold` |
| `0x0A81` `KEYSYNC_STARTED` | `access.fetch_started` | signal | `keysync_started_t` (16): `call` 0, `reason` 4, `started_utc` 8 | `keysync_react` | `keysync_fold` |
| `0x0A82` `KEYSYNC_ENDED` | `access.fetch_ended` | signal | `keysync_ended_t` (24): `call` 0, `outcome` 4, `n_keys` 5, `n_skipped` 6, `n_dropped` 7, `http_status` 8, `doc_rc` 10, `retry_after_s` 12, `ended_utc` 16 | `keysync_react` on `CLUB_NET_DONE` | `keysync_fold` |

Reasons (`keysync_reason_t`): `SCHEDULE` 1, `START` 2, `UNKNOWN_KEY` 3, `NO_KEYS` 4, `MANUAL` 5. The reactor
also consumes the root commands `CLUB_TICK`, `CLUB_SYNC_NOW` and `CLUB_NET_DONE` and emits `CLUB_NET_WANTED`.

**No rejection fact.** A `KEYSYNC_WANTED` that is malformed, rate-limited or arrives while a call runs produces
nothing: no caller waits for an answer, and `access` has no facts at all (ruling 26). `keysync_make_wanted(command, now_utc, reason)` returns false (writing
nothing) for NULL, `now_utc <= 0`, or a reason other than `START`, `UNKNOWN_KEY`, `NO_KEYS`.

### 2.5 The slice

`keysync_slice_t`, slice `CLUB_SLICE_ACCESS`, **56 bytes**, no capacity (counters saturate: `failures` at 255,
`fetches` and `failed_fetches` wrap at 2^32, which at one fetch a minute takes 8,000 years). Zero is "never
fetched", and zero is what every start begins with (nothing is replayed into it), so the first tick with a synced
clock is due. Fields: `last_call` (number of the last started call; calls are numbered from 1, 0 is skipped on wrap),
`in_flight` (call running, 0 none), `started_utc` (of the last started call), `last_ok_utc`, `last_failure_utc`,
`fetches`, `failed_fetches`, `last_http_status`, `last_outcome` (of the last failed call), `failures`
(consecutive), `asked` (0/1), `reason` (of the last started call), `n_keys`, `n_skipped` (of the last success), `retry_after_s` (of the last
failure, 0 when the answer had no `Retry-After`).

Fold:

| Signal | Effect |
|---|---|
| `ASKED` | `asked = 1` |
| `STARTED` | `last_call = in_flight = call`, `reason`, `started_utc`, `asked = 0` |
| `ENDED`, `call != in_flight` | nothing |
| `ENDED`, `call == in_flight` | `in_flight = 0`; `fetches++`; `t = ended_utc` or `started_utc` when `ended_utc` is 0; outcome `CLUB_NET_OK`: `last_ok_utc = t`, `failures = 0`, `n_keys`, `n_skipped`; otherwise `last_failure_utc = t`, `last_outcome`, `last_http_status`, `retry_after_s`, `failures` + 1 (saturating), `failed_fetches++` |

### 2.6 The reactor: state × input

Helpers (public, pure): `keysync_backoff_s(f)` = `min(60 * 2^(f-1), 900)` for `f >= 1` (computed without overflow for any `f` up to 255), 0 for `f == 0` (60,
120, 240, 480, 900, 900...). `keysync_wait_s(s)` = 0 when `failures == 0`, else `max(backoff(failures),
min(retry_after_s, 3600))` (ruling 27: a `Retry-After` from the proxy is honoured up to an hour). With `d(t) = now -
t`:

- `keysync_due(s, now)`: `now > 0` and (`s->asked`, or `failures == 0` and (`last_ok_utc == 0` or `d(last_ok_utc)
  >= 3600` or `d(last_ok_utc) < 0`), or `failures > 0` and (`d(started_utc) >= keysync_wait_s(s)` or `d(started_utc) < 0`)).
- `keysync_may_trigger(s, now)`: `now > 0` and (`started_utc == 0` or `d(started_utc) >= max(60, keysync_wait_s(s))`
  or `d(started_utc) < 0`).
- *busy*: `in_flight != 0`. While the process lives every `CLUB_NET_WANTED` gets its `CLUB_NET_DONE` (platform
  5.2); after a restart the slice is zero, so no call recorded by an earlier process can hold it.

"Start(r, now)" emits, in this order, `STARTED {call = last_call + 1 (1 after 0xFFFFFFFF), reason r, started_utc =
now}` and `CLUB_NET_WANTED {call, op KEYWIRE_OP_FETCH, adapter 3, deadline_ms KEYSYNC_DEADLINE_MS 10000, arg =
keywire_fetch_arg_t {started_utc = now}}`.

| Input | Condition | Output |
|---|---|---|
| `CLUB_TICK {now}` | not busy and `keysync_due` | Start(`MANUAL` if `asked` else `SCHEDULE`, now) |
| `CLUB_TICK` | otherwise | nothing |
| `CLUB_SYNC_NOW {adapter}` | `adapter == 3`, not busy, `asked == 0` | `ASKED {MANUAL}` (the next tick, which the root runs right after a writing tool call, starts the fetch with a time) |
| `CLUB_SYNC_NOW` | otherwise | nothing |
| `KEYSYNC_WANTED {now, START}` | `now > 0`, not busy | Start(`START`, now) |
| `KEYSYNC_WANTED {now, UNKNOWN_KEY or NO_KEYS}` | `now > 0`, not busy, `keysync_may_trigger` | Start(reason, now) |
| `KEYSYNC_WANTED` | otherwise (bad reason, bad time, busy, too soon) | nothing |
| `CLUB_NET_DONE` | `adapter == 3`, `call == in_flight != 0` | `ENDED {call, outcome, http_status, retry_after_s, n_keys/n_skipped/n_dropped/doc_rc from arg as keywire_done_t, ended_utc = now_utc}` |
| `CLUB_NET_DONE` | otherwise | nothing |

`max_emit` 2 (ruling 15: at most 3), rank `CLUB_RANK_SYNC`, reads `{CLUB_SLICE_ACCESS}`. Its share of one tick's
fan-out is 2 events. A forged-key storm causes at most one fetch per minute (and per backoff while the proxy fails),
and every fetch also learns a real new key, so a storm cannot delay a rotation by more than one gap.

Log cost: none (ruling 26). Composition: the three signals are emitted by `keysync_react` and consumed by
`keysync_fold` only, so `rxwire_validate` finds a consumer for each (check 8), no reactor consumes them (no rank
edge, check 7), the cascade depth is 2 (`CLUB_TICK` → `STARTED`, `CLUB_NET_WANTED`), and the hub's outbox does not
take them (a fold lists them); they are effects, folded in their instant and then delivered to `out->signal`.

### 2.7 Status and adapter

`keysync_status(slice, out)`: false for NULL; otherwise `last_ok_utc`, `last_failure_utc`, `waiting_changes` 0,
`failed_changes` 0, `last_outcome`, `in_flight` = `in_flight != 0`, reserved zero; true. `get_sync_status` prints its usual
line for `access`, in whatever time format `synctool` uses after ruling 13.

`access_adapter` = {`"access"`, `CLUB_ADAPTER_ACCESS`, `CLUB_SLICE_ACCESS`, `sizeof(keywire_session_t)` (2,640),
`keywire_build`, `keywire_parse`, `keysync_status`}; `keysync_module` = {`"access"`, 4 types, 1 fold of 56 bytes, 1
reactor}. Both are appended at the end of the registry lists (ruling 18).

---

## 3. The checks on each request (`tokencheck`)

`tokencheck_run(token, keys, now_utc, config, scratch, scratch_cap, out)`: pure (the clock is an argument). It
zeroes `*out` first (when not NULL), then checks in this order; the first failure is the verdict.

| # | Verdict | When |
|---|---|---|
| 0a | `TOKENCHECK_E_ARG` | `out`, `keys`, `config` or `scratch` NULL; `scratch_cap < TOKENCHECK_SCRATCH_BYTES`; `!tokencheck_config_ok(config)` |
| 0b | `TOKENCHECK_E_CLOCK` | `now_utc <= 0` (the wall clock is unsynced: no time-based check can be made) |
| 1 | `TOKENCHECK_E_SHAPE` | `claims_split` not OK (longer than 8,192, not two dots, a byte outside base64url, empty header or payload); empty signature segment; the header does not decode to one JSON object (`CLAIMS_E_BASE64`, `_JSON`) or holds `alg` twice; the header has a member `crit` (RFC 7515 4.1.11: no extension is understood here) |
| 2 | `TOKENCHECK_E_ALG` | `alg` missing, not a string, or not exactly `RS256` (so `none`, `HS256`, `RS384`, `PS256`, `ES256`, `rs256` are refused before any key is looked at) |
| 3 | `TOKENCHECK_E_NO_KEYS` | `keys->n_keys` 0 or above 4, `fetched_utc <= 0`, or `now_utc - fetched_utc > TOKENCHECK_KEYS_MAX_AGE_S` (86,400) |
| 4a | `TOKENCHECK_E_KID_BAD` | `kid` missing, twice, not a string, or not `keywire_kid_ok` |
| 4b | `TOKENCHECK_E_KID_UNKNOWN` | `keywire_find` gives NULL (`out->kid` is filled) |
| 5 | `TOKENCHECK_E_SIGNATURE` | the signature segment does not decode or decodes to more than 512 bytes; `rs256_verify` over `signed_part` is `RS256_E_LENGTH`, `RS256_E_BAD` or `RS256_E_KEY` |
| 5' | `TOKENCHECK_E_INTERNAL` | `rs256_verify` is `RS256_E_MEMORY`, `RS256_E_CRYPTO` or `RS256_E_ARG` (a defect) |
| 6 | `TOKENCHECK_E_SHAPE` | the payload does not decode to one JSON object (read only now: no payload byte is parsed before the signature holds) |
| 6 | `TOKENCHECK_E_ISSUER` | `iss` missing, twice, not a string, longer than `TOKENCHECK_ISSUER_MAX`, or not byte-equal to `config->issuer` |
| 7 | `TOKENCHECK_E_AUDIENCE` | `claims_has_string(aud, config->audience)` is not OK with found true: `aud` missing, twice, neither a string nor an array of strings, or without the tag |
| 8a | `TOKENCHECK_E_TIMES` | `exp` missing, twice or not an integer; `nbf` present but twice or not an integer |
| 8b | `TOKENCHECK_E_NOT_YET` | `nbf` present and `now_utc < nbf - TOKENCHECK_SKEW_S` |
| 8c | `TOKENCHECK_E_EXPIRED` | `now_utc >= exp + TOKENCHECK_SKEW_S` |
| 9 | `TOKENCHECK_E_EMAIL` | `email` missing, twice, not a string, longer than 254 bytes, empty, holding a byte below 0x21 or equal to 0x7F (bytes of 0x80 and above, UTF-8, are allowed), or without `@` |
| | `TOKENCHECK_OK` | `out->email`, `email_len` (NUL-terminated) |

`out->kid`/`kid_len` are filled from step 4a on when the kid is well formed; `exp_utc`, `nbf_utc` and the bits
`TOKENCHECK_HAS_EXP`, `TOKENCHECK_HAS_NBF` of `times` from step 8 on. Nothing else is written; no claim value other
than these leaves the function.

**Allowance.** 60 seconds both ways. The server's wall clock is NTP-synced (an unsynced clock refuses everything,
row 0b); the proxy issues tokens for the request it forwards, so a larger allowance would only lengthen the life of a
captured token. `iat` is not checked.

`tokencheck_config_ok(c)`: `c` not NULL; `keywire_issuer_host(c->issuer)` true; `c->audience` 1..128 bytes of
0x21..0x7E.

`tokencheck_class(v)`: `OK` → `TOKENCHECK_PASS`; `SHAPE`, `ALG`, `KID_BAD`, `SIGNATURE`, `ISSUER`, `AUDIENCE`,
`TIMES` → `TOKENCHECK_FORGED`; `ARG`, `CLOCK`, `NO_KEYS`, `KID_UNKNOWN`, `INTERNAL` → `TOKENCHECK_UNCHECKABLE`;
`NOT_YET`, `EXPIRED` → `TOKENCHECK_STALE`; `EMAIL` → `TOKENCHECK_NO_EMAIL`; any other value `TOKENCHECK_FORGED`.

`tokencheck_word(v)`: `ok`, `arg`, `clock`, `shape`, `alg`, `no_keys`, `kid_bad`, `kid_unknown`, `signature`,
`internal`, `issuer`, `audience`, `times`, `not_yet`, `expired`, `email`; `unknown` for any other value.

### 3.1 What `lib/fmt/claims` gains (task T234-claims)

Two functions and one result value, with the check order of `claims_string`:

```c
typedef enum { /* ... every existing value, unchanged ... */ CLAIMS_E_NOT_INTEGER } claims_rc_t;

claims_rc_t claims_i64(core_str_t token, claims_segment_t segment, core_str_t name, void *scratch,
                       size_t scratch_cap, int64_t *out);
claims_rc_t claims_has_string(core_str_t token, claims_segment_t segment, core_str_t name, core_str_t value,
                              void *scratch, size_t scratch_cap, bool *found);
```

- `claims_i64`: `*out` = 0 first. `CLAIMS_E_ARG` (`out` or `scratch` NULL, scratch too small, bad segment, empty
  name), split, `_BASE64`, `_JSON`, `_TWICE`, `_MISSING`, then `CLAIMS_E_NOT_INTEGER` when the value is not a JSON
  number of the form `-?(0|[1-9][0-9]*)` or is outside `int64_t` (`1.0`, `1e3`, `"1"` and `9223372036854775808` are
  not integers); `CLAIMS_OK`.
- `claims_has_string`: `*found` = false first. ARG (`found` or `scratch` NULL, `value.ptr` NULL with `len > 0`, ...),
  split, `_BASE64`, `_JSON`, `_TWICE`, `_MISSING`, then `CLAIMS_E_NOT_STRING` when the value is neither a string nor
  an array whose every element is a string (an empty array is fine); `CLAIMS_OK` with `*found` true when the string,
  or some element, equals `value` byte for byte after unescaping.

Tests: each row; `aud` as string and as array, matching first, last, none; an array holding a number; `exp` at
`INT64_MAX` and one above, negative, `-0`, `01`; the fuzz target gains selectors for both functions.

---

## 4. How the root uses it (task T234-app)

### 4.1 Configuration, from the credentials file (platform 5.4)

| Key | Value | Absent |
|---|---|---|
| `ACCESS_MODE` | `log` or `enforce` | `enforce` |
| `ACCESS_ISSUER` | the team URL, `https://` + host (2.2) | open fails |
| `ACCESS_AUDIENCE` | the application's AUD tag, 1..128 printable ASCII | open fails |

`app_open` gains `APP_E_ACCESS` (at the end of `app_rc_t`) for: a missing or invalid key above, or a registry
without `keysync_module` and `access_adapter`. `clubd` prints one of (values never printed), exit 1:
`clubd: the credentials file lacks ACCESS_ISSUER`, `clubd: the credentials file lacks ACCESS_AUDIENCE`, `clubd:
ACCESS_MODE must be log or enforce`, `clubd: ACCESS_ISSUER must be https:// followed by a host name`, `clubd:
ACCESS_AUDIENCE must be 1 to 128 printable ASCII characters`, `clubd: the access adapter is not registered`.

### 4.2 Memory

`app_t` loses `claims_` (12,288) and gains `_Alignas(16) unsigned char check_[TOKENCHECK_SCRATCH_BYTES]` (37,376),
`tokencheck_result_t result_` (408), the mode, the `tokencheck_config_t`, a pointer to the access session
(`keywire_store(session of access_adapter)`, found by pointer equality as `synctool` is) and the log limiter
(4.5). Net +25.5 KB.

### 4.3 Per request

In `app_serve`, before `route_request`:

1. Read `Cf-Access-Jwt-Assertion` with `httpsrv_header`. Absent: no caller, verdict `absent`, go to 4.
2. `v = tokencheck_run(value, store, wall seconds or 0 when unsynced, &config, check_, sizeof check_, &result_)`.
3. Trigger: `v` is `NO_KEYS` or `KID_UNKNOWN` and the wall is synced: run `keysync_make_wanted(now, NO_KEYS or
   UNKNOWN_KEY)` through the hub with the plain root output (`corr` 0). The reactor rate-limits it (2.6), so this
   starts at most one fetch a minute whatever arrives and writes nothing to the log; it is pushed here, never from `admit` (ruling 17).
4. Log (4.5), then by mode:

| Class of `v` | `enforce` | `log` |
|---|---|---|
| absent header | no caller | as today |
| `PASS` | caller = `result_.email` | as today |
| `FORGED` | reply **`403`, no body** (`route_bare(403)`, as for a bad `Origin`); `route_request` and MCP are not called | as today |
| `UNCHECKABLE` | no caller; `admit` refuses with *cannot check* | as today |
| `STALE` | no caller; `admit` refuses with *expired* | as today |
| `NO_EMAIL` | no caller; `admit` refuses with *no email* | as today |

"As today" is platform 4.3: the email of `claims_string` without a signature check, kept on `CLAIMS_OK`. In log
mode the check changes nothing a client sees.

`admit` texts (HTTP 200, `isError` true, no command submitted, ruling 17):

| Case | Text |
|---|---|
| absent header (platform 4.3, unchanged) | `Refused: no signed-in caller. This server answers tool calls only for requests that pass its sign-in proxy.` |
| *cannot check* | `Refused: the server cannot check sign-ins right now. Try again in a minute.` |
| *expired* | `Refused: the sign-in has expired or is not valid yet. Sign in again, then retry.` |
| *no email* | `Refused: the sign-in carries no usable email address.` |

After a caller is kept, platform 4.3 steps 2 to 4 (and ruling 17) run as before.

### 4.4 Why 403 for a bad signature, at the HTTP level

A token that is present but fails shape, algorithm, signature, issuer, audience or the time claims' form was not
issued by the proxy for this application: the request is not from a signed-in user here. It is refused before MCP
handling, for every method, because nothing of the server (not even `tools/list`) is owed to it.

- **Not 401:** 401 tells an MCP client to start OAuth discovery; this server serves none, and the proxy already
  owns sign-in.
- **Not `admit` (200 with a tool error):** that path serves `initialize` and `tools/list` and exists for a caller
  who is real but not admitted; a forged token is not that. A refusal at the HTTP level is also loud: a wrong
  `ACCESS_AUDIENCE` makes every request fail visibly, which is why log mode comes first.
- **403:** the transport already answers a bad `Origin` with `403` and no body; MCP clients show it as an error and
  start no authorization flow (only 401, or 403 carrying `WWW-Authenticate: ... error="insufficient_scope"`, does;
  no such header is sent).

Unknown key, no keys, an unsynced clock and expiry are different: the token may be genuine and the cause is on the
server's side or in time, so the caller gets words through `admit` and the client keeps working.

### 4.5 What is logged

Standard error, one line per request that carried the header, in both modes, at most `APP_ACCESS_LOG_LINES` = 10
lines per 60 seconds of monotonic time (the lines over that are counted and the count is printed on the next line):

```
clubd: access <log|enforce> verdict=<word> kid=<kid|-> exp_in=<seconds|-> email=<yes|no> suppressed=<n>
```

`kid` only when well formed (printable ASCII, step 4a), else `-`; `exp_in` = `exp - now` when `exp` was read, else
`-`; `email` = whether the verdict is `ok`. Never logged: the token or any segment of it, the signature, the email
address, any other claim value, `ACCESS_ISSUER`, `ACCESS_AUDIENCE`. Example (invented): `clubd: access log
verdict=ok kid=5c1f0e7a exp_in=41 email=yes suppressed=0`.

After every exchange of the access adapter, one line from the result of `parse` and the session:

```
clubd: access keys <ok|failed: <synctool outcome words>> http=<status> keys=<n> skipped=<s> dropped=<d> kids=<kid>,<kid>|-
```

`kids` lists the stored key ids on `ok`, `-` otherwise.

### 4.6 Start and per-request cost

At the end of `app_open`, when the wall clock is synced, and otherwise before the first tick that runs, the root
pushes `KEYSYNC_WANTED {now, START}` once per process. `clubd serve` then runs `app_net_turn` while
`app_net_pending` (at most the one key fetch, 10 s budget) before its first `plis_wait`, so the first request
normally finds the keys loaded.

Cost per request with the header: one RSA public operation (0.05 ms at 2048 bits, 0.2 ms at 4096), one SHA-256 of
the signed part, and six reads of a JSON segment of about 1 KB (`claims_*`): well under 0.5 ms. A request costs far
more in its synced log append (platform ruling 6) and its HTTP handling.

### 4.7 No cache of verified tokens

Decided against. The saving is under 0.5 ms on a request rate of a few per second at most; a cache would need a
digest of the token as key, its own expiry and a flush on every key change, and `exp` must still be compared on
every request, so it adds state and failure modes to a security check for no measurable gain. Nothing about a
token is stored anywhere, in memory beyond the request or in any event.

---

## 5. The switch for the first deployment

1. Deploy with `ACCESS_MODE=log`, `ACCESS_ISSUER` and `ACCESS_AUDIENCE` in the credentials file (private
   repository). Behaviour is exactly as before; the log shows `verdict=` for live traffic and the `keys` lines.
2. Confirm on real requests from each client in use (browser and the MCP clients through managed OAuth): `verdict=ok`
   and `email=yes`. The note on the proxy documents `email` only for browser sign-in; an `email` verdict here means
   the OAuth flow does not carry it (open question 5).
3. Set `ACCESS_MODE=enforce` (or remove the line) and restart.

---

## 6. Tests

### 6.1 `keywire` (T234-keywire)

`parse_doc`: each row of 2.2 in order; the invented example above (two keys, order, `kid`, `n_len`, `e`); a 4096-bit
`n`; `alg` absent and `use` absent accepted; `kty` `EC`, `alg` `RS384`, `use` `enc`, `kid` with a space, `kid` of
129 bytes, `n` with padding `=`, `n` with a leading zero byte, even `e`, `n` of 255 bytes: each skipped; five usable
keys keep four and drop one; a duplicate kid; a duplicate kid in the fifth key (dropped, not an error); PEM
certificates of 3 KB skipped; `keys` empty; a top-level array; nested depth 16 and 17; body of 65,536 and 65,537
bytes; `scratch_cap` one below. `issuer_host`: accepted and refused forms (`http://`, port, path, trailing `/`, `.`
first, upper case, 254 bytes). `find`: first, last, none, NULL. `build`: request fields; missing and invalid issuer;
wrong op; scratch too small. `parse`: each row of 2.3 including the session left unchanged byte for byte on every
failure, `fetched_utc` from the argument, a withdrawn key gone after a second document. `keywire_fuzz` (`c_fuzz`):
bytes up to 70,000 as the document; asserts a known code, `n_keys <= 4`, every stored key `rs256_key_ok` and
`keywire_kid_ok`, no duplicate kid on OK, canaries after scratch and store unchanged.

### 6.2 `keysync` (T234-keysync), per wave2.md section 9

Layout (sizes and offsets of the four payloads and the slice); fold per signal (each row of 2.5, saturation of
`failures` at 255, `ENDED` for another call ignored, `ended_utc` 0); reactor per input (each row of 2.6, through
`hub` with `keysync_module` and an in-memory log): first tick ever starts `SCHEDULE`; tick at 3,599 and 3,600 s after
`last_ok_utc`; backoff 60, 120, ..., 900 after failures; clock moved back; `START` while busy does nothing; a `NET_DONE` for
another call is ignored; `UNKNOWN_KEY` at 59 and 60 s; a storm of 100 `UNKNOWN_KEY` in one
second gives one `STARTED`; `SYNC_NOW` gives `ASKED`, a second `SYNC_NOW` nothing, the next tick `STARTED` with
`MANUAL`; `SYNC_NOW` for adapter 1 nothing; the
`CLUB_NET_WANTED` fields and argument; `NET_DONE` with each outcome; call numbering across 0xFFFFFFFF;
`keysync_make_wanted` refusals; idempotence (a repeated `SYNC_NOW`, a repeated stale `NET_DONE` add nothing);
a restart: a zeroed slice and a tick start a fetch at once; no event of `access` reaches the log
(`hub_memlog_t.n_facts` stays 0 and the three signals arrive through `signals`); `retry_after_s` 1,800 after a
`LIMITED` answer delays the next tick-driven fetch to 1,800 s and 7,200 to 3,600 s; `keysync_status` fields; `access_adapter`
fields; `hub_open` of `keysync_module` with the root types succeeds and the reactor's fan-out on `CLUB_TICK` is 2.

### 6.3 `tokencheck` (T234-tokencheck)

Fixtures: one throwaway 2048-bit and one 4096-bit RSA key made once with OpenSSL (`openssl genpkey -algorithm RSA
-pkeyopt rsa_keygen_bits:N`); tokens signed with `openssl dgst -sha256 -sign` over the signing input built with
invented claims (issuer `https://club-team.example.net`, audience `0f1e2d3c4b5a69788796a5b4c3d2e1f0`, email
`ana@example.org`, `exp`/`nbf` near 1764964800); the commands are kept verbatim in `tests/README.md`, the private
keys are deleted and only `n`, `e` and the tokens are checked in as C arrays (like the gate's test PKI).

By behaviour: OK with each key size and with `aud` as string and as array; each row of section 3 in its order, with
one token per row that passes every earlier step (so the order is proven: an `alg` of `none` with a bad signature is
`ALG`; an unknown kid with a bad issuer is `KID_UNKNOWN`; a bad signature with a payload that is not JSON is
`SIGNATURE`; an expired token without email is `EXPIRED`); `alg` `none`, `HS256` (signed with the modulus as HMAC
key, the classic confusion), `RS384`, `PS256`, `ES256`, `rs256`; `crit` present; header key `alg` twice; `kid` of
128 and 129 bytes; one bit flipped in signed part and signature; signature of 255 bytes; keys stale at 86,400 and
86,401 s; `nbf` and `exp` exactly at the allowance edges (`nbf - 60`, `exp + 59`, `exp + 60`); `exp` as `"1764964800"`
and `1.764964800e9`; email of 254 and 255 bytes, empty, with a space, without `@`, `\u0000` inside; `now_utc` 0;
`scratch_cap` one below; `out` fields per step (kid filled from 4a, times from 8). `tokencheck_class` and
`tokencheck_word` for every value and one above the last. `tokencheck_fuzz` (`c_fuzz`): byte 0 picks the store (empty,
the 2048 key, both), the rest up to 9,000 bytes is the token, a fixed clock; asserts a known verdict, `OK` only for
the fixture tokens' bytes (the fuzz corpus seeds them), `email_len < 255` and NUL-terminated, canaries unchanged.

### 6.4 The root (T234-app)

Through `app.h` on `simfs`, `simclock` and the HTTPS fake, with fixture tokens of 6.3: open with each
`APP_E_ACCESS` case; start pushes `START` and the fake sees one `GET /cdn-cgi/access/certs` to the issuer host; enforce:
OK token admitted, each class's answer (403 with no body for a bad signature on `initialize`, `tools/list` and
`tools/call`; the three `admit` texts with 200), an unknown kid triggers one fetch and a second unknown kid within
60 s none; log mode: every verdict answers as without the check; the log lines (format, no token or email bytes in
them: the test scans standard error for the fixture's email, payload and signature), the limiter at 10 lines and the
`suppressed` count; keys line after a fetch.

---

## 7. Implementation tasks

| Task | Paths | Needs merged first | Can run beside |
|---|---|---|---|
| T234-rs256 | `lib/io/rs256/**` (and the lead adds the gate policy row with `allow_mutable_data`) | nothing | all below |
| T234-claims | `lib/fmt/claims/**` | nothing (`claims` is on `main`) | all |
| T234-keywire | `systems/club/access/keywire/**` | T234-rs256 (its `rs256_key_set`) | T234-keysync, T234-claims |
| T234-keysync | `systems/club/access/keysync/**` | T204-hub (tests), the `keywire` header (in the tree) | T234-keywire |
| T234-tokencheck | `systems/club/access/tokencheck/**` | T234-rs256, T234-claims, T234-keywire | T234-keysync |
| T234-app | `systems/club/root/app/**`, `systems/club/root/clubd/**`, registry rows | T205-app, T234-keysync, T234-tokencheck | none |

---

## 8. Memory

| Part | Bytes |
|---|---|
| slice `CLUB_SLICE_ACCESS` | 56 |
| adapter session (key store, 4 keys) | 2,640 of `APP_SESSION_BYTES` |
| root check scratch (`TOKENCHECK_SCRATCH_BYTES`: claims 12,288 + signature 512 + RSA work 24,576), replacing the 12,288 of `claims_` | 37,376 |
| `tokencheck_result_t` | 408 |
| parse temporaries in the MCP arena (store and scratch, during `parse` only) | 4,688 |
| stack of one `tokencheck_run` | about 1 KiB (`mbedtls_rsa_context`, SHA-256 context, `jpull_t`) |

---

## 9. Capacities and what was assumed

Four keys (the proxy publishes two, current and previous; four leave room for an overlap during a manual rotation).
A key id of up to 128 bytes (the proxy's are 64 hex characters). A key document of up to 64 KiB (about 4 KB today).
Keys of 2048 to 4096 bits (the proxy does not state its size; the note infers 2048).

---

## 10. Rulings applied

Ruling 14: the slice is 56 bytes. Ruling 24: task names T234-*, vectors from OpenSSL. Ruling 26: the fetch
bookkeeping is three signals, nothing is logged. Ruling 27: `retry_after_s` paces the next fetch. Ruling 28: see
2.3. Ruling 15: `max_emit` 2, two events per tick. Ruling 17: `admit` refuses with a
text and submits nothing; the key-fetch trigger is pushed before routing and is rate-limited by the reactor; a bad
signature is refused at the HTTP level, not through `admit`. Ruling 18: registry rows at the end.

## 11. Departures

1. **Credentials keys are `ACCESS_MODE`, `ACCESS_ISSUER`, `ACCESS_AUDIENCE`**, not `access.issuer`: platform 5.4
   allows only `A-Z 0-9 _` in keys.
2. **The root reads one adapter session** (`keywire_store`), read-only; platform 5.5 says the root never touches a
   session again after zeroing it.
3. **No `*_REJECTED` fact in `keysync`** (2.4); wave2.md section 3 rule 1 asks for one. `access` has no facts.
4. **`app_open` fails without the access keys** in the credentials file (fail closed); every app test must supply
   them, and a deployment must add them before this lands (`ACCESS_MODE=log` for the first run).
5. **`clubd` runs the start fetch before accepting connections** (4.6), a change to platform 5.7.
6. **`claims` gains `CLAIMS_E_NOT_INTEGER`**, one value beyond "nothing else" of platform 2.3.
7. **`lib/io/rs256` keeps one mutable static** (1.4); it needs the gate policy exception `tls_stream` has.

## 12. Open questions for the lead

1. *The mutable static and the global hook of `rs256`.* The alternative is to do the modular exponentiation in
   `rs256` itself (Montgomery multiplication over caller limbs, about 150 lines, public data so no constant-time
   need) and use mbedTLS only for SHA-256: no hook, no static, no constraint with TLS. Recommendation: keep mbedTLS
   (reviewed bignum and PKCS#1 code; the exception has a precedent) and tell T208 that `httpsx` must close its
   connection inside each exchange.
2. *(Settled by ruling 24: vectors from OpenSSL.)*
3. *Default when `ACCESS_MODE` is absent.* Recommendation: `enforce` (fail closed); the first deployment writes
   `log` explicitly.
4. *Key age limit of 24 hours.* If the key document cannot be fetched for a day, every tool call is refused.
   Recommendation: keep it; the proxy's own key endpoint being down for a day means sign-in is down too.
5. *`email` in the managed OAuth flow is inferred, not documented.* Recommendation: run log mode until `verdict=ok
   email=yes` is seen from each MCP client; if `email` is missing there, a later task maps `sub` to a person.
