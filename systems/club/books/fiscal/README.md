# fiscal: fiscal devices and their monthly reports

Keeps the fiscal devices (vendor, register kind, whether `clubd` mirrors their receipts) and the figures of their two
monthly reports, and checks them against the mirrored receipts or the device's own Z sums. Pure; reads `monthend`.
The contract is `plan/wave4/close.md` section 4.

## Slice

| slice id | struct | bytes |
|---|---|---|
| `FISCAL_SLICE` (58) | `fiscal_slice_t`: `devices[8]` (72), `reports[1024]` (72), four u32 | 74,320 |

Devices sit at `device - 1`; reports are kept ascending by month, device, kind, currency and source, one per key.

## Commands and refusals

- `fiscal.put_device`: `BAD_FIELD`, `BAD_DATE`, `UNKNOWN`, `FIXED`, a serial in use on overlapping days (`BAD_FIELD`),
  equal (no fact), `FULL`, else `fiscal.device_set` with the new id `n_devices + 1` when `device` is 0.
- `fiscal.put_report`: `BAD_FIELD`, `UNKNOWN`, `BAD_DATE`, `BAD_AMOUNT`, `NOT_ACTIVE`, `CLOSED` (the month is closed in
  `monthend`), equal (no fact), `PERSON_DECIDED`, `FULL`, else `fiscal.report_set`.
- At most one fact per command. The fold counts `fiscal.rejected` and every fact it cannot apply in `n_rejected`.

## Decisions where the contract is silent

- `fiscal_expected_t` (88): cash, card, other, total, tips, refunds, the four expected VAT turnovers, nights.
- `fiscal_device_check_t` (96): `held` and `files` as `FISCAL_HELD_*` bits per (kind, source), `vat_ok`, `z_gap`,
  `printed_agrees`, `ok`, the previous month's last Z and this month's first Z, and `PRINTED − ZSUM` per figure.
- `fiscal_compare_t` (344): the expected figures, the summed `PRINTED` figures of the mirrored devices and their
  difference from the receipts per figure (VAT index 4 is not compared; `vat_ok` covers it), the `ZSUM` figures of the
  devices outside the mirror, and the flags of the contract.
- `fiscal_register_month_t` (88): payments and VAT figures, device count and `from_receipts`.
- `fiscal_device_by_serial` returns the record or NULL; `fiscal_devices` returns how many pointers it wrote.
- Refusal facts of `put_device` carry `month_day` 0 and the command's `device`; those of `put_report` carry its key.
- `OTHER_GROUPS` on a payments report is `BAD_FIELD`. `ZSUM` with `z_count` above 0 needs `last_z`; the count is held
  to `last_z − first_z + 1` only when Z numbers are given. Labels are not required to be unique (the tool checks).
- `put_device` is not refused for a closed month; the contract lists `CLOSED` for reports only.
- Group VAT rounds half away from zero, so a negative turnover mirrors a positive one.
- `fiscal_device_check` takes, per (kind, source), the EUR report, else the report in another currency.
  `printed_agrees` applies to devices outside the mirror: every held `PRINTED` report has a `ZSUM` of its kind in the
  same currency within `FISCAL_TOLERANCE_CENTS` per figure (true when none is printed); it is 0 for a `POS` device.
  `vat_ok` needs a VAT report and every held one adding up. The Z range of a month is its payments `ZSUM` when that
  has Z reports, else its VAT `ZSUM`.
- `fiscal_compare` and `fiscal_register_month` count only EUR reports. `has_payments`, `has_vat`, `files_ok` and
  `vat_ok` describe the summed `PRINTED` reports of the mirrored devices; `other_groups` also covers the VAT `ZSUM` of
  devices outside the mirror. With no device of the register kind in use the comparison is `ok`. Register kind other
  has no receipts.
- `fiscal_register_month` takes the receipts for a kind of report when a mirrored device in use lacks its EUR
  `PRINTED` report of that kind (receipts are per register kind, so they replace the mirrored reports of that kind
  whole), or when no device of the register kind is in use and receipts exist. The VAT from receipts is group Б at 20 %.

## Layout

`src/fiscal_valid.c` field checks, `fiscal_react*.c` the reactor, `fiscal_fold.c` the fold, `fiscal_select.c` the
records, `fiscal_vat.c` VAT and expected figures, `fiscal_check.c` one device's month, `fiscal_compare.c` a register's
month. Tests use the fixture `tests/fifx.*`.
