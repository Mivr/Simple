# lib/io/posix_listen

A loopback-only TCP listener with a fixed table of accepted connections, over a const seam. The contract is the
comment in `posix_listen.h`.

Waits: `plis_wait` watches the listener and every open connection. `plis_wait_some(p, watch, timeout_ms)` watches
the listener only with `PLIS_WATCH_LISTENER` and each open connection whose bit `1u << conn` is set, so a socket
the caller will not read now cannot make the wait return at once. With nothing to watch it makes one
`wait_readable` call with `n` 0, which means sleep the timeout; only this call passes `n` 0.

Tests: `conn_test`, `listen_test`, `fixed_test`, `waitconn_test` on the scripted seam of `tests/kit.c`;
`real_test`, `waitconn_real_test` over libc on loopback; `waitsome_test` (scripted) and `waitsome_real_test`
(half-closed socket) for `plis_wait_some`.
