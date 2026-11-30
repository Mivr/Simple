# payreq: payment requests a person pays in the Viva app, and the bank's notifications

The third state module of the `bank` subsystem. It keeps payment requests: a beneficiary IBAN, an amount, a due
day and the reason to type in the Viva app. **Nothing here moves money.** A request is a record; a person pays it
in the Viva app and marks it paid (later possibly a wallet transaction does). A request ends `PAID` or `CANCELLED`
and is never edited: a wrong one is cancelled and requested again. The module also owns the `bank.watch` reactor,
which raises the bank's two notifications through `NOTIFY_RAISE`. Pure: no allocation, no recursion, no I/O, no
clock. The contract is `plan/wave3/bank.md` section 6 on top of `plan/wave3.md` (sections 3 and 8, rulings 1, 3,
4) and `plan/wave2.md` sections 3 and 9.

Ids are counters born here, from 1, dense: request `r` is record `r - 1`. A **local day** is
`eutime_local_day(utc, CLUB_UTC_OFFSET_S)`; due and paid dates are local days within 10957..47481 (2000-01-01 to
2099-12-31). A request is **overdue** from the day after its due day.

## Event types

Version 1, rank 0. Commands `EV_EPHEMERAL`, facts `EV_DURABLE`.

| id | name | payload | bytes |
|---|---|---|---|
| 0x0C10 | `payreq.request` | `payreq_request_t` | 72 |
| 0x0C11 | `payreq.put_reason` | `textparts_part_t` | 72 |
| 0x0C12 | `payreq.mark_paid` | `payreq_paid_t` | 40 |
| 0x0C13 | `payreq.cancel` | `payreq_cancel_t` | 16 |
| 0x0C50 | `payreq.added` | `payreq_request_t` | 72 |
| 0x0C51 | `payreq.reason_set` | `textparts_part_t` | 72 |
| 0x0C52 | `payreq.payment_marked` | `payreq_paid_t` | 40 |
| 0x0C53 | `payreq.cancel_recorded` | `payreq_cancel_t` | 16 |
| 0x0C54 | `payreq.rejected` | `payreq_rejected_t` | 16 |

Little-endian, no implicit padding, pinned in `payreq.h` and `tests/payreq_layout_test.c`:

- `payreq_request_t`: `request` u32 at 0 (0 in the command, the new id in `added`), `requested_by` 4,
  `requested_utc` i64 8, `amount_cents` i32 16 (1..10,000,000), `due_day` 20, `reason_len` u16 24 (1..140),
  `iban_len` 26 (15..34), `reserved` 27, `iban[34]` 28 (upper-case letters and digits, ISO 13616 check, zero after
  `iban_len`), `reserved2[10]` 62.
- The reason travels as `textparts_part_t` parts: `owner` = `club_id_from_u32(request)`, `field` 1. At most 140
  bytes (the SEPA remittance limit; about 70 Cyrillic letters).
- `payreq_paid_t`: `request` 0, `marked_by` 4, `marked_utc` 8, `paid_day` 16, `paid_by` 20 (1 person, 2 wallet),
  `reserved[3]` 21, `txn[16]` 24 (zero for a person, the wallet transaction id for the wallet).
- `payreq_cancel_t`: `request` 0, `cancelled_by` 4, `cancelled_utc` 8.
- `payreq_rejected_t`: `request` 0 (0 for a new request or an unreadable owner), `command` u16 4, `reason` 6,
  `reserved[9]` 7.

## Reactor `payreq_react` (at most one fact)

Every fact copies `corr` and `mono_ms` of its command. A command whose row or version does not match, a fact, and
NULL arguments produce nothing. The first failing check emits one `payreq.rejected`.

| command | check, in order | reason |
|---|---|---|
| `request` | `request` not 0; `requested_by` 0; `reason_len` 0 or above 140; a reserved byte not 0 | `BAD_FIELD` 1 |
| `request` | `iban_len` outside 15..34; a byte after it not 0; `wallet_iban_ok` false | `BAD_IBAN` 2 |
| `request` | amount outside 1..10,000,000 | `BAD_AMOUNT` 3 |
| `request` | `requested_utc <= 0`; due day out of range or before the local day of `requested_utc` | `BAD_DATE` 4 |
| `request` | 2,048 requests held | `FULL` 7 |
| `put_reason` | owner not `club_id_from_u32` of an id; field not 1; `textparts_part_ok` false | `BAD_FIELD` 1 |
| `put_reason` | no such request | `UNKNOWN` 5 |
| `put_reason` | the reason is already complete | `TEXT_DONE` 9 |
| `put_reason` | `textparts_apply` refuses it, the text would pass `reason_len`, or it completes shorter | `TEXT_ORDER` 8 |
| `mark_paid` | `marked_by` 0; `paid_by` not 1 or 2; `txn` not zero for 1 or zero for 2; reserved not 0 | `BAD_FIELD` 1 |
| `mark_paid` | no such request | `UNKNOWN` 5 |
| `mark_paid` | status not `REQUESTED` | `NOT_REQUESTED` 6 |
| `mark_paid` | `marked_utc <= 0`; paid day out of range or after the local day of `marked_utc` | `BAD_DATE` 4 |
| `cancel` | `cancelled_by` 0 | `BAD_FIELD` 1 |
| `cancel` | no such request | `UNKNOWN` 5 |
| `cancel` | status not `REQUESTED` | `NOT_REQUESTED` 6 |
| `cancel` | `cancelled_utc <= 0` | `BAD_DATE` 4 |

Otherwise `payreq.added` (numbered `n_requests + 1`), `payreq.reason_set` (the part as received; part 0 restarts a
half-received reason), `payreq.payment_marked` or `payreq.cancel_recorded`, each with the payload as received.

## Folds

- `payreq_fold` on `PAYREQ_SLICE`: `added` writes record `request - 1` with status `REQUESTED` and sets
  `n_requests`; `payment_marked` sets status `PAID`, `paid_day`, `paid_by`, `txn`, `closed_by`, `closed_utc`;
  `cancel_recorded` sets `CANCELLED`, `closed_by`, `closed_utc`; `rejected` counts `n_rejected`. A fact for a
  missing record, a closed record, an `added` whose id is not `n_requests + 1`, or a malformed payload only counts
  `n_rejected`. A fact that is already applied (the same request, payment or cancel) changes nothing.
- `payreq_texts_fold` on `PAYREQ_TEXTS_SLICE`: `added` sets the text's `reason_len` and clears it; `reason_set`
  applies the part with `textparts_apply` into `reason` (capacity 140). A part that cannot be applied counts
  `n_refused`; the part just applied, given again, changes nothing.

Both folds are idempotent, and a replay of the facts into zero slices gives the same bytes.

## Slices

| slice | struct | bytes | capacity | full |
|---|---|---|---|---|
| `PAYREQ_SLICE` (46) | `records[2048]` of `payreq_record_t` (96) and 4 counters | 196,624 | 2,048 requests | `FULL` |
| `PAYREQ_TEXTS_SLICE` (47) | `texts[2048]` of `payreq_text_t` (148) | 303,112 | one reason per request | - |

## Watch `payreq_watch` (reactor `bank.watch`)

In `CLUB_TICK`; reads `PAYREQ_SLICE`, `CARDPAY_SLICE`, `SALES_SLICE`, `NOTIFY_SLICE`; emits `NOTIFY_RAISE`, at
most one per tick, with `corr` and `mono_ms` of the tick. Nothing when the tick's `now_utc` is not in
1..4,294,967,295. With `today` the local day and `tonight` the night of `now_utc`:

1. **Overdue request**: walking `payreq_next_overdue(payreq, today, r)` upwards from 0, the first request for which
   `notify_raised(PAYMENT_OVERDUE, club_id_from_u32(r))` is false is raised: kind 0x0C01, subsystem 0x0C, night 0,
   `raised_utc` = now, subject the request id, amount the request's amount, title `Payment <r> overdue`.
2. **Card gap**, only when no request was raised: for nights `tonight - 14` to `tonight - 1` ascending, the first
   with `cardpay_gap` true and `notify_raised(CARD_GAP, club_id_from_u32(N))` false is raised: kind 0x0C02, night
   N, subject the night, amount the gap, title `Card gap YYYY-MM-DD`.

`notify` keeps one notification per (kind, subject) for ever, so a request or night is raised once, also after it
was marked done. A gap found more than 14 nights back is not raised (it still shows in `get_card_income`).

## Selectors

| function | returns | bad input |
|---|---|---|
| `payreq_status(slice, request, paid_day)` | the status; `*paid_day` = the paid local day for `PAID`, else 0 | NULL, unknown: `PAYREQ_UNKNOWN` |
| `payreq_get(p, request)` | the record | NULL, unknown: NULL |
| `payreq_count(p)`, `payreq_full(p)` | `n_requests`, 2,048 held | NULL: 0, false |
| `payreq_list(p, status, skip, out, cap, matched)` | records of that status (0 = all), newest first, after `skip`; `*matched` counts all that match | NULL `p` or `out`: 0 |
| `payreq_next_overdue(p, today, after)` | the lowest id above `after` that is `REQUESTED` with `due_day < today`, else 0 | NULL: 0 |
| `payreq_reason(texts, request)`, `payreq_reason_complete(texts, request)` | the reason when complete (else empty), and whether it is | NULL: empty, false |

## Layout

`src/payreq_types.c` the type table and wiring; `src/payreq_check.c` field checks; `src/payreq_react.c` and
`src/payreq_react_reason.c` the reactor; `src/payreq_fold.c` and `src/payreq_texts.c` the folds and text
selectors; `src/payreq_select.c` the record selectors; `src/payreq_watch.c` the notifications. Tests in `tests/`,
with the fixture `prfx` (invented IBANs, people and dates); `payreq_watch_test` drives the watch with the real
notify reactor and fold, `payreq_hub_test` runs `sales`, `cardpay`, `alerts` and `payreq` through the real hub.
