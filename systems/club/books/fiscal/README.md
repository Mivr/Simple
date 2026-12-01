# fiscal: fiscal devices and their monthly reports

Keeps the fiscal devices (vendor, register kind, whether `clubd` mirrors their receipts) and the figures of their two
monthly reports, and checks them against the mirrored receipts or the device's own Z sums. Pure; reads `monthend`.
The contract is `plan/wave4/close.md` section 4.

Status: header and stubs; the implementation is task T402-fiscal.

## Slice

| slice id | struct | bytes |
|---|---|---|
| `FISCAL_SLICE` (58) | `fiscal_slice_t`: `devices[8]` (72), `reports[1024]` (72), four u32 | 74,320 |

## Decisions where the contract is silent

- `fiscal_expected_t` (88): cash, card, other, total, tips, refunds, the four expected VAT turnovers, nights.
- `fiscal_device_check_t` (96): `held` and `files` as `FISCAL_HELD_*` bits per (kind, source), `vat_ok`, `z_gap`,
  `printed_agrees`, `ok`, the previous month's last Z and this month's first Z, and `PRINTED − ZSUM` per figure.
- `fiscal_compare_t` (344): the expected figures, the summed `PRINTED` figures of the mirrored devices and their
  difference from the receipts per figure (VAT index 4 is not compared; `vat_ok` covers it), the `ZSUM` figures of the
  devices outside the mirror, and the flags of the contract.
- `fiscal_register_month_t` (88): payments and VAT figures, device count and `from_receipts`.
- `fiscal_device_by_serial` returns the record or NULL.
