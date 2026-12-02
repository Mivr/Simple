# lib/fmt/pct: percent-encoding (RFC 3986)

`url_pct_encode` and `url_pct_decode`, both appending to a caller-owned `core_buf_t`. Contract in `pct.h` and
`lib/fmt/url/url.h` (status codes); tests in `tests/`: the encoder and decoder cases, a table of encoder results pinned
before T538c (`pinned_test`) and a stack probe (`wipe_test`).

## What is wiped

The encoder builds each `%XX` triple in a three-byte local `t`; when the input is a secret (a session value, a key)
the last triple holds one byte of it in text form. After the triple is appended it is overwritten with zeros through a
`volatile char *` store loop, so nothing of the last triple stays on the stack when `url_pct_encode` returns. This library
does not link mbedTLS, so there is no `mbedtls_platform_zeroize`; the volatile store loop takes its place. Every store through a
volatile lvalue is an observable side effect (C17 5.1.2.3), so no optimisation level may remove it. The results (statuses, appended
bytes, overflow flag) are unchanged. `wipe_test` finds no `%XX` of the last triple on the stack after the call, on a
complete encoding and after an overflow.
