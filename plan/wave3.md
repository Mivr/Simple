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
  | 12 | `uint8_t reserved2[4]` | zero |
  | 16 | `uint8_t subject[16]` | the record it concerns (invoice id, transaction id, …) |
  | 32 | `int64_t amount_cents` | an amount that matters, or 0 |
  | 40 | `char title[32]` | short English title, UTF-8, zero padded |

- A raising reactor emits `NOTIFY_RAISE` only while handling a command or signal of its own (rule 2 of wave 2:
  usually `CLUB_TICK`), and lists it in its emits. It first asks `notify_raised(slice, kind, subject)` and does not
  raise again what was ever raised.
- `notify`'s reactor consumes `NOTIFY_RAISE` and answers with a fact. One notification per `(kind, subject)`, ever:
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
| bank | [wave3/bank.md](wave3/bank.md) | to be fixed by the designer | `banktool` |
| viva adapter | [wave3/viva.md](wave3/viva.md) | `vivawire`, `vivasync` | - |
| invoices | [wave3/invoices.md](wave3/invoices.md) | to be fixed by the designer | `invtool` |
| invoice reader | [wave3/reader.md](wave3/reader.md) | outside `clubd` | - |

## 6. Outside facts the designers build on

- **Viva, readable today** with the merchant id and API key (Basic auth, host of the classic API): card sales by
  date window (at most 72 hours, no paging; an error answers HTTP 200 with `Success` false), wallet balances, and
  saved beneficiaries (bank account id, IBAN, beneficiary name, friendly name, archived flag).
- **Viva tips:** `TipAmount` per sale, already inside `Amount`. Some terminals record no tip at all; there the tip
  exists only as the tip line on the fiscal receipt. Compare card totals including tips, and take the tip split from
  the receipts whenever Viva shows none.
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
