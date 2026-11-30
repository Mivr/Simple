# tokencheck

The check the server runs on each request that carries the sign-in proxy's identity token (the
`Cf-Access-Jwt-Assertion` header): an RS256 signature against the proxy's keys, then issuer, audience, the time
claims and the caller's identity: a person's email or, for a token without `email`, a service token's client id
(`common_name`). Pure: the clock is an argument, no I/O, no allocation, no recursion, no mutable static
data. Contract: `plan/wave2/access.md` section 3 (with `plan/wave2.md` sections 2 and 11).

Dependencies: `lib/fmt/claims` (split, base64url, one member of header or payload), `lib/io/rs256` (the signature),
`systems/club/access/keywire` (the key store and `keywire_find`, `keywire_kid_ok`, `keywire_issuer_host`).

## `tokencheck_run`

`*out` is zeroed first (when not NULL). Then the first failing row is the verdict:

| # | Verdict | When |
|---|---|---|
| 0a | `TOKENCHECK_E_ARG` | `out`, `keys`, `config` or `scratch` NULL; `scratch_cap < TOKENCHECK_SCRATCH_BYTES`; `!tokencheck_config_ok(config)` |
| 0b | `TOKENCHECK_E_CLOCK` | `now_utc <= 0` |
| 1 | `TOKENCHECK_E_SHAPE` | `claims_split` refuses the token (over 8,192 bytes, not two dots, a byte outside `A-Z a-z 0-9 - _`, so `=`, `+`, `/`, spaces; empty header or payload); empty signature; the header is not one JSON object; `alg` twice; a member `crit` of any value |
| 2 | `TOKENCHECK_E_ALG` | `alg` missing, not a string, or not exactly `RS256` after unescaping (`none`, `HS256`, `RS384`, `PS256`, `ES256`, `rs256`, `"RS256 "`) |
| 3 | `TOKENCHECK_E_NO_KEYS` | `keys->n_keys` 0 or above 4; `fetched_utc <= 0`; `now_utc - fetched_utc > 86,400` |
| 4a | `TOKENCHECK_E_KID_BAD` | `kid` missing, twice, not a string, over 128 bytes, or not `keywire_kid_ok` |
| 4b | `TOKENCHECK_E_KID_UNKNOWN` | no stored key has that `kid` |
| 5 | `TOKENCHECK_E_SIGNATURE` | the signature segment does not decode or is over 512 bytes; `rs256_verify` over `header.payload` is `RS256_E_LENGTH`, `_BAD` or `_KEY` |
| 5' | `TOKENCHECK_E_INTERNAL` | `rs256_verify` is `RS256_E_MEMORY`, `_CRYPTO` or `_ARG` (a defect: the work memory is always `RS256_WORK_BYTES`) |
| 6 | `TOKENCHECK_E_SHAPE` | the payload is not one JSON object (no payload byte is parsed before the signature holds) |
| 6 | `TOKENCHECK_E_ISSUER` | `iss` missing, twice, not a string, over 261 bytes, or not byte-equal to `config->issuer` |
| 7 | `TOKENCHECK_E_AUDIENCE` | `aud` missing, twice, neither a string nor an array of strings, or without `config->audience` |
| 8a | `TOKENCHECK_E_TIMES` | `exp` missing, twice or not an integer (`"1764965400"`, `1.7649654e9`, `1764965400.0`, above `INT64_MAX`); `nbf` twice or not an integer |
| 8b | `TOKENCHECK_E_NOT_YET` | `nbf` present and `now_utc < nbf - 60` |
| 8c | `TOKENCHECK_E_EXPIRED` | `now_utc >= exp + 60` |
| 9a | `TOKENCHECK_E_EMAIL` | `email` present but twice, not a string, empty, over 254 bytes, a byte below 0x21 or equal to 0x7F, or no `@` (`common_name` is then never read) |
| 9b | `TOKENCHECK_E_EMAIL` | `email` absent and `common_name` missing, twice, not a string, empty, over 128 bytes, or a byte outside 0x21..0x7E |
| | `TOKENCHECK_OK` | with `email`: `out->identity` is `TOKENCHECK_IDENTITY_EMAIL` and `out->email` holds the email, NUL-terminated, `email_len` bytes; without: `out->identity` is `TOKENCHECK_IDENTITY_SERVICE` and `out->client_id` holds the client id, NUL-terminated, `client_id_len` bytes, `out->email` empty |

Values are compared after JSON unescaping, as `claims` reads them: `"RS256"` is `RS256` and
`"alg"` is a second `alg`. Header members not named here (`typ`, `jku`, `x5u`, an embedded `jwk`) are ignored:
only the store decides which key verifies. The time comparisons cannot overflow (`exp` near `INT64_MAX`, `nbf` near
`INT64_MIN`). `iat` is not read.

What leaves the function: the verdict, `out->kid`/`kid_len` from row 4a on when the kid is well formed (so also with
`KID_UNKNOWN`), `exp_utc`, `nbf_utc` and the bits `TOKENCHECK_HAS_EXP`, `TOKENCHECK_HAS_NBF` of `times` from row 8 on
(each as it was read), and on `OK` the identity with the email or the client id (never both). On every other verdict
`identity` is `TOKENCHECK_IDENTITY_NONE` and `email`, `client_id` are all zero. Nothing else of the token.

## Identity: email or service client id

A person signed in through the proxy carries `email`. A Cloudflare Access service token carries no `email`, an empty
`sub`, `type` `app` and its client id in `common_name` (`notes/access-claims.md`, service-token variant). Rule:

- `email` present: today's check, byte for byte; `common_name` is never read, so a token with both is the person
  and a refused email is never rescued by a client id (no downgrade from a bad person to a service).
- `email` absent: `common_name` must be 1 to 128 bytes of 0x21..0x7E (client ids are ASCII; no space, control or
  UTF-8 byte); then `OK` with `TOKENCHECK_IDENTITY_SERVICE`.
- Neither: `TOKENCHECK_E_EMAIL`, as before. A bad `common_name` is the same verdict: the class `TOKENCHECK_NO_EMAIL`
  means "no usable identity", and no new verdict keeps every caller's words and classes unchanged.

Which client ids may act, and as whom, is the caller's decision (`plan/wave3.md` section 10); `tokencheck` only
proves the proxy signed this client id for this audience in time.

## Scratch

`TOKENCHECK_SCRATCH_BYTES` (37,376), aligned to 16 for the best use of the RSA work memory:

| Bytes | Use |
|---|---|
| 0 .. 12,288 | `claims` scratch: the decoded segment, then jpull's string scratch |
| 12,288 .. 12,800 | the value room: `alg`, `kid`, the decoded signature, then `iss`, then `email`, then `common_name` |
| 12,800 .. 37,376 | `rs256` work memory (`RS256_WORK_BYTES`) |

After every verdict from row 0b on, `scratch[0 .. TOKENCHECK_SCRATCH_BYTES)` is set to zero before the function
returns, so no decoded segment, claim or signature stays in the caller's memory. Bytes after that are never written.
For row 0a nothing is written but `*out`.

`rs256_verify` installs mbedTLS's global allocator hooks: `tokencheck_run` must never run between a `tls_stream`
connect and its close (`lib/io/rs256/README.md`).

## Configuration, classes and words

`tokencheck_config_ok(c)`: `c` not NULL, `keywire_issuer_host(c->issuer)` true (`https://` and a lower-case host), and
`c->audience` 1 to 128 bytes of 0x21..0x7E.

`tokencheck_class` gives what the caller does with a verdict: `OK` is `TOKENCHECK_PASS`; `SHAPE`, `ALG`, `KID_BAD`,
`SIGNATURE`, `ISSUER`, `AUDIENCE`, `TIMES` are `TOKENCHECK_FORGED`; `ARG`, `CLOCK`, `NO_KEYS`, `KID_UNKNOWN`,
`INTERNAL` are `TOKENCHECK_UNCHECKABLE`; `NOT_YET`, `EXPIRED` are `TOKENCHECK_STALE`; `EMAIL` is
`TOKENCHECK_NO_EMAIL`; any other value is `TOKENCHECK_FORGED`. `tokencheck_word` gives `ok`, `arg`, `clock`, `shape`,
`alg`, `no_keys`, `kid_bad`, `kid_unknown`, `signature`, `internal`, `issuer`, `audience`, `times`, `not_yet`,
`expired`, `email`, and `unknown` for any other value.

## What the caller does (`systems/club/root/app`, contract section 4)

- Modes are the caller's: in `enforce` a `FORGED` verdict is HTTP 403 without a body, `UNCHECKABLE`, `STALE` and
  `NO_EMAIL` leave the request without a caller (with the `admit` texts of the contract), and only `PASS` gives
  `out->email` as the caller; in `log` every verdict is logged and the request is served as before.
- A `PASS` with `TOKENCHECK_IDENTITY_SERVICE` has an empty `out->email`: a caller that reads only the email (the app
  before `plan/wave3.md` section 10) refuses it as having no usable email, as it refused the token before.
- On `NO_KEYS` or `KID_UNKNOWN` with a synced clock, the caller pushes `keysync_make_wanted(now, NO_KEYS or
  UNKNOWN_KEY)`; `keysync` limits that to one fetch a minute.
- The log line holds `tokencheck_word(v)`, `out->kid` when `kid_len > 0`, `exp_utc - now` when `times` has
  `TOKENCHECK_HAS_EXP`, and whether the verdict is `ok`. Never the token or any segment, the signature, the email or
  another claim, `ACCESS_ISSUER` or `ACCESS_AUDIENCE`.

## Layout

- `tokencheck.h`: the public header.
- `src/tokencheck.c`: `tokencheck_run`, the signature step. `src/header.c`: rows 1 to 4. `src/payload.c`: rows 6
  to 8. `src/identity.c`: row 9, the email or the client id. `src/verdict.c`: `tokencheck_config_ok`,
  `tokencheck_class`, `tokencheck_word`. `src/internal.h`: the
  scratch offsets and the job shared by the steps.
- `tests/tkfx.c`, `tests/tkfx.h`: the fixture: a store of the 2048-bit key (kid `5c1f0e7a`), the 4096-bit key
  (`9d22a6b1`) and the 2048-bit key again under a kid of 128 bytes, fetched 1,800 s before `nbf`; the config; a
  checker with canaries after the scratch; a base64url encoder and token edits.
- `tests/tk_moduli.c`, `tests/tk_table.c`, `tests/tk_tokens_*.c`, `tests/tkfx_tokens.h`: generated (below).
- `tests/order_test.c` (each row, with a token that passes every earlier row), `tests/ok_test.c`,
  `tests/header_test.c` (algorithms, `crit`, duplicates, kid), `tests/shape_test.c` (size, padding, standard
  alphabet, trailing and leading bytes), `tests/signature_test.c` (foreign keys, an embedded key, a stored kid with
  another key, lengths, zero and modulus signatures, every flipped bit, moved signatures), `tests/claims_test.c`
  (`iss`, `aud`, `exp`/`nbf` forms, `email`), `tests/time_test.c` (allowance edges, key age, store size),
  `tests/verdict_test.c` (class and word of every value, config), `tests/wipe_test.c` (scratch zero after every
  verdict, bytes after the need untouched, unaligned scratch, `out` per step).
- `tests/identity_test.c`: service tokens (passing, 128 bytes, every refused `common_name`, every earlier check
  still applying, the whole result), a token with both claims, a bad email beside a good client id, neither.
- `tests/tokencheck_fuzz.c` (`c_fuzz`): byte 0 picks the store (no key, the 2048-bit key, all three) and, with bit 2,
  a seed token edited by the rest in 4-byte groups (overwrite, insert, delete, truncate); otherwise the rest, cut at
  9,000 bytes, is the token. Fixed clock. Asserts a known verdict (never `ARG`, `CLOCK` or `INTERNAL`), `OK` only for
  the bytes of a fixture token, an unedited seed with all keys gives its known verdict, a NUL-terminated email under
  255 bytes and client id under 129, on `OK` exactly one identity (an email with an `@` and no client id, or a
  printable client id and no email), otherwise identity `NONE` and both empty, the kid NUL-terminated, the scratch
  all zero after return and the canaries after it intact.

## Fixtures

Invented values: issuer `https://club-team.example.net`, audience `0f1e2d3c4b5a69788796a5b4c3d2e1f0`, email
`ana@example.org`, service client id `4c3b2a19f8e7d6c5b4a3928170f6e5d4.access`, `nbf` 1764964800, `exp` 1764965400,
the tests' clock 1764965000. Three throw-away RSA keys (2048 bits, 4096 bits, and a 2048-bit attacker key that is
never in the default store) were made with OpenSSL 3.5.5
and deleted with their directory when the script ended; only the moduli (exponent 65537) and the tokens are checked
in. The HS256 tokens are keyed with the 2048-bit key's public PEM and with its raw modulus (the key-confusion attack).
Every file `tests/tk_*.c` and `tests/tkfx_tokens.h` is the output of one run of this script, as
`TMPDIR=<scratch> python3 -I make_tokens.py systems/club/access/tokencheck/tests` (a new run makes new keys and
replaces all of them together):

```python
import base64
import os
import subprocess
import sys
import tempfile

O = "/usr/bin/openssl"
ISS = "https://club-team.example.net"
AUD = "0f1e2d3c4b5a69788796a5b4c3d2e1f0"
EMAIL = "ana@example.org"
NBF = 1764964800
EXP = NBF + 600
KID_A = "5c1f0e7a"
KID_B = "9d22a6b1"
KID_LONG = ("k0" + "x" * 58 + "-~!#") * 2
KID_UNKNOWN = "0e0e0e0e"
CLIENT_ID = "4c3b2a19f8e7d6c5b4a3928170f6e5d4.access"
BASE = [("aud", '["%s"]' % AUD), ("email", '"%s"' % EMAIL), ("exp", str(EXP)), ("iat", str(NBF)),
        ("iss", '"%s"' % ISS), ("nbf", str(NBF)), ("sub", '"6b1d0c2e"')]


def b64(raw):
    return base64.urlsafe_b64encode(raw).rstrip(b"=").decode()


def ossl(*args, data=None):
    return subprocess.run([O, *args], input=data, capture_output=True, check=True).stdout


def hdr(alg='"RS256"', kid='"%s"' % KID_A, extra=""):
    return '{"alg":%s,"kid":%s,"typ":"JWT"%s}' % (alg, kid, extra)


def body(sets=None, drop=(), add=()):
    sets = sets or {}
    items = [(k, sets.get(k, v)) for k, v in BASE if k not in drop] + list(add)
    return "{" + ",".join('"%s":%s' % (k, v) for k, v in items) + "}"


def service(name='"%s"' % CLIENT_ID, sets=None, add=()):
    sets = dict({"sub": '""'}, **(sets or {}))
    return body(sets, drop=("email", "nbf"), add=[("common_name", name), ("type", '"app"')] + list(add))


def both(email='"%s"' % EMAIL):
    return body({"email": email}, add=[("common_name", '"%s"' % CLIENT_ID)])


class Keys:
    def __init__(self, room):
        self.room = room
        self.n = {}
        for name, bits in (("k2048", 2048), ("k4096", 4096), ("attacker", 2048)):
            pem = os.path.join(room, name + ".pem")
            ossl("genpkey", "-algorithm", "RSA", "-pkeyopt", "rsa_keygen_bits:%d" % bits, "-out", pem)
            text = ossl("rsa", "-in", pem, "-modulus", "-noout").decode().strip()
            self.n[name] = bytes.fromhex(text.split("=", 1)[1])
            assert ossl("rsa", "-in", pem, "-text", "-noout").decode().count("publicExponent: 65537") == 1
        self.pub_pem = ossl("pkey", "-in", os.path.join(room, "k2048.pem"), "-pubout")

    def rs(self, name, signing):
        return ossl("dgst", "-sha256", "-sign", os.path.join(self.room, name + ".pem"), data=signing)

    def hs(self, secret, signing):
        return ossl("dgst", "-sha256", "-binary", "-mac", "HMAC", "-macopt", "hexkey:" + secret.hex(), data=signing)


def segs(header, payload):
    return b64(header.encode()), b64(payload.encode())


def token(keys, spec):
    name, signer, header, payload = spec[:4]
    h, p = segs(header, payload)
    if len(spec) > 4:
        p = spec[4](p)
    signing = (h + "." + p).encode()
    if signer == "empty":
        sig = b""
    elif signer == "hs_pem":
        sig = keys.hs(keys.pub_pem, signing)
    elif signer == "hs_n":
        sig = keys.hs(keys.n["k2048"], signing)
    else:
        sig = keys.rs(signer, signing)
    return name, h + "." + p + "." + b64(sig)


def bad_b64(p):
    while len(p) % 4 != 1:
        p += "A"
    return p


def sized(total):
    for grow in range(0, 4):
        header = hdr(extra=',"x":"%s"' % ("y" * grow))
        room = total - len(b64(header.encode())) - 2 - 342
        for fill in range(0, room):
            payload = body(add=[("pad", '"%s"' % ("z" * fill))])
            if len(b64(payload.encode())) == room:
                return header, payload
    raise SystemExit("no size fits")


def jwk_attacker(keys):
    return ',"jwk":{"kty":"RSA","e":"AQAB","n":"%s"}' % b64(keys.n["attacker"])


def specs(keys):
    k = "k2048"
    s = [
        ("ok_2048", k, hdr(), body()),
        ("ok_4096", "k4096", hdr(kid='"%s"' % KID_B), body({"aud": '"%s"' % AUD})),
        ("ok_aud_string", k, hdr(), body({"aud": '"%s"' % AUD})),
        ("ok_aud_first", k, hdr(), body({"aud": '["%s","https://other.example.net"]' % AUD})),
        ("ok_aud_last", k, hdr(), body({"aud": '["https://other.example.net","x","%s"]' % AUD})),
        ("ok_no_nbf", k, hdr(), body(drop=("nbf",))),
        ("ok_kid_long", k, hdr(kid='"%s"' % KID_LONG), body()),
        ("ok_email_254", k, hdr(), body({"email": '"%s@example.org"' % ("a" * 242)})),
        ("ok_email_utf8", k, hdr(), body({"email": '"aná+é@example.org"'})),
        ("ok_far_times", k, hdr(), body({"exp": "9223372036854775807", "nbf": "-9223372036854775808"})),
        ("ok_alg_escaped", k, hdr(alg='"RS\\u0032\\u0035\\u0036"'), body()),
        ("ok_jku_ignored", k, hdr(extra=',"jku":"https://keys.example.com/certs"'), body()),
        ("ok_8192", k) + sized(8192),
        ("big_8193", k) + sized(8193),
        ("hdr_crit", k, hdr(extra=',"crit":["exp"]'), body()),
        ("hdr_crit_empty", k, hdr(extra=',"crit":[]'), body()),
        ("hdr_crit_object", k, hdr(extra=',"crit":{"exp":1}'), body()),
        ("hdr_alg_twice", k, '{"alg":"RS256","alg":"RS256","kid":"%s"}' % KID_A, body()),
        ("hdr_alg_twice_escaped", k, '{"alg":"RS256","kid":"%s","\\u0061lg":"none"}' % KID_A, body()),
        ("hdr_not_json", k, "RS256 %s" % KID_A, body()),
        ("hdr_array", k, '["RS256","%s"]' % KID_A, body()),
        ("hdr_trailing", k, hdr() + "{}", body()),
        ("alg_none_empty", "empty", hdr(alg='"none"'), body()),
        ("alg_none", k, hdr(alg='"none"'), body()),
        ("alg_hs256_pem", "hs_pem", hdr(alg='"HS256"'), body()),
        ("alg_hs256_n", "hs_n", hdr(alg='"HS256"'), body()),
        ("alg_rs384", k, hdr(alg='"RS384"'), body()),
        ("alg_ps256", k, hdr(alg='"PS256"'), body()),
        ("alg_es256", k, hdr(alg='"ES256"'), body()),
        ("alg_lower", k, hdr(alg='"rs256"'), body()),
        ("alg_space", k, hdr(alg='"RS256 "'), body()),
        ("alg_nul", k, hdr(alg='"RS256\\u0000"'), body()),
        ("alg_missing", k, '{"kid":"%s","typ":"JWT"}' % KID_A, body()),
        ("alg_number", k, hdr(alg="256"), body()),
        ("alg_array", k, hdr(alg='["RS256"]'), body()),
        ("alg_null", k, hdr(alg="null"), body()),
        ("kid_missing", k, '{"alg":"RS256","typ":"JWT"}', body()),
        ("kid_twice", k, hdr(extra=',"kid":"%s"' % KID_A), body()),
        ("kid_number", k, hdr(kid="5"), body()),
        ("kid_empty", k, hdr(kid='""'), body()),
        ("kid_space", k, hdr(kid='"5c1f 0e7a"'), body()),
        ("kid_129", k, hdr(kid='"%sx"' % KID_LONG), body()),
        ("kid_unknown_bad_iss", k, hdr(kid='"%s"' % KID_UNKNOWN), body({"iss": '"https://evil.example.com"'})),
        ("forged_attacker", "attacker", hdr(), body()),
        ("forged_embedded_jwk", "attacker", hdr(extra=jwk_attacker(keys)), body()),
        ("payload_not_json", k, hdr(), EMAIL),
        ("payload_array", k, hdr(), "[" + body() + "]"),
        ("payload_trailing", k, hdr(), body() + "{}"),
        ("payload_bad_b64", k, hdr(), body(), bad_b64),
        ("iss_missing", k, hdr(), body(drop=("iss",))),
        ("iss_twice", k, hdr(), body(add=[("iss", '"%s"' % ISS)])),
        ("iss_number", k, hdr(), body({"iss": "1"})),
        ("iss_slash", k, hdr(), body({"iss": '"%s/"' % ISS})),
        ("iss_upper", k, hdr(), body({"iss": '"https://Club-team.example.net"'})),
        ("iss_suffix", k, hdr(), body({"iss": '"%s.example.org"' % ISS})),
        ("iss_long", k, hdr(), body({"iss": '"https://%s"' % ("a" * 254)})),
        ("aud_missing", k, hdr(), body(drop=("aud",))),
        ("aud_twice", k, hdr(), body(add=[("aud", '"%s"' % AUD)])),
        ("aud_other", k, hdr(), body({"aud": '"%s1"' % AUD[:-1]})),
        ("aud_prefix", k, hdr(), body({"aud": '"%s"' % AUD[:-1]})),
        ("aud_array_without", k, hdr(), body({"aud": '["x","%s "]' % AUD})),
        ("aud_empty_array", k, hdr(), body({"aud": "[]"})),
        ("aud_array_number", k, hdr(), body({"aud": '["%s",1]' % AUD})),
        ("aud_nested", k, hdr(), body({"aud": '[["%s"]]' % AUD})),
        ("aud_number", k, hdr(), body({"aud": "123"})),
        ("aud_object", k, hdr(), body({"aud": '{"aud":"%s"}' % AUD})),
        ("exp_missing", k, hdr(), body(drop=("exp",))),
        ("exp_twice", k, hdr(), body(add=[("exp", str(EXP))])),
        ("exp_string", k, hdr(), body({"exp": '"%d"' % EXP})),
        ("exp_float", k, hdr(), body({"exp": "1.7649654e9"})),
        ("exp_decimal", k, hdr(), body({"exp": "%d.0" % EXP})),
        ("exp_too_big", k, hdr(), body({"exp": "9223372036854775808"})),
        ("nbf_twice", k, hdr(), body(add=[("nbf", str(NBF))])),
        ("nbf_string", k, hdr(), body({"nbf": '"%d"' % NBF})),
        ("nbf_null", k, hdr(), body({"nbf": "null"})),
        ("email_missing", k, hdr(), body(drop=("email",))),
        ("email_twice", k, hdr(), body(add=[("email", '"bo@example.org"')])),
        ("email_number", k, hdr(), body({"email": "7"})),
        ("email_array", k, hdr(), body({"email": '["%s"]' % EMAIL})),
        ("email_255", k, hdr(), body({"email": '"%s@example.org"' % ("a" * 243)})),
        ("email_empty", k, hdr(), body({"email": '""'})),
        ("email_space", k, hdr(), body({"email": '"ana @example.org"'})),
        ("email_no_at", k, hdr(), body({"email": '"ana.example.org"'})),
        ("email_nul", k, hdr(), body({"email": '"ana\\u0000@example.org"'})),
        ("email_del", k, hdr(), body({"email": '"ana\\u007f@example.org"'})),
        ("email_tab", k, hdr(), body({"email": '"ana\\t@example.org"'})),
        ("ok_service", k, hdr(), service()),
        ("ok_service_128", k, hdr(), service('"%s"' % ("c" * 128))),
        ("ok_service_aud_string", k, hdr(), service(sets={"aud": '"%s"' % AUD})),
        ("ok_both", k, hdr(), both()),
        ("both_email_space", k, hdr(), both('"ana @example.org"')),
        ("both_email_null", k, hdr(), both("null")),
        ("service_129", k, hdr(), service('"%s"' % ("c" * 129))),
        ("service_empty", k, hdr(), service('""')),
        ("service_space", k, hdr(), service('"4c3b 2a19.access"')),
        ("service_tab", k, hdr(), service('"4c3b\\t2a19.access"')),
        ("service_nul", k, hdr(), service('"4c3b\\u00002a19.access"')),
        ("service_del", k, hdr(), service('"4c3b\\u007f2a19.access"')),
        ("service_utf8", k, hdr(), service('"4c3b\u00e92a19.access"')),
        ("service_twice", k, hdr(), service(add=[("common_name", '"%s"' % CLIENT_ID)])),
        ("service_number", k, hdr(), service("7")),
        ("service_null", k, hdr(), service("null")),
        ("service_array", k, hdr(), service('["%s"]' % CLIENT_ID)),
        ("service_iss_other", k, hdr(), service(sets={"iss": '"https://evil.example.com"'})),
        ("service_aud_other", k, hdr(), service(sets={"aud": '"%s1"' % AUD[:-1]})),
        ("service_exp_string", k, hdr(), service(sets={"exp": '"%d"' % EXP})),
        ("service_forged", "attacker", hdr(), service()),
    ]
    return s


def c_lines(text):
    return ['    "%s"' % text[at:at + 100] for at in range(0, len(text), 100)]


def write(path, lines):
    assert len(lines) <= 480 and all(len(line) <= 120 for line in lines)
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")


def token_block(name, text):
    block = ["const char *const tkfx_text_%s[] = {" % name]
    for at in range(0, len(text), 4000):
        block += c_lines(text[at:at + 4000])
        block[-1] += ","
    return block + ["    NULL,", "};"]


def token_files(out, tokens):
    head = ["#include <stddef.h>", "", "#include \"systems/club/access/tokencheck/tests/tkfx_tokens.h\"", ""]
    files, lines = [], list(head)
    for name, text in tokens:
        block = token_block(name, text)
        if len(lines) + len(block) > 470:
            files.append(lines)
            lines = list(head)
        lines += block
    files.append(lines)
    for at, lines in enumerate(files):
        write(os.path.join(out, "tk_tokens_%d.c" % (at + 1)), lines)
    return len(files)


def table_file(out, tokens):
    lines = ["#include <string.h>", "", "#include \"systems/club/access/tokencheck/tests/tkfx.h\"", ""]
    lines += ["static const char *const *const parts[TKFX_TOKEN_COUNT] = {"]
    lines += ["    tkfx_text_%s," % name for name, _ in tokens]
    lines += ["};", "", "static char pool[TKFX_POOL_BYTES];", "static const char *texts[TKFX_TOKEN_COUNT];",
              "static bool ready;", ""]
    lines += ["static size_t assemble_one(tkfx_token_t id, size_t used) {",
              "    texts[id] = pool + used;",
              "    for (const char *const *part = parts[id]; *part != NULL; part++) {",
              "        size_t len = strlen(*part);",
              "        memcpy(pool + used, *part, len);",
              "        used += len;",
              "    }",
              "    pool[used] = 0;",
              "    return used + 1;",
              "}", "",
              "const char *tkfx_text(tkfx_token_t id) {",
              "    size_t used = 0;",
              "    for (int at = 0; !ready && at < TKFX_TOKEN_COUNT; at++) {",
              "        used = assemble_one((tkfx_token_t)at, used);",
              "    }",
              "    ready = true;",
              "    return id < TKFX_TOKEN_COUNT ? texts[id] : \"\";",
              "}"]
    write(os.path.join(out, "tk_table.c"), lines)


def ids_file(out, tokens):
    pool = sum(len(text) + 1 for _, text in tokens)
    lines = ["#ifndef TOKENCHECK_TESTS_TKFX_TOKENS_H", "#define TOKENCHECK_TESTS_TKFX_TOKENS_H", "", "typedef enum {"]
    lines += ["    TKFX_%s," % name.upper() for name, _ in tokens]
    lines += ["    TKFX_TOKEN_COUNT", "} tkfx_token_t;", "", "enum { TKFX_POOL_BYTES = %d };" % pool, ""]
    lines += ["extern const char *const tkfx_text_%s[];" % name for name, _ in tokens]
    lines += ["#endif"]
    write(os.path.join(out, "tkfx_tokens.h"), lines)


def moduli_file(out, keys):
    lines = ["#include \"systems/club/access/tokencheck/tests/tkfx.h\"", ""]
    for name in ("k2048", "k4096", "attacker"):
        n = keys.n[name]
        lines.append("const uint8_t tkfx_n_%s[%d] = {" % (name, len(n)))
        for at in range(0, len(n), 16):
            lines.append("    " + " ".join("0x%02x," % b for b in n[at:at + 16]))
        lines.append("};")
    write(os.path.join(out, "tk_moduli.c"), lines)


def main():
    out = sys.argv[1]
    with tempfile.TemporaryDirectory(dir=os.environ.get("TMPDIR")) as room:
        keys = Keys(room)
        tokens = [token(keys, spec) for spec in specs(keys)]
    assert len(dict(tokens)) == len(tokens) and len(KID_LONG) == 128
    assert len(dict(tokens)["ok_8192"]) == 8192 and len(dict(tokens)["big_8193"]) == 8193
    print("token files:", token_files(out, tokens), "tokens:", len(tokens))
    table_file(out, tokens)
    ids_file(out, tokens)
    moduli_file(out, keys)


main()
```
