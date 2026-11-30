# Wave 3: bank, invoices, notifications

*2026-11-30 · shared contracts for parallel tasks · orchestrator document*

Wave 2 made `clubd` the central system for the calendar, people, reservations, money, staff and the POS. Wave 3
adds the money that moves through the bank, the supplier invoices that explain it, and notifications that tell the
team when something needs a person.

[wave2.md](wave2.md) still binds every task: sections 2 (rules), 3 (events), 4 (kit), 7 (fixed interfaces),
8 (tools), 9 (tests) and the rulings of section 11. This file adds what wave 3 tasks share. Where it disagrees with
wave 2, this file wins. Each subsystem has its own contract file in [wave3/](wave3/).

Style correction since wave 2 was written: headers use include guards, never `#pragma`; no one- or two-letter
identifiers in new code.

## 1. Shape

```
                         ┌─ bank (pure) ◀── viva adapter (pure) ◀── Viva Wallet APIs
clubd ─ subsystems ──────┼─ invoices (pure) ◀──MCP tools── invoice reader (outside clubd)
                         └─ notify (pure) ◀── signals from any subsystem
invoice reader: mirrors the Drive folder with rclone, reads each new file (text layer or OCR), submits fields
```

- **bank** mirrors the Viva card payments (with tips) and the wallet's own transactions, compares card income per
  night with the fiscal receipts already mirrored from the POS, and keeps payment requests that a person approves
  in the Viva app.
- **invoices** holds one record per invoice file the reader found and what it read from it, and matches invoices to
  bank transactions.
- **notify** keeps notifications. Subsystems raise them; any person (or agent acting for one) can mark one done.
- **The invoice reader** is a separate program on a workstation. `clubd` never runs a model and never talks to Drive.
  The reader mirrors the folder with rclone, submits each new file (Drive id, path, checksum, times), reads it and
  submits the fields through tools. `clubd` deduplicates on the checksum.

## 2. Ids

| Subsystem | Type base | Slice base | Type budget |
|---|---|---|---|
| notify | `CLUB_BASE_NOTIFY = 0x0B00` | `CLUB_SLICE_NOTIFY = 40` | 10 |
| bank | `CLUB_BASE_BANK = 0x0C00` | `CLUB_SLICE_BANK = 44` | 24 |
| viva adapter | `CLUB_BASE_VIVA = 0x0D00` | `CLUB_SLICE_VIVA = 48` | 8 |
| invoices | `CLUB_BASE_INVOICES = 0x0E00` | `CLUB_SLICE_INVOICES = 52` | 24 |

The runtime holds at most 256 types (`HUB_MAX_TYPES`); about 150 are in use. A subsystem stays within its budget
or asks the lead. Adapter id: `CLUB_ADAPTER_VIVA = 4`. Slice base 56 and type base 0x1000 stay free.

## 3. Raising a notification

Any subsystem may raise a notification. It is the only cross-subsystem write in wave 3, and it goes through one
signal so that `notify` stays the only owner of its slice.

- `NOTIFY_RAISE` (`CLUB_BASE_NOTIFY + CLUB_SIGNALS_AT`) is a signal with this payload (72 bytes):

  | Offset | Field | Meaning |
  |---|---|---|
  | 0 | `uint16_t kind` | what happened; kinds are listed in `notify.h`, one range per subsystem |
  | 2 | `uint8_t subsystem` | the raising subsystem, by its type base high byte |
  | 3 | `uint8_t reserved[5]` | zero |
  | 8 | `int32_t night` | the night it concerns, or 0 |
  | 12 | `uint32_t raised_utc` | Unix seconds, taken from the `CLUB_TICK` (or command) being handled |
  | 16 | `uint8_t subject[16]` | the record it concerns (invoice id, transaction id, …) |
  | 32 | `int64_t amount_cents` | an amount that matters, or 0 |
  | 40 | `char title[32]` | short English title, UTF-8, zero padded |

- A raising reactor emits `NOTIFY_RAISE` only while handling a command or signal of its own (rule 2 of wave 2:
  usually `CLUB_TICK`), and lists it in its emits. It raises **at most one notification per input**; the rest wait
  for the next tick. `notify` keeps no clock: the time of a notification is `raised_utc`. It first asks `notify_raised(slice, kind, subject)` and does not
  raise again what was ever raised.
- `notify`'s reactor consumes `NOTIFY_RAISE` and answers with a fact, `NOTIFY_OPENED`, which carries no id: notify's
  fold numbers the notifications in log order (`n_records + 1`), so two raises answered in one input (bank and
  invoices on the same `CLUB_TICK`) get two ids. One notification per `(kind, subject)`, ever:
  a second raise of the same pair changes nothing, even after it was marked done. Marking done is final for the
  condition that raised it.
- `notify` decides nothing about the condition. The raising subsystem owns the rule (for example "an invoice with
  no bank transaction 7 days after its date").

## 4. The invoice reader's identity

The reader calls `clubd` as a person like any other caller: through the sign-in proxy with its own service
credential, which maps to one person record named for the reader. Every invoice it submits is attributed to that
person in `CLUB_CALLED`. It holds no rights a person does not have.

## 5. Subsystems

| Subsystem | Contract | State modules | Tool module |
|---|---|---|---|
| notify | [wave3/notify.md](wave3/notify.md) | `alerts` | `alerttool` |
| bank | [wave3/bank.md](wave3/bank.md) | `cardpay`, `wallet`, `payreq` | `banktool` |
| viva adapter | [wave3/viva.md](wave3/viva.md) | `vivawire`, `vivasync` | - |
| invoices | [wave3/invoices.md](wave3/invoices.md) | `invoices` | `invtool` |
| invoice reader | [wave3/reader.md](wave3/reader.md) | outside `clubd` | - |

## 6. Outside facts the designers build on

- **Viva, readable today** with the merchant id and API key (Basic auth, host of the classic API): card sales by
  date window (at most 72 hours, no paging; an error answers HTTP 200 with `Success` false), wallet balances, and
  saved beneficiaries (bank account id, IBAN, beneficiary name, friendly name, archived flag).
- **Tips are entered on the POS.** Since the end of November the tip is a line on the fiscal receipt and Viva
  receives the whole amount with `TipAmount` 0. Older sales may carry `TipAmount`, already inside `Amount`. Compare
  card totals including tips; the tip split comes from the receipts.
- **Viva, not readable yet:** the wallet's own transaction list (fees, payouts, transfers out). It needs credentials
  the owner has not issued. The adapter has the operation, configured off: `VIVA_ACCOUNT_*` keys absent means the
  sync never asks and the tools say "not available yet".
- **Viva has no "send and wait for approval in the app".** Its transfer API sends at once. Wave 3 never sends
  money.
- **Fiscal receipts cannot be issued from `clubd`.** A missing tip or sale is shown as the lines a person rings up
  on the bar till.
- **Invoices:** Bulgarian фактури, many scanned. Duplicates of one file sit in several folders; the reader
  deduplicates on the file checksum, and so does `clubd`.

## 7. Rulings

1. **Payments are made by a person in the Viva app.** `clubd` keeps payment requests (beneficiary, amount, reason,
   due date, the invoices it pays). A request ends as paid (marked by a person, or matched to a wallet transaction
   once those are readable) or cancelled. No tool and no adapter moves money.
2. **Card income per night** compares, for the bar night, the sum of completed Viva card sales (with tips) against
   the card payments of the fiscal receipts (with the tip line). Payments are matched one to one by amount and time
   where possible; the unmatched ones on the Viva side become suggested receipt lines.
3. **A notification is raised by the subsystem that owns the condition** (section 3). Wave 3 kinds:
   an invoice with no payment after its due date (or 14 days after its date when it has none), a payment request
   past its due date, a night whose Viva card total exceeds its fiscal card total by more than 1.00 euro once the
   night is final, and an adapter that has failed for 24 hours.
4. **An invoice paid in cash** is matched to a cash ledger entry, not to the bank. One invoice links to at most one
   payment request or one ledger entry; one payment request may pay several invoices of one beneficiary.
5. **Secrets:** the Viva keys live only in the credentials file (`VIVA_MERCHANT_ID`, `VIVA_API_KEY`, later
   `VIVA_ACCOUNT_CLIENT_ID`, `VIVA_ACCOUNT_CLIENT_SECRET`). An IBAN is not a secret but is personal data of a
   supplier: it lives in slices, never in this repository's fixtures (invent them).
6. **Notify lives in `systems/club/notify/alerts/alerts.h`** (module `alerts_module`); the fixed names are unchanged.
7. **Tick budget.** `RX_CASCADE_CAP` and `RX_EFFECTS_CAP` go from 16 to 32 (platform task T301-rx), because the tick
   already fans out to 12 events and wave 3 adds sync and raising reactors. Measured with every wave 3 module: the
   real `CLUB_TICK` weight is 18 (12 + `bank.watch` 2 + viva tick 2 + `invoices.unpaid` 2; viva raises on
   `CLUB_NET_DONE`, which weighs 12, not on the tick), `CLUB_SYNC_NOW` 10.
8. **Memory.** `APP_SLICE_BYTES` goes from 16 MiB to 32 MiB (in T302-registry), and the service memory limit
   rises to match (T302-deploy).
9. **Invoices:** a fourth way of being paid, `INVOICES_PAID_ELSEWHERE = 3` (a person says so), and "paid" printed on
   the document counts. No notification for an invoice that was already past due (or past its 14-day mark, when no
   due date is printed) before **its own** file arrived (the local day of that record's `seen_utc`, not of the first
   file ever), nor for one more than 60 days past due.

## 8. Fixed interfaces between wave 3 subsystems

Designed in parallel; these names are fixed. Each owner may add more.

**Notification kinds** (`notify.h`), the high byte is the raising subsystem's type base:

| Kind | Value | Raised by | Subject |
|---|---|---|---|
| `NOTIFY_KIND_PAYMENT_OVERDUE` | `0x0C01` | bank | payment request id (`club_id_from_u32`) |
| `NOTIFY_KIND_CARD_GAP` | `0x0C02` | bank | the night (`club_id_from_u32` of the night) |
| `NOTIFY_KIND_ADAPTER_FAILING` | `0x0D01` | viva sync | bytes 0–3 the adapter id, bytes 4–7 the night the failing streak began: `eutime_night(failing_since_utc)` (i32 little-endian) |
| `NOTIFY_KIND_INVOICE_UNPAID` | `0x0E01` | invoices | invoice id |

```c
bool notify_raised(const notify_slice_t *slice, uint16_t kind, const uint8_t subject[16]);
```

**Payment requests** (state module `payreq` in `systems/club/bank/payreq`). Ids are counters born in `clubd`, from 1.

```c
typedef enum { PAYREQ_UNKNOWN = 0, PAYREQ_REQUESTED = 1, PAYREQ_PAID = 2, PAYREQ_CANCELLED = 3 } payreq_status_t;
payreq_status_t payreq_status(const payreq_slice_t *slice, uint32_t request, int32_t *paid_day);
```

**Invoices** (state module `invoices` in `systems/club/invoices/invoices`). Ids are counters born in `clubd`, from 1.

```c
bool invoices_exists(const invoices_slice_t *slice, uint32_t invoice);
int64_t invoices_gross_cents(const invoices_slice_t *slice, uint32_t invoice);
core_str_t invoices_iban(const invoices_slice_t *slice, uint32_t invoice);
uint8_t invoices_pay_state(const invoices_slice_t *slice, const ledger_slice_t *ledger,
                           const invoices_requests_t *requests, uint32_t invoice);
size_t invoices_of_request(const invoices_slice_t *slice, uint32_t request, uint32_t *out, size_t cap);
```

Parameter names are not part of the ABI: the fixed `s` became `slice` (no one- or two-letter names), and
`payreq_status`'s last argument is `paid_day` (a local day). Ways of being paid (`invoices_paid_by_t`):
`INVOICES_PAID_BY_REQUEST = 1`, `INVOICES_PAID_BY_LEDGER = 2`, `INVOICES_PAID_ELSEWHERE = 3` (ruling 9).
`invoices_of_request` lists the invoices whose stored link names the request, also after it was cancelled.

- **Who owns the link.** `invoices` owns "invoice X is paid by Y", Y being a payment request, a cash ledger entry or
  a person's word (`INVOICES_PAID_BY_REQUEST = 1`, `INVOICES_PAID_BY_LEDGER = 2`, `INVOICES_PAID_ELSEWHERE = 3`).
  `banktool`'s `request_payment` takes invoice ids and **refuses before submitting anything** unless every invoice
  exists, is unpaid (`invoices_pay_state` = `INVOICES_PAY_UNPAID`; a link to a cancelled request is dead and
  ignored) and has an `invoices_iban` equal to the request's beneficiary IBAN; only then it submits the request to
  `payreq`, then one link command per invoice to `invoices` (bank.md 9.4, invoices.md 4.1). An invoice counts as
  paid when its request's `payreq_status` is `PAYREQ_PAID`, when it links to a cash entry that is not voided, when
  it is paid elsewhere, or when the document says so.
- **Fiscal side of card income.** `bank` reads the receipts through the selectors of `systems/club/money/sales`. If
  those do not give each receipt's card payment, tip line and time, the bank designer specifies the selector to add
  to `sales` in the bank contract; the lead assigns it.

## 9. Task list

The order of the review (`T300-review`, "Task order"), adjusted by the lead's decisions on it. A task starts when
the tasks it names are merged. Each task touches only its paths; the contract files and the stub headers are
already as section 8 and the subsystem files fix them (T300-fix).

| # | Task | Paths | After | What |
|---|---|---|---|---|
| 1 | T301-rx | `lib/rt/rx/**` | - | `RX_CASCADE_CAP` and `RX_EFFECTS_CAP` 16 → 32 (ruling 7) in `rx.h`, and the shape test that pins them |
| 2 | T300-fix | `plan/wave3.md`, `plan/wave3/*.md`, `systems/club/notify/**`, `systems/club/bank/**`, `systems/club/viva/**`, `systems/club/invoices/**` (headers and stubs only) | - | done: review blockers 2 to 4, ruling 9, the tick budget texts, one registry task, argument errors, names |
| 3 | T300-sales | `systems/club/money/sales/**` | - | changes S1 and S2 of [wave3/bank.md](wave3/bank.md) section 8 |
| 4 | T300-alerts | `systems/club/notify/alerts/**` | 2 | [wave3/notify.md](wave3/notify.md) section 4 |
| 5a | T301-cardpay | `systems/club/bank/cardpay/**` | 3 | bank.md section 4 |
| 5b | T301-wallet | `systems/club/bank/wallet/**` | 2 | bank.md section 5 |
| 6 | T301-payreq | `systems/club/bank/payreq/**` | 4, 5a, 5b | bank.md section 6, the watch reactor included |
| 7 | T300-invoices-state | `systems/club/invoices/invoices/**` | 4, 6 | [wave3/invoices.md](wave3/invoices.md) section 4 |
| 8a | T300-alerttool | `systems/club/notify/alerttool/**` | 4 | notify.md section 6 |
| 8b | T300-invtool | `systems/club/invoices/invtool/**` | 7 | invoices.md section 5 |
| 8c | T301-banktool | `systems/club/bank/banktool/**` | 5a, 5b, 6, 7 | bank.md section 9 |
| 9a | T301-vivawire | `systems/club/viva/vivawire/**` | 5a, 5b | [wave3/viva.md](wave3/viva.md) sections 4 to 8 |
| 9b | T301-vivasync | `systems/club/viva/vivasync/**` | 4, 5a, 5b, 9a | viva.md sections 5, 9, 11, 12 |
| 9c | T301-vivajoint | `systems/club/viva/joint/**` | 9a, 9b | viva.md section 13, the end-to-end test |
| 10 | T302-registry | `systems/club/root/app/**`, `tools/mcp-conformance.sh` | 1, 4 to 9 | below |
| 11 | T302-deploy (private) | the private repository | 10 | the `VIVA_*` keys, the service memory limit (ruling 8), the reader's service credential and person (section 4); then the lead runs the viva live checklist (viva.md section 15) |
| 12 | T300-reader (private) | the private repository | 10, 11 | [wave3/reader.md](wave3/reader.md) |

**T302-registry**, the one registry task of wave 3 (it replaces the registry tasks the subsystem files named):

- `src/registry.c` and `BUCK`: append, at the end and in this order (wave2 ruling 18), the modules
  `alerts_module`, `cardpay_module`, `wallet_module`, `payreq_module`, `vivasync_module`, `invoices_module`; the
  toolsets `alerttool_toolset`, `banktool_toolset`, `invtool_toolset`; and last the adapter `viva_adapter` (4 of
  `APP_ADAPTERS_MAX` 4; `synctool` lists it from the registry).
- `app.h`: `APP_TOOLS_MAX` 64 → 96 (54 tools today + 17 = 71), `APP_SLICE_BYTES` 16 MiB → 32 MiB (33,554,432;
  ruling 8), `APP_CREDENTIALS_KEYS` 32 → 48 (25 keys today + 6 `VIVA_*`); `src/credentials.c`: the refusal text
  "more than 48 keys".
- `src/open.c`: the server instructions name the notifications, bank and invoices tools.
- Tests: `REGISTERED_TOOLS` 71 in `tests/app_write_test.c`, the credentials key limit in
  `tests/app_credentials_test.c`, and every root test that pins the registry, the counts or the instructions; one
  test that opens the full registry through `hub_open` (`HUB_OK`; `CLUB_TICK` weight 18 within 32).
- `tools/mcp-conformance.sh`: the header comment (71 tools in 12 toolsets), `TOOLS` in registry order and
  `TOOLSETS` 12.

## 10. Service identity

Section 4 says the invoice reader calls `clubd` through the sign-in proxy with its own service credential. In
`enforce` mode the proxy forwards, for a Cloudflare Access service token, a signed token with `common_name` (the
service token's client id), an empty `sub`, `type` `app` and no `email`. Two phases make that a caller.

**Phase 1 (T302-service, done): `systems/club/access/tokencheck`.** Every check before the identity is unchanged.
Then, with `email` present, today's check byte for byte (`common_name` is never read: a token with both is the
person, and a refused email is never rescued by a client id). With `email` absent, `common_name` must be 1 to 128
bytes of 0x21..0x7E; then `TOKENCHECK_OK` with `out->identity == TOKENCHECK_IDENTITY_SERVICE`,
`out->client_id`/`client_id_len` (NUL-terminated, at most 128) and `out->email` empty. Neither, or a bad
`common_name`: `TOKENCHECK_E_EMAIL` as before (class `TOKENCHECK_NO_EMAIL`, "no usable identity"; no new verdict).
On `OK` with an email, `out->identity == TOKENCHECK_IDENTITY_EMAIL`; on every other verdict
`TOKENCHECK_IDENTITY_NONE`. `tokencheck_result_t` grows from 408 to 536 bytes. Until phase 2 the app sees a service
token as `PASS` with an empty email and refuses it with "no usable email address", as it did before (its access
log line says `verdict=ok ... email=yes` until rule 6 below).

**Phase 2 (T302-service, done after T302-registry; paths `systems/club/root/app/**` only).**
Constants (in `src/access.c` and `src/caller.c`, or one shared `static const` in `src/internal.h`):

| Name | Value |
|---|---|
| credentials key | `ACCESS_READER_CLIENT_ID` |
| reader email | `invoice-reader@service.invalid` (`.invalid` is reserved, RFC 2606: no person can own it) |
| reader name | `Invoice reader` |
| refusal, other service token | `Refused: this service token is not allowed here.` |
| refusal, reserved email | `Refused: this sign-in email is reserved for a service.` |
| problem text | `ACCESS_READER_CLIENT_ID must be 1 to 128 printable ASCII characters` |

Rules:

1. Configuration (`src/access.c` `configure`, after the audience): `ACCESS_READER_CLIENT_ID` is optional. Absent: no
   service token is ever a caller. Present: 1 to 128 bytes of 0x21..0x7E, else `APP_E_ACCESS` with the new
   `APP_ACCESS_BAD_READER`, appended after `APP_ACCESS_NOT_REGISTERED` in `app.h` (values of the others unchanged),
   text in `src/accesslog.c`'s problem table. Copied into `app_t` at open (`char
   access_reader_[TOKENCHECK_CLIENT_ID_BYTES]`, `size_t access_reader_len_`), like the issuer and audience, so
   `app_forget_credentials` does not change it; `app_access_reset` clears it.
2. Enforce, `PASS` (`src/access.c`, `take_checked_email` becomes `take_checked_identity`), by `result_.identity`:
   - `TOKENCHECK_IDENTITY_EMAIL`: as today, except an email equal to the reader email (ASCII case-insensitive,
     compared in `src/access.c`: `people_email_equal` is internal to `people`) is refused with the reserved-email text and no caller.
   - `TOKENCHECK_IDENTITY_SERVICE`: a reader is configured and `client_id_len == access_reader_len_` and the bytes are
     equal: the caller's email is the reader email (`email_`, `n_email_`, `has_email_`) and the new `bool
     caller_is_reader_` is set (cleared with `has_email_` in `app_check_caller`). Any other client id, or none
     configured: the other-service-token text and no caller.
   - anything else: the no-usable-email text, as today.
3. Person (`src/caller.c` `add_caller`): unchanged lookup by email; when the reader is not yet in the people list it
   is added with `people_make_add(&command, reader email, reader name)` instead of the local part. An existing person
   with that email is the reader whatever its current name. It is an ordinary person: same `admit`, same rights, the
   same `PEOPLE_CAP` refusal.
4. `CLUB_CALLED`: no change. `app_admit` sets `call_.person` to the reader's person id and `src/write.c`
   `queue_called` records it as for any person; every write of the reader's calls is attributed to "Invoice reader".
5. Log mode: unchanged (`app_take_unchecked_email` reads only `email`, so a service token is never a caller there).
6. Access log line (`src/accesslog.c` `app_access_log_request`): ` email=yes` only when the verdict is `ok` and the
   identity is email; ` email=no service=yes` when `ok` with a service identity; ` email=no` otherwise. Never the
   client id, the configured value or the reader email.
7. `README.md` of the app: the credentials table row, the memory table (`tokencheck_result_t` 536), the access
   section and the test list.

Tests (phase 2): `tests/accessfx.c`, `tests/accessfx.h` recopy the two key documents (base64url of `tkfx_n_k2048`
and `tkfx_n_k4096` from `systems/club/access/tokencheck/tests/tk_moduli.c`) and the five tokens from the regenerated
tokencheck fixture (`ok_2048`, `ok_4096`, `forged_attacker`, `alg_none`, `email_missing`: its keys
changed in phase 1, so the old copies no longer match it), and add `ok_service` (client id
`4c3b2a19f8e7d6c5b4a3928170f6e5d4.access`), `ok_service_128` (another client id) and `ok_both`, plus a key document
and a token with the email `Invoice-Reader@service.invalid` signed by one throw-away key of the app's own (the
tokencheck fixture has no such token); `tests/accessrun.c` `fxa_open_with` (extra credential lines). Cases, all in the new
`tests/app_access_reader_test.c`: the configured client id writes and the `CLUB_CALLED` record names the person
"Invoice reader" with the reader email, a second call reuses it; `ok_service_128` and a reader not configured give
the other-service-token text with no write; `ok_both` is Ana; an email token carrying the reader email gets the
reserved-email text; the three line forms with no client id or reader email in any line; the key at open (1, 128
and punctuation open; 129 bytes, a space, a tab, DEL, UTF-8: `APP_ACCESS_BAD_READER`; empty is refused by the
credentials parser). The existing access tests are unchanged.
