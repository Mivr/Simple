# monthend: what people state about a month, and its close

The leaf state module of the `books` subsystem: confirmations and waivers of checklist items, the close and reopen of
a month with the fingerprint of its figures, and the expense class of each supplier. It reads only its own slice and
depends on nothing else in `books`, so `bankbook`, `recon` and `fiscal` call `monthend_month_closed`. The contract is
`plan/wave4/close.md` sections 5.1 to 5.3 and 5.6.

Status: header and stubs; the implementation is task T401-monthend.

## Slice

| slice id | struct | bytes |
|---|---|---|
| `MONTHEND_SLICE` (59) | `monthend_slice_t`: `months[240]` (96), `marks[2048]` (72), `classes[512]` (24), four counters | 182,800 |

## Decisions where the contract is silent

- Texts (`note`, `eik`) are `char` arrays; the contract's `u8[n]` is the same bytes.
- A month row exists only after its first close; `state` is `MONTHEND_STATE_OPEN` 1 or `MONTHEND_STATE_CLOSED` 2.
- A waiver's `report` uses `MONTHEND_REPORT_BOTH` 0, `PAYMENTS` 1, `VAT` 2 (equal to `fiscal`'s report kinds).
- `monthend_class(slice, eik)` takes the EIK as text; word lookups return `bool` and write the value.
