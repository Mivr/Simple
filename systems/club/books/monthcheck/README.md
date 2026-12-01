# monthcheck: the month-end checklist and its watch

No event types, no fold, no slice. Computes the checklist of a month from the `books` slices and the slices of the
modules they explain, the fingerprint figures of a close, and raises the month-end notifications on `CLUB_TICK`.
Nothing in `books` depends on it. The contract is `plan/wave4/close.md` sections 5.4 to 5.6.

## Checklist (`monthcheck_check`)

Each item 1..9 gets a state, its target day (the 3rd, 5th, 8th, 9th or 10th of the next month) and, while open or
not yet due, its first gap. An item whose slices are missing is `UNKNOWN`; every item of a month before the first
account's month is `BEFORE_BOOKS`; an open item before its target day is `NOT_YET`. `ready` needs the month open,
items 1..8 done or waived and the 8th of the next month; `changed` needs the month closed and the cash, invoice,
receipt or shift pay figure moved off the stored fingerprint.

| item | needs | first gap |
|---|---|---|
| statements | `monthend`, `bankbook` | no account active in the month (`NO_ACCOUNT`); else first account by id: gap day, balance break day, incomplete statement, statement without file, closed not zero |
| fiscal | `monthend`, `fiscal`, `sales` | no device active in the month (`NO_DEVICE`, receipts not compared); else first device: missing kind and source (`kind × 4 + source`), no scan, VAT not adding up, Z gap (the earlier last Z), printed against Z sum; then the first register kind whose reports differ from the receipts (largest difference) |
| invoices | `invoices`, `invoice_texts` | files `new` or `unreadable` found up to the 9th of the next month; else read invoices of the month with fields to check |
| bank_matched | `recon`, `bankbook`, `ledger` | no account active in the month (`NO_ACCOUNT`); else unmatched lines (count, absolute euro sum, first line); else unbalanced matches (count, first match) |
| cash | `recon`, `bankbook`, `ledger` | no count on or after the month's last night; else unmatched cash taken out (count, sum, first entry) |
| shifts | `monthend`, `fiscal`, `sales`, `shifts`, `calendar` | first night with receipts and nobody on shift; else shifts without fixed times (count, first night); else no shift with a person in the month (`NO_SHIFT`); else a device outside the mirror in use |
| 7, 8 | `monthend` | a live confirm mark |
| package_sent | `monthend` | a live confirm mark decided after the month's last close, while closed |

Items 1..6 take a waiver of the whole item; statements a waiver per account; fiscal a waiver per device or per
report kind of a device. A state reached only through a waiver is `WAIVED`; its gap is cleared. An item is never done
by absence: `NO_ACCOUNT`, `NO_DEVICE` and `NO_SHIFT` carry the month in `day` and keep the item open until something
is registered or the item is waived. The watch's unmatched rule ignores `bank_matched` open for `NO_ACCOUNT`.

## Figures (`monthcheck_figures`)

Needs every slice but `monthend` and `invoice_texts`. Bank net: euro value of the lines booked in the month, voided
lines left out. Cash net: live entries of the month's nights, in minus out. Invoices: euro gross of read invoices whose
tax event day (else issue day) is in the month, credit notes negative, proformas left out. Receipts: cash, card and
other of door and bar for the calendar month (S3). Fiscal: the payments total of each device's EUR report (the Z sum of
a device outside the mirror when held, else its printed report). Undocumented: allocations of reason `undocumented` of
the month's balanced matches; no other reason counts. Shift pay: pay of the shifts with a person on the month's nights.

## Watch (`monthcheck.watch`)

On `CLUB_TICK`, `today` is the local day of `now_utc` and `M` the month before. Rules in order: statements (from the
3rd), fiscal devices (from the 8th), unmatched money (from the 9th), month not closed (from the 11th), then each of
the three months from `M` back that is closed and changed. A subject already in `notify_raised` is skipped before
its check runs; the first failing one is raised and the tick ends. Months before the first account's month are
ignored by rules 1 to 4.

| kind | subject bytes | title |
|---|---|---|
| `STATEMENT_MISSING` | 0 account, 1..4 month (i32 LE) | `Statement <account> <YYYY-MM>` |
| `FISCAL_MISSING` | 0 device, 1..4 month | `Fiscal <device> <YYYY-MM>` |
| `UNMATCHED` | 0..3 month; amount = unmatched lines + cash taken out | `Unmatched money <YYYY-MM>` |
| `MONTH_OPEN` | 0..3 month | `Month <YYYY-MM> not closed` |
| `CLOSED_CHANGED` | 0..3 month, 4 close count | `Closed month <YYYY-MM> changed` |

`raised_utc` is the tick's `now_utc`; `night` is 0. The watch reads no clock.

## Decisions where the contract is silent

- `monthcheck_inputs_t` also holds `invoice_texts` (`INVOICES_TEXTS_SLICE`): `invoices_check_fields` needs it and
  returns 0 without it. The watch therefore reads eleven slices (`MONTHCHECK_READ_SLICES`).
- `monthcheck_item_t` (32): state, problem code (`monthcheck_code_t`), subject, day, count, amount, target day.
- `monthcheck_t` (304): nine items, the month, the first day it can be closed, `closed`, `ready`, `changed`.
- `MONTHCHECK_EURO_FROM_DAY` is 2026-02-01: earlier months are checked in leva and the receipts comparison, which
  counts EUR reports only, is skipped for them.
- A register kind with a waived device or waived report kind is not compared with the receipts.
- The watch's fiscal rule raises for a device whose own check fails; a register that only differs from the receipts
  keeps the item open without a notification.
- `NOTIFY_RAISE` carries no body, so labels stay out of the notifications; titles name ids only.
- Stack frames are at most 512 bytes: a night reads at most 4 calendar events and an event at most 12 shifts
  (`MONTHCHECK_EVENTS_PER_NIGHT`, `MONTHCHECK_SHIFTS_PER_EVENT`); shifts beyond them are not seen.

## Layout

`src/monthcheck_check.c` the checklist; `monthcheck_common.c` scope, marks, first month; `monthcheck_statements.c`,
`monthcheck_fiscal.c`, `monthcheck_money.c`, `monthcheck_shifts.c` and `monthcheck_event.c` the items;
`monthcheck_figures.c` figures and `changed`; `monthcheck_watch.c` the reactor; `monthcheck_module.c` the wiring.
Tests build their slices from facts through each module's fold with the `mcfx` fixture (`tests/mcfx*.c`); invoice
records are written into their slice directly. `tests/monthcheck_empty_test.c` proves no step is done by absence.
