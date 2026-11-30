# Wave 3 contract: `bank` (card income, the Viva wallet, payment requests)

*2026-11-30 · task T300-bank · binds `systems/club/bank/cardpay`, `wallet`, `payreq`, `banktool`*

## 1. Purpose and scope

`bank` mirrors the venue's Viva card payments and compares them, night by night, with the card payments of the
fiscal receipts already mirrored in `sales`; it mirrors the Viva wallet's balances and saved beneficiaries; and it
keeps payment requests that a person pays in the Viva app. It raises two notifications: an overdue payment request
and a final night whose Viva card money exceeds its fiscal card money.

Out of scope: moving money (no tool, no command, no adapter call ever sends a transfer, a refund or a payout);
issuing or changing fiscal receipts (`clubd` cannot; it suggests lines a person rings up on the bar till); invoices
(`invoices` owns them and the link "invoice X is paid by request Y"); the wallet's own transaction list beyond
storing it (not readable until Viva issues credentials; section 5.4); matching wallet transactions to requests
automatically (later, when transactions are readable; the command already carries the field, 6.1); calls to Viva
(`viva` adapter, `plan/wave3/viva.md`).

Binding: `plan/wave3.md` (all of it; sections 2, 3, 6, 7, 8) on top of `plan/wave2.md` sections 2, 3, 4, 7, 8, 9
and every ruling of its section 11. The headers `cardpay.h`, `wallet.h`, `payreq.h` and `banktool.h` are the code
form of this file: names, types, constants and signatures are fixed. Style: include guards, no comments, no macros,
no one- or two-letter identifiers in new code (`tasks/STYLE.md`).

## 2. Words

- **Night** N: `eutime_night(utc, CLUB_UTC_OFFSET_S)`, noon to noon local time (`plan/wave2.md` rule 6).
  **Local day** D: `eutime_local_day(utc, CLUB_UTC_OFFSET_S)`, midnight to midnight. A due date and a paid date are
  local days; the fixed selector `payreq_status` returns the paid local day in its `paid_day` argument.
- **Viva sale**: one row of Viva's card transaction list (`cardpay_sale_t`). **Till sale**: a sale whose terminal
  is one of the venue's tills (flag `CARDPAY_FLAG_TILL`, set by the adapter from `VIVA_TILL_TERMINALS`; every sale
  when the key is absent). **Counted sale**: status `FINISHED` and Viva transaction type `CARDPAY_TYPE_CHARGE` (5);
  `cardpay_counted(sale)`. Viva's `Amount` already contains the tip.
- **Viva card money of night N**: the sum of `amount_cents` of counted till sales of N, tips included.
- **Fiscal card money of night N**: `sales_night(N)->card_cents` (all registers, sales minus refunds; it contains
  the tip line when the tip was paid by card). **Fiscal tips**: `sales_night(N)->tip_cents`.
- **The tip split comes from the receipts.** Since the new terminals, tips are entered on the till as the tip line
  and Viva receives the whole amount with `TipAmount` 0. The comparison is on totals including tips; tools show tips
  from the receipts, and Viva's own tip figure only when it is not zero (older nights). Nothing here expects Viva to
  carry tips.
- **Difference** = Viva card money - fiscal card money. **Gap**: a difference above `CARDPAY_GAP_MIN_CENTS` (1.00
  euro) on a night that is final on both sides.
- **Final**: on the Viva side `cardpay_night_final` (the adapter's mark has passed the end of the night, and it
  passes it only 6 hours after the night ended, `viva.md` 9.4); on the fiscal side `sales_night_final`.

## 3. Event types

Version 1, rank 0. Commands `EV_EPHEMERAL`, facts `EV_DURABLE`. 23 of the 24 ids of the budget (one left).

| id | name | kind | payload | bytes | emitted by | consumed by |
|---|---|---|---|---|---|---|
| 0x0C00 | `cardpay.put_sale` | command | `cardpay_sale_t` | 48 | `viva_parse` | `cardpay_react` |
| 0x0C01 | `cardpay.put_taken_up_to` | command | `cardpay_taken_up_to_t` | 8 | `viva_parse` | `cardpay_react` |
| 0x0C40 | `cardpay.sale_set` | fact | `cardpay_sale_t` | 48 | `cardpay_react` | `cardpay_fold` |
| 0x0C41 | `cardpay.taken_up_to` | fact | `cardpay_taken_up_to_t` | 8 | `cardpay_react` | `cardpay_fold` |
| 0x0C42 | `cardpay.rejected` | fact | `cardpay_rejected_t` | 24 | `cardpay_react` | `cardpay_fold` |
| 0x0C08 | `wallet.put_balance` | command | `wallet_balance_t` | 48 | `viva_parse` | `wallet_react` |
| 0x0C09 | `wallet.put_beneficiary` | command | `wallet_beneficiary_t` | 72 | `viva_parse` | `wallet_react` |
| 0x0C0A | `wallet.put_beneficiary_name` | command | `wallet_name_t` | 72 | `viva_parse` | `wallet_react` |
| 0x0C0B | `wallet.put_txn` | command | `wallet_txn_t` | 72 | `viva_parse` | `wallet_react` |
| 0x0C48 | `wallet.balance_set` | fact | `wallet_balance_t` | 48 | `wallet_react` | `wallet_fold` |
| 0x0C49 | `wallet.beneficiary_set` | fact | `wallet_beneficiary_t` | 72 | `wallet_react` | `wallet_fold` |
| 0x0C4A | `wallet.beneficiary_named` | fact | `wallet_name_t` | 72 | `wallet_react` | `wallet_fold` |
| 0x0C4B | `wallet.txn_set` | fact | `wallet_txn_t` | 72 | `wallet_react` | `wallet_fold` |
| 0x0C4C | `wallet.rejected` | fact | `wallet_rejected_t` | 24 | `wallet_react` | `wallet_fold` |
| 0x0C10 | `payreq.request` | command | `payreq_request_t` | 72 | `banktool` | `payreq_react` |
| 0x0C11 | `payreq.put_reason` | command | `textparts_part_t` | 72 | `banktool` | `payreq_react` |
| 0x0C12 | `payreq.mark_paid` | command | `payreq_paid_t` | 40 | `banktool` (later: a matcher) | `payreq_react` |
| 0x0C13 | `payreq.cancel` | command | `payreq_cancel_t` | 16 | `banktool` | `payreq_react` |
| 0x0C50 | `payreq.added` | fact | `payreq_request_t` | 72 | `payreq_react` | `payreq_fold`, `payreq_texts_fold` |
| 0x0C51 | `payreq.reason_set` | fact | `textparts_part_t` | 72 | `payreq_react` | `payreq_texts_fold` |
| 0x0C52 | `payreq.payment_marked` | fact | `payreq_paid_t` | 40 | `payreq_react` | `payreq_fold` |
| 0x0C53 | `payreq.cancel_recorded` | fact | `payreq_cancel_t` | 16 | `payreq_react` | `payreq_fold` |
| 0x0C54 | `payreq.rejected` | fact | `payreq_rejected_t` | 16 | `payreq_react` | `payreq_fold` |

The fact names `payreq.added`, `payreq.payment_marked`, `payreq.cancel_recorded` avoid the enum names
`PAYREQ_REQUESTED`, `PAYREQ_PAID`, `PAYREQ_CANCELLED` that `plan/wave3.md` section 8 fixes for `payreq_status_t`.

Every fact copies `corr` and `mono_ms` of its command. A command whose type row or version does not match, a fact
given to a reactor, and NULL arguments produce nothing. A command whose payload has a non-zero reserved byte is
refused `BAD_FIELD`. Rejections are facts (`plan/wave2.md` rule 1) and are folded only as a counter.

The bank also emits the signal `NOTIFY_RAISE` (`CLUB_BASE_NOTIFY + CLUB_SIGNALS_AT`, payload of `plan/wave3.md`
section 3, with `raised_utc`) from its watch reactor (6.5). The stub lists the id as that expression; the
implementer uses the name from `systems/club/notify/alerts/alerts.h` once T300-notify is merged.

## 4. `cardpay`: the mirror of Viva card sales

### 4.1 Payloads

`cardpay_sale_t` (48): `sale_id` 16 raw bytes of Viva's `TransactionId` (not all zero); `ins_utc` (Viva `InsDate`, > 0);
`night` = `eutime_night(ins_utc)`; `amount_cents` (signed, as Viva gives it, tip included); `tip_cents`
(`TipAmount`, 0..|amount|); `commission_cents` (0..`CARDPAY_SALE_MAX_CENTS`; 0 until Viva fills it after
clearance); `terminal` (`SourceTerminalId`, 0 when null); `status` (`cardpay_status_t` 1..7: F finished, E error,
A pending, R refunded, X cancelled, M and M? disputed, anything else other); `type` (Viva `TransactionTypeId`
0..255); `flags` (`TILL` 1, `HAS_PARENT` 2 = Viva gave a `ParentId`); `reserved` 0.

`cardpay_taken_up_to_t` (8): `up_to_utc`. `cardpay_rejected_t` (24): `sale` (the `sale_id`, zero for a mark), `night` (as
received, 0 for a mark), `command` (type id), `reason`, `reserved`.

### 4.2 Reactor `cardpay_react` (at most `CARDPAY_MAX_EMIT` = 1 fact)

| command | check, in order | reason |
|---|---|---|
| `put_sale` | `sale_id` all zero; status outside 1..7; flags outside `TILL`\|`HAS_PARENT`; reserved not 0 | `BAD_FIELD` 1 |
| `put_sale` | night outside `CARDPAY_NIGHT_MIN..MAX`; `ins_utc <= 0`; night not `eutime_night(ins_utc)` | `BAD_NIGHT` 2 |
| `put_sale` | `|amount| > CARDPAY_SALE_MAX_CENTS`; tip < 0 or tip > |amount|; commission < 0 or above the max | `BAD_AMOUNT` 3 |
| `put_sale` | the sale is not kept and its night <= `frozen_up_to_night` | `TOO_OLD` 5 |
| `put_sale` | its night is new and `CARDPAY_NIGHTS_CAP` (2,048) nights are held | `FULL` 6 |
| `put_taken_up_to` | `up_to_utc <= 0` or >= the start of night `CARDPAY_NIGHT_MAX + 1` | `BAD_TIME` 4 |

Then `put_sale`: a kept sale byte-equal to the command produces nothing; otherwise `cardpay.sale_set` with the
payload as received. `put_taken_up_to`: nothing when `up_to_utc <=` the stored mark, or when it is less than
`CARDPAY_TAKEN_STEP_S` (600 s) later and in the same night as the stored mark; else `cardpay.taken_up_to`. (Same
rule as `sales`: finality stays exact at night boundaries, the log grows by at most about 150 marks a night.)

### 4.3 Fold `cardpay_fold` and the kept window

As `sales` does with receipts (`systems/club/money/sales/README.md`, "Kept window"):

- `sale_set`: withdraw the kept record's contribution from its night, add the new one to its night (created in
  ascending order when missing), store the record. A new sale takes slot `kept_next` of the ring of
  `CARDPAY_KEPT_CAP` (8,192); a sale already in that slot is evicted, keeps its contribution for ever and raises
  `frozen_up_to_night` to its night. An update of a kept sale stays in its slot. `newest_utc = max(newest_utc,
  ins_utc)`.
- Contribution to `cardpay_night_t`: a counted till sale adds 1 to `sales` and its amount, tip and commission to
  `amount_cents`, `tip_cents`, `commission_cents`; a counted sale without `TILL` adds 1 to `other_sales` and its
  amount to `other_cents` (and its commission); any other sale adds 1 to `not_counted` and its amount to
  `not_counted_cents`. Counters saturate.
- `taken_up_to`: keeps the maximum. `rejected`: `n_rejected` + 1; a `TOO_OLD` one also counts `refused` on its
  night when that night is held.
- A fact the reactor cannot emit (a malformed payload, a new night in a full table) only counts `n_rejected`.
  Every state fact applied twice equals once; a replay of the facts into a zero slice gives the same bytes.

### 4.4 Slice `CARDPAY_SLICE` (`CLUB_SLICE_BANK + 0`), 524,328 bytes

| part | capacity | bytes | full |
|---|---|---|---|
| `nights[2048]` of `cardpay_night_t` (64), ascending, first `n_nights` used | 2,048 nights | 131,072 | a sale of a new night: `FULL` |
| `kept[8192]` of `cardpay_sale_t` (48), ring, id zero = free | 8,192 sales | 393,216 | the oldest is evicted (4.3) |
| `taken_up_to_utc`, `newest_utc`, `n_nights`, `n_kept`, `kept_next`, `frozen_up_to_night`, `n_rejected`, `reserved` | - | 40 | - |

Assumptions: up to 300 card sales on a busy night, about 150 nights with sales a year, plus online or other
sources on other days. 2,048 nights hold more than 5 years even with a sale every day; the window of 8,192 sales
holds the last 27 busy nights (more on ordinary ones), which is what one-to-one matching and the 72-hour re-reads
need. Older nights keep exact totals. Above the 256 KB guidance: the night table must last years and the window
must hold whole recent nights; ruling 14 allows 8 MB and T20B removed the per-fold copies.

### 4.5 Selectors

| function | returns | bad input |
|---|---|---|
| `cardpay_counted(sale)` | status FINISHED and type 5 | NULL: false |
| `cardpay_status_name(status)` | `finished`, `error`, `pending`, `refunded`, `cancelled`, `disputed`, `other` | else empty |
| `cardpay_night(cp, night)` | the night's record or NULL | NULL: NULL |
| `cardpay_nights_between(cp, from, to, out, cap)` | records with from <= night <= to, ascending | NULL, cap 0, from > to: 0 |
| `cardpay_night_final(cp, night)` | `taken_up_to_utc >= eutime_night_start_utc(night + 1)` | NULL, out of range: false |
| `cardpay_nights_full(cp)` | 2,048 nights held | NULL: false |
| `cardpay_taken_up_to`, `cardpay_newest_utc`, `cardpay_frozen_up_to` | the stored values | NULL: 0 |
| `cardpay_sale(cp, id)` | the kept sale or NULL | NULL: NULL |
| `cardpay_night_sales(cp, night, out, cap)` | kept sales of the night, ascending by (`ins_utc`, `sale_id` bytes) | NULL, cap 0: 0 |
| `cardpay_match_night(cp, sales, night, out)` | 4.6 | NULL `cp` or `out`, night out of range: false; NULL `sales`: no receipts |
| `cardpay_gap(cp, sales, night, gap)` | true when both sides are final, at least one has a record, and the difference > 100 cents; `*gap` = the difference | NULL: false |

### 4.6 One night compared (`cardpay_match_night`)

Implements ruling 2. `out` is zeroed, then:

1. Flags: `viva_final` = `cardpay_night_final`; `fiscal_final` = `sales_night_final`; `viva_whole` = night >
   `cardpay_frozen_up_to`; `fiscal_whole` = night > `sales_frozen_up_to` (no sale or receipt of the night has left
   its window).
2. Totals from the night records (0 without one): `viva_cents`, `viva_tip_cents`, `viva_other_cents`,
   `not_counted`, `not_counted_cents` from `cardpay_night`; `fiscal_card_cents`, `fiscal_tip_cents` from
   `sales_night`; `difference_cents = viva_cents - fiscal_card_cents`.
3. Only when both sides are whole: `viva[]` = the counted till sales of the night (`cardpay_night_sales`, in its
   order), `fiscal[]` = the night's complete receipts of kind sale with `card_cents > 0` (`sales_night_receipts`,
   change S2 of section 8, in its order); at most 1,024 each (`truncated` = 1 when either had more).
4. Round 1: for each Viva sale in order, among unpaired receipts with `card_cents == amount_cents` and
   `|complete_utc - ins_utc| <= CARDPAY_MATCH_NEAR_S` (600), pair the one with the smallest time distance (ties:
   the lower index). Round 2: the same for still unpaired sales with `CARDPAY_MATCH_FAR_S` (3,600).
   `viva_pair[i]` / `fiscal_pair[j]` hold the partner's index + 1, 0 when unpaired. `matched_near`, `matched_far`.
5. `viva_left`, `viva_left_cents`: unpaired Viva sales and their sum; `fiscal_left`, `fiscal_left_cents` likewise.

A refund receipt or a Viva sale that is not counted takes no part in pairing; both appear in the totals. A
receipt paid by two card payments leaves both payments and the receipt unpaired; the tool shows them.

## 5. `wallet`: balances, saved beneficiaries, wallet transactions

### 5.1 Payloads

- `wallet_balance_t` (48): `wallet` (Viva `WalletId`, > 0), `amount_cents`, `available_cents`, `overdraft_cents`
  (each within +-`WALLET_BALANCE_MAX_CENTS`), `changed_utc` (> 0: the time of the call that saw it), `currency`
  (ISO 4217 number 1..999, 978 = EUR), `primary` 0/1, `reserved`.
- `wallet_beneficiary_t` (72): `account` (16 bytes, `wallet_id_from_text` of Viva's `BankAccountId`),
  `prev_account` (the account before it in the same list, all zero for the first), `iban` (`iban_len` 15..34 bytes, upper-case letters and
  digits, no spaces, `wallet_iban_ok`; zero after `iban_len`), `flags` (`ARCHIVED` 1 in a command; facts may also
  carry `GONE` 2), `currency`, `reserved`. **An all-zero `account` is the end marker** of a complete list:
  `prev_account` is the last account of the list.
- `wallet_name_t` (72): `account`, `field` (`WALLET_NAME_BENEFICIARY` 1 = Viva's `BeneficiaryName`,
  `WALLET_NAME_FRIENDLY` 2 = `FriendlyName`), `flags` (`WALLET_NAME_FLAG_CUT` 1), `len` 0..52, `text` (UTF-8, zero
  after `len`).
- `wallet_txn_t` (72): `txn_id` (16 bytes of `accountTransactionId`), `created_utc`, `amount_cents` (signed),
  `balance_after_cents`, `wallet`, `subtype` (Viva `subTypeId`), `type` (`typeId`), `text_len` 0..20, `text` (Viva
  `userDescription`, else `counterPart`, cut on a character boundary).
- `wallet_rejected_t` (24): `record` (the account or `txn_id` as received; zero for a balance), `command`, `reason`, `reserved`.

`wallet_id_from_text(text, account)`: a UUID (36 characters with dashes or 32 hex digits, either case) gives its 16 raw
bytes; 1 to 19 decimal digits without a leading zero give the value as 8 little-endian bytes in bytes 0..7 and zero
in bytes 8..15; anything else false. `wallet_id_to_text` writes the UUID form (36 bytes, lower case), or the decimal
form when bytes 8..15 are zero; it returns the length, 0 when `cap` is too small. (The live checklist of `viva.md`
confirms the form Viva uses; both are accepted.)

`wallet_iban_ok(iban)`: 15 to 34 bytes; two letters `A-Z`, two digits, then `A-Z 0-9`; the ISO 13616 check (move
the first four to the end, letters as 10..35, the number mod 97 is 1). Spaces are not accepted here; callers remove
them first.

### 5.2 Reactor `wallet_react` (at most `WALLET_MAX_EMIT` = 8 facts)

| command | check, in order | reason |
|---|---|---|
| `put_balance` | wallet 0; currency 0 or > 999; primary > 1; reserved not 0 | `BAD_FIELD` 1 |
| `put_balance` | an amount outside +-`WALLET_BALANCE_MAX_CENTS` | `BAD_AMOUNT` 3 |
| `put_balance` | `changed_utc <= 0` | `BAD_TIME` 4 |
| `put_balance` | a new wallet while 8 are held | `FULL` 6 |
| `put_beneficiary` (not the end marker) | flags other than `ARCHIVED`; currency > 999; reserved not 0 | `BAD_FIELD` 1 |
| `put_beneficiary` | `iban_len` outside 15..34, bytes after it not 0, `wallet_iban_ok` false | `BAD_IBAN` 2 |
| `put_beneficiary_name` | field not 1 or 2; flags > 1; `len > 52`; bytes after `len` not 0; a byte < 0x20 | `BAD_FIELD` 1 |
| `put_beneficiary_name` | no stored beneficiary with that id | `UNKNOWN` 5 |
| `put_txn` | `txn_id` all zero; `text_len > 20` or bytes after it not 0 | `BAD_FIELD` 1 |
| `put_txn` | an amount outside +-`WALLET_BALANCE_MAX_CENTS` | `BAD_AMOUNT` 3 |
| `put_txn` | `created_utc <= 0` | `BAD_TIME` 4 |

Then:

- `put_balance`: a stored wallet with equal amount, available, overdraft, currency and primary produces nothing (a
  newer `changed_utc` alone is nothing); else `wallet.balance_set`.
- `put_beneficiary`, **gone detection** (the pattern of `pos.put_item`): first, for each stored beneficiary that is
  not `GONE` and whose account lies strictly between `prev_account` and `account` (byte order; for the end marker:
  strictly above `prev_account`, or every one when it is zero), in ascending order, at most `WALLET_GONE_PER_COMMAND` (7):
  `wallet.beneficiary_set` with its stored values, `prev_account` zero and flags \| `GONE` (the rest are found by the next
  complete pull). Then, not for the end marker: a stored beneficiary that is not `GONE` and has the same IBAN,
  `ARCHIVED` bit and currency produces nothing; otherwise `wallet.beneficiary_set` with `prev_account` zeroed (a gone one
  comes back); a new account while 128 are held gives `wallet.rejected FULL` instead.
- `put_beneficiary_name`: equal stored text and cut flag produce nothing; else `wallet.beneficiary_named`.
- `put_txn`: a kept transaction byte-equal produces nothing; else `wallet.txn_set`.

### 5.3 Fold `wallet_fold`

`balance_set` replaces or inserts (ascending by wallet). `beneficiary_set` replaces or inserts (ascending by id
bytes); names are kept; `GONE` stays visible in the record (old requests keep showing it). `beneficiary_named`
sets the name or friendly name and its cut flag (`WALLET_BENEFICIARY_NAME_CUT` 4 / `FRIENDLY_CUT` 8 in the record's
flags). `txn_set` updates a kept transaction in place or takes slot `txn_next` of the ring (the oldest is
overwritten); `newest_txn_utc` keeps the maximum `created_utc`. `rejected`: `n_rejected` + 1. A fact it cannot
apply (malformed, a new record in a full table) counts `n_rejected` only. Idempotent; replay gives the same bytes.

### 5.4 Slice `WALLET_SLICE` (`CLUB_SLICE_BANK + 1`), 316,320 bytes

| part | capacity | bytes | full |
|---|---|---|---|
| `wallets[8]` of `wallet_balance_t` | 8 wallets (2 today: EUR and BGN) | 384 | `FULL` |
| `payees[128]` of `wallet_payee_t` (164): id, IBAN, flags, currency, both names | 128 saved beneficiaries (19 today) | 20,992 | `FULL` |
| `txns[4096]` of `wallet_txn_t`, ring | 4,096 transactions | 294,912 | the oldest is overwritten |
| `newest_txn_utc`, `n_wallets`, `n_payees`, `n_txns`, `txn_next`, `n_rejected`, `reserved` | - | 32 | - |

The wallet's transaction list is not readable today (`plan/wave3.md` 6). The commands, the fold and the ring exist
so that turning the credentials on needs no new ids; until then `n_txns` stays 0 and tools say "not available
yet". Fees per card sale may be separate transactions; 4,096 then hold a few weeks, which is enough to match recent
payments (open question 5).

### 5.5 Selectors

| function | returns | bad input |
|---|---|---|
| `wallet_iban_ok`, `wallet_id_from_text`, `wallet_id_to_text` | 5.1 | false / 0 |
| `wallet_balances(w, out, cap)` | the wallets, ascending by wallet id | NULL, cap 0: 0 |
| `wallet_primary(w, currency)` | the wallet with `primary` 1 of that currency, else the lowest wallet of it, else NULL | NULL: NULL |
| `wallet_payee(w, id)` | the record (also when `GONE`) | NULL: NULL |
| `wallet_payee_by_iban(w, iban)` | the first record by id order with that IBAN that is not `GONE`, preferring one not `ARCHIVED` | NULL, empty: NULL |
| `wallet_payees(w, with_archived, out, cap)` | records not `GONE` (and not `ARCHIVED` unless asked), ascending by friendly name bytes, then name, then id | NULL: 0 |
| `wallet_payee_name`, `wallet_payee_friendly`, `wallet_payee_iban` | the texts | NULL: empty |
| `wallet_txn_count`, `wallet_newest_txn_utc` | `n_txns`, `newest_txn_utc` | NULL: 0 |
| `wallet_txns_between(w, from, to, out, cap)` | kept transactions with from <= created < to, newest first | NULL, cap 0: 0 |

## 6. `payreq`: payment requests

Ruling 1: a person pays in the Viva app; `clubd` keeps the request. A request starts `REQUESTED` and ends `PAID`
(marked by a person; later possibly by a wallet transaction) or `CANCELLED`. Ids are counters born in `clubd`, from
1, dense (`id - 1` is the record index).

### 6.1 Payloads

- `payreq_request_t` (72): `request` (0 in the command, the new id in `payreq.added`), `requested_by` (person),
  `requested_utc`, `amount_cents` (1..`PAYREQ_MAX_CENTS` = 100,000.00 euro), `due_day` (local day), `reason_len`
  (1..140: the bytes of the reason that follow as parts), `iban_len` and `iban` (as in 5.1), reserved zero.
- The reason travels as `textparts_part_t` parts: `owner` = `club_id_from_u32(request)`, `field`
  `PAYREQ_FIELD_REASON` 1. It is the text to type as the transfer's reason in the Viva app, at most
  `PAYREQ_REASON_MAX` 140 bytes (the SEPA remittance limit; about 70 Cyrillic letters).
- `payreq_paid_t` (40): `request`, `marked_by`, `marked_utc`, `paid_day`, `paid_by` (`PERSON` 1, `WALLET` 2),
  `txn` (all zero for `PERSON`; the wallet transaction id for `WALLET`).
- `payreq_cancel_t` (16): `request`, `cancelled_by`, `cancelled_utc`.
- `payreq_rejected_t` (16): `request` (0 for a new request), `command`, `reason`, reserved.

### 6.2 Reactor `payreq_react` (at most 1 fact)

| command | check, in order | reason |
|---|---|---|
| `request` | `request` not 0; `requested_by` 0; `reason_len` 0 or > 140; reserved bytes not 0 | `BAD_FIELD` 1 |
| `request` | `iban_len` outside 15..34, bytes after it not 0, `wallet_iban_ok` false | `BAD_IBAN` 2 |
| `request` | amount outside 1..10,000,000 | `BAD_AMOUNT` 3 |
| `request` | `requested_utc <= 0`; due day outside `PAYREQ_DAY_MIN..MAX` or before the local day of `requested_utc` | `BAD_DATE` 4 |
| `request` | 2,048 requests held | `FULL` 7 |
| `put_reason` | owner is not `club_id_from_u32` of an id; field not 1; `textparts_part_ok` false | `BAD_FIELD` 1 |
| `put_reason` | no such request | `UNKNOWN` 5 |
| `put_reason` | the reason is already complete | `TEXT_DONE` 9 |
| `put_reason` | `textparts_apply` would refuse it, or the text would pass `reason_len`, or it completes shorter | `TEXT_ORDER` 8 |
| `mark_paid` | `marked_by` 0; `paid_by` not 1 or 2; `txn` not zero for 1 or zero for 2; reserved not 0 | `BAD_FIELD` 1 |
| `mark_paid` | no such request | `UNKNOWN` 5 |
| `mark_paid` | status not `REQUESTED` | `NOT_REQUESTED` 6 |
| `mark_paid` | `marked_utc <= 0`; paid day outside the range or after the local day of `marked_utc` | `BAD_DATE` 4 |
| `cancel` | `cancelled_by` 0 | `BAD_FIELD` 1 |
| `cancel` | no such request | `UNKNOWN` 5 |
| `cancel` | status not `REQUESTED` | `NOT_REQUESTED` 6 |
| `cancel` | `cancelled_utc <= 0` | `BAD_DATE` 4 |

Otherwise `payreq.added` (with `request = n_requests + 1`), `payreq.reason_set` (the part as received; part 0 of a
reason with an earlier half-received text restarts it, as ruling 34 does for mirrored text), `payreq.payment_marked`,
`payreq.cancel_recorded`. A request is never edited: a wrong one is cancelled and requested again.

### 6.3 Folds

`payreq_fold` on `PAYREQ_SLICE`: `added` writes record `request - 1` (status `REQUESTED`) and sets `n_requests`;
`payment_marked` sets status `PAID`, `paid_day`, `paid_by`, `txn`, `closed_by`, `closed_utc`; `cancel_recorded`
sets status `CANCELLED`, `closed_by`, `closed_utc`; `rejected` counts. A fact for a missing record or out of order
(an `added` whose id is not `n_requests + 1`) only counts `n_rejected`.

`payreq_texts_fold` on `PAYREQ_TEXTS_SLICE`: `added` sets the text's `reason_len` and clears its state;
`reason_set` applies the part with `textparts_apply` into `reason` (capacity 140); a refused part counts
`n_refused`. Both folds are idempotent; replay gives the same bytes.

### 6.4 Slices

| slice | struct | bytes | capacity | full |
|---|---|---|---|---|
| `PAYREQ_SLICE` (`CLUB_SLICE_BANK + 2`) | `payreq_slice_t`: `records[2048]` of `payreq_record_t` (96) and 4 counters | 196,624 | 2,048 requests | `FULL` |
| `PAYREQ_TEXTS_SLICE` (`+ 3`) | `payreq_texts_t`: `texts[2048]` of `payreq_text_t` (148) | 303,112 | one reason per request | - |

Assumption: a few supplier payments a week, about 300 a year: 2,048 last six years or more. The texts sit in their
own slice so the request records stay small (`plan/wave2.md` section 3).

### 6.5 The watch reactor `payreq_watch` (notifications)

Reactor `bank.watch`, rank `CLUB_RANK_DOMAIN`, `in` = {`CLUB_TICK`}, `reads` = {`PAYREQ_SLICE`, `CARDPAY_SLICE`,
`SALES_SLICE`, `CLUB_SLICE_NOTIFY`}, `emits` = {`NOTIFY_RAISE`}, `max_emit` `PAYREQ_WATCH_MAX_EMIT` = 1. It owns
both bank conditions of ruling 3 and raises at most one notification per tick (`plan/wave3.md` section 3). With
`now` = the tick's `now_utc` (nothing when `<= 0`), `today = eutime_local_day(now)`, `tonight = eutime_night(now)`:

1. **Overdue request.** For `r = payreq_next_overdue(payreq, today, r)` from 0 while `r != 0`: the first `r` for
   which `notify_raised(notify, NOTIFY_KIND_PAYMENT_OVERDUE, club_id_from_u32(r))` is false is raised:
   `{kind 0x0C01, subsystem 0x0C, night 0, raised_utc = now, subject club_id_from_u32(r), amount_cents = the
   request's amount, title "Payment <r> overdue"}`.
2. **Card gap.** Else for night N from `tonight - PAYREQ_GAP_LOOKBACK_NIGHTS` (14) up to `tonight - 1`, ascending:
   the first N with `cardpay_gap(cardpay, sales, N, &gap)` true and `notify_raised(notify, NOTIFY_KIND_CARD_GAP,
   club_id_from_u32(N))` false is raised: `{kind 0x0C02, subsystem 0x0C, night N, raised_utc = now,
   subject club_id_from_u32((uint32_t)N), amount_cents gap, title "Card gap <YYYY-MM-DD>"}`.
3. Otherwise nothing: at most one raise per tick (`plan/wave3.md` section 3). Titles are ASCII, zero padded to 32
   bytes.

`payreq_next_overdue(p, today, after)`: the lowest id above `after` with status `REQUESTED` and `due_day < today`
(the request is overdue from the day after its due date); 0 when none. The look-back of 14 nights keeps the first
start after a long backfill from raising years of old gaps; a gap found later than 14 nights is still shown by
`get_card_income`.

### 6.6 Selectors

| function | returns | bad input |
|---|---|---|
| `payreq_status(slice, request, paid_day)` (fixed) | the status; `*paid_day` = the paid local day for `PAID`, else 0 (when not NULL) | NULL, unknown: `PAYREQ_UNKNOWN` |
| `payreq_get(p, request)` | the record | NULL, unknown: NULL |
| `payreq_count(p)`, `payreq_full(p)` | `n_requests`, `n_requests == 2048` | NULL: 0, false |
| `payreq_list(p, status, skip, out, cap, matched)` | records of that status (0 = all), newest first, after skipping `skip`; `*matched` = all that match | NULL `p` or `out`: 0 |
| `payreq_next_overdue(p, today, after)` | 6.5 | NULL: 0 |
| `payreq_reason(texts, request)`, `payreq_reason_complete(texts, request)` | the reason when complete (else empty), and whether it is | NULL: empty, false |

### 6.7 Wiring (`payreq_module`)

Folds `payreq` and `payreq.texts` as in 6.3 (`in`: `added`, `payment_marked`, `cancel_recorded`, `rejected` /
`added`, `reason_set`). Reactor `payreq` (commands -> facts, reads both payreq slices, `max_emit` 1, rank domain)
and `bank.watch` (6.5).

## 7. Fan-out and composition

- W(`CLUB_TICK`) gains 2 from `bank.watch`: `1 x (1 + W(NOTIFY_RAISE))` with `W(NOTIFY_RAISE)` = 1 (notify's
  reactor emits one fact). The real tick weight with every wave 3 module is **18**: wave 2's 12, `bank.watch` 2, the
  viva tick reactor 2 (`viva.md` 3; viva raises on `CLUB_NET_DONE`, not on the tick) and `invoices.unpaid` 2. It
  fits the caps of 32 that wave 3 ruling 7 sets (`RX_CASCADE_CAP`, `RX_EFFECTS_CAP`, task T301-rx); with 16 the hub
  refuses it (`HUB_E_FANOUT`).
- `NOTIFY_RAISE` is consumed by notify's reactor at rank 4 (ruling 6), above every raiser.
- Commands from `viva_parse`: W(`cardpay.put_sale`) = 1, W(`wallet.put_beneficiary`) = 8.
- New modules for the registry (task T302-registry, `plan/wave3.md` section 9): `cardpay_module`, `wallet_module`,
  `payreq_module`; toolset `banktool_toolset` (name `bank`). Slices: 4 (1.34 MB together).

## 8. Changes to `sales` (task for the lead to assign: T300-sales)

`sales` does not give each receipt's time, and has no list of a night's receipts. Ruling 2 needs both.

- **S1.** `sales_kept_t` gains `int64_t complete_utc`, laid out like `sales_receipt_t`: `receipt` 0, `night` 4,
  `complete_utc` 8, `cash_cents` 16, `card_cents` 20, `other_cents` 24, `tip_cents` 28, `reg` 32, `status` 33,
  `kind` 34, `reserved[5]` 35; 40 bytes. The fold stores `complete_utc` from `sales.receipt_set` (0 for open and
  void). The reactor rule "a change of `complete_utc` alone is nothing" stays. The slice grows to 262,176 bytes
  (`kept` at 98,304, `taken_up_to_utc` at 262,144); `sales_layout_test` and the pinned sizes change with it.
- **S2.** `size_t sales_night_receipts(const sales_slice_t *s, int32_t night, const sales_kept_t **out, size_t
  cap);` writes the kept receipts of the night with status complete, ascending by (`complete_utc`, `receipt`), at
  most `cap`, and returns how many it wrote; NULL `s` or `out`, `cap` 0 or a night out of range: 0. Whether the
  night is whole is `night > sales_frozen_up_to(s)` (exists).

Until S1 and S2 are merged, `cardpay_match_night` cannot be implemented beyond the totals; its tests need them.

## 9. `banktool`: the tools

### 9.1 Common rules

- Toolset name `bank`. Context `banktool_ctx_t`: the env, `invoice_requests` (an `invoices_requests_t` whose
  status function wraps `payreq_status` on the payreq slice, as `invtool` binds it) and the working memory of one call
  (ruling 33; the implementer may add fields). Slices are read at call time through `club_slice`: `CARDPAY_SLICE`,
  `WALLET_SLICE`, `PAYREQ_SLICE`, `PAYREQ_TEXTS_SLICE`, `SALES_SLICE`, `CLUB_SLICE_PEOPLE`, `INVOICES_SLICE` (for
  `invoices_exists`, `invoices_iban`, `invoices_pay_state`, `invoices_gross_cents`, `invoices_of_request`) and
  `LEDGER_SLICE` (for `invoices_pay_state`, which reads cash links). A missing slice: the tools answer `the bank
  tools are not available.` (`is_error` true).
- Money: `<euro>.<cents> EUR` (non-EUR wallets: the amount and `currency <n>`). Times: local `YYYY-MM-DD HH:MM`.
  Dates `YYYY-MM-DD`; nights also with the weekday (`2026-11-28 (Saturday)`). A Viva sale id as UUID text; a
  beneficiary id as `wallet_id_to_text`. People by `people_name`, `nobody` for 0.
- A night argument `date` is the local date the night starts. `from_date`/`to_date` (ruling 22) with `date` is an
  argument error. A range is at most `BANKTOOL_RANGE_MAX_NIGHTS` (62).
- Output budget `BANKTOOL_TEXT_BUDGET` (24,000): stop at a record boundary and end with `<k> more not shown; call
  again with offset <n>.` (ruling 16).
- Refusals (`plan/wave2.md` 8, rulings 1, 13): `is_error` true and text starting `Refused: `. A failed submit:
  `is_error` true, `Not <done>: the change could not be recorded.`
- Argument errors (`is_error` true, one line, nothing submitted) take the form of the other tools (`ledgertool`,
  `notify`, `invoices`): `<arg>: give …` or `<arg>: <why>.`, checked in this order: `arguments: give a JSON
  object.`; `unknown argument: <name>.` (cut to 64 bytes on a character boundary); then each tool's own, in schema
  order:

  | case | text |
  |---|---|
  | a date | `<arg>: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` |
  | `date` with `from_date` or `to_date` | `date: give either date or from_date and to_date.` |
  | `to_date` before `from_date` | `to_date: must not be before from_date.` |
  | a range over 62 nights | `to_date: give at most 62 nights from from_date.` |
  | `offset` | `offset: give a whole number from 0 to <max>.` (`get_card_income` 1024, `list_payment_requests` 2048) |
  | a boolean | `<arg>: give true or false.` |
  | `status` | `status: give open, paid, cancelled or all.` |
  | `request_id` | `request_id: give a whole number from 1 to 2048.` |
  | no such request | `request_id: no request <n>.` |
  | `paid_date` | `paid_date: give a date from <today - 366> to today.` |
  | `beneficiary_id` and `iban` both or neither | `give either beneficiary_id or iban.` |
  | `beneficiary_id` | `beneficiary_id: give a beneficiary_id from get_wallet.` (also when no saved beneficiary has it) |
  | `iban` | `iban: give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.` |
  | `amount` | `amount: give euro from 0.01 to 100000 with at most two decimals.` |
  | `reason` | `reason: give 1 to 140 bytes of text without line breaks (about 70 Cyrillic or 140 Latin letters).` |
  | `due_date` | `due_date: give a date from today to <today + 366>.` |
  | `invoice_ids` | `invoice_ids: give 1 to 16 different invoice ids.` |
  | an invoice that does not exist | `invoice_ids: no invoice <n>.` |
  | missing | `<arg>: required.` |
- Line R of a request (used by three tools):
  `Request <id> | <state> | <amount> EUR | <beneficiary> | IBAN <iban> | due <date> | reason: <reason> | by <person> <time>`
  where state is `open`, `open, OVERDUE` (today after the due date), `paid <paid date> (marked by <person>
  <time>)` or `cancelled (by <person> <time>)`; beneficiary is the saved beneficiary's friendly name, then `(saved
  as <beneficiary name>)` when that differs, from `wallet_payee_by_iban`, or `not saved in Viva`; an incomplete
  reason shows `(reason incomplete)`. When `invoices_of_request` returns invoices, ` | invoices <i>, <j>` is added
  after the reason (ascending ids).
- Block P, what to enter in the Viva app (exactly these lines, two spaces in front):
  ```
    Beneficiary: <friendly name> (saved as <beneficiary name>), IBAN <iban>
    Amount: <amount> EUR
    Reason: <reason>
  ```
  When the IBAN is not saved: `  Beneficiary: not saved in the Viva app; add IBAN <iban> as a new beneficiary
  there first.` When saved only as archived: `... (archived in the app; restore it there first)`.

### 9.2 `get_card_income`

Title `Compare card income with receipts`. Flags `MCP_TOOL_READ_ONLY`. Description (exact):

> Compares, per bar night, the card money Viva received (finished card payments on the venue's own terminals, tips
> included) with the card payments on the fiscal receipts (the tip line included). Give date (YYYY-MM-DD, the night
> that starts that day; a night runs from noon to noon) for one night in detail: both totals, the difference, the
> payments matched one to one by amount and time, the Viva payments that have no receipt and, for them, the lines a
> person can ring up on the bar till. Give from_date and to_date (at most 62 nights) for one line per night; with
> no date the last 7 nights are listed. Tips are taken from the receipts' tip line; Viva's own tip figure is shown
> only when it is not zero. A night is final when both sides have been read past its end. Reads only: it never
> issues a receipt and never changes anything in Viva or on the till.

Schema:

```json
{"type":"object","properties":{
 "date":{"type":"string","description":"One night in detail, YYYY-MM-DD (the day the night starts)."},
 "from_date":{"type":"string","description":"First night of a list, YYYY-MM-DD."},
 "to_date":{"type":"string","description":"Last night of a list, YYYY-MM-DD; default from_date + 6 or today's night."},
 "offset":{"type":"integer","minimum":0,"maximum":1024,"description":"With date: skip this many Viva payments without receipt (for long lists)."}},
 "additionalProperties":false}
```

**One night** (`date`), with `m` = `cardpay_match_night`:

1. `Night <date> (<weekday>): <state>.` with state `final on both sides`; `not final: Viva read up to <time>,
   receipts taken in up to <time>` (a side never read says `Viva not read yet` or `receipts not taken in yet`);
   `not started` for a night after the current one.
2. `Viva card: <viva> EUR in <n> payments.` then, only when not zero: `Viva's own tip figure: <t> EUR.`;
   `Other Viva sources (not the venue's terminals): <n> payments, <x> EUR, not compared.`; `Not counted: <n> Viva
   rows, <x> EUR (failed, pending, refunded, cancelled, disputed or not a card charge).`
3. `Receipts paid by card: <fiscal> EUR; tips on the receipts: <tip> EUR.`
4. `Difference: Viva has <d> EUR more than the receipts.` / `Difference: the receipts have <d> EUR more card money
   than Viva.` / `Difference: none.`
5. When both windows hold the night: `Matched one to one: <k> (<near> within 10 minutes, <far> within an hour).`
   and, when `truncated`, `Only the first 1024 payments of each side were matched.`; otherwise `Payments cannot be
   matched one by one: the night is older than the kept <Viva payments|receipts|Viva payments and receipts>;
   totals only.` and steps 6 to 8 are left out.
6. `Viva payments without a receipt: <n>, <x> EUR.` then one line each, ascending by time, from `offset`:
   `- <time> <amount> EUR terminal <t> payment <uuid>`.
7. `Receipts paid by card without a Viva payment: <n>, <x> EUR.` then `- <time> <card> EUR receipt <id>`.
8. Only when Viva payments without a receipt exist: `Suggested lines to ring up on the bar till (a receipt rung up
   now carries today's date; night <date> keeps its own record):` then for each listed payment `- <amount> EUR for
   the payment at <time>: if it was a tip, one tip line of <amount> EUR paid by card; if drinks were sold, the
   drinks at their menu prices, once the owner says what was sold.` When the night is not final, the heading ends
   `... (the night is not final; this may change):`.

**A list** (`from_date`/`to_date`, or none): first line `Card income <from> to <to>: <k> nights with card money,
Viva <v> EUR, receipts <f> EUR, <difference phrase of step 4, lower case>.` or `No card income from <from> to
<to>.`; then one line per night that has a record on either side, newest first:
`<date> <Wkd> | <final|not final> | Viva <v> (<n>) | receipts <f> | tips <t> | <Viva +<d>|receipts +<d>|equal>`.

| outcome | text | `is_error` |
|---|---|---|
| a date and a range, bad date text, range over 62 nights, `to < from` | the argument errors of 9.1 | true |
| a night without any record | `Night <date> (<weekday>): no card payments on either side.` | false |

Example (invented), `{"date":"2026-11-28"}`:

```
Night 2026-11-28 (Saturday): final on both sides.
Viva card: 912.40 EUR in 71 payments.
Receipts paid by card: 897.40 EUR; tips on the receipts: 64.00 EUR.
Difference: Viva has 15.00 EUR more than the receipts.
Matched one to one: 70 (69 within 10 minutes, 1 within an hour).
Viva payments without a receipt: 1, 15.00 EUR.
- 2026-11-29 01:12 15.00 EUR terminal 7001 payment 0c5e7a10-1d2b-4c3d-9e4f-5a6b7c8d9e0f
Receipts paid by card without a Viva payment: 0, 0.00 EUR.
Suggested lines to ring up on the bar till (a receipt rung up now carries today's date; night 2026-11-28 keeps its own record):
- 15.00 EUR for the payment at 2026-11-29 01:12: if it was a tip, one tip line of 15.00 EUR paid by card; if drinks were sold, the drinks at their menu prices, once the owner says what was sold.
```

### 9.3 `get_wallet`

Title `Show the Viva wallet`. Flags `MCP_TOOL_READ_ONLY`. Description (exact):

> Shows the Viva wallet as last read from Viva: each wallet's balance and available amount, and the saved
> beneficiaries (the bank accounts saved in the Viva app) with the beneficiary_id that request_payment takes, the
> friendly name, the beneficiary name and the IBAN. Archived beneficiaries are left out unless include_archived is
> true. The wallet's own transactions (fees, payouts, transfers) are shown when they can be read; today Viva has not
> issued the credentials for that, and the answer says so. Reads only; it never moves money.

Schema: `include_archived` (boolean), `from_date`, `to_date` (transactions of those local days; default the newest
`BANKTOOL_TXNS_SHOWN` = 50).

Output: `Viva wallet: <w> wallets, <b> saved beneficiaries.` (or `Viva wallet: not read from Viva yet; see
get_sync_status.` and nothing more when no wallet and no beneficiary is held); one line per wallet `Wallet <id>
(<primary, >EUR): balance <a> EUR, available <v> EUR<, overdraft o>; as of <changed time>.`; `Saved beneficiaries:`
and one line each `- beneficiary_id <id> | <friendly> | <name> | IBAN <iban><| archived>`; then either `Wallet
transactions: not available yet (Viva has not issued the credentials to read them).` when `wallet_txn_count` is 0,
or `Wallet transactions <from> to <to>: <n>.` and `- <time> <signed amount> EUR | balance after <b> | type
<type>/<subtype> | <text> | id <uuid>`.

Example (invented):

```
Viva wallet: 2 wallets, 2 saved beneficiaries.
Wallet 100000000001 (primary, EUR): balance 4210.35 EUR, available 4210.35 EUR; as of 2026-11-30 14:05.
Wallet 100000000002 (currency 975): balance 0.00, available 0.00; as of 2026-11-30 14:05.
Saved beneficiaries:
- beneficiary_id 3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d | Ice supplier | Example Ice Ltd | IBAN BG95EXMP12341012345678
- beneficiary_id 9d2e4f60-1a2b-4c3d-8e9f-0a1b2c3d4e5f | Sound rental | Example Audio Ltd | IBAN BG73TEST56781098765432
Wallet transactions: not available yet (Viva has not issued the credentials to read them).
```

### 9.4 `request_payment`

Title `Request a payment`. Flags 0. Description (exact):

> Records a payment request for a person to pay in the Viva app; this system never sends money. Give the
> beneficiary as beneficiary_id (from get_wallet) or as iban, the amount (euro, at most two decimals, at most
> 100000), the reason (the text to type as the transfer's reason in the app, at most 140 bytes: about 70 Cyrillic or
> 140 Latin letters), due_date (YYYY-MM-DD, today or later, at most a year ahead) and, optionally, invoice_ids (at
> most 16) of the invoices this payment settles; each must be an unpaid invoice whose IBAN is the IBAN paid. Nothing
> is recorded when one is not. The answer shows exactly
> what to enter in the Viva app. A notification is raised when the request is still open after its due date. Once
> it is paid in the app, call mark_payment_paid. The change is immediate and lives only in this system.

Schema:

```json
{"type":"object","properties":{
 "beneficiary_id":{"type":"string","description":"A saved beneficiary's id from get_wallet."},
 "iban":{"type":"string","description":"The IBAN to pay, when not choosing a saved beneficiary; spaces are ignored."},
 "amount":{"type":"number","minimum":0.01,"maximum":100000,"description":"Euro, at most two decimals."},
 "reason":{"type":"string","description":"The transfer's reason as it will be typed in the app; 1 to 140 bytes."},
 "due_date":{"type":"string","description":"YYYY-MM-DD, today or later."},
 "invoice_ids":{"type":"array","items":{"type":"integer","minimum":1},"maxItems":16,"description":"Invoices this payment settles."}},
 "required":["amount","reason","due_date"],"additionalProperties":false}
```

Steps:

1. Arguments (9.1): exactly one of `beneficiary_id` and `iban`; `beneficiary_id` must parse (`wallet_id_from_text`)
   and name a stored beneficiary; `iban` with spaces removed and letters upper-cased must pass `wallet_iban_ok`;
   amount with at most two decimals; reason 1..140 bytes of valid UTF-8 without control bytes; due date from today
   (local) to today + `BANKTOOL_DUE_DAYS_MAX` (366); invoice ids distinct and each `invoices_exists`. The
   **request's IBAN** is then the saved beneficiary's IBAN, or the given one.
2. Rules the tool checks **before submitting anything** (refusals, nothing submitted), in this order; each invoice
   in the order given, the first that fails wins:
   1. the saved beneficiary is `GONE`: `Refused: beneficiary <id> is no longer saved in the Viva app; nothing
      changed.`
   2. `invoices_pay_state(invoices, ledger, &invoice_requests, i)` is not `INVOICES_PAY_UNPAID` (invoices' own rules,
      `plan/wave3/invoices.md` 4.6: a link to a cancelled request or a voided cash entry is dead and ignored, so such
      an invoice is unpaid and its link is replaced by this request's):
      `NOT_PAYABLE`: `Refused: invoice <i> is not a read invoice that can be paid (not read yet, not an invoice, or a
      credit note); nothing changed.`; `REQUESTED`: `Refused: invoice <i> is already in payment request <r>; nothing
      changed.` (`r` from `invoices_record`'s `paid_ref`); `PAID`: `Refused: invoice <i> is already paid; nothing
      changed.`
   3. `invoices_iban(invoices, i)` is empty: `Refused: invoice <i> has no valid IBAN; correct it with
      correct_invoice first. Nothing changed.`; not equal to the request's IBAN: `Refused: invoice <i> names IBAN
      <x>, not <iban>; nothing changed.`
   4. `payreq_full`: `Refused: the list of payment requests is full (2048); nothing changed.`
3. Submit `payreq.request` (`requested_by` = caller, `requested_utc` = now, `reason_len`); then the reason's parts
   in order, stopping at the first part not answered by `payreq.reason_set`; then `invoices.set_payment` once per
   invoice (`INVOICES_PAID_BY_REQUEST`, `reference` = the new id, `person` = caller, `decided_utc` = now). After
   step 2 every link is accepted (`invoices.md` 4.1: the invoice is payable and has no live link, the request is
   requested); a link that is refused all the same (a submit failure) is reported as a warning and the next is
   tried, so the request is never left without saying so.

| outcome | first line | `is_error` |
|---|---|---|
| `payreq.added` | `Requested payment <id>; not paid yet. Pay it in the Viva app:` | false |
| rejection `FULL` | `Refused: the list of payment requests is full (2048); nothing changed.` | true |
| other rejection | `Refused: the request is not valid (reason <code>); nothing changed.` | true |
| submit not OK | `Not requested: the change could not be recorded.` | true |

After the first line: block P; `Due <date>.`; with invoices `Invoices: <i>, <j> (together <sum> EUR).`; then
warnings, each on its own line: `Warning: the invoices add up to <sum> EUR, the request is <a> EUR.`, `Warning:
invoice <i> was not linked: <the invoices rejection in words>.`, `Warning: the reason was not recorded completely;
cancel this request and request it again.`; last line `When it is paid, call mark_payment_paid with request_id
<id>.`

Example (invented), `{"beneficiary_id":"3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d","amount":245.8,"reason":"Invoice
0000001234 of 2026-11-20","due_date":"2026-12-05","invoice_ids":[31]}`:

```
Requested payment 12; not paid yet. Pay it in the Viva app:
  Beneficiary: Ice supplier (saved as Example Ice Ltd), IBAN BG95EXMP12341012345678
  Amount: 245.80 EUR
  Reason: Invoice 0000001234 of 2026-11-20
Due 2026-12-05.
Invoices: 31 (together 245.80 EUR).
When it is paid, call mark_payment_paid with request_id 12.
```

### 9.5 `list_payment_requests`

Title `List payment requests`. Flags `MCP_TOOL_READ_ONLY`. Description (exact):

> Lists payment requests, newest first: id, state (open, OVERDUE when open after its due date, paid with the date,
> or cancelled), amount, beneficiary as saved in the Viva app, IBAN, due date, reason, and who asked for it and
> when. status chooses open (default), paid, cancelled or all. Give request_id to see one request with exactly what
> to enter in the Viva app. At most 50 per call; offset fetches the next ones. Reads only.

Schema: `status` (enum `open`, `paid`, `cancelled`, `all`), `request_id` (integer 1..2048), `offset` (integer 0..2048).

Output: `<n> <status> payment requests.` (`No open payment requests.` when none), then line R per request. With
`request_id`: `Request <id>: <state>.`, line R, and for an open request `Pay it in the Viva app:` and block P;
unknown id: argument error.

Example (invented), `{}`:

```
2 open payment requests.
Request 12 | open | 245.80 EUR | Ice supplier (saved as Example Ice Ltd) | IBAN BG95EXMP12341012345678 | due 2026-12-05 | reason: Invoice 0000001234 of 2026-11-20 | by Ana Petrova 2026-11-30 14:10
Request 9 | open, OVERDUE | 600.00 EUR | not saved in Viva | IBAN BG73TEST56781098765432 | due 2026-11-25 | reason: Sound rental November | by Boris Kolev 2026-11-18 11:02
```

### 9.6 `mark_payment_paid`

Title `Mark a payment request paid`. Flags 0. Description (exact):

> Records that payment request request_id was paid in the Viva app, on paid_date (YYYY-MM-DD; default today; not in
> the future and at most a year back). Only an open request can be marked paid. The invoices it settles then count
> as paid. The change is immediate and lives only in this system; it does not check Viva.

Schema: `request_id` (integer 1..2048, required), `paid_date` (string). Submits `payreq.mark_paid` (`paid_by`
`PERSON`, `marked_by` caller, `marked_utc` now, `paid_day`).

| outcome | first line | `is_error` |
|---|---|---|
| `payment_marked` | `Marked request <id> paid on <date>.` then line R | false |
| `NOT_REQUESTED` | `Refused: request <id> is already <paid on <date>|cancelled>; nothing changed.` | true |
| `UNKNOWN` | argument error `request_id: no request <id>.` (checked before submitting) | true |
| other | `Refused: the change is not valid (reason <code>); nothing changed.` | true |
| submit not OK | `Not marked: the change could not be recorded.` | true |

### 9.7 `cancel_payment_request`

Title `Cancel a payment request`. Flags `MCP_TOOL_DESTRUCTIVE`. Description (exact):

> Cancels an open payment request that will not be paid. It stays listed as cancelled, and the invoices it was to
> settle count as unpaid again. A paid request cannot be cancelled. Nothing changes in Viva: if the transfer was
> already made in the app, mark the request paid instead. The change is immediate and cannot be undone; to pay
> later, request the payment again.

Schema: `request_id` (integer 1..2048, required). Submits `payreq.cancel`. Outcomes as 9.6 with `Cancelled request
<id>.` and `Not cancelled: ...`.

## 10. Tests the implementers write (`plan/wave2.md` section 9)

**cardpay**: layout of every struct; `cardpay_types` passes `ev_table_check`; each check of 4.2 with its reason;
a sale set, changed (status F -> R moves it from counted to not counted), and repeated (no fact); till and other
sources; the mark's 600 s rule and night boundary; the kept window: eviction freezes, a correction of an evicted
sale is `TOO_OLD` and counted in `refused`, totals stay exact (a property test against an independent model, as
`sales_property_test`); nights full; replay into a zero slice gives the same bytes; one test through `hub` with
`cardpay_module` and `sales_module`. Matching: exact pairs, nearest in time, ties, round 2 within an hour, equal
amounts in a burst, a split receipt, refunds left out, not whole on either side, truncation at 1,024; `cardpay_gap`
at 1.00 (no gap) and 1.01 (gap), not final on either side, no record on one side.

**wallet**: layouts; each check; balance unchanged with a newer `changed_utc` gives nothing; beneficiaries: a first
list, the same list again (no facts), one removed in the middle, at the end (end marker), all removed (end marker
with zero `prev`), 8 removed at once (7, then 1 on the next pull), a removed one returning, archived toggled, names
set and cut, name for an unknown id; `wallet_iban_ok` with valid invented IBANs of several countries and every
failure; `wallet_id_from_text` / `to_text` round trips (UUID both cases, 32 hex, decimal, 20 digits refused); the
transaction ring overwrite; capacity of each table; replay; one test through `hub`.

**payreq**: layouts; every rejection of 6.2; a request with a reason in 3 parts, a restart at part 0, a part out of
order, a part after completion; paid and cancelled, and each again; `payreq_status` for each state and the paid day;
capacity 2,048 then `FULL`; replay; list order, filter and skip. Watch: an overdue request raises once (a second
tick with `notify_raised` true raises nothing), the due day itself is not overdue, two overdue requests over two
ticks, a paid request is not raised; a gap raises once per night, not for a night that is not final, not older than
14 nights, overdue before gap in one tick; through `hub` with the real notify module once merged (until then a fake
notify slice and a stub fold).

**banktool**: every tool's examples byte for byte from invented slices built through `hub`; each argument error of
9.1 in order; each refusal; `request_payment` refusing, with nothing submitted (the fake sink sees no command), an
invoice not read, a credit note, one already requested, one paid (by request, cash, elsewhere, on the document), one
without an IBAN, one with another IBAN, and the second of two invoices failing; an invoice linked to a cancelled
request accepted and re-linked; the beneficiary block for saved, archived and unsaved IBANs; links to invoices
including a link refused by a failing sink (with the real or a fake invoices module); the reason cut in parts; text budget and `offset`; local times in
summer and winter; a `c_fuzz` target over the argument JSON of all six tools.

## 11. Implementation tasks

| task | paths | depends on |
|---|---|---|
| T300-sales | `systems/club/money/sales/**` | change S1, S2 of section 8 |
| T301-cardpay | `systems/club/bank/cardpay/**` | `sales` header (S1, S2 for the match tests); `eutime`; `hub` for tests |
| T301-wallet | `systems/club/bank/wallet/**` | kit; `hub` for tests |
| T301-payreq | `systems/club/bank/payreq/**` | cardpay, wallet headers; `systems/club/notify/alerts/alerts.h` (`notify_raised`, `NOTIFY_RAISE` payload) from T300-notify; `textparts`, `eutime` |
| T301-banktool | `systems/club/bank/banktool/**` | the three bank modules; `sales`; `people`; `ledger`; invoices (`invoices.set_payment`, `invoices_exists`, `invoices_iban`, `invoices_pay_state`, `invoices_record`, `invoices_gross_cents`, `invoices_of_request`) implemented by T300-invoices-state; `jdom`, `eutime` |

Each writes its `README.md` (the parts of this file that concern it), its tests and real sources. Registration is
the single task T302-registry (`plan/wave3.md` section 9).

## 12. Departures and open questions

Departures (decided here):

1. Fact ids are named `payreq.added`, `.payment_marked`, `.cancel_recorded` because section 8 of `plan/wave3.md`
   fixes `PAYREQ_REQUESTED`, `PAYREQ_PAID`, `PAYREQ_CANCELLED` as status values.
2. The end of the beneficiary list is a `put_beneficiary` with an all-zero id instead of its own type (keeps one id
   of the 24 free).
3. Fiscal card money is the night's card total over all registers (door and bar), because `sales` keeps card per
   night, not per register; `VIVA_TILL_TERMINALS` must then name the door's terminal too if it has one.
4. `payreq_status`'s last argument is named `paid_day` (it carries the paid local day, a date, not a noon-to-noon
   night; parameter names are not part of the ABI, so wave3 section 8 now says `paid_day`).
5. The watch reads notify's slice as `CLUB_SLICE_NOTIFY` (+ 0) and `viva_react_done` does the same; if notify keeps
   `notify_raised`'s slice elsewhere, both `reads` lists take that id.

Open questions, each with a recommendation:

Answered by the lead (wave 3 rulings 6 to 9): the tick caps go to 32; notify is `alerts` at rank 4; the `sales`
change of section 8 is accepted (T300-sales); invoices adds `invoices_of_request` and re-linking after a
cancelled request; slice memory is 32 MiB.

1. **Card payment of a suggested line.** On the till, the card pay type starts tap-on-phone, so ringing up a
   suggested line "paid by card" may charge the guest's card again (the till's card pay type is wired to the tap-on-phone terminal).
   *Recommendation:* the owner adds a card pay type without the Viva link in the I-Cash back office before anyone
   uses the suggestions; the tool text stays "paid by card", and the owner agrees the practice with the accountant.
2. **Refunds on Viva.** Only finished charges (type 5) count; a refunded charge (status R) stops counting, and other
   rows show as "not counted". *Recommendation:* keep; item 4 of the viva live checklist confirms how a refund
   looks.
3. **Wallet transactions** may include one fee row per card sale, which would fill 4,096 in weeks.
   *Recommendation:* decide capacity and filters when the credentials arrive and real rows can be seen.
