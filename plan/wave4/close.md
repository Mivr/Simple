# Wave 4 contract: `books` part 2 (`fiscal`, `monthend`, `closetool`) and the `sales` change

*2026-12-01 · T400-design · binds `systems/club/books/fiscal`, `systems/club/books/monthend`,
`systems/club/books/closetool`, `systems/club/money/sales` (S3, S4), T402-registry and the papers reader and pack
program where they call these tools*

[wave4.md](../wave4.md) and [books.md](books.md) section 2 (words) bind this file. Every example value is invented.

## 1. Purpose and scope

`fiscal` keeps the fiscal devices (vendor, which register each serves, when it was in use, whether `clubd` mirrors
its receipts) and the figures of their two monthly reports, and checks them: against the receipts `clubd` mirrors
for a device whose receipts come through the POS, and against the device's own daily Z reports for a device outside
the mirror. `monthend` keeps what people state about a
month (confirmations, waivers), the close and reopen of a month with a fingerprint of its figures, and the class of
each supplier for the P&L; its watch raises the month-end notifications. `closetool` shows the checklist, takes the
fiscal figures, computes both P&L views, exports the package parts and closes the month.

Out of scope: printing a fiscal report (people do); reading one (the papers reader reads scans, the journal month
summary reads stored journals, wave4.md 12); talking to the devices or to the POS; storing the P&L (it is computed); sending the package (a person does); refusing changes in modules outside
`books` for a closed month (wave4 ruling 5).

## 2. Platform helpers (task T401-eutime)

Added to `lib/fmt/eutime/eutime.h` (pure, no system strings), each with tests over 2000..2099, leap years and month
ends:

```c
int32_t eutime_month_first(int32_t day);
int32_t eutime_month_next(int32_t month_first);
int32_t eutime_month_days(int32_t month_first);
int32_t eutime_weekday(int32_t day);
int32_t eutime_week_monday(int32_t day);
bool eutime_month_from_text(core_str_t text, int32_t *month_first);
size_t eutime_month_to_text(int32_t month_first, char *out, size_t cap);
```

`eutime_weekday`: 0 Monday .. 6 Sunday. `eutime_month_from_text`: exactly `YYYY-MM`, 2000-01..2099-12. A day outside
10957..47481 gives 0 (and false, and 0 bytes).

## 3. Change to `sales` (task T400-sales): S3 and S4

The fiscal devices close a Z report per calendar day (Н-18 art. 39(1)); bar nights run noon to noon. The month's
fiscal figures need the receipts split at local midnight, per register; the staffing rule needs receipts per hour.
The kept window (4,096 receipts) is too short for both, so `sales` folds them per night.

- **S3.** `sales_night_t` gains, at offset 96, `sales_split_t split[2][2]` (index `[register: 0 door, 1 bar][part:
  0 completed on the night's start day, 1 completed after local midnight]`), each 40 bytes: `cash_cents`,
  `card_cents`, `other_cents`, `tip_cents` (net of refunds, as the night's own totals), `refund_cents` (the sum of the
  refund receipts' totals, positive). Part = 1 when `eutime_local_day(complete_utc) > night`.
- **S4.** Then, at offset 256, `sales_hour_t hours[2][24]` (8 bytes: `receipts` u16, `reserved` u16, `cents` i32),
  hour `h = (complete_utc - eutime_night_start_utc(night)) / 3600` clamped to 0..23 (hour 0 is 12:00–13:00 local;
  a night with a clock change keeps 24 buckets). `receipts` counts complete sale receipts, saturating; `cents` adds
  sales and subtracts refunds.
- `sales_night_t` is 640 bytes; the slice is 819,232 bytes (`kept` at 655,360, `taken_up_to_utc` at 819,200).
- The fold withdraws a kept receipt's old contribution and adds the new one exactly as for the existing night
  totals; only complete receipts of register door or bar with `complete_utc > 0` contribute; an evicted receipt
  keeps its contribution. Replay of the stored `sales.receipt_set` facts (they always carried `complete_utc`) fills
  both for the whole history.
- New selectors:

  ```c
  typedef struct { int64_t cash_cents, card_cents, other_cents, tip_cents, refund_cents; uint32_t nights; uint32_t reserved; } sales_month_t;
  bool sales_month_register(const sales_slice_t *s, uint8_t reg, int32_t month_first, sales_month_t *out);
  bool sales_night_hours(const sales_slice_t *s, int32_t night, uint8_t reg, sales_hour_t out[24]);
  ```

  `sales_month_register` sums part 0 of the nights starting in the month and part 1 of the nights starting on the
  days from the month's first day − 1 to its last day − 1; `nights` counts the nights that had a record; false for
  NULL, a register other than door or bar, or a day that is not a month's first. `sales_night_hours` gives the
  night's 24 buckets (zero when the night has no record).
- Tests: the new layout pins; a receipt at 23:59:59 and one at 00:00:00 of the next day in the two parts; a
  correction moving a receipt across midnight; refunds; the month sum across a month boundary night; hour buckets at
  the clamp; a property test of S3 and S4 against the independent model of `sales_property_test`; replay.

## 4. `fiscal`

### 4.0 Devices, kinds and where each report comes from

The venue may run fiscal devices of two kinds side by side, and devices are added and retired during a month (the
inventory is private configuration):

| | **journal device** (serves every document over a LAN API; for example Datecs, BlueCash Fiscal Service API) | **print-only device** (a POS till whose receipts the POS mirror brings into `sales`) |
|---|---|---|
| receipts in `sales` | **no** (`FISCAL_MIRROR_NONE`) | yes, through the POS register `pos_register` (`FISCAL_MIRROR_POS`) |
| payments report (cash, card, other) | **automatic**, source `ZSUM`: the sum of the month's daily Z reports, read from the journals a collector outside `clubd` already stored with GET requests only (wave4.md 5, 12) | **scan**, source `PRINTED`: what the device prints for the month, read by the papers reader |
| VAT report (groups, rates, VAT) | **automatic**, source `ZSUM`, from the same Z journals; a periodic report a person prints on the device lands in its journal and enters as `PRINTED` with no scan | **scan**, source `PRINTED`: the periodic fiscal-memory report for the month |
| checked against | its own `ZSUM` (a `PRINTED` report must agree with it), and Z numbers that continue from the latest earlier month with Z reports | the receipts `clubd` mirrors (S3), per register kind |

No proven code reads a print-only device's report automatically: the POS client API has no report method and no
protocol client for those tills exists (wave4.md 13). `fiscal` does not care how a report entered; `source` says
which kind of figure it is.

A month's `ZSUM` counts the Z reports **dated** in the month. The fiscal memory dates a Z on the day it is printed: a
night's evening part is closed at 23:59:59 and its after-midnight part by the next day's Z, exactly as a periodic
report by date range counts them.

### 4.1 Event types and payloads

| id | name | kind | payload (bytes) | emitted by | consumed by |
|---|---|---|---|---|---|
| 0x1020 | `fiscal.put_device` | command | `fiscal_device_t` (72) | `closetool` | `fiscal_react` |
| 0x1021 | `fiscal.put_report` | command | `fiscal_report_t` (72) | `closetool` | `fiscal_react` |
| 0x1060 | `fiscal.device_set` | fact | `fiscal_device_t` | `fiscal_react` | `fiscal_fold` |
| 0x1061 | `fiscal.report_set` | fact | `fiscal_report_t` | `fiscal_react` | `fiscal_fold` |
| 0x1062 | `fiscal.rejected` | fact | `fiscal_rejected_t` (16) | `fiscal_react` | `fiscal_fold` |

**`fiscal_device_t`** (72): `device` u8 @0 (0 adds; the new id 1..8 in the fact), `register_kind` u8 @1
(`SALES_REG_DOOR` 1, `SALES_REG_BAR` 2, `SALES_REG_OTHER` 3), `pos_register` u16 @2 (the POS register number; 0 for
a device outside the mirror), `from_day` i32 @4 (first day in use), `to_day` i32 @8 (0 = still in use), `serial_len`
u8 @12 (1..16), `memory_len` u8 @13 (0..16), `label_len` u8 @14 (1..16), `vendor` u8 @15 (`FISCAL_VENDOR_DATECS` 1,
`FISCAL_VENDOR_DAISY` 2, `FISCAL_VENDOR_OTHER` 3), `serial` u8[16] @16 (the device serial, `A-Z0-9`), `memory` u8[16]
@32 (the fiscal memory number, `A-Z0-9`), `label` u8[16] @48 (as an account label, books.md 4.1), `mirror` u8 @64
(`FISCAL_MIRROR_POS` 1 = its receipts reach `sales` through `pos_register`; `FISCAL_MIRROR_NONE` 2 = they do not),
`reserved` u8[7] @65.

**`fiscal_report_t`** (72): `device` u8 @0, `kind` u8 @1 (`FISCAL_REPORT_PAYMENTS` 1, `FISCAL_REPORT_VAT` 2),
`currency` u16 @2 (978; 975 for a month printed in leva), `month_day` i32 @4 (the month's first day), `file` u32 @8
(the `invoices` record of the scan; 0 none, and always 0 for `ZSUM`), `first_z` u32 @12, `last_z` u32 @16 (the Z
numbers of the period; 0 when the report does not print them; required for `ZSUM` unless `z_count` is 0), `flags` u8
@20 (`FISCAL_FLAG_CHECKED` 1 = a person confirmed the figures, `FISCAL_FLAG_OTHER_GROUPS` 2 = the report shows
turnover in groups Д to З), `review` u8 @21 (bit per amount the reader flags for a check, bits 0..4), `source` u8 @22
(`FISCAL_SOURCE_PRINTED` 1 = a report the device printed, read from a scan or from its journal; `FISCAL_SOURCE_ZSUM`
2 = the sum of the month's daily Z reports), `z_count` u8 @23 (the Z reports summed or printed; 0 = none that
month), `amounts` i64[5] @24, `rates` u16[4] @64 (the VAT rate of groups А, Б, В, Г as the report prints it, in
hundredths of a percent: 2000 = 20 %; all 0 for a payments report):

| index | `PAYMENTS` | `VAT` |
|---|---|---|
| 0 | cash | turnover group А |
| 1 | card | turnover group Б |
| 2 | other payment types (vouchers, bank) | turnover group В |
| 3 | total | turnover group Г |
| 4 | storno total | VAT of all groups |

The VAT of each group is computed from its turnover and printed rate (turnover × rate ÷ (10,000 + rate), rounded half
up); `fiscal_compare` checks that the groups' VAT adds up to index 4. A device may print a rate for a group it
never uses; `rates` keeps what is printed.

**`fiscal_rejected_t`** (16): `month_day` i32 @0, `command` u16 @4, `device` u8 @6, `kind` u8 @7, `reason` u8 @8,
`source` u8 @9, `reserved` u8[6] @10.

`fiscal_reject_t`: 1 `BAD_FIELD`, 2 `BAD_DATE`, 3 `BAD_AMOUNT` (an amount above 10,000,000,000 cents in size), 4
`UNKNOWN`, 5 `NOT_ACTIVE`, 6 `CLOSED`, 7 `FIXED` (a device's serial, memory number, vendor, mirror or register kind
changed), 8 `PERSON_DECIDED` (a report without `CHECKED` for a key a person already checked), 9 `FULL` (8 devices,
1,024 reports).

### 4.2 Reactor `fiscal_react` (reads `FISCAL_SLICE`, `MONTHEND_SLICE`; at most 1 fact)

**`put_device`**: `BAD_FIELD` (register kind 1..3, vendor 1..3, mirror 1..2, `pos_register` 0 exactly when mirror is
`NONE`, mirror `POS` only for register kind door or bar, lengths, bytes outside their sets, reserved); `BAD_DATE`
(from out of range, `to_day` not 0 and before `from_day`); `UNKNOWN` (an id not held); `FIXED`; another device with
the same serial whose days overlap: `BAD_FIELD` (a device moved to another register is added again from the first
day of a month, with `to_day` set on its old record to the day before); equal: nothing; `FULL`; else
`fiscal.device_set` (a new id `n_devices + 1`).

**`put_report`**: `BAD_FIELD` (`device` 0, kind 1..2, source 1..2, currency 0 or > 999, flags or review bits outside
their sets, a payments report with a rate not 0, a VAT report with rate А not 0 or any rate above 2500, `ZSUM` with
a file, `ZSUM` for a device whose mirror is `POS`, reserved); `UNKNOWN` (device); `BAD_DATE` (`month_day` not a
month's first day or out of range; `first_z > last_z`; `z_count` 0 with Z numbers, or more than `last_z − first_z +
1`); `BAD_AMOUNT`; `NOT_ACTIVE` (the device was not in use on any day of the month); `CLOSED`; a held report with the
key (device, kind, month, currency, source): equal: nothing; held `CHECKED` and the command without it:
`PERSON_DECIDED`; `FULL`; else `fiscal.report_set`.

### 4.3 Fold, slice, selectors

`fiscal_fold`: `device_set` writes record `device - 1` (a new id appends); `report_set` replaces the report of its key
or inserts it (ascending by month, device, kind, currency, source); `rejected` counts. Idempotent; replay gives the
same bytes.

`FISCAL_SLICE` (`CLUB_SLICE_BOOKS + 2` = 58), 74,320 bytes: `devices[8]` (576), `reports[1024]` of `fiscal_report_t`
(73,728), `n_devices`, `n_reports`, `n_rejected`, `reserved` (16). Five devices of mixed kinds take at most 14 reports a
month (2 sources × 2 kinds for a journal device, 2 kinds for a print-only one): at five devices, about six years.

| function | returns | bad input |
|---|---|---|
| `fiscal_device(slice, device)`, `fiscal_devices(slice, out, cap)`, `fiscal_device_by_serial(slice, serial, day)` | records | NULL / 0 |
| `fiscal_active(slice, device, month_day)` | in use on a day of the month | false |
| `fiscal_report(slice, device, kind, month_day, currency, source)` | the record or NULL | NULL |
| `fiscal_vat_ok(report)` | a VAT report's groups' VAT (from turnover and rate) adds up to index 4 within `FISCAL_TOLERANCE_CENTS` | false |
| `fiscal_expected(sales, register_kind, month_day, out)` | `fiscal_expected_t` from `sales_month_register` (3): cash, card, other, total, tips, refunds, and the expected VAT turnovers: А = tips, Б = total − tips, В = Г = 0 | false |
| `fiscal_device_check(fiscal, device, month_day, out)` | `fiscal_device_check_t` for one device and month: which (kind, source) reports are held, files present, `vat_ok`, for a `NONE` device the difference of `PRINTED` against `ZSUM` per figure (when both are held) and `z_gap` (the latest earlier month whose `ZSUM` of the device has `z_count` > 0 ends at a `last_z` whose successor is not this month's `first_z`; a month with `z_count` 0 has no gap of its own), `ok` | false |
| `fiscal_compare(fiscal, sales, register_kind, month_day, out)` | `fiscal_compare_t`: the EUR `PRINTED` reports of every `POS` device of that register kind active in the month summed, against `fiscal_expected`; per figure the difference; plus the `ZSUM` figures of every `NONE` device of that register kind (shown, not compared with receipts); `has_payments`, `has_vat`, `files_ok`, `other_groups`, `ok` (for the `POS` devices both kinds held with files and every difference at most `FISCAL_TOLERANCE_CENTS` 100, rate Б 2000, `vat_ok`; and `fiscal_device_check(...).ok` for each `NONE` device) | false |
| `fiscal_register_month(fiscal, sales, register_kind, month_day, out)` | the register's month for the P&L: `POS` devices' `PRINTED` figures (or the receipts where a report is missing, `from_receipts` set) plus `NONE` devices' `ZSUM` figures (or `PRINTED` where no `ZSUM` is held) | false |

`fiscal_device_check(...).ok`: a `NONE` device has both kinds as `ZSUM` (the `z_count` may be 0 for a month without
sales), `vat_ok`, no `z_gap`, and any `PRINTED` report agrees with its `ZSUM` within `FISCAL_TOLERANCE_CENTS`; a
`POS` device has both kinds as `PRINTED` with a file and `vat_ok`. The expected VAT split from receipts assumes the
tip line is the only group А item and no item is in В or Г (true of both menus today; `fiscal_compare` says
"assumed" in the tool). Months printed in leva are shown, not compared.

### 4.4 Wiring (`fiscal_module`)

Fold `fiscal_fold`, reactor `fiscal_react` (`in` the two commands, `reads` {`FISCAL_SLICE`, `MONTHEND_SLICE`}, emits
the three facts, `max_emit` 1, rank domain).

### 4.5 The journal month summary (outside `clubd`; task T404-datecs-month)

A command-line program, `fiscal-month`, kept where the journal collector and its tested parser live (private
configuration; it reuses that parser's Z and periodic report grammar). It **never talks to a device** and has no
network client: it reads the raw document files the collector already stored (one directory per device,
`YYYY/MM/receipt_NNNNNNN.json`, the wrapper JSON with the journal text), finds the daily Z reports and any periodic
fiscal-memory report dated in the month, and **always** writes, for each device and month,
`journal-<serial>-<YYYY-MM>.json` (invented example):

```json
{"serial":"XX000001","month":"2026-11","complete":true,"problems":[],
 "z_count":24,"first_z":201,"last_z":224,"z_missing":[],
 "zsum":{"payments":{"cash":"1520.40","card":"3310.20","other":"0.00","total":"4830.60","storno":"12.00"},
         "vat":{"turnover":{"A":"210.30","B":"4620.30","V":"0.00","G":"0.00"},"vat":"770.05",
                "rates":{"A":"0.00","B":"20.00","V":"20.00","G":"9.00"}}},
 "printed":null}
```

plus `journal-<serial>-<YYYY-MM>.txt`, the month's Z journals (and the periodic report's, when printed) in document
order, for the package. `printed` has the shape of `zsum.vat` with `document` (its journal number) when a periodic
report of exactly the month was printed. `z_missing` lists Z numbers between the first and last that are not on
disk. When `z_missing` is not empty or a Z's payments do not add up to its total, the file says `"complete":false`
with `problems` (for example `["z 212 missing", "z 219: payments 10.00 short of total"]`), the sums cover what was
found, and the program exits with status 2; the reader refuses an incomplete file and `monthend.status` shows the
device open with the first problem. It prints counts only, never amounts or journal text, to its log. Tests use the
anonymised fixtures next to the parser and invented journals.

The papers reader (wave4.md 12) picks the complete JSON files up, maps the serial to the device with
`monthend.devices`, and submits `monthend.submit_fiscal_report` with `source` `zsum` (and `printed` when present).
The pack program copies the `.txt` into `02-fiscal/`.

## 5. `monthend` (state, a leaf) and `monthcheck` (checklist and watch)

`monthend` holds only what people state and the close: marks, close and reopen, supplier classes. It reads its own
slice and depends on nothing else in `books`, so `bankbook`, `recon` and `fiscal` can call `monthend_month_closed`.
The checklist and the watch, which read every books slice, are the separate module `monthcheck` (5.4, 5.5).

### 5.1 Event types and payloads

| id | name | kind | payload (bytes) | emitted by | consumed by |
|---|---|---|---|---|---|
| 0x1030 | `monthend.mark` | command | `monthend_mark_t` (72) | `closetool` | `monthend_react` |
| 0x1031 | `monthend.close` | command | `monthend_close_t` (72) | `closetool` | `monthend_react` |
| 0x1032 | `monthend.reopen` | command | `monthend_reopen_t` (72) | `closetool` | `monthend_react` |
| 0x1033 | `monthend.put_class` | command | `monthend_class_t` (24) | `closetool` | `monthend_react` |
| 0x1070 | `monthend.marked` | fact | `monthend_mark_t` | `monthend_react` | `monthend_fold` |
| 0x1071 | `monthend.closed` | fact | `monthend_close_t` | `monthend_react` | `monthend_fold` |
| 0x1072 | `monthend.reopened` | fact | `monthend_reopen_t` | `monthend_react` | `monthend_fold` |
| 0x1073 | `monthend.class_set` | fact | `monthend_class_t` | `monthend_react` | `monthend_fold` |
| 0x1074 | `monthend.rejected` | fact | `monthend_rejected_t` (16) | `monthend_react` | `monthend_fold` |
| 0x0B80 | `NOTIFY_RAISE` (notify's) | signal | wave 3 section 3 | `monthcheck.watch` (5.5) | notify's reactor |

**`monthend_mark_t`** (72): `month_day` i32 @0, `item` u8 @4, `action` u8 @5 (`MONTHEND_CONFIRM` 1, `WAIVE` 2,
`WITHDRAW` 3), `subject` u8 @6 (a waiver of `STATEMENTS`: the account; of `FISCAL`: the device; 0 = the whole item),
`report` u8 @7 (a waiver of `FISCAL` for one device may name one report kind, 1 payments or 2 VAT; 0 = both), `person` u32 @8, `reserved2` u32 @12, `decided_utc` i64 @16, `note` u8[48] @24 (UTF-8, no control
byte, zero padded; 1..48 bytes required to waive, optional to confirm, empty to withdraw).

Items (`monthend_item_t`, tool word): 1 `statements`, 2 `fiscal`, 3 `invoices`, 4 `bank_matched`, 5 `cash`, 6
`shifts` (computed; may be waived), 7 `paper_invoices_scanned`, 8 `undocumented_reviewed` (confirmed by a person), 9
`package_sent` (confirmed by a person after closing).

**`monthend_figures_t`** (56): `bank_net_cents` (lines booked in the month), `cash_net_cents` (live cash entries of
the month's nights), `invoices_euro_cents` (gross of read invoices of the month), `receipts_cents` (door and bar, the
calendar month, S3), `fiscal_cents` (the EUR fiscal totals entered), `undocumented_cents` (allocations of reason
`undocumented` whose money is in the month), `shift_pay_cents` (pay of the shifts of the month's nights), all i64.

**`monthend_close_t`** (72): `month_day` i32 @0, `person` u32 @4, `decided_utc` i64 @8, `figures` @16.
**`monthend_reopen_t`** (72): `month_day` i32 @0, `person` u32 @4, `decided_utc` i64 @8, `note` u8[56] @16 (1..56
bytes, required). **`monthend_class_t`** (24): `eik` u8[13] @0 (9 or 13 ASCII digits passing `invoices_eik_valid`,
NUL padded), `class` u8 @13 (0 removes, 1..9), `reserved` u16 @14, `person` u32 @16, `reserved2` u32 @20.
**`monthend_rejected_t`** (16): `month_day` i32 @0, `command` u16 @4, `reason` u8 @6, `item` u8 @7, `reserved` u8[8]
@8.

Supplier classes (`monthend_class_name`): 1 `stock` (drinks, consumables), 2 `rent`, 3 `utilities`, 4 `security`, 5
`services` (accounting, cleaning, sound, repairs), 6 `marketing`, 7 `equipment`, 8 `fees`, 9 `other`.

`monthend_reject_t`: 1 `BAD_FIELD`, 2 `BAD_MONTH` (not a month's first day, out of range, or after the month of
`decided_utc`), 3 `UNKNOWN` (not emitted by the leaf reactor, which cannot read `bankbook` or `fiscal`: `closetool` refuses an
unknown account or device before submitting), 4 `CLOSED` (a mark other than `package_sent` on a
closed month), 5 `NOT_CLOSED` (reopen, or `package_sent`, of a month that is not closed), 6 `ALREADY` (close of a
closed month), 7 `TOO_EARLY` (close before the 8th of the next month by the local day of `decided_utc`), 8
`NOT_MARKED` (withdraw with no live mark), 9 `FULL` (240 months, 2,048 marks, 512 classes).

### 5.2 Reactor `monthend_react` (reads `MONTHEND_SLICE`; at most 1 fact)

- **`mark`**: `BAD_FIELD` (item 1..9; action 1..3; confirm only items 7..9; waive only items 1..6; `subject` only
  for a waiver of items 1 (1..16) and 2 (1..8); `report` 0..2 and only with a device subject of item 2; the note rules;
  `person` 0; `decided_utc <= 0`; reserved); `BAD_MONTH`; `CLOSED` / `NOT_CLOSED`; withdraw without a live mark of that (month, item, subject, report): `NOT_MARKED`; a live mark equal
  in action and note: nothing; `FULL`; else `monthend.marked`.
- **`close`**: `BAD_FIELD`; `BAD_MONTH`; `ALREADY`; `TOO_EARLY`; `FULL`; else `monthend.closed`. The reactor does
  not judge readiness (wave4 ruling 8): `closetool` refuses before submitting when the month is not ready, and puts
  the figures it computed into the command.
- **`reopen`**: `BAD_FIELD` (note empty or invalid UTF-8); `BAD_MONTH`; `NOT_CLOSED`; else `monthend.reopened`.
- **`put_class`**: `BAD_FIELD`; the same class held: nothing; `FULL`; else `monthend.class_set`.

### 5.3 Fold and slice

`monthend_fold`: `marked` replaces the live mark of its (month, item, subject, report) or appends (withdraw sets action 3,
which counts as no mark); `closed` creates or updates the month row (ascending): state closed, `closes` + 1, closer,
time and figures; `reopened`: state open, `reopens` + 1, who and when; `class_set` inserts or replaces by EIK
(ascending; class 0 kept as removed); `rejected` counts. Idempotent; replay gives the same bytes.

Selectors: `monthend_month_closed(slice, day)` (the month of `day` is closed; used by bankbook, recon, fiscal),
`monthend_month(slice, month_day)`, `monthend_mark(slice, month_day, item, subject, report)` (the live mark or NULL),
`monthend_class(slice, eik)` (0 none), `monthend_item_name`, `monthend_item_from_name`, `monthend_class_name`,
`monthend_class_from_name` (each `_from_name(name, out)` returns `bool`).

`MONTHEND_SLICE` (`CLUB_SLICE_BOOKS + 3` = 59), 182,800 bytes: `months[240]` of `monthend_month_t` (96: `month_day`,
`state` u8, `closes` u8, `reopens` u8, reserved u8, `closed_by`, `reopened_by`, `closed_utc` i64, `reopened_utc` i64,
`figures` (56), reserved to 96) = 23,040; `marks[2048]` of `monthend_mark_t` = 147,456; `classes[512]` of
`monthend_class_t` = 12,288; four u32 counters = 16. Twenty years of months; about ten marks a month.

### 5.4 The checklist: module `monthcheck` (`systems/club/books/monthcheck`)

`monthcheck` has no event types, no fold and no slice. It owns the checklist selectors and the watch, and depends on
`monthend`, `bankbook`, `recon`, `fiscal`, `ledger`, `invoices`, `sales`, `shifts` and `cal`; nothing in `books`
depends on it (`closetool` calls it). This split keeps the Buck graph acyclic: `bankbook`, `recon` and `fiscal` read
only the leaf `monthend` (wave4 ruling 13).

`monthcheck_inputs_t` holds const pointers to the slices `MONTHEND`, `BANKBOOK`, `RECON`, `FISCAL`, `LEDGER`,
`INVOICES`, `INVOICES_TEXTS` (for `invoices_check_fields`), `SALES`, `SHIFTS`, `CLUB_SLICE_CALENDAR` (a NULL one makes its items `unknown`). It does not read
`contracts` or `people`: labour findings are not part of the close (wave4 ruling 14).

```c
bool monthcheck_check(const monthcheck_inputs_t *in, int32_t month_day, int32_t today, monthcheck_t *out);
bool monthcheck_figures(const monthcheck_inputs_t *in, int32_t month_day, monthend_figures_t *out);
int32_t monthcheck_first_month(const monthcheck_inputs_t *in);
```

`monthcheck_t` (in the tool context, not on a stack: 9 items × 32 bytes + 16 = 304 bytes) holds, per item 1..9, a
state (`MONTHCHECK_DONE` 1, `WAIVED` 2, `OPEN` 3, `NOT_YET` 4 = before its target day and open, `UNKNOWN` 5,
`BEFORE_BOOKS` 6) and the first gap (`subject` u32, `day` i32, `count` u32, `amount_cents` i64, `code` u8 naming the
problem); plus `closed`, `ready` and `changed`. Codes (`monthcheck_code_t`): 0 `NONE`, 1 `STATEMENT_GAP`, 2
`BALANCE_BREAK`, 3 `STATEMENT_INCOMPLETE`, 4 `STATEMENT_NO_FILE`, 5 `CLOSED_NOT_ZERO`, 6 `REPORT_MISSING`, 7
`REPORT_NO_FILE`, 8 `VAT_NOT_ADDING_UP`, 9 `Z_GAP`, 10 `PRINTED_DIFFERS`, 11 `RECEIPTS_DIFFER`, 12 `FILES_WAITING`, 13
`FIELDS_TO_CHECK`, 14 `LINES_UNMATCHED`, 15 `MATCH_UNBALANCED`, 16 `NO_COUNT`, 17 `CASH_UNMATCHED`, 18
`NIGHT_UNSTAFFED`, 19 `TIMES_NOT_FIXED`, 20 `UNSEEN_NIGHTS`, 21 `NOT_CONFIRMED` (a person's item 7..9 without its
mark); the tool's texts are in 6.2. `monthcheck_first_month` is the month of the earliest `opened_day` of
any account (0 when there is none); every item of an earlier month is `BEFORE_BOOKS` and the watch ignores it. Rules,
for month M:

| item | done when | first gap reported |
|---|---|---|
| `statements` | every account active in M has `bankbook_coverage(...).ok` and not `closed_not_zero`, or a waiver for that account or the item | account, problem, day |
| `fiscal` | every device active in M has `fiscal_device_check(...).ok` (a mirrored device: both kinds printed with a file; a device outside the mirror: both kinds summed from its Z reports, no Z gap, any printed report agreeing), in EUR (or leva for a month before 2026-02), and `fiscal_compare(...).ok` for each register kind; or a waiver for the item, a device, or one report kind of a device | device, missing kind and source, Z gap, or the largest difference |
| `invoices` | no `invoices` record found up to the 9th of M+1 is `new` or `unreadable`, and no read invoice whose month is M has a field waiting for a check (`invoices_check_fields`) | count, first id |
| `bank_matched` | `recon_month_open_money` has no unmatched, not voided line and `recon_month_unbalanced(M)` is 0 (money matched `own_transfer` alone counts as matched: in transit) | count, sum, first line |
| `cash` | a cash count exists for a night on or after M's last day (`ledger_counts_between`), and every live cash entry taken out with a night in M is matched (`recon_cash_matched`; corrections by `count_difference`) | count, sum, first entry |
| `shifts` | every night of M with mirrored receipts has at least one shift with a person, and every shift of M's nights has its times fixed (`SHIFTS_ROW_TIMES_FIXED`); **and** no fiscal device outside the mirror was active in M, because nights whose sales were rung only there are invisible: in such a month the item stays `OPEN` with code `UNSEEN_NIGHTS` until a person waives it ("nights of the unmirrored devices checked") | night, shift, or `UNSEEN_NIGHTS` |
| `paper_invoices_scanned`, `undocumented_reviewed` | a live confirm mark | - |
| `package_sent` | a live confirm mark decided after the month's last close (`decided_utc > closed_utc`; only after closing) | - |

`ready` = not closed, items 1..8 done or waived, and `today >= eutime_month_next(M) + 7` (the 8th). `changed` =
closed and `monthcheck_figures` differs from the stored figures in `cash_net_cents`, `invoices_euro_cents`,
`receipts_cents` or `shift_pay_cents` (the books' own figures cannot change while closed). Target days (constants,
wave4 question 12): statements 3, invoices and paper 5, shifts 5, fiscal 8, matching and cash 9, undocumented 9,
close 10, all of M+1.

### 5.5 The watch `monthcheck.watch` (notifications)

Reactor `monthcheck.watch`, rank domain, `in` {`CLUB_TICK`}, `reads` the ten slices of `monthcheck_inputs_t` and
`NOTIFY_SLICE` (11 of `RX_MAX_READS` 16), `emits` {`NOTIFY_RAISE`}, `max_emit` 1. With `today` the local day of the
tick's `now_utc` (nothing when `<= 0`), `M` = the month before today's month, `N` = `eutime_month_next(M)` (today's
month's first day). Rules are tried in this order; for each, the candidate subjects are listed cheaply, each is
first looked up with `notify_raised` (an O(1) test on the notify slice), and the rule's check runs only for a subject
not raised yet. The first due, unraised, failing subject is raised, then nothing more this tick:

1. `today >= N + 2`: the first account (by id) active in M whose coverage is not ok and not waived:
   `NOTIFY_KIND_STATEMENT_MISSING`, subject byte 0 the account, bytes 1..4 M; title `Statement <account id>
   <YYYY-MM>`; the body names the label and the problem.
2. `today >= N + 7`: the first device active in M whose `fiscal` item is open: `NOTIFY_KIND_FISCAL_MISSING`, subject
   byte 0 the device, bytes 1..4 M; title `Fiscal <device id> <YYYY-MM>` (for a device outside the mirror the body
   says the journal month summary is missing or incomplete, since nobody scans it).
3. `today >= N + 8` and item `bank_matched` or `cash` open: `NOTIFY_KIND_UNMATCHED`, subject bytes 0..3 M, amount the
   unmatched sum; title `Unmatched money <YYYY-MM>`.
4. `today >= N + 10` and M not closed: `NOTIFY_KIND_MONTH_OPEN`; title `Month <YYYY-MM> not closed`.
5. For each of the three months before N that is closed and `changed`: `NOTIFY_KIND_CLOSED_CHANGED`, subject bytes
   0..3 the month, byte 4 its `closes` count; title `Closed month <YYYY-MM> changed`.

Titles are at most 28 bytes (the longest is rule 5); bodies carry labels and are cut on a UTF-8 boundary at
`NOTIFY_BODY_BYTES`. **Work bound per tick**: at most 16 accounts × one month's statements (coverage), 8 devices ×
14 reports, one pass over the month's lines and cash entries with O(1) matched tests (about 300 records), and three
fingerprints; once every candidate of every rule is raised or passing, a tick costs the `notify_raised` lookups
only. `CLUB_TICK` weight + 2.

### 5.6 Wiring

`monthend_module`: fold `monthend_fold`; reactor `monthend_react` (commands, `reads` {`MONTHEND_SLICE`}).
`monthcheck_module`: no fold; reactor `monthcheck.watch` (5.5). `monthend` is registered in the first registry round
with `bankbook` (it reads nothing else); `monthcheck` after `recon` and `fiscal` (wave4.md 16).

## 6. `closetool` (family `monthend`)

### 6.1 Common rules

- As books.md 7.1 (money M, days, months `YYYY-MM`, budget, refusals, argument error order, `Not <done>: ...`).
  Toolset name `monthend`. Slices: those of `monthcheck_inputs_t`, `CLUB_SLICE_PEOPLE`, `CARDPAY_SLICE`,
  `INVOICES_TEXTS_SLICE`, `LEDGER_TEXTS_SLICE` (`NOTIFY_SLICE` is not read). A missing `MONTHEND_SLICE`: `the
  month-end tools are not available.` (`is_error` true); another missing slice makes what it gives `unknown` (status)
  or leaves it out with the line `Not available: <module>.`.
- Tool table, in this order (the index is `CLUB_CALLED.tool`; wave4.md 11): 0 `get_month_status` (6.2), 1
  `confirm_month_item` (6.3), 2 `list_fiscal_devices` (6.4), 3 `set_fiscal_device` (6.4), 4 `submit_fiscal_report`
  (6.5), 5 `get_fiscal_month` (6.6), 6 `set_supplier_class` (6.7), 7 `get_month_pnl` (6.8), 8 `export_month` (6.9),
  9 `close_month` (6.10), 10 `reopen_month` (6.10).
- `month` defaults to the previous month (local today); `devices` defaults to the last three months; `export`,
  `close` and `reopen` require it. A month after the current one is an argument error for every action
  (`month: give a month that has started.`).
- A read-only action never says `nothing changed`: its refusal is `Refused: <words>.`.
- **Family schema rule** (families.md 3.3.2): one identical sub-schema per shared property. confirm's reason is
  `note` (1..48 bytes, `monthend_mark_t.note`) and reopen's is `reason` (1..56 bytes, `monthend_reopen_t.note`), so
  no name carries two limits; confirm's choice of confirm, waive or withdraw is `mark`, because `action` is the
  family's own property; the fiscal figures are one object `figures` (6.5). Shared properties:

  | property | actions | sub-schema |
  |---|---|---|
  | `month` | status, confirm, devices, submit_fiscal_report, fiscal, pnl, export, close, reopen | `{"type":"string","minLength":7,"maxLength":7,"description":"A month as YYYY-MM. Default: the previous month (devices: the last three months); required by export, close and reopen."}` |
  | `device` | confirm, set_device, submit_fiscal_report | `{"type":"string","minLength":1,"maxLength":16,"description":"A fiscal device's label or id, as devices shows them."}` |
  | `kind` | confirm, submit_fiscal_report | `{"type":"string","enum":["payments","vat"],"description":"A fiscal report kind: payments (by payment type) or vat (by VAT group)."}` |

  Every other property (`item`, `mark`, `account`, `note`, `label`, `vendor`, `register`, `mirror`, `pos_register`,
  `serial`, `fiscal_memory`, `from_date`, `to_date`, `source`, `currency`, `figures`, `other_groups`, `first_z`,
  `last_z`, `z_count`, `file_id`, `review`, `checked`, `eik`, `class`, `view`, `part`, `offset`, `reason`) is used by
  one action only.
- Argument errors besides books.md 7.1's (day, `month`, boolean, missing):

  | case | text |
  |---|---|
  | `item` | `item: give one of statements, fiscal, invoices, bank_matched, cash, shifts, paper_invoices_scanned, undocumented_reviewed or package_sent.` |
  | `mark` | `mark: give confirm, waive or withdraw.` / `mark: <item> is computed; waive it instead.` / `mark: <item> is confirmed by a person; it cannot be waived.` |
  | `account` | `account: give an account label or id from books accounts.` / `account: only to waive statements.` |
  | `device` | `device: give a device label or id from devices.` / `device: only to waive fiscal.` |
  | `kind` | `kind: give payments or vat.` / `kind: only with device.` |
  | `note` | `note: give 1 to 48 bytes of text without line breaks.` / `note: required to waive.` / `note: not with withdraw.` |
  | `label` | `label: give 1 to 16 lower-case letters, digits or '-', starting with a letter.` |
  | `vendor` | `vendor: give datecs, daisy or other.` |
  | `register` | `register: give door, bar or other.` |
  | `mirror` | `mirror: give pos or none.` / `mirror: pos only for register door or bar.` |
  | `pos_register` | `pos_register: give a whole number from 1 to 65535.` / `pos_register: required with mirror pos.` / `pos_register: not with mirror none.` |
  | `serial`, `fiscal_memory` | `<arg>: give 1 to 16 letters and digits.` |
  | `source` | `source: give printed or zsum.` |
  | `currency` | `currency: give EUR or BGN.` |
  | `figures` | `figures: give an object of the report's figures.` / `figures.<key>: not part of a <kind> report.` / `figures.<key>: give an amount with at most two decimals, at most 100000000 in size.` / `figures.rate_<g>: give a percent from 0.00 to 25.00 with two decimals.` |
  | `other_groups` | `other_groups: only with kind vat.` |
  | `first_z`, `last_z` | `<arg>: give a whole number from 0 to 4294967295.` / `last_z: must not be below first_z.` |
  | `z_count` | `z_count: give a whole number from 0 to 255.` / `z_count: give at most last_z - first_z + 1.` |
  | `file_id` | `file_id: give a whole number from 1 to 8192.` / `file_id: no file <n>.` / `file_id: not with source zsum.` |
  | `review` | `review: give at most 5 different figure names of a <kind> report.` |
  | `eik` | `eik: give 9 or 13 digits of a valid EIK.` |
  | `class` | `class: give one of stock, rent, utilities, security, services, marketing, equipment, fees, other or none.` |
  | `view` | `view: give accounting, real or both.` |
  | `part` | `part: give manifest, files, bank_lines, fiscal, purchases or cash.` |
  | `offset` | `offset: give a whole number from 0 to 65535.` |
  | `reason` | `reason: give 1 to 56 bytes of text without line breaks.` |

- **Reason words** (`<words>`, printed `Refused: <words>; nothing changed.` by the rule of books.md 7.1):

  | `fiscal` reason | words |
  |---|---|
  | `BAD_FIELD` | `the <device\|report> is not valid (a field outside its limits)` |
  | `BAD_DATE` | `the days, the month or the Z numbers are not valid` |
  | `BAD_AMOUNT` | `a figure is above 100000000 in size` |
  | `UNKNOWN` | `device <id> is not known` |
  | `NOT_ACTIVE` | `<label> was not in use in <YYYY-MM>` |
  | `CLOSED` | `<YYYY-MM> is closed; reopen it first` |
  | `FIXED` | `serial, fiscal memory, vendor, mirror and register cannot change; add the device again from the first of a month` |
  | `PERSON_DECIDED` | `a person already checked the <kind> report (<source>) of <label> for <YYYY-MM>; give checked true to replace it` |
  | `FULL` | `the list of fiscal devices is full (8)` / `the list of fiscal reports is full (1024)` |

  | `monthend` reason | words |
  |---|---|
  | `BAD_FIELD` | `the <mark\|close\|reopen\|class> is not valid (a field outside its limits)` |
  | `BAD_MONTH` | `<YYYY-MM> has not started yet` |
  | `UNKNOWN` | `the account or device is not known` (the leaf reactor never emits it) |
  | `CLOSED` | `<YYYY-MM> is closed; only package_sent can be confirmed` |
  | `NOT_CLOSED` | `<YYYY-MM> is not closed` (reopen) / `<YYYY-MM> is not closed; package_sent is confirmed after closing` (mark) |
  | `ALREADY` | `<YYYY-MM> is already closed` |
  | `TOO_EARLY` | `<YYYY-MM> can be closed from <date>` |
  | `NOT_MARKED` | `<item> has no confirmation or waiver to withdraw` |
  | `FULL` | `the month-end store is full (240 months, 2048 marks or 512 classes)` |

  A code these tables do not hold prints `the change is not valid (reason <code>)`.
- **Device line D** (devices, set_device, export manifest): `Device <id> <label> | <vendor> | <register> | <pos
  <r>|not mirrored> | serial <serial> | memory <memory|none> | in use <from> to <to|now>`.
- **Held reports H** of a device, kind and month: `<kind> ` then the held sources joined by ` and `: `printed (file
  <f>[, checked][, <k> figures to check])` (`journal` instead of `file <f>` when `file` is 0), `Z sum Z
  <first>-<last> (<z_count>)` (`Z sum, no Z reports` when `z_count` is 0), each followed by ` in BGN` for currency
  975; `waived` when nothing is held and a live waiver covers it; else `missing`.

### 6.2 `get_month_status` (action `status`)

Title `Show the month-end checklist`. Flags `MCP_TOOL_READ_ONLY`. Description (exact):

> Shows the month-end checklist of one month (default: the previous month): each step (statements, fiscal reports,
> invoices read, bank lines matched, cash, shifts, paper invoices scanned, undocumented expenses reviewed, package
> sent) with done, waived, open or not yet due, the first gaps with the ids to act on and the tool to use, the target
> day of each step, and whether the month can be closed now. A closed month also shows who closed it and whether its
> figures changed since. Reads only.

Schema:

```json
{"type":"object","properties":{
 "month":{"type":"string","minLength":7,"maxLength":7,"description":"A month as YYYY-MM. Default: the previous month (devices: the last three months); required by export, close and reopen."}},
 "additionalProperties":false}
```

Steps: `monthcheck_check(in, M, today)`; people, labels and waivers from their slices.

First line:

| case | text |
|---|---|
| every item `BEFORE_BOOKS` | `Month <M>: before the books (the first account opened in <YYYY-MM>); nothing to check.` and nothing more |
| `ready` | `Month <M>: open, ready to close.` |
| open, not ready | `Month <M>: open, not ready (<k> steps open[; closing is possible from <date>]).` (`k` = items 1..8 neither done nor waived; the date part while today is before the 8th of M+1) |
| closed | `Month <M>: closed on <date> <HH:MM> by <person>[ (closed <n> times)].` and, when `changed`, ` Figures changed since: <cash net\|invoices\|receipts\|shift pay>, ...` |

Then one line per item 1..9: `<n> <item>: <state>[ (target <date>)].[ <gap>][ <waivers>][ <hint>]` with state `done`,
`waived`, `open`, `not yet`, `unknown (<module> not available)`; the target for open and not yet items; `<waivers>`
each live waiver of the item: `Waived[ for <label>[ (<kind> report)]] by <person> on <date>: <note>.`. Item 9 before
closing reads `9 package_sent: after closing.`; a done manual item adds ` (confirmed by <person> on <date>)` to
`done`. The gap texts, by the first gap's `code` (`MONTHCHECK_CODE_<NAME>`, numbered in 5.4):

| item | problem (`code`) | gap fields used | text |
|---|---|---|---|
| statements | `STATEMENT_GAP` | subject account, day | `<label>: no statement from <day>; the reader submits it with books.submit_statement.` |
| statements | `BALANCE_BREAK` | account, day | `<label>: balance does not chain at <day>; see books.accounts.` |
| statements | `STATEMENT_INCOMPLETE` | account, count = statement | `<label>: statement <s> incomplete; the reader submits its lines with books.submit_lines.` |
| statements | `STATEMENT_NO_FILE` | account, count = statement | `<label>: statement <s> has no file; use books.submit_statement with statement_id <s> and file_id.` |
| statements | `CLOSED_NOT_ZERO` | account, amount | `<label>: closed with <M>, not 0.00; see books.accounts.` |
| fiscal | `REPORT_MISSING` | device, count = kind × 4 + source | `<label>: no <kind> <printed report\|Z sum> yet.` |
| fiscal | `REPORT_NO_FILE` | device, count = kind | `<label>: the <kind> report has no scan; give file_id with submit_fiscal_report.` |
| fiscal | `VAT_NOT_ADDING_UP` | device | `<label>: the groups' VAT does not add up to the total VAT.` |
| fiscal | `Z_GAP` | device, count = the earlier month's last Z | `<label>: Z numbers do not continue from <count>.` |
| fiscal | `PRINTED_DIFFERS` | device, amount | `<label>: a printed report differs from the Z sum by <M>.` |
| fiscal | `RECEIPTS_DIFFER` | subject register kind, amount | `<register>: the reports differ from the receipts by <M>; see fiscal.` |
| invoices | `FILES_WAITING` | count, subject first id | `<count> files not read yet; first <id>. Use invoices.list_files.` |
| invoices | `FIELDS_TO_CHECK` | count, subject first invoice | `<count> invoices with fields to check; first <id>. Use invoices.list_files.` |
| bank_matched | `LINES_UNMATCHED` | count, amount, subject first line | `<count> lines, <M> unmatched; first line <id>. Use books.suggest.` |
| bank_matched | `MATCH_UNBALANCED` | count, subject first match | `<count> unbalanced matches; first match <id>. Dissolve it with books.unmatch or complete it with books.match.` |
| cash | `NO_COUNT` | day (M's last day) | `No count on or after <day>; use cash.count.` |
| cash | `CASH_UNMATCHED` | count, amount, subject first entry | `<count> entries taken out, <M> not explained; first entry <id>. Use books.suggest with source cash.` |
| shifts | `NIGHT_UNSTAFFED` | day | `Night <day> has receipts and no shift with a person.` |
| shifts | `TIMES_NOT_FIXED` | count, day | `<count> shifts without fixed times; first on night <day>. Use shifts.list.` |
| shifts | `UNSEEN_NIGHTS` | subject device | `A fiscal device outside the mirror was in use (<label>); check its nights, then waive with a note.` |

Hints of the person's items: 7 open: `Confirm when every paper invoice of <M> is scanned.`; 8 open: `Review with pnl
view real, then confirm.`; 9 closed and open: `Build the package with the pack program, send it, then confirm.`.

Example (invented), `{"month":"2026-11"}` on 2026-12-06:

```
Month 2026-11: open, not ready (7 steps open; closing is possible from 2026-12-08).
1 statements: open (target 2026-12-03). wallet-eur: statement 14 has no file; use books.submit_statement with statement_id 14 and file_id.
2 fiscal: not yet (target 2026-12-08). bar-1: no payments printed report yet.
3 invoices: done.
4 bank_matched: open (target 2026-12-09). 23 lines, 1406.12 EUR unmatched; first line 802. Use books.suggest.
5 cash: open (target 2026-12-09). 31 entries taken out, 2310.00 EUR not explained; first entry 1290. Use books.suggest with source cash.
6 shifts: open (target 2026-12-05). A fiscal device outside the mirror was in use (door-1); check its nights, then waive with a note.
7 paper_invoices_scanned: open (target 2026-12-05). Confirm when every paper invoice of 2026-11 is scanned.
8 undocumented_reviewed: not yet (target 2026-12-09). Review with pnl view real, then confirm.
9 package_sent: after closing.
```

### 6.3 `confirm_month_item` (action `confirm`)

Title `Confirm or waive a month-end step`. Flags `MCP_TOOL_IDEMPOTENT`. Description (exact):

> Records a person's word on one step of a month: confirm paper_invoices_scanned, undocumented_reviewed or
> package_sent (the last only after closing); waive a computed step (statements, fiscal, invoices, bank_matched, cash,
> shifts) with a note of at most 48 bytes, for the whole step or, for statements and fiscal, one account or device
> (and for a device, one report kind); or withdraw an earlier confirmation or waiver (mark withdraw). Refused for a
> closed month except package_sent. The change is immediate and lives only in this system.

Schema:

```json
{"type":"object","properties":{
 "month":{"type":"string","minLength":7,"maxLength":7,"description":"A month as YYYY-MM. Default: the previous month (devices: the last three months); required by export, close and reopen."},
 "item":{"type":"string","enum":["statements","fiscal","invoices","bank_matched","cash","shifts","paper_invoices_scanned","undocumented_reviewed","package_sent"],"description":"The checklist step, as status names it."},
 "mark":{"type":"string","enum":["confirm","waive","withdraw"],"description":"confirm (default; paper_invoices_scanned, undocumented_reviewed, package_sent), waive (a computed step) or withdraw."},
 "account":{"type":"string","minLength":1,"maxLength":20,"description":"With item statements: waive for this account only (label or id from books accounts)."},
 "device":{"type":"string","minLength":1,"maxLength":16,"description":"A fiscal device's label or id, as devices shows them."},
 "kind":{"type":"string","enum":["payments","vat"],"description":"A fiscal report kind: payments (by payment type) or vat (by VAT group)."},
 "note":{"type":"string","maxLength":48,"description":"Why the step is waived: 1 to 48 bytes, required to waive; optional to confirm."}},
 "required":["item"],"additionalProperties":false}
```

Steps:

1. Arguments (6.1): `mark` defaults to `confirm`; confirm only items 7..9, waive only items 1..6 (the `mark` texts);
   `account` only with `statements` and waive, held in `bankbook`; `device` only with `fiscal` and waive, held in
   `fiscal`; `kind` only with `device`; `note` required to waive, optional to confirm, refused with withdraw (1..48
   bytes, valid UTF-8, no control byte). An unknown account or device is an argument error, since the leaf reactor
   cannot check it.
2. Submit `monthend.mark` (`subject` the account or device id or 0, `report` 1 payments, 2 vat or 0, `person` the
   caller, `decided_utc` now, `note` zero padded). A withdraw names the same (item, subject, report) as the mark it
   removes.

| outcome | text | `is_error` |
|---|---|---|
| `marked`, confirm | `Confirmed <item> of <M>.` | false |
| `marked`, waive | `Waived <item> of <M>[ for <label>[ (<kind> report)]]: <note>.` | false |
| `marked`, withdraw | `Withdrew the <confirmation\|waiver> of <item> of <M>[ for <label>[ (<kind> report)]].` | false |
| no fact | `Unchanged.` | false |
| `CLOSED` | `Refused: <M> is closed; only package_sent can be confirmed. Nothing changed.` | true |
| `NOT_CLOSED` | `Refused: <M> is not closed; package_sent is confirmed after closing. Nothing changed.` | true |
| `NOT_MARKED` | `Refused: <item> has no confirmation or waiver to withdraw; nothing changed.` | true |
| `BAD_MONTH`, `BAD_FIELD`, `FULL`, `UNKNOWN` | `Refused: <words>; nothing changed.` (6.1) | true |
| submit not OK | `Not recorded: the change could not be recorded.` | true |

After a success or `Unchanged.`, the item's status line of 6.2 follows. Example (invented), `{"month":"2026-11",
"item":"shifts","mark":"waive","note":"Nights of door-1 checked by hand"}` on 2026-12-06:

```
Waived shifts of 2026-11: Nights of door-1 checked by hand.
6 shifts: waived. Waived by Ana Petrova on 2026-12-06: Nights of door-1 checked by hand.
```

### 6.4 `list_fiscal_devices` (action `devices`) and `set_fiscal_device` (action `set_device`)

`devices`: title `List fiscal devices`, flags `MCP_TOOL_READ_ONLY`. Description (exact):

> Lists the fiscal devices (cash registers) with their vendor, the register each serves (door, bar, other),
> whether this system mirrors their receipts (pos, with the POS register number) or not (none), serial and fiscal
> memory number, the days each was in use, and for the last three months which of its two monthly reports are held
> and from where (printed, or summed from its Z reports). Reads only.

Schema:

```json
{"type":"object","properties":{
 "month":{"type":"string","minLength":7,"maxLength":7,"description":"A month as YYYY-MM. Default: the previous month (devices: the last three months); required by export, close and reopen."}},
 "additionalProperties":false}
```

Output: `Devices: <n>.` (nothing more when 0), then per device in id order line D and per month `  <YYYY-MM>: not in
use` or `  <YYYY-MM>: <H payments>, <H vat>` (6.1). The papers reader maps a journal summary's serial to the device
whose serial matches and whose days hold the month. Example (invented), `{}` on 2026-12-06:

```
Devices: 2.
Device 1 bar-1 | daisy | bar | pos 2 | serial XB000101 | memory 50000101 | in use 2025-06-01 to now
  2026-10: payments printed (file 1290, checked), vat printed (file 1291, checked)
  2026-11: payments missing, vat printed (file 1403, 2 figures to check)
  2026-12: payments missing, vat missing
Device 2 door-1 | datecs | door | not mirrored | serial XD000201 | memory 02000201 | in use 2026-02-01 to now
  2026-10: payments Z sum Z 160-190 (31), vat Z sum Z 160-190 (31)
  2026-11: payments Z sum Z 191-220 (30), vat Z sum Z 191-220 (30)
  2026-12: payments missing, vat missing
```

`set_device`: title `Add or change a fiscal device`, flags 0. Description (exact):

> Adds a fiscal device or changes one: give label, vendor (datecs, daisy or other), register (door, bar or other),
> mirror (pos when its receipts reach this system through the POS, with pos_register; none otherwise), serial,
> fiscal_memory and from_date to add; give device and any of label, pos_register, from_date and to_date to change.
> Serial, fiscal memory number, vendor, mirror and register cannot change: a replaced or moved device is added as a
> new record from the first of a month, with to_date set on the old one. The change is immediate and lives only in
> this system.

Schema:

```json
{"type":"object","properties":{
 "device":{"type":"string","minLength":1,"maxLength":16,"description":"A fiscal device's label or id, as devices shows them."},
 "label":{"type":"string","minLength":1,"maxLength":16,"description":"1 to 16 lower-case letters, digits or '-', starting with a letter; used in file names of the package."},
 "vendor":{"type":"string","enum":["datecs","daisy","other"],"description":"The maker; only when adding."},
 "register":{"type":"string","enum":["door","bar","other"],"description":"The register the device serves; only when adding."},
 "mirror":{"type":"string","enum":["pos","none"],"description":"pos when its receipts reach this system through the POS, none otherwise; only when adding."},
 "pos_register":{"type":"integer","minimum":1,"maximum":65535,"description":"The POS register number; required with mirror pos."},
 "serial":{"type":"string","minLength":1,"maxLength":16,"description":"The device serial: letters and digits; only when adding."},
 "fiscal_memory":{"type":"string","maxLength":16,"description":"The fiscal memory number: letters and digits; only when adding."},
 "from_date":{"type":"string","minLength":10,"maxLength":10,"description":"YYYY-MM-DD: the first day in use; required when adding."},
 "to_date":{"type":"string","maxLength":10,"description":"YYYY-MM-DD: the last day in use; \"\" while in use."}},
 "additionalProperties":false}
```

Steps:

1. Arguments (6.1); `serial` and `fiscal_memory` upper-cased. Without `device` (add): `label`, `vendor`,
   `register`, `mirror`, `serial`, `from_date` required; `pos_register` exactly with mirror `pos`; mirror `pos` only
   for register door or bar. With `device` (change): held, and at least one of `label`, `pos_register`, `from_date`,
   `to_date` (`device: give label, pos_register, from_date or to_date to change.`); `vendor`, `register`, `mirror`,
   `serial`, `fiscal_memory` only equal to the held values, else the `FIXED` refusal before submitting.
2. Before submitting: another device with the label: `Refused: <label> is already used by device <id>; nothing
   changed.`; another device with the serial whose days overlap: `Refused: serial <serial> is device <id> on those
   days; set to_date on device <id> first. Nothing changed.`.
3. Submit `fiscal.put_device` (`to_day` 0 for `""`).

| outcome | text | `is_error` |
|---|---|---|
| `device_set`, new | `Added device <id> <label>.` then line D | false |
| `device_set`, change | `Changed device <id>.` then line D | false |
| no fact | `Unchanged.` then line D | false |
| `FIXED` (also step 1) | `Refused: serial, fiscal memory, vendor, mirror and register cannot change; add the device again from the first of a month. Nothing changed.` | true |
| `BAD_DATE` | `Refused: to_date is before from_date; nothing changed.` | true |
| `FULL` | `Refused: the list of fiscal devices is full (8); nothing changed.` | true |
| `BAD_FIELD`, `UNKNOWN` | `Refused: <words>; nothing changed.` | true |
| submit not OK | `Not added: ...` / `Not changed: the change could not be recorded.` | true |

Example (invented), `{"label":"bar-2","vendor":"daisy","register":"bar","mirror":"pos","pos_register":3,
"serial":"XB000102","fiscal_memory":"50000102","from_date":"2026-12-01"}`:

```
Added device 3 bar-2.
Device 3 bar-2 | daisy | bar | pos 3 | serial XB000102 | memory 50000102 | in use 2026-12-01 to now
```

### 6.5 `submit_fiscal_report` (action `submit_fiscal_report`)

Title `Submit a fiscal device's monthly report`. Flags `MCP_TOOL_IDEMPOTENT`. Description (exact):

> Records the figures of one monthly report of one fiscal device: kind payments (figures cash, card, other, total,
> storno) or vat (figures group_a, group_b, group_v, group_g, each group's rate as printed, and the total vat);
> source printed (a report the device printed: give file_id, the invoices file record of the scan, unless it was
> read from the device journal) or zsum (the sum of the month's daily Z reports of a device this system does not
> mirror, from the journal month summary); the first and last Z numbers and how many Z reports. The papers reader
> submits what it read with review naming the figures to check; a person submits with checked true after comparing
> with the paper, and the reader can then no longer overwrite them. The answer compares the figures with the
> receipts this system mirrors, or with the device's own Z sum. Refused for a closed month. The change is immediate.

Schema:

```json
{"type":"object","properties":{
 "device":{"type":"string","minLength":1,"maxLength":16,"description":"A fiscal device's label or id, as devices shows them."},
 "month":{"type":"string","minLength":7,"maxLength":7,"description":"A month as YYYY-MM. Default: the previous month (devices: the last three months); required by export, close and reopen."},
 "kind":{"type":"string","enum":["payments","vat"],"description":"A fiscal report kind: payments (by payment type) or vat (by VAT group)."},
 "source":{"type":"string","enum":["printed","zsum"],"description":"printed (default): a report the device printed; zsum: the sum of the month's Z reports."},
 "currency":{"type":"string","enum":["EUR","BGN"],"description":"The currency printed; default EUR."},
 "figures":{"type":"object","description":"The report's figures in the currency printed; missing ones are 0.","properties":{
  "cash":{"type":"number","minimum":-100000000,"maximum":100000000,"description":"payments: cash."},
  "card":{"type":"number","minimum":-100000000,"maximum":100000000,"description":"payments: card."},
  "other":{"type":"number","minimum":-100000000,"maximum":100000000,"description":"payments: other payment types."},
  "total":{"type":"number","minimum":-100000000,"maximum":100000000,"description":"payments: total."},
  "storno":{"type":"number","minimum":-100000000,"maximum":100000000,"description":"payments: storno total."},
  "group_a":{"type":"number","minimum":-100000000,"maximum":100000000,"description":"vat: turnover of group A."},
  "group_b":{"type":"number","minimum":-100000000,"maximum":100000000,"description":"vat: turnover of group B."},
  "group_v":{"type":"number","minimum":-100000000,"maximum":100000000,"description":"vat: turnover of group V."},
  "group_g":{"type":"number","minimum":-100000000,"maximum":100000000,"description":"vat: turnover of group G."},
  "rate_a":{"type":"string","maxLength":5,"description":"Rate of group A as printed, percent with two decimals (20.00); vat only."},
  "rate_b":{"type":"string","maxLength":5,"description":"Rate of group B as printed, percent with two decimals (20.00); vat only."},
  "rate_v":{"type":"string","maxLength":5,"description":"Rate of group V as printed, percent with two decimals (20.00); vat only."},
  "rate_g":{"type":"string","maxLength":5,"description":"Rate of group G as printed, percent with two decimals (20.00); vat only."},
  "vat":{"type":"number","minimum":-100000000,"maximum":100000000,"description":"vat: the VAT of all groups."}},"additionalProperties":false},
 "other_groups":{"type":"boolean","description":"vat: true when the report shows turnover in groups Д to З."},
 "first_z":{"type":"integer","minimum":0,"maximum":4294967295,"description":"The first Z number of the period; 0 when not printed."},
 "last_z":{"type":"integer","minimum":0,"maximum":4294967295,"description":"The last Z number of the period; 0 when not printed."},
 "z_count":{"type":"integer","minimum":0,"maximum":255,"description":"How many Z reports the period holds."},
 "file_id":{"type":"integer","minimum":1,"maximum":8192,"description":"printed: the invoices file record of the scan; omit when read from the journal."},
 "review":{"type":"array","maxItems":5,"items":{"type":"string","enum":["cash","card","other","total","storno","group_a","group_b","group_v","group_g","vat"]},"description":"Figures the reader flags for a person to check."},
 "checked":{"type":"boolean","description":"true when a person compared the figures with the paper; default false."}},
 "required":["device","kind"],"additionalProperties":false}
```

Steps:

1. Arguments (6.1): `figures` keys of the other kind, `rate_*` with payments, `other_groups` with payments, and
   `review` names of the other kind are argument errors; a rate is `0.00`..`25.00` with two decimals; `first_z <=
   last_z`; `z_count <= last_z - first_z + 1` when Z numbers are given; `file_id` not with `zsum`.
2. Before submitting: `zsum` for a device whose mirror is `pos`: `Refused: <label> is mirrored through the POS; its
   reports are printed, not summed. Nothing changed.`
3. Submit `fiscal.put_report`: `amounts` by the index table of 4.1 (payments: cash, card, other, total, storno; vat:
   group_a, group_b, group_v, group_g, vat), in cents; `rates` in hundredths of a percent; `review` bit `i` for the
   figure at index `i`; `flags` `CHECKED` from `checked`, `OTHER_GROUPS` from `other_groups`; `currency` 978 or 975.

| outcome | text | `is_error` |
|---|---|---|
| `report_set` | `Recorded the <kind> report (<printed\|Z sum>) of <label> for <M>.` | false |
| no fact | `Unchanged: the <kind> report (<printed\|Z sum>) of <label> for <M> is already recorded.` | false |
| `PERSON_DECIDED` | `Refused: a person already checked the <kind> report (<printed\|Z sum>) of <label> for <M>; give checked true to replace it. Nothing changed.` | true |
| `CLOSED` | `Refused: <M> is closed; reopen it first. Nothing changed.` | true |
| `NOT_ACTIVE` | `Refused: <label> was not in use in <M>; nothing changed.` | true |
| `BAD_FIELD`, `BAD_DATE`, `BAD_AMOUNT`, `UNKNOWN`, `FULL` | `Refused: <words>; nothing changed.` (6.1) | true |
| submit not OK | `Not recorded: the change could not be recorded.` | true |

After a success or `Unchanged: ...`, the register block of 6.6 for the device's register follows. Example (invented),
`{"device":"bar-1","month":"2026-11","kind":"payments","figures":{"cash":2104.50,"card":3310.20,"total":5414.70,
"storno":12.00},"file_id":1402,"checked":true}`, with the vat report of 6.4 held:

```
Recorded the payments report (printed) of bar-1 for 2026-11.
Bar:
  bar-1 (daisy, pos 2): payments printed (file 1402, checked), vat printed (file 1403, 2 figures to check).
  cash: reports 2104.50, receipts 2104.50, difference 0.00
  card: reports 3310.20, receipts 3295.20, difference 15.00
  other: reports 0.00, receipts 0.00, difference 0.00
  total: reports 5414.70, receipts 5399.70, difference 15.00
  storno: reports 12.00, receipts 12.00, difference 0.00
  group_a: reports 210.30, receipts 210.30, difference 0.00
  group_b: reports 5204.40, receipts 5189.40, difference 15.00
  group_v: reports 0.00, receipts 0.00, difference 0.00
  group_g: reports 0.00, receipts 0.00, difference 0.00
  vat: report 867.40, from the groups 867.40
  differences above 1.00 EUR: card 15.00, total 15.00, group_b 15.00
```

### 6.6 `get_fiscal_month` (action `fiscal`)

Title `Compare fiscal reports with receipts`. Flags `MCP_TOOL_READ_ONLY`. Description (exact):

> For one month, per register (door, bar, other): the figures of each device's two reports as entered and where
> they came from; for devices whose receipts this system mirrors, the same figures computed from those receipts for
> the calendar month (fiscal days end at midnight, not at the end of the bar night) and the difference of each; for
> devices it does not mirror, the sum of their Z reports, a printed report against it, and any gap in the Z
> numbers; and the figures waiting for a person's check. The VAT split from receipts assumes the tip line is the
> only group A item. Reads only.

Schema:

```json
{"type":"object","properties":{
 "month":{"type":"string","minLength":7,"maxLength":7,"description":"A month as YYYY-MM. Default: the previous month (devices: the last three months); required by export, close and reopen."}},
 "additionalProperties":false}
```

Output: `Fiscal reports <M>: <ok|not ok>.` (`ok` when `fiscal_compare(...).ok` for every register kind with a
device in use; `Fiscal reports <M>: no fiscal device was in use.` and nothing more when none was), then `The VAT split
from receipts assumes the tip line is the only group A item.`, then a block per register kind with a device in use,
in the order door, bar, other:

1. `<Door|Bar|Other>:`
2. per mirrored (`pos`) device in use: `  <label> (<vendor>, pos <r>): <H payments>, <H vat>.`; then, when there is
   one, the sum of their EUR printed reports against `fiscal_expected`: `  <figure>: reports <a>, receipts <b>,
   difference <d>` for cash, card, other, total, storno (against refunds), group_a (against tips), group_b, group_v,
   group_g (amounts without code, euro); `  vat: report <v>, from the groups <g>`; then the verdict `  ok`, or the
   problems joined by `; `: `differences above 1.00 EUR: <figure> <d>, ...`, `missing: <label> <kind> report`, `no
   scan: <label> <kind> report`, `printed in BGN: shown, not compared`, `the groups' VAT does not add up`.
3. per device outside the mirror in use: `  <label> (<vendor>, not mirrored): <H payments>, <H vat>; printed:
   <none|agrees|differs by <d> on <figure>>.`, then `    payments: cash <a>, card <b>, other <c>, total <t>, storno
   <s>` and `    vat: A <a> at <r> %, B <b> at <r> %, V <v> at <r> %, G <g> at <r> %, VAT <x>` from its Z sums (from
   its printed reports where no Z sum is held; a line is left out when neither is held), then `    ok` or the
   problems joined by `; `: `Z gap: previous month ended at <z>`, `missing: <kind> Z sum`, `the groups' VAT does not
   add up`, `printed <kind> differs from the Z sum`.

Last line: `Figures waiting for a person's check: <label> <kind>: <names>; ...` (reports with `review` bits and
without `CHECKED`) or `No figures wait for a check.`. Example (invented), `{"month":"2026-11"}`:

```
Fiscal reports 2026-11: not ok.
The VAT split from receipts assumes the tip line is the only group A item.
Door:
  door-1 (datecs, not mirrored): payments Z sum Z 191-220 (30), vat Z sum Z 191-220 (30); printed: none.
    payments: cash 1520.40, card 1310.20, other 0.00, total 2830.60, storno 0.00
    vat: A 0.00 at 0.00 %, B 2830.60 at 20.00 %, V 0.00 at 20.00 %, G 0.00 at 9.00 %, VAT 471.77
    ok
Bar:
  bar-1 (daisy, pos 2): payments printed (file 1402, checked), vat printed (file 1403, 2 figures to check).
  cash: reports 2104.50, receipts 2104.50, difference 0.00
  card: reports 3310.20, receipts 3295.20, difference 15.00
  other: reports 0.00, receipts 0.00, difference 0.00
  total: reports 5414.70, receipts 5399.70, difference 15.00
  storno: reports 12.00, receipts 12.00, difference 0.00
  group_a: reports 210.30, receipts 210.30, difference 0.00
  group_b: reports 5204.40, receipts 5189.40, difference 15.00
  group_v: reports 0.00, receipts 0.00, difference 0.00
  group_g: reports 0.00, receipts 0.00, difference 0.00
  vat: report 867.40, from the groups 867.40
  differences above 1.00 EUR: card 15.00, total 15.00, group_b 15.00
Figures waiting for a person's check: bar-1 vat: group_a, group_b.
```

### 6.7 `set_supplier_class` (action `set_supplier_class`)

Title `Set a supplier's expense class`. Flags `MCP_TOOL_IDEMPOTENT`. Description (exact):

> Sets the expense class of a supplier, by EIK, for the profit and loss: stock, rent, utilities, security, services,
> marketing, equipment, fees or other; none removes it. Applies to all its invoices, past and future, closed months
> included: their profit and loss and a package built again show the new class (the answer lists the closed months
> affected). The change is immediate and lives only in this system.

Schema:

```json
{"type":"object","properties":{
 "eik":{"type":"string","minLength":9,"maxLength":13,"description":"The supplier's EIK: 9 or 13 digits."},
 "class":{"type":"string","enum":["stock","rent","utilities","security","services","marketing","equipment","fees","other","none"],"description":"The expense class; none removes it."}},
 "required":["eik","class"],"additionalProperties":false}
```

Steps: `eik` must pass `invoices_eik_valid`; submit `monthend.put_class` (`class` 0 for `none`, `person` the caller).
The supplier's name is the name of its latest read invoice (by issue date), else `no invoice yet`; the closed months
affected are the closed months holding a read invoice of that EIK (by tax event date, else issue date).

| outcome | text | `is_error` |
|---|---|---|
| `class_set`, a class | `Set <eik> (<supplier>) to <class>.` | false |
| `class_set`, none | `Removed the class of <eik> (<supplier>).` | false |
| no fact | `Unchanged: <eik> (<supplier>) is already <class\|without a class>.` | false |
| `FULL`, `BAD_FIELD` | `Refused: <words>; nothing changed.` | true |
| submit not OK | `Not changed: the change could not be recorded.` | true |

A success adds `Invoices of this supplier: <n>; closed months affected: <YYYY-MM>, ... .` (`none` when there is no
closed month). Example (invented), `{"eik":"204000010","class":"security"}`:

```
Set 204000010 (Example Guard Ltd) to security.
Invoices of this supplier: 14; closed months affected: 2026-09, 2026-10.
```

### 6.8 `get_month_pnl` (action `pnl`)

Title `Show the month's profit and loss`. Flags `MCP_TOOL_READ_ONLY`. Description (exact):

> Computes the profit and loss of one month. view accounting (default) shows what the documents support: sales net
> of VAT from the fiscal reports (or from the receipts where a report is missing, labelled so), tips apart,
> purchases from invoices by supplier class (by tax event date; fee invoices apart), fees, salaries, contributions
> and other taxes from explained bank and cash money, and the result; VAT paid or refunded is shown below the result,
> not in it. view real also subtracts the undocumented expenses (money explained as
> undocumented: shift pay, purchases without invoice, other) and shows shift pay owed by the shifts against shift pay
> paid. view both shows the two side by side. The month need not be closed; an open month's figures can change.
> Reads only; the real view is never exported.

Schema:

```json
{"type":"object","properties":{
 "month":{"type":"string","minLength":7,"maxLength":7,"description":"A month as YYYY-MM. Default: the previous month (devices: the last three months); required by export, close and reopen."},
 "view":{"type":"string","enum":["accounting","real","both"],"description":"accounting (default), real or both side by side."}},
 "additionalProperties":false}
```

Rules: wave4.md section 8. Amounts net of VAT for invoices when the company is VAT registered
(`CLOSETOOL_VAT_REGISTERED` = true, wave4 question 4); an invoice in another currency without a euro amount is listed
as "not counted". **Fees are counted once, from the money**: the `Fees` line is money explained `fee` plus money
matched to invoices of class `fees`; invoices of class `fees` are not in `Purchases` (they are listed under the
result as "fee invoices: documents of the fee line"). `Salaries` = money explained `salary`; `Contributions` =
`contributions`; `Other taxes` = `other_tax`; money explained `vat` is shown as `VAT paid to (refunded by) the tax
office` below the result. All figures are euro (wave4.md 6, currency).

Layout: first line `Profit and loss <M> (<open; figures can still change|closed on <date>|closed on <date>;
figures changed since>).`; with `both`, a header of 35 spaces, `accounting` and `      real`. Each row: the label
left-aligned and padded with spaces to 35 bytes, then one figure per view right-aligned in 10 bytes (`-` where the
row does not apply to the view), then for sales and tips `   (<note>)`. Rows in this order, a row whose figures are
all 0 left out except sales and result: `Sales net of VAT` (note: per register with sales, `<register>: <sources>`
joined by `; `, sources among `fiscal reports`, `Z sums`, `printed reports`, `receipts, a report missing`, joined by
` and `), `Tips collected (group A)` (note `passed to staff; not in the result`), `Purchases: <class>` in class order
1..7 and 9, `Purchases: unclassified (<n> EIKs)`, `Fees`, `Salaries`, `Contributions`, `Other taxes`, with real or
both `Undocumented: shift pay`, `Undocumented: purchases`, `Undocumented: other`, then `Result`. Below: `VAT paid to
the tax office: <x> EUR (not in the result).` (or `VAT refunded by the tax office: ...`); `Fee invoices: <n>
(invoice <id>, <gross> EUR[; ...]), documents of the fee line.`; with real or both `Shift pay owed by the shifts of
<M>: <o> EUR; paid as shift pay: <p> EUR documented by nothing, <r> EUR not yet paid or paid otherwise.` and `Card
income received by the bank: <v> EUR; card payments on the receipts: <c> EUR.` (the month's nights in `cardpay`);
`Not counted: <n> invoice[s] without a euro amount (invoice <id>[, ...]).`. A line with nothing to say is left out.
Example (invented), `{"month":"2026-11","view":"both"}`:

```
Profit and loss 2026-11 (open; figures can still change).
                                   accounting      real
Sales net of VAT                     21450.00  21450.00   (bar: fiscal reports; door: Z sums)
Tips collected (group A)              1820.40   1820.40   (passed to staff; not in the result)
Purchases: stock                     -6120.33  -6120.33
Purchases: rent                      -2500.00  -2500.00
Purchases: security                  -1350.00  -1350.00
Purchases: services                   -451.28   -451.28
Purchases: unclassified (2 EIKs)      -212.40   -212.40
Fees                                  -149.96   -149.96
Salaries                             -1500.00  -1500.00
Contributions                         -480.00   -480.00
Other taxes                            -35.00    -35.00
Undocumented: shift pay                     -  -2160.00
Undocumented: purchases                     -   -184.50
Result                                8651.03   6306.53
VAT paid to the tax office: 2310.00 EUR (not in the result).
Fee invoices: 1 (invoice 1290, 42.10 EUR), documents of the fee line.
Shift pay owed by the shifts of 2026-11: 3940.00 EUR; paid as shift pay: 2160.00 EUR documented by nothing, 1780.00 EUR not yet paid or paid otherwise.
Card income received by the bank: 9120.40 EUR; card payments on the receipts: 9105.40 EUR.
Not counted: 1 invoice without a euro amount (invoice 1288).
```

### 6.9 `export_month` (action `export`)

Title `Export the accountant's package`. Flags `MCP_TOOL_READ_ONLY`. Description (exact):

> For the pack program: returns one part of the accountant's package of a closed month as CSV (UTF-8, ';' separated,
> decimal point, dates YYYY-MM-DD, one header row): manifest (text), files (which source files to copy and the name
> each gets), bank_lines, fiscal, purchases or cash. Long parts come in pages; call again with offset. Only
> documented records are exported: undocumented expenses and the real profit and loss never are; the cash part ends
> with one line for the month's cash without documents as a net amount. Staff schedules and hours come from
> labour.export. Reads only.

Schema:

```json
{"type":"object","properties":{
 "month":{"type":"string","minLength":7,"maxLength":7,"description":"A month as YYYY-MM. Default: the previous month (devices: the last three months); required by export, close and reopen."},
 "part":{"type":"string","enum":["manifest","files","bank_lines","fiscal","purchases","cash"],"description":"The part to return."},
 "offset":{"type":"integer","minimum":0,"maximum":65535,"description":"Rows to skip; the last line of a cut answer gives it."}},
 "required":["month","part"],"additionalProperties":false}
```

Refused for a month that is not closed: `Refused: <YYYY-MM> is not closed; close it first.` (`is_error` true). CSV
rules: amounts with a decimal point and no code (bank amounts in the account's currency, the rest euro), empty for
none; a field holding `;`, `"` or a line break is written in `"` with `"` doubled; rows end with `\n`. `offset`
skips data rows (the header is always written); a cut part ends with the plain line `<k> more rows not shown; call
again with offset <n>.`. Columns:

| part | header |
|---|---|
| `files` | `part;file_id;drive_id;source_path;target_name` (statements: `01-bank/<label>-<YYYY-MM>-s<id>.<ext>` and, for a `source_file`, `01-bank/<label>-<YYYY-MM>-s<id>-source.<ext>`; fiscal scans: `02-fiscal/<label>-<payments\|vat>-<YYYY-MM>.<ext>` (the journal devices' Z journals are not `invoices` files: the pack program copies them from the month summary, 4.5); invoices of M: `03-purchases/<issue YYYY-MM-DD>-<EIK>-<number>.<ext>`, the number reduced to `A-Za-z0-9-`) |
| `bank_lines` | `account;booked;value;amount;balance_after;name;party_account;reference;bank_ref;kind;rows;match;explained_by` (`explained_by`: `invoice <number> <supplier>` joined by ` + `, `request <id>`, `fee`, `card income <night>`, `salary`, `contributions`, `vat`, `other tax`, `owner`, `own transfer <account>`, `in transit`, `refund`, `other: <note>`, and `no document` for `undocumented`; voided lines are left out) |
| `fiscal` | `register;device;vendor;serial;kind;source;currency;first_z;last_z;z_count;group_a;group_b;group_v;group_g;rate_a;rate_b;rate_v;rate_g;vat;cash;card;other;total;storno;receipts_cash;receipts_card;receipts_other;receipts_tips;receipts_refunds` (the receipts columns only on rows of mirrored devices) |
| `purchases` | `invoice_id;target_name;number;issue_date;tax_date;due_date;supplier;eik;vat_number;kind;net;vat;gross;currency;gross_eur;paid_by;paid_ref;class` |
| `cash` | `night;direction;amount;kind;category;counterparty;document` for entries put in and entries taken out that are matched to an invoice or a reason other than `undocumented`; then the counts `night;count;counted;book;difference`; then `;;<amount>;;;cash without documents;` (the net of money explained `undocumented` with a night in M) |
| `manifest` | text, below |

The manifest, one line each, in this order: `Package <M>`; `Closed <date> <HH:MM> by <person> (close <n>).`;
`Figures: bank net <a> EUR; cash net <b> EUR; invoices <c> EUR; receipts <d> EUR; fiscal <e> EUR.` (the stored
figures; `undocumented_cents` and `shift_pay_cents` belong to the real view and are left out, ruling 9); `Part files:
<n> files.`; `Part bank_lines: <n> lines, in <a> EUR, out <b> EUR, <all matched|<k> not matched>.`; `Part fiscal:
<n> rows.`; `Part purchases: <n> invoices, gross <g> EUR.`; `Part cash: <n> entries, <k> counts, cash without
documents <x> EUR.`; per account active in M `Account <id> <label> | <currency> | IBAN <iban> | statements <ids> |
closing <M> on <date>`; per device in use in M `Device <id> <label> | <vendor> | <register> | <pos <r>|not mirrored>
| <H payments>, <H vat>`; per live waiver `Waived: <item>[ for <label>[ (<kind> report)]] by <person> on <date>:
<note>.`; `In transit: <n> own transfers, <x> EUR.` or `In transit: none.` (`recon_transit`); `Staff schedule and
hours: labour export.`. Example (invented), `{"month":"2026-11","part":"manifest"}`:

```
Package 2026-11
Closed 2026-12-09 18:40 by Ana Petrova (close 1).
Figures: bank net 329.58 EUR; cash net 812.50 EUR; invoices 10840.20 EUR; receipts 25930.10 EUR; fiscal 25930.10 EUR.
Part files: 151 files.
Part bank_lines: 160 lines, in 6210.00 EUR, out -5880.42 EUR, all matched.
Part fiscal: 4 rows.
Part purchases: 142 invoices, gross 10840.20 EUR.
Part cash: 96 entries, 30 counts, cash without documents -2344.50 EUR.
Account 1 pay-old | EUR | IBAN LT123500010001234567 | statements 13 | closing 0.00 EUR on 2026-11-30
Account 2 wallet-eur | EUR | IBAN BG18XMPL91550123456789 | statements 14 | closing 3120.55 EUR on 2026-11-30
Device 1 bar-1 | daisy | bar | pos 2 | payments printed (file 1402, checked), vat printed (file 1403, checked)
Device 2 door-1 | datecs | door | not mirrored | payments Z sum Z 191-220 (30), vat Z sum Z 191-220 (30)
Waived: shifts by Ana Petrova on 2026-12-06: Nights of door-1 checked by hand.
In transit: none.
Staff schedule and hours: labour export.
```

Example (invented), `{"month":"2026-11","part":"bank_lines","offset":159}`:

```
account;booked;value;amount;balance_after;name;party_account;reference;bank_ref;kind;rows;match;explained_by
bank-main;2026-11-30;2026-11-30;-245.80;;Example Ice Ltd;BG95EXMP12341012345678;Invoice 0000001234;5120001;transfer_out;1;240;invoice 0000001234 Example Ice Ltd
```

### 6.10 `close_month` (action `close`) and `reopen_month` (action `reopen`)

`close`: title `Close a month`, flags 0. Description (exact):

> Closes a month once every step is done or waived and it is the 8th of the next month or later: stores the month's
> figures, after which bank statements, lines, matches and fiscal reports of that month are refused until it is
> reopened. Refused with the open steps listed when the month is not ready. Then build the package with the pack
> program. The change is immediate.

Schema:

```json
{"type":"object","properties":{
 "month":{"type":"string","minLength":7,"maxLength":7,"description":"A month as YYYY-MM. Default: the previous month (devices: the last three months); required by export, close and reopen."}},
 "required":["month"],"additionalProperties":false}
```

Steps: `monthcheck_check`; before submitting, first failing wins: closed (`Refused: <M> is already closed; nothing
changed.`); every item `BEFORE_BOOKS` (`Refused: <M> is before the books; nothing changed.`); an item 1..8 neither
done nor waived (`Refused: <M> is not ready: <item>, <item>. Nothing changed.`, the items in checklist order);
before the 8th of M+1 (`Refused: <M> can be closed from <date>; nothing changed.`). Then submit `monthend.close`
with `monthcheck_figures`.

| outcome | text | `is_error` |
|---|---|---|
| `closed` | `Closed <M>.` then `Figures stored: bank net <a> EUR; cash net <b> EUR; invoices <c> EUR; receipts <d> EUR; fiscal <e> EUR; undocumented <u> EUR; shift pay <s> EUR.` and `Build the package with the pack program, send it, then confirm package_sent.` | false |
| `ALREADY`, `TOO_EARLY`, `BAD_MONTH`, `BAD_FIELD`, `FULL` | `Refused: <words>; nothing changed.` (6.1) | true |
| submit not OK | `Not closed: the change could not be recorded.` | true |

Example (invented), `{"month":"2026-11"}` on 2026-12-09:

```
Closed 2026-11.
Figures stored: bank net 329.58 EUR; cash net 812.50 EUR; invoices 10840.20 EUR; receipts 25930.10 EUR; fiscal 25930.10 EUR; undocumented 2344.50 EUR; shift pay 3940.00 EUR.
Build the package with the pack program, send it, then confirm package_sent.
```

`reopen`: title `Reopen a closed month`, flags `MCP_TOOL_DESTRUCTIVE`. Description (exact):

> Reopens a closed month so that its books can be changed; give the reason (at most 56 bytes). The package already
> sent becomes out of date: close the month again and send the new package. The change is immediate.

Schema:

```json
{"type":"object","properties":{
 "month":{"type":"string","minLength":7,"maxLength":7,"description":"A month as YYYY-MM. Default: the previous month (devices: the last three months); required by export, close and reopen."},
 "reason":{"type":"string","minLength":1,"maxLength":56,"description":"Why it is reopened: 1 to 56 bytes without line breaks."}},
 "required":["month","reason"],"additionalProperties":false}
```

Steps: `reason` 1..56 bytes, valid UTF-8, no control byte; before submitting, a month that is not closed: `Refused:
<M> is not closed; nothing changed.`. Submit `monthend.reopen` (`note` = `reason`, zero padded).

| outcome | text | `is_error` |
|---|---|---|
| `reopened` | `Reopened <M> (reopen <n>): <reason>.` then `The package of <M> is out of date: fix the books, close the month again and send the new package.` | false |
| `NOT_CLOSED`, `BAD_MONTH`, `BAD_FIELD` | `Refused: <words>; nothing changed.` (6.1) | true |
| submit not OK | `Not reopened: the change could not be recorded.` | true |

Example (invented), `{"month":"2026-11","reason":"Late supplier invoice found"}`:

```
Reopened 2026-11 (reopen 1): Late supplier invoice found.
The package of 2026-11 is out of date: fix the books, close the month again and send the new package.
```

## 7. Tests the implementers write

**fiscal**: layouts; each rejection of 4.2; devices replaced mid-month (two devices of one register), a device
added on the 17th and one retired on the 9th of the same month, a device moved to another register from the first of
a month (same serial, two records); five devices of two vendors on two registers; reports replaced, `CHECKED`
protection, the same report again (nothing), one key per source; `fiscal_vat_ok` with rates 0, 9, 20 % and rounding
over 31 Z reports; `fiscal_device_check` for a `NONE` device: both sums held, a month with `z_count` 0, a Z gap, a
printed report agreeing and one disagreeing, a Z gap judged against the latest earlier month with Z reports (a
month with `z_count` 0 in between gives no gap); `fiscal_compare` within and beyond tolerance with `NONE` devices on the
same register not compared with receipts; `fiscal_register_month` mixing sums, printed figures and receipts; leva
months not compared; files missing; capacity; replay; through `hub` with `sales_module`.

**fiscal-month** (4.5, its own repository): fixtures with a full month, a missing Z, a Z after midnight on the
1st, a periodic report of the month and one of another range (ignored), payments not adding up; the log prints no
amount.

**monthend**: layouts; each rejection of 5.2 (also `TOO_EARLY` at 23:59 of the 7th and accepted at 00:00 of the 8th
local, in summer and winter); marks: confirm, waive per subject, withdraw, the same again; close and reopen cycles
with `closes`/`reopens`; classes; replay.

**monthcheck**: `monthcheck_check` for every item and gap with invented slices (an account opened in
mid-month, one closed in mid-month, a device waived, an unbalanced match); `changed` after a cash entry is added to a
closed month; the watch: each of the five raises once, in order, at most one per tick, not before its day; replay.

**closetool**: every example byte for byte; argument errors; `close` refusals and success with the figures; `export`
of every part for an invented closed month, paging, the cash line, and that no row of `undocumented` money appears in
`bank_lines` except as `no document`; `pnl` both views with VAT net, credit notes, unclassified suppliers, receipts
fallback; `confirm` with `mark` waive and withdraw, a device waiver with `kind`; `submit_fiscal_report` refusing
`figures` keys of the other kind; the merged family schema validates (`month`, `device`, `kind` shared; `note` 48
and `reason` 56 bytes apart); a `c_fuzz` target over the arguments of all eleven actions.

## 8. Implementation tasks

| task | paths | depends on |
|---|---|---|
| T401-eutime | `lib/fmt/eutime/**` | - |
| T400-sales | `systems/club/money/sales/**` | T401-eutime (tests only) |
| T401-monthend | `systems/club/books/monthend/**` (5.1–5.3, 5.6: the leaf) | T401-caps, T401-eutime |
| T402-fiscal | `systems/club/books/fiscal/**` | T400-sales, T401-monthend |
| T402-monthcheck | `systems/club/books/monthcheck/**` (5.4–5.6) | T401-monthend, T401-bankbook, T401-recon, T402-fiscal, T402-alerts, `shifts`, `cal`, `ledger`, `invoices` |
| T402-closetool | `systems/club/books/closetool/**` | T402-monthcheck, T401-booktool-match (shared line texts), `cardpay` |
| T404-datecs-month | outside this repository, next to the journal parser (4.5) | - (the JSON of 4.5 is the contract) |

## 9. Departures and open questions

Departures: the close readiness is judged by the tool (wave4 ruling 8), because it reads eleven slices; the reactor
keeps the rules that need only its own slice. Outside modules are not frozen; drift is flagged (ruling 5).

Open questions for the lead:

1. **Fiscal figures from receipts only.** If the owner prefers not to type or read the report figures, `fiscal` could
   hold only the two files per device and the P&L could use the receipts. *Recommendation:* keep the figures; the
   reader extracts them, and the comparison is the only check that the POS mirror equals the device.
2. **Per-device instead of per-register comparison.** `sales` folds per register kind, not per POS register.
   *Recommendation:* compare per register kind; the mirrored devices of one register kind in one month are summed.
   Devices outside the mirror are checked on their own (4.3).
3. **`changed` covers four outside figures.** Shifts changing after close (a late time fix) will flag the month.
   *Recommendation:* keep; reopening is cheap and the package must match the books.
4. **Journal-device receipts stay outside `sales`.** The month summary gives month figures only, so night totals
   and the staffing rule do not see those sales. *Default chosen:* the `shifts` item stays open in a month with an
   active journal device until a person waives it (5.4, code `UNSEEN_NIGHTS`), and coverage answers `incomplete`
   (labour.md 4.7). *Recommendation:* a later wave adds a per-night, per-hour feed from the same journals (wave4
   question 14).
5. **A payments report from a print-only device.** Н-18's periodic report lists VAT groups, not payment types. If a
   till cannot print payment types for a date range, the person waives the payments report of that device (by
   kind, 5.1), and the package's `fiscal` CSV carries the payment split from the mirrored receipts.
   *Recommendation:* try once on the device on the 8th; keep the waiver path.
