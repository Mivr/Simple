# signin library catalog

The `signin` library catalog (`EV_SCOPE_LIBRARY`): the events of fetching the sign-in keys of an identity issuer, and
the three state types of the key fetch, the key store and the access log limiter. It defines no kind numbers; a subsystem catalog that lists an
entry gives it a kind. Every entry is external and consumed. The fixed parts and tails below are the structs of
`signin_catalog.h`. No entry holds a time: a fetch started and ended at its `signin.fetch_status` records' head times,
and the keys were fetched at the head time of `signin.keys_fetched`. The key records of `signin.keys_fetched` are the
656-byte `keyset_key_t` of `lib/fmt/keyset`, not copied here.

The five entries of `plan/wave5/host.md` section 3.7, and `signin.hold` (P767), appended so no index moves.

| Index | Entry | Fixed part | Tail (most) |
|---|---|---|---|
| 0 | `signin.issuer` | 8 bytes | text, 253 |
| 1 | `signin.keys_wanted` | 8 bytes | none |
| 2 | `signin.fetch_now` | 8 bytes | none |
| 3 | `signin.fetch_status` | 16 bytes | none |
| 4 | `signin.keys_fetched` | 8 bytes | text, 2,877 |
| 5 | `signin.hold` | 8 bytes | none |

Reasons: `SCHEDULE` 1, `START` 2, `UNKNOWN_KEY` 3, `NO_KEYS` 4, `MANUAL` 5. Phases: `STARTED` 1, `ENDED` 2. The outcome is
the `outcall` outcome, 0 to 10.

## signin.issuer

Emitted by the root after every open (an input of Front); consumed by `signin.fetch`, which folds it and starts a
fetch. Crosses a border.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `host_bytes` | u16, 0..253 | tail part 1: the issuer's host |
| 2 | `reserved` | u8[6] | zero |

Tail: the host, at most 253 bytes.

## signin.keys_wanted

Emitted by `signin.check`; consumed by `signin.fetch`. Stays inside one subsystem.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `reason` | u8, 3..4 | 3 key id unknown, 4 no keys |
| 1 | `reserved` | u8[7] | zero |

No tail.

## signin.fetch_now

Emitted by Outside on a manual run of the key fetch; consumed by `signin.fetch`, which folds `asked`. Crosses a border.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `reason` | u8, 5..5 | manual |
| 1 | `reserved` | u8[7] | zero |

No tail.

## signin.fetch_status

Emitted by `signin.fetch` when a fetch starts and when it ends; consumed by `signin.fetch`, which folds `signin.pace`,
and routed Front to Outside for its status copy. Crosses a border.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `call` | u32 | the call number |
| 4 | `phase` | u8, 1..2 | 1 started, 2 ended |
| 5 | `reason` | u8, 1..5 | why the fetch started |
| 6 | `outcome` | u8, 0..10 | the `outcall` outcome (ended) |
| 7 | `keys` | u8, 0..4 | keys read |
| 8 | `skipped` | u8 | keys skipped (saturates at 255) |
| 9 | `dropped` | u8 | keys dropped (saturates at 255) |
| 10 | `http_status` | u16, 0..599 | status |
| 12 | `retry_after_s` | u32, 0..3,600 | capped `Retry-After` |

No tail.

## signin.keys_fetched

Emitted by `signin.fetch` on a successful fetch; consumed by `signin.check`, which folds `signin.keys` (replaced
whole). Stays inside one subsystem.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `issuer_bytes` | u16, 0..253 | tail part 1: the issuer host |
| 2 | `reserved` | u16 | zero |
| 4 | `keys_bytes` | u32, 0..2,624 | tail part 2: the keys |

Tail: the issuer host, then the keys, at most 2,877 bytes. The keys are whole `keyset_key_t` records, at most 4; the
layout check only compares the parts with the tail, so `signin.check` refuses a keys part that is not a multiple of
656 bytes, holds more than four records, or names an issuer other than the one `signin.issuer` set.

## signin.hold

A root setting (P767): posted by the root at settle when it differs from the pace; folded by `signin.fetch` into
`signin.pace` `hold_slots`. The socket driver lets at most that many requests wait for a keys fetch in flight; 0
turns the wait off.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `slots` | u8, 0..4 | requests that may wait at once (`SIGNIN_HOLD_SLOTS_MAX` 4, the driver's connections) |
| 1 | `reserved` | u8[7] | zero |

## State types

| Type | Bytes | Selector | Contents |
|---|---|---|---|
| `signin_store` | 2,904 | `signin.keys` | `issuer_bytes` u16 at 0, `age_known` u8 at 2 (1 once a fetch is taken, 0 for keys of unknown age), `reserved` u8[1] at 3, `age_s` u32 at 4 (seconds since the fetch, counted by ticks, saturating), `issuer` char[253] at 8, `issuer_pad` u8[3] at 261, `store` (`keyset_store_t`, 2,640) at 264 |
| `signin_limiter` | 24 | `signin.limiter` | `window_left_s`, `lines`, `suppressed` (u32) at 0, 4, 8; `fresh` u8 at 12; `reserved` u8[3] at 13; `wake_s` u32 at 16 (P751); `wake_reserved` u32 at 20: the access log limiter of `signin.check` (10 lines per 60 s window counted by ticks) |
| `signin_pace` | 328 | `signin.pace` | ages `start_age_s`, `ok_age_s`, `failure_age_s` (u32 seconds, counted by ticks) at 0, 4, 8; `wake_s` (u32) at 12 (P751); the marks `start_fresh`, `ok_fresh`, `failure_fresh` (u8) at 16, 17, 18 (an age set since the last tick: the next tick clears the mark and leaves that age); `mark_reserved` u8[1] at 19; `start_s` (u32) at 20: the wall second of the step that opened the last fetch (0: unknown; P751, ruling CT3); `last_call`, `in_flight`, `fetches`, `failed_fetches`, `retry_after_s` (u32) at 24 to 40; `last_http_status`, `issuer_bytes` (u16) at 44, 46; `last_outcome`, `failures`, `asked`, `reason`, `n_keys`, `n_skipped` (u8) at 48 to 53; `hold_slots` u8 at 54 (P767: the folded `signin.hold`); `reserved` u8[1] at 55; `issuer` char[253] at 56; `issuer_pad` u8[3] at 309; `ok_s` (u32) at 312: the wall second of the step that closed the last good fetch (0: unknown; CT3); `ok_reserved` u8[4] at 316; `go_seq` u64 at 320: the sequence number of the `outcall.go` whose request is in flight, so that the fetch acts only on the answer to its own request (0: no request of its own in flight) |

`SIGNIN_KEYS_MAX_AGE_S` (86,400) is the age at which the edge stops trusting the keys. `signin.check` counts its key-age
wake to it, and `edgetoken_numbers_test` checks that it equals `EDGETOKEN_KEYS_MAX_AGE_S`.

A zeroed object is the empty state in all three: no issuer, no key, nothing in flight (no `go_seq`), nothing asked, no failure. The layout
of `signin_pace` is the catalog's choice (the plan fixes its size and its fields, not their order).
