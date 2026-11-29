# rs256

Verifies an RSASSA-PKCS1-v1_5 signature with SHA-256 (RFC 8017 section 8.2.2, the JWS algorithm `RS256` of RFC 7518
section 3.3) over given bytes, with a public key given as modulus and exponent. Public-key operation only, on the
gate's vendored mbedTLS 3.6.7. No PSA call, no random generator, no clock. Not thread-safe. Contract:
`plan/wave2/access.md` section 1.

## Keys

`rs256_key_set` copies `n` and `e`, unsigned big-endian bytes as a JWK carries them after base64url decoding. The first
failing rule wins and leaves `*key` unchanged:

| Result | When |
|---|---|
| `RS256_E_ARG` | `key`, `n` or `e` NULL |
| `RS256_E_KEY` | `n_len` outside 256..512 (every length between is accepted); `n[0] == 0`; `n` even; `e_len` outside 1..4; `e[0] == 0`; the exponent below 3 or even |
| `RS256_OK` | `n_len`, `e` as a number and `n[0 .. n_len)` set; `reserved` and `n[n_len ..)` zero |

`rs256_key_ok` is true iff the key is not NULL and every field is as `rs256_key_set` leaves it on success.

## Verify

`*work_used` is set to 0 first, then, once the RSA operation ran, to the bytes of `work` it consumed (alignment skew
included). Results, first match wins:

| Result | When |
|---|---|
| `RS256_E_ARG` | `key` or `sig` NULL; `msg` NULL with `msg_len > 0`; `work` NULL with `work_cap > 0` |
| `RS256_E_KEY` | `!rs256_key_ok(key)`, or mbedTLS refuses the key (import, complete, check) |
| `RS256_E_LENGTH` | `sig_len != key->n_len` |
| `RS256_E_MEMORY` | an mbedTLS allocation did not fit `work[0 .. work_cap)`, `work_cap` 0 included |
| `RS256_E_BAD` | the signature as an integer is `>= n`, or `s^e mod n` is not byte for byte `00 01 FF..FF 00 DigestInfo(SHA-256) H` |
| `RS256_E_CRYPTO` | any other mbedTLS failure (never seen in tests) |
| `RS256_OK` | the signature is valid |

`msg_len` 0 is the empty message; any byte of `msg` is data. The check is mbedTLS building the whole expected
encoding and comparing in constant time, never a parse of the decrypted block, so lax-parser forgeries (short padding,
garbage after the hash, other DigestInfo encodings, the e = 3 cube root) are refused.

## Memory and the mbedTLS hooks

`work` is a bump arena: each `calloc(count, size)` takes `count * size` rounded up to 16 plus a 16-byte header from
the front (overflow refused), zeroed, never reused; `free` does nothing. A `work` not aligned to 16 loses its skew.

Measured need (mbedTLS 3.6.7, the same for every message and valid signature of a key size): 6,048 bytes for 2048-bit keys, 8,864 for 3072, 11,680 for
4096. `RS256_WORK_BYTES` is 24,576. One byte less than the need is `RS256_E_MEMORY`; nothing past `work_cap` is
written.

mbedTLS has one process-global allocator pair. Every `rs256_verify` that passes the argument, key and length checks
points the module's one mutable static, `current_arena` in `src/rs256.c`, at its arena and installs its own hooks
before the first allocation, so libc's allocator is never reached. After the call the static is NULL and the hooks
stay installed and refuse every allocation, until another module installs its own. Calls refused before that point do
not touch the hooks.

`lib/io/tls_stream` installs its hooks at every connect, before its first mbedTLS call, and frees everything at close.
So `rs256_verify` must never run between a `tls_stream` connect and its close; before a connect and after a close it
is safe in both orders (`tests/tls_mix_test.c`). `lib/fmt/hmac` uses SHA-256 only and never allocates.

The static needs the gate policy row `allow_mutable_data = true` for `//lib/io/rs256:rs256`, with the reason
`tls_stream` has: the mbedTLS calloc/free hook has no context argument (third-party API).

## Time

Measured in release on the development machine (loaded), 200 calls each, SHA-256 of a 40-byte message included:
about 0.06 ms per call for a 2048-bit key and 0.23 ms for 4096 bits (`work_test`, printed to standard error).

## Test vectors

`tests/vectors.c` (keys, messages, valid signatures) and `tests/forged.c` (signatures of hand-built blocks) hold public
material only: modulus, exponent (without leading zero bytes), message and signature, each the bytes of one file below.
The private keys were deleted. Made with OpenSSL 3.5.5 and this script:

```sh
#!/bin/bash
set -euo pipefail
O=/usr/bin/openssl
cd "$(dirname "$0")"
rm -rf out && mkdir out && cd out
trap 'rm -f ./*.pem' EXIT

ff() { head -c "$1" /dev/zero | tr '\0' '\377'; }
zeros() { head -c "$1" /dev/zero; }
hex() { printf '%s' "$1" | xxd -r -p; }
DI_SHA256=3031300d060960864801650304020105000420
DI_SHA224_OID=3031300d060960864801650304020405000420
DI_NO_NULL=302f300b0609608648016503040201
OCTET32=0420

key() {
    $O genpkey -algorithm RSA -pkeyopt rsa_keygen_bits:"$2" -pkeyopt rsa_keygen_pubexp:"$3" -out "$1.pem" 2>/dev/null
    $O rsa -in "$1.pem" -modulus -noout | sed 's/^Modulus=//' | xxd -r -p > "$1.n"
    printf '%08x' "$3" | xxd -r -p > "$1.e"
}

sign() { $O dgst -sha256 -sign "$1.pem" -out "$3" "$2"; }
raw() { $O pkeyutl -decrypt -inkey "$1.pem" -pkeyopt rsa_padding_mode:none -in "$2" -out "$3"; }
h() { $O dgst -sha256 -binary "$1"; }

printf '' > m_empty
printf '\000' > m_zero
printf '%s' 'eyJhbGciOiJSUzI1NiJ9.eyJzdWIiOiJ0ZXN0In0' > m_jws
printf '%s' 'eyJhbGciOiJSUzI1NiJ9.eyJzdWIiOiJvdGhlciJ9' > m_other
python3 -I -c 'import sys; sys.stdout.buffer.write(bytes((i * 31 + 7) & 255 for i in range(1024)))' > m_pattern

key k2048 2048 65537
key k3072 3072 65537
key k4096 4096 65537
key k2048e3 2048 3

for m in m_empty m_zero m_jws m_pattern; do sign k2048 $m s2048_$m; done
for m in m_empty m_jws; do sign k3072 $m s3072_$m; done
for m in m_empty m_jws m_pattern; do sign k4096 $m s4096_$m; done
sign k2048e3 m_jws s2048e3_m_jws

{ printf '\000\001'; ff 202; printf '\000'; hex $DI_SHA256; h m_jws; } > b_good
raw k2048 b_good r_good
cmp r_good s2048_m_jws

{ printf '\000\001'; ff 202; printf '\000'; hex $DI_SHA224_OID; h m_jws; } > b_wrong_hash
{ printf '\000\001'; ff 204; printf '\000'; hex $DI_NO_NULL; hex $OCTET32; h m_jws; } > b_no_null
{ zeros 196; printf '\001'; ff 7; printf '\000'; hex $DI_SHA256; h m_jws; } > b_short_pad
{ printf '\000\001'; ff 100; printf '\376'; ff 101; printf '\000'; hex $DI_SHA256; h m_jws; } > b_pad_byte
{ printf '\000\002'; ff 202; printf '\000'; hex $DI_SHA256; h m_jws; } > b_type2
{ printf '\000\001'; ff 8; printf '\000'; hex $DI_SHA256; h m_jws; head -c 194 m_pattern; } > b_garbage
{ printf '\000\001'; ff 202; printf '\000'; hex $DI_SHA256; h m_other; } > b_other_hash
for b in b_wrong_hash b_no_null b_short_pad b_pad_byte b_type2 b_garbage b_other_hash; do
    test "$(wc -c < $b)" = 256
    raw k2048 $b r_${b#b_}
done

{ printf '\000\001'; ff 8; printf '\000'; hex $DI_SHA256; h m_jws; } > b_cube_prefix
python3 -I -c '
import sys
p = int.from_bytes(open("b_cube_prefix", "rb").read(), "big") << (8 * 194)
lo, hi = 0, 1 << 700
while lo < hi:
    mid = (lo + hi) // 2
    lo, hi = (mid + 1, hi) if mid ** 3 < p else (lo, mid)
s = lo
assert (s ** 3) >> (8 * 194) == p >> (8 * 194)
sys.stdout.buffer.write(s.to_bytes(256, "big"))
' > r_cube_forgery
```

The raw private-key operation is `pkeyutl -decrypt` with padding `none`: OpenSSL 3.5's `pkeyutl -sign` refuses an
input longer than 64 bytes even with padding `none`. `cmp r_good s2048_m_jws` proves the hand assembly: the correct
block signed raw is byte for byte OpenSSL's own signature. `r_cube_forgery` needs no private key: the integer cube
root of a block with 8 `FF` bytes, the hash and 194 bytes of garbage, valid for a parser that stops after the hash.

## Tests

`key_test` (every `rs256_key_set` rule, the copy, `rs256_key_ok`), `verify_test` (every valid vector, every result
row in order, lengths, values `>= n`, other keys), `forged_test` (the hand-built blocks), `flip_test` (each bit of
signature, message and modulus), `work_test` (exact need, one byte less, canaries, skew, 4096 bits under 16,384
bytes, time), `hooks_test` (installed hooks never called, allocations refused after a call), `tls_mix_test`
(`tls_stream` exchanges over an in-memory pipe to the gate's TLS peer, before and after verifies, in one process).
