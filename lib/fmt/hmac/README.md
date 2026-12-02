# lib/fmt/hmac: HMAC-SHA256 with a constant-time verify and a strict hex decoder

`hmac_sha256` (RFC 2104 over the gate's mbedTLS SHA-256, test vectors of RFC 4231), `hmac_sha256_verify` (the full
32-byte tag, constant time over the 32 bytes) and `hmac_hex_decode` (exactly 64 hex digits into 32 bytes). Contract in
`hmac.h`; tests in `tests/`: the RFC 4231 vectors, edge cases, verify, hex, a table of outputs pinned before T538c
(`pinned_test`) and a stack probe (`wipe_test`).

## What is wiped

Every buffer that holds key material is wiped before the function returns, on every path that has written to it:
`hmac_sha256` wipes the key block `k0`, the pad `pad` (which holds the outer pad at the end) and the inner digest
`inner`; `hmac_sha256_verify` wipes the computed MAC `mac` (also after a failed compare); `hmac_hex_decode` wipes the
decoded bytes `bytes` (after the copy to `out`, and on the refusal of a bad digit). The wipe is `mbedtls_platform_zeroize`
(`mbedtls/platform_util.h`). The compiler cannot remove it: the function is compiled in mbedTLS's own translation unit
and clears memory through a volatile function pointer, the sealed flags have no link-time optimisation, so the caller's
compiler neither sees the call's body nor may drop a call it cannot see through. Results, output bytes and the unspecified
contents of `out` on an mbedTLS failure are unchanged; nothing but stack bytes that the caller never sees is touched.
`wipe_test` reads the stack the call used, right after it returns, and finds none of the 16-byte runs of the key block,
the pads, the inner digest, the MAC or the decoded bytes; a control shows the probe finds bytes a function leaves.
