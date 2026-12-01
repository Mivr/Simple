# monthcheck: the month-end checklist and its watch

No event types, no fold, no slice. Computes the checklist of a month from the `books` slices and the slices of the
modules they explain, the fingerprint figures of a close, and raises the month-end notifications on `CLUB_TICK`.
Nothing in `books` depends on it. The contract is `plan/wave4/close.md` sections 5.4 to 5.6.

Status: header and stubs; the implementation is task T402-monthcheck.

## Decisions where the contract is silent

- `monthcheck_inputs_t` also holds `invoice_texts` (`INVOICES_TEXTS_SLICE`): `invoices_check_fields` needs it and
  returns 0 without it. The watch therefore reads eleven slices (`MONTHCHECK_READ_SLICES`).
- `monthcheck_item_t` (32): state, problem code (`monthcheck_code_t`), subject, day, count, amount, target day.
- `monthcheck_t` (304): nine items, the month, the first day it can be closed, `closed`, `ready`, `changed`.
- `MONTHCHECK_EURO_FROM_DAY` is 2026-02-01: earlier months are checked in leva.
