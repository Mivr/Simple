# recon: matches of money and what explains it

Keeps matches: balanced groups of money (bank lines, cash ledger entries) and explanations (invoices, payment
requests, reasons), with every allocation in euro cents. Pure; reads `bankbook`, `ledger`, `invoices`, `payreq` and
`monthend`. The contract is `plan/wave4/books.md` sections 5 and 6.

Status: header and stubs; the implementation is task T401-recon.

## Slice

| slice id | struct | bytes |
|---|---|---|
| `RECON_SLICE` (57) | `recon_slice_t`: `matches[16384]` (32), `members[40960]` (40), allocations and unbalanced counts per subject, `months[240]`, text references, `pool[512 KiB]`, eight u32 | 3,245,984 |

## Decisions where the contract is silent

- `recon_open_t` (32 bytes): counts and absolute sums of unmatched lines and cash entries, and the first id of each.
- `recon_transit_t` (16 bytes): count and euro sum.
- `RECON_UNDOCUMENTED_ALL` 0 selects every undocumented class in `recon_reason_sum`.
- Word lookups return `bool` and write the value.
