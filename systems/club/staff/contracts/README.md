# contracts: labour contracts, position roles and approved schedules

Keeps the labour contracts of the people who work shifts, which shift positions count as bar or door staff, and the
approved schedule of each month; computes labour findings and the staffing of a night from the recorded shifts, and
raises labour notifications on `CLUB_TICK`. The contract is `plan/wave4/labour.md` sections 3 and 4.

Status: header and stubs; the implementation is task T403-contracts.

## Slice

| slice id | struct | bytes |
|---|---|---|
| `CONTRACTS_SLICE` (21) | `contracts_slice_t`: `contracts[64]` (72), `roles[32]` (8), `approvals[240]` (40), `approved_rows[8192]` (32), `staging[256]` (32), twelve u32 | 284,848 |

## Decisions where the contract is silent

- The scalar tail is `staging_month`, `n_staged`, `n_contracts`, `n_approvals`, `n_approved_rows`, `n_rejected`,
  `approvals_made` and five reserved u32, which brings the slice to the contract's 284,848 bytes.
- Finding 12 is three rules: `NOT_APPROVED` 12, `APPROVED_LATE` 14, `CHANGED_SINCE_APPROVAL` 15.
- `contracts_fingerprint_t` (16): shifts, minutes, hash. `contracts_coverage_t` (440): the night, a clock-change
  flag, and per register (bar, door) 24 hour buckets, turnover per staff-hour, declared staff minutes, the first
  failing hour per rule (`CONTRACTS_NO_HOUR` when none), `fails`, `incomplete`, `ok`.
