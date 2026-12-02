# signin library catalog

The `signin` library catalog (`EV_SCOPE_LIBRARY`): the events of fetching the sign-in keys of an identity issuer, and
the two state types of the key fetch and the key store. It defines no kind numbers; a subsystem catalog that lists an
entry gives it a kind. Every entry is external and consumed. The fixed parts and tails below are the structs of
`signin_catalog.h`. No entry holds a time: a fetch started and ended at its `signin.fetch_status` records' head times,
and the keys were fetched at the head time of `signin.keys_fetched`. The key records of `signin.keys_fetched` are the
656-byte `keyset_key_t` of `lib/fmt/keyset`, not copied here.

All five entries of `plan/wave5/host.md` section 3.7.

| Index | Entry | Fixed part | Tail (most) |
|---|---|---|---|
| 0 | `signin.issuer` | 8 bytes | text, 253 |
| 1 | `signin.keys_wanted` | 8 bytes | none |
| 2 | `signin.fetch_now` | 8 bytes | none |
| 3 | `signin.fetch_status` | 16 bytes | none |
| 4 | `signin.keys_fetched` | 8 bytes | text, 2,877 |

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

## State types

| Type | Bytes | Selector | Contents |
|---|---|---|---|
| `signin_store` | 2,904 | `signin.keys` | `issuer_bytes` u16 at 0, `reserved` u8[6] at 2, `issuer` char[253] at 8, `issuer_pad` u8[3] at 261, `store` (`keyset_store_t`, 2,640) at 264 |
| `signin_pace` | 328 | `signin.pace` | times `started_utc`, `last_ok_utc`, `last_failure_utc` (i64, from heads) at 0, 8, 16; `last_call`, `in_flight`, `fetches`, `failed_fetches`, `retry_after_s` (u32) at 24 to 40; `last_http_status`, `issuer_bytes` (u16) at 44, 46; `last_outcome`, `failures`, `asked`, `reason`, `n_keys`, `n_skipped` (u8) at 48 to 53; `reserved` u8[2] at 54; `issuer` char[253] at 56; `issuer_pad` u8[11] at 309; `go_seq` u64 at 320: the sequence number of the `outcall.go` whose request is in flight, so that the fetch acts only on the answer to its own request (0: no request of its own in flight) |

A zeroed object is the empty state in both: no issuer, no key, nothing in flight (no `go_seq`), nothing asked, no failure. The layout
of `signin_pace` is the catalog's choice (the plan fixes its size and its fields, not their order).
