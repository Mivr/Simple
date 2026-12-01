# bankbook: bank accounts, statements and statement lines

Keeps the venue's bank and payment accounts (with the days each was active), the statements imported for them and
every statement line with its three texts. Pure; reads `MONTHEND_SLICE` to refuse changes to a closed month. The
contract is `plan/wave4/books.md` sections 2 to 4.

Status: header and stubs; the implementation is task T401-bankbook.

## Slice

| slice id | struct | bytes |
|---|---|---|
| `BANKBOOK_SLICE` (56) | `bankbook_slice_t`: `accounts[16]` (72), `statements[1024]` (64), `lines[16384]` (96), `pool[2 MiB]`, eight u32 | 3,736,736 |

## Decisions where the contract is silent

- `iban` and `label` are `char` arrays; limits above `INT_MAX` (`BANKBOOK_BALANCE_MAX_CENTS`, `BANKBOOK_NO_BALANCE`)
  are `static const int64_t`.
- Word lookups return `bool` and write the value (`bankbook_kind_from_name`), because kind 0 `unknown` is a word.
- `bankbook_space_t` holds used and free counts of accounts, statements, lines and pool bytes.
