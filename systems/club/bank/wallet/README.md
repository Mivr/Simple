# wallet: the Viva wallet's balances, saved beneficiaries and transactions

The second state module of the `bank` subsystem. It mirrors what the `viva` adapter reads from the Viva wallet: one
balance per wallet, the list of saved beneficiaries (IBAN, currency, archived, both names) and, once Viva issues the
credentials, the wallet's own transactions. It never moves money. Pure: no allocation, no statics that change, no
recursion, no I/O. The contract is `plan/wave3/bank.md` section 5 on top of `plan/wave3.md` and `plan/wave2.md`.

Depends on `//lib/base/core`, `//lib/rt/ev`, `//lib/rt/rxwire` and `//systems/club/base/kit`. The reactor fills
`rx_emit_t` itself, as `rx_emit` would.

## Events

Version 1, rank 0. Commands `EV_EPHEMERAL` (from `viva_parse`), facts `EV_DURABLE`.

| id | name | payload | bytes |
|---|---|---|---|
| 0x0C08 | `wallet.put_balance` | `wallet_balance_t` | 48 |
| 0x0C09 | `wallet.put_beneficiary` | `wallet_beneficiary_t` | 72 |
| 0x0C0A | `wallet.put_beneficiary_name` | `wallet_name_t` | 72 |
| 0x0C0B | `wallet.put_txn` | `wallet_txn_t` | 72 |
| 0x0C48 | `wallet.balance_set` | `wallet_balance_t` | 48 |
| 0x0C49 | `wallet.beneficiary_set` | `wallet_beneficiary_t` | 72 |
| 0x0C4A | `wallet.beneficiary_named` | `wallet_name_t` | 72 |
| 0x0C4B | `wallet.txn_set` | `wallet_txn_t` | 72 |
| 0x0C4C | `wallet.rejected` | `wallet_rejected_t` | 24 |

`wallet_module`: fold `wallet_fold` on `WALLET_SLICE` (`CLUB_SLICE_BANK + 1`) for the five facts; reactor
`wallet_react`, rank `CLUB_RANK_DOMAIN`, the four commands in, reads `WALLET_SLICE`, emits the five facts,
`max_emit` 8. Layouts are pinned by `_Static_assert` in `wallet.h` and by `wallet_layout_test`. Little-endian, no
implicit padding, reserved bytes zero, texts NUL-padded after their length (a full field has no terminator).

## Ids and IBANs

- `wallet_id_from_text`: 36 characters with dashes at 8, 13, 18, 23 or 32 hex digits (either case) give the 16 raw
  bytes; 1 to 19 decimal digits, the first not `0`, give the value as 8 little-endian bytes in bytes 0..7 and zero in
  8..15. Anything else (20 digits, `0`, a leading zero, a sign, spaces) is false and leaves `account` untouched.
- `wallet_id_to_text`: the decimal form when bytes 8..15 are zero, else the 36-character lower-case UUID. It needs
  `cap` at least the length (36 for a UUID, so a `WALLET_ID_TEXT_MAX` buffer is enough), adds a NUL only when `cap`
  is larger, and returns the length, or 0 (nothing written) when `cap` is too small or an argument is NULL.
- `wallet_iban_ok`: 15 to 34 bytes, two letters `A-Z`, two digits, then `A-Z` and `0-9` only, and the ISO 13616
  check (the first four moved to the end, letters as 10..35, the number mod 97 is 1). No spaces, no lower case.

## The reactor

Every fact copies `corr` and `mono_ms` of its command. A command whose `ev_get` fails (type, version or size), a
fact, an unknown type and NULL arguments produce nothing. Checks run in this order; the first failure emits one
`wallet.rejected` (`record`: the account or `txn_id` as received, zero for a balance; `command`; `reason`).

| command | checks, in order | facts |
|---|---|---|
| `put_balance` | `BAD_FIELD` (wallet 0, currency 0 or above 999, primary above 1, reserved); `BAD_AMOUNT` (amount, available or overdraft beyond +-`WALLET_BALANCE_MAX_CENTS`); `BAD_TIME` (`changed_utc <= 0`); `FULL` (a new wallet while 8 are held) | nothing when amount, available, overdraft, currency and primary are stored as given (a newer `changed_utc` alone is nothing); else `balance_set` |
| `put_beneficiary` | `BAD_FIELD` (a flag other than `ARCHIVED`, currency above 999, reserved); `BAD_IBAN` (`iban_len` outside 15..34, bytes after it, `wallet_iban_ok` false); end marker: `BAD_FIELD` for reserved only | gone facts, then nothing when stored, not gone, with the same IBAN, `ARCHIVED` bit and currency; else `beneficiary_set` with `prev_account` zero; a new account while 128 are held: `rejected FULL` after the gone facts |
| `put_beneficiary_name` | `BAD_FIELD` (field not 1 or 2, flags above 1, `len` above 52, bytes after `len`, a byte below 0x20, reserved); `UNKNOWN` (no stored beneficiary with that id; a gone one is stored) | nothing when the stored text and its cut flag are equal; else `beneficiary_named` |
| `put_txn` | `BAD_FIELD` (`txn_id` zero, `text_len` above 20, bytes after it); `BAD_AMOUNT` (amount or balance after beyond the limit); `BAD_TIME` (`created_utc <= 0`) | nothing when a kept transaction is byte-equal; else `txn_set` |

Gone detection: the adapter puts one complete list in ascending account order, each command naming the account
before it in `prev_account` (zero for the first), and ends it with an all-zero account whose `prev_account` is the
last one. A command marks each stored beneficiary that is not gone and lies strictly between `prev_account` and
`account` (for the end marker: strictly above `prev_account`), in ascending order, at most
`WALLET_GONE_PER_COMMAND` (7), with a `beneficiary_set` of its stored values, `prev_account` zero and flags
`GONE` plus its `ARCHIVED` bit. The rest are found by the next pull. A put out of order (`prev_account` not below
`account`) marks nothing. At most 7 gone facts and one more fact: never above `WALLET_MAX_EMIT`.

## The fold

| fact | effect |
|---|---|
| `balance_set` | replace the wallet or insert it, ascending by wallet id |
| `beneficiary_set` | replace or insert, ascending by account bytes; IBAN, currency, `ARCHIVED` and `GONE` from the fact; names and the two cut flags are kept |
| `beneficiary_named` | the beneficiary name (`NAME_CUT` 4) or friendly name (`FRIENDLY_CUT` 8) and its cut flag |
| `txn_set` | update a kept transaction with that id in place, else write slot `txn_next` of the ring (the oldest when full) and move `txn_next`; `newest_txn_utc` keeps the maximum `created_utc` ever folded |
| `rejected` | `n_rejected` + 1, saturating |

A fact it cannot apply counts `n_rejected` and changes nothing else: a wrong version, a payload the reactor would
refuse (a fact may also carry `GONE`; an all-zero account is not a fact), a name for an unknown account, a new
wallet or beneficiary in a full table. Applying a fact twice gives the bytes of applying it once, and the facts of
a run folded into a zeroed slice give the same bytes.

## The slice

One `wallet_slice_t` of 316,320 bytes; a zeroed slice is the empty wallet.

| part | capacity | bytes | full |
|---|---|---|---|
| `wallets` (`wallet_balance_t`), ascending by wallet | `WALLET_WALLETS_CAP` 8 | 384 | `FULL` |
| `payees` (`wallet_payee_t`: account, IBAN, flags, currency, both names), ascending by account | `WALLET_BENEFICIARIES_CAP` 128; gone ones keep their slot | 20,992 | `FULL` |
| `txns` (`wallet_txn_t`), ring | `WALLET_TXNS_CAP` 4,096; slots `0 .. n_txns` are kept | 294,912 | the oldest is overwritten |
| `newest_txn_utc`, `n_wallets`, `n_payees`, `n_txns`, `txn_next`, `n_rejected`, `reserved` | | 32 | |

## Selectors

NULL slices and outputs, an empty IBAN and a `cap` of 0 give NULL, 0 or the empty text.

| function | returns |
|---|---|
| `wallet_balances` | the wallets ascending by id, at most `cap` |
| `wallet_primary` | the wallet of that currency with `primary` 1, else its lowest wallet, else NULL |
| `wallet_payee` | the record by account, also when gone |
| `wallet_payee_by_iban` | the first record by account order with that IBAN, not gone, not archived; else the first archived one |
| `wallet_payees` | records not gone (and not archived unless asked), ascending by friendly name bytes, then name bytes (a shorter prefix first), then account; the first `cap` of that order |
| `wallet_payee_name`, `wallet_payee_friendly`, `wallet_payee_iban` | the stored texts |
| `wallet_txn_count`, `wallet_newest_txn_utc` | `n_txns`, `newest_txn_utc` |
| `wallet_txns_between` | kept transactions with `from <= created_utc < to`, newest first, equal times by ascending `txn_id`; the newest `cap` |

## Readings of the contract

- The end marker is checked only for reserved bytes (the general rule of section 3); its other fields are ignored.
- `put_beneficiary` with currency 0 is accepted: the contract refuses only above 999.
- The `BAD_AMOUNT` check of `put_txn` covers `balance_after_cents` as well as `amount_cents`.
- Equal times in `wallet_txns_between` are ordered by ascending `txn_id`, so the order does not depend on the ring.
- `wallet_id_to_text` of an id whose bytes 8..15 are zero always prints decimal, also when the value has 20 digits
  or is 0, which `wallet_id_from_text` refuses; such ids do not come from Viva.

## Tests

`wallet_layout_test` (sizes, offsets, ids, type table, module), `wallet_id_test` (IBANs of several countries,
every failure, id round trips), `wallet_balance_test`, `wallet_payee_test`, `wallet_name_test`, `wallet_txn_test`
(each check with its reason and order, sets, unchanged puts, gone detection, selectors), `wallet_fold_test` (each
fact, malformed facts, twice is once), `wallet_capacity_test` (the last free slot, then full; the ring overwrite),
`wallet_select_test`, `wallet_scenario_test` (pulls interleaved with changes, replay into a zeroed slice) and
`wallet_hub_test` (the module in `systems/club/base/hub`, commands run and replayed into a fresh hub). Fixture:
`tests/wlfx.c`; every IBAN, id, name and amount is invented.

## Layout

`src/wallet_types.c` (type table, module), `src/wallet_id.c` (ids, IBAN), `src/wallet_check.c` (payload checks),
`src/wallet_find.c` (lookups), `src/wallet_react.c` and `src/wallet_react_payee.c` (reactor),
`src/wallet_fold.c` and `src/wallet_fold_payee.c` (fold), `src/wallet_select.c` and `src/wallet_lists.c`
(selectors).
