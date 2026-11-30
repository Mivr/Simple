# Wave 3 contract: `viva` (the Viva Wallet adapter)

*2026-11-30 · task T300-bank · binds `systems/club/viva/vivawire` and `systems/club/viva/vivasync`*

## 1. Purpose and scope

The adapter mirrors from Viva into `bank`: the card sales (with tips) into `cardpay`, the wallet balances and the
saved beneficiaries into `wallet`, and, once Viva issues the credentials, the wallet's own transactions into
`wallet`. `vivawire` is the stateless codec (one request, one answer); `vivasync` is the state machine that decides
the next call and raises `NOTIFY_KIND_ADAPTER_FAILING`; `root` does the exchange. It follows the I-Cash adapter
(`plan/wave2/icash.md`, `systems/club/icash/{icashwire,icashsync}`) and wave 2 rulings 26, 27, 28, 30, 34 and 38.

**It never moves money.** Only these calls exist: three GET calls on the classic API (card sales, wallets, saved
beneficiaries), the OAuth token call and one search call for wallet transactions (both configured off today). No
call creates, captures, refunds, cancels or transfers anything; `build` has no code path that could.

Out of scope: webhooks (they need a public URL), Smart Checkout, the transaction by id calls, the deprecated
transfer calls, any tool (status and "sync now" are `synctool`'s; it gains this fourth adapter, which
`SYNCTOOL_ADAPTERS_MAX` 4 allows).

Binding: `plan/wave3.md` sections 2, 3, 6, 7, 8 on top of `plan/wave2.md` sections 2, 3, 4, 7, 8, 9 and 11, and
`plan/wave2/platform.md` section 5 (the executor, 16 KiB request scratch, 1 MiB answer, 15 s budget). The headers
`vivawire.h` and `vivasync.h` are the code form of this file. Field names below are Viva's; every value in an
example is invented.

## 2. How one call runs

```
CLUB_TICK ──▶ viva_react_tick ── viva.started + CLUB_NET_WANTED {op, arg} ──▶ root
root: viva_build(session, config, slices, wanted) ──▶ HTTPS ──▶ viva_parse(session, wanted, status, body)
      parse issues cardpay.* / wallet.* commands (each runs through the hub at once)
root ──▶ CLUB_NET_DONE {outcome, http_status, done_arg} ──▶ viva_react_done ── viva.ended [+ NOTIFY_RAISE]
```

- One call in flight at most, started only on a `CLUB_TICK`, at least `VIVA_SPACING_S` (2 s) after the previous
  start. Viva publishes no limit and sends no limit headers; one call per 2 s and a back-off on 403, 429 and 5xx is
  gentle.
- `build` and `parse` are pure; their only memory is the root-owned session (`viva_session_t`, 4,192 bytes): the
  OAuth token and its expiry, the copy of the till terminal list (`parse` gets no `config`), the window `build`
  resolved, and what `build` sent (`sent`). The merchant id, the API key and the client secret are read from
  `config` on every call and never enter the session, a slice, an event or the done bytes. The token is a secret
  that lives only for the session (`plan/wave2.md` 4).
- All sync state is in one slice, `viva_slice_t` (216 bytes), changed only by `viva_fold`, only by the module's own
  signals (ruling 26): nothing is stored, the slice starts zeroed at every start, the module appends nothing to the
  log. What must survive a restart is durable in `bank`: the card sales, the mark `cardpay_taken_up_to` (the
  cursor of the card pass), balances, beneficiaries and transactions (`wallet_newest_txn_utc`).

## 3. Event types and wiring

Version 1, rank 0, every row `EV_EPHEMERAL`. Three of the 8 ids of the budget. Table `viva_types` (in `vivawire`).

| id | name | kind | payload | bytes | emitted by | consumed by |
|---|---|---|---|---|---|---|
| 0x0D80 | `viva.started` | signal | `viva_started_t` | 64 | `viva_react_tick` | `viva_fold` |
| 0x0D81 | `viva.ended` | signal | `viva_ended_t` | 72 | both reactors | `viva_fold` |
| 0x0D82 | `viva.sync_requested` | signal | `viva_sync_requested_t` | 8 | `viva_react_tick` | `viva_fold` |

No reactor of any module may list a `viva.*` signal in `in` (as for `icash.*`). Commands `parse` issues:
`cardpay.put_sale`, `cardpay.put_taken_up_to`, `wallet.put_balance`, `wallet.put_beneficiary`,
`wallet.put_beneficiary_name`, `wallet.put_txn` (`plan/wave3/bank.md`).

`vivasync_module` (name `vivasync`, `types` = `viva_types`):

- fold `viva_fold` on `VIVA_SLICE` (= `CLUB_SLICE_VIVA`, 216 bytes), `in` = the three signals;
- reactor `viva.sync_tick`: `viva_react_tick`, rank `CLUB_RANK_SYNC`, `in` = {`CLUB_TICK`, `CLUB_SYNC_NOW`},
  `reads` = {`VIVA_SLICE`, `CARDPAY_SLICE`, `WALLET_SLICE`, `CLUB_SLICE_CALENDAR`}, `emits` = {`viva.started`,
  `viva.ended`, `viva.sync_requested`, `CLUB_NET_WANTED`}, `max_emit` `VIVA_TICK_MAX_EMIT` = 2;
- reactor `viva.sync_done`: `viva_react_done`, rank `CLUB_RANK_SYNC`, `in` = {`CLUB_NET_DONE`}, `reads` =
  {`VIVA_SLICE`, `CLUB_SLICE_NOTIFY`}, `emits` = {`viva.ended`, `NOTIFY_RAISE`}, `max_emit` `VIVA_DONE_MAX_EMIT` = 2.

Two reactors, so that `NOTIFY_RAISE` (consumed by notify's reactor) does not enter the tick's fan-out: W(`CLUB_TICK`)
gains 2, W(`CLUB_NET_DONE`) gains `2 x (1 + W(NOTIFY_RAISE))` = 4 (total 12 with the three wave 2 adapters), within
the caps of 32 (wave 3 ruling 7). Notify's reactor has rank 4 (ruling 6), above both reactors.
Slices `CLUB_SLICE_VIVA + 1 .. + 3` stay unused.

`viva_adapter`: name `viva`, id `CLUB_ADAPTER_VIVA` (4), `sync_slice` `VIVA_SLICE`, `session_bytes` 4,192, `build`
`viva_build`, `parse` `viva_parse`, `status` `viva_status`.

## 4. Payloads between wire and sync

### 4.1 `viva_arg_t` (the 56 argument bytes of `CLUB_NET_WANTED`)

| field | ops | meaning |
|---|---|---|
| `now_utc` | all | wall seconds of the tick (> 0); every "now" of `build` |
| `from_utc`, `to_utc` | SALES, ACCOUNT_TXNS | the window; SALES `from_utc` 0 = "the configured start" (9.4) |
| `mark_utc` | SALES | on the last window of a pass: a mark `parse` issues after the rows (0 none) |
| `pass_to_utc` | SALES | the end of the pass this window belongs to (the fold needs it on the first window) |
| `wallet` | ACCOUNT_TXNS | `WalletId` to search, 0 = all |
| `page` | ACCOUNT_TXNS | page number from 1 |
| `flags` | SALES | `VIVA_ARG_LAST_WINDOW` 1, `VIVA_ARG_FIRST_WINDOW` 2 |

Ops (`viva_op_t`): `SALES` 1, `WALLETS` 2, `BENEFICIARIES` 3, `ACCOUNT_TXNS` 4. `deadline_ms` is
`VIVA_DEADLINE_MS` 15,000 for every op.

### 4.2 `viva_done_t` (the 48 `done_arg` bytes; all zero when `parse` did not run)

`newest_utc` (largest `InsDate` of a SALES answer), `from_utc`/`to_utc` (the window `build` actually sent, from the
session), `rows` (array length), `put` (commands issued for rows), `skipped` (rows that failed validation or were
ignored), `error_code` (Viva's `ErrorCode` of an error envelope), `answer` (`viva_answer_t`), `flags`
(`VIVA_DONE_MARKED` 1 = the mark was issued, `VIVA_DONE_STARTED_FROM_CONFIG` 2 = the configured start was issued,
`VIVA_DONE_LIST_COMPLETE` 4 = the beneficiary end marker was issued, or a transaction page was short).

## 5. The slice `viva_slice_t` (216 bytes)

The call in flight (`arg`, `call`, `op` 0 = idle, `started_utc`); status and back-off (`last_ok_utc`,
`last_failure_utc`, `last_outcome`, `fail_streak`, `limited_streak`, `retry_at_utc`, `not_configured`,
`config_retry_utc`, `failing_since_utc`, `skipped`); the card pass (`pass_active`, `pass_wanted`,
`pass_started_utc`, `pass_from_utc`, `pass_to_utc`, `pass_cursor_utc`, `window_s` 0 = `VIVA_WINDOW_MAX_S`); the
lists (`wallets_wanted`, `wallets_done_utc`, `beneficiaries_wanted`, `beneficiaries_done_utc`); wallet transactions
(`account_active`, `account_wanted`, `account_off`, `account_off_until_utc`, `account_done_utc`,
`account_from_utc`, `account_page`). A zeroed slice is a fresh start: nothing in flight, every list and the pass
due at once.

## 6. Authentication

- **Classic API** (SALES, WALLETS, BENEFICIARIES): `Authorization: Basic <base64(VIVA_MERCHANT_ID ":"
  VIVA_API_KEY)>`, written by `viva_basic_auth(user, password, out, cap, len)` (standard alphabet with padding,
  prefix `Basic `; false when `cap` is too small or a part is empty).
- **OAuth** (ACCOUNT_TXNS only): when `session.token_state` is not `VIVA_TOKEN_OPEN`, or `arg.now_utc >=
  token_expires_utc - VIVA_TOKEN_MARGIN_S` (120), `build` writes the token request instead of the op and sets
  `session.sent = VIVA_SENT_TOKEN`; `parse` reads the answer: `access_token` a string of 1..4,096 bytes 0x21..0x7E
  and `expires_in` an integer 300..86,400 give `token`, `token_expires_utc = arg.now_utc + expires_in`, state OPEN,
  answer `TOKEN`, outcome OK. The op did not run; its page did not move, so the next tick asks it again. Any other
  token answer sets the state to NONE: HTTP 400 or 401 is `TOKEN_REFUSED` / `CLUB_NET_UNAUTHORIZED`; else
  `MALFORMED` / `CLUB_NET_BAD_ANSWER`. A 401 on the search sets the state to NONE as well.

## 7. Requests (`viva_build`)

`build` returns false, writing nothing to `request` (and to the session only `terminals` and `n_terminals`), when:
any argument is NULL; `wanted->adapter` is not `CLUB_ADAPTER_VIVA`; op not 1..4; `arg.now_utc <= 0`; a required
key is missing or invalid (section 10; for op 4 also when `VIVA_ACCOUNT_CLIENT_ID` or `_SECRET` is missing:
**the operation is off**); SALES with `to_utc <= from_utc` or `to_utc - from_utc > VIVA_WINDOW_LIMIT_S` (72 h)
when `from_utc > 0`; the request does not fit `scratch`. The root then reports `CLUB_NET_REFUSED`, status 0, and
makes no exchange: **a missing key causes no outside call.**

Otherwise every string points into `scratch`, and `session.sent`, `window_from_utc`, `window_to_utc` are set:

| op | method, host | path | body |
|---|---|---|---|
| SALES | GET `www.vivapayments.com` | `/api/transactions?dateFrom=<from>&dateTo=<to>` | empty |
| WALLETS | GET `www.vivapayments.com` | `/api/wallets` | empty |
| BENEFICIARIES | GET `www.vivapayments.com` | `/api/bankaccounts` | empty |
| token | POST `accounts.vivapayments.com` | `/connect/token` | `grant_type=client_credentials` (form) |
| ACCOUNT_TXNS | POST `api.vivapayments.com` | `/dataservices/v2/accounttransactions/Search?PageSize=500&Page=<page>&OrderBy=Ascending` | JSON, below |

- `<from>`, `<to>`: `viva_local_text(utc)`: local wall time `YYYY-MM-DDTHH:MM:SS` (19 bytes; `eutime_local_day` and
  `eutime_offset_s` with `CLUB_UTC_OFFSET_S`). Viva reads these as Greek local time, which has Sofia's offset all
  year. SALES with `from_utc` 0: `build` resolves `from = eutime_local_to_utc(D, 12 h)` (the start of the night of
  `VIVA_SALES_FROM`, or of the local day `VIVA_DEFAULT_HISTORY_S` (7 days) before `now` without the key, through
  `viva_start_day`) and `to = from + VIVA_WINDOW_MIN_S` (1,800).
- Content type: empty for GET, `application/x-www-form-urlencoded` for the token, `application/json` for the
  search. Authorization: Basic (merchant) for the classic host, Basic (client id and secret) for the token, `Bearer
  <token>` for the search.
- Search body, keys in this order, no spaces: `{"DateFrom":"<f>","DateTo":"<t>","WalletId":<w>}` with
  `viva_offset_text(utc)` = local `YYYY-MM-DDTHH:MM:SS+02:00` (or `+03:00` in summer); `WalletId` left out when 0.
  `from_utc` 0 resolves as for SALES; `to_utc` 0 means `now`.

Example (invented values, authorization shortened):

```
GET /api/transactions?dateFrom=2026-11-28T12:00:00&dateTo=2026-11-29T12:00:00
Authorization: Basic ZXhhbXBsZS1tZXJjaGFudDpleGFtcGxlLWtleQ==
```

## 8. Answers (`viva_parse`)

`parse` first zeroes `done_arg` and copies `from_utc`/`to_utc` from the session. Then:

| case | answer | outcome |
|---|---|---|
| `http_status` 429 | `HTTP_ERROR` | `CLUB_NET_LIMITED` |
| 401, 403 (token call: 6) | `HTTP_ERROR` | `CLUB_NET_UNAUTHORIZED` |
| 204 on ACCOUNT_TXNS | `END` | `CLUB_NET_OK` |
| any other status but 200 | `HTTP_ERROR` | `CLUB_NET_BAD_ANSWER` |
| not one valid JSON value, the wrong top-level shape, a command returned false, the arena too small | `MALFORMED` | `CLUB_NET_BAD_ANSWER` |
| a top-level object with `Success` false or `ErrorCode` not 0 (errors arrive as HTTP 200) | `API_ERROR`, `error_code` | `CLUB_NET_REFUSED` |
| the token call | 6 | 6 |
| otherwise | `DATA` | `CLUB_NET_OK` |

**Robustness.** The body is outside input of at most 1 MiB. It is read twice with `jpull`, never copied: pass 1
validates the whole document and finds the envelope keys at the top level (any order); pass 2 issues commands. A
broken document issues nothing. Limits: depth `VIVA_JSON_DEPTH` 16, `skip_overlong` on, string scratch
`VIVA_STRING_MAX_BYTES` 4,096 from `arena`. Unknown keys are ignored. Integers as JSON integers or strings of
digits; money (`viva_cents`) as JSON numbers or strings matching `-?[0-9]{1,13}(\.[0-9]{1,6})?`, rounded half away
from zero to cents; times (`viva_time_utc`) as `YYYY-MM-DDTHH:MM:SS`, an optional fraction of 1..7 digits, then `Z`
or `+HH:MM` / `-HH:MM` (required; a real date, hours 00-23). A row that fails validation is skipped and counted in
`done.skipped`. Texts are cut by `viva_cut_text` on a character boundary, control bytes and NUL turned into spaces.
Fuzzed (section 13).

### 8.1 SALES

Top level: an object with `Success` true, `ErrorCode` 0 or absent, and `Transactions` an array. First, when
`arg.from_utc` was 0: `cardpay.put_taken_up_to {session.window_from_utc}` (flag `STARTED_FROM_CONFIG`). Then per row:

| field of `cardpay.put_sale` | from | row skipped when |
|---|---|---|
| `sale_id` | `TransactionId` (UUID text) | missing or not a UUID |
| `ins_utc`, `night` | `InsDate`; `eutime_night` | missing or invalid |
| `status` | `StatusId` by `viva_status_code`: `F` 1, `E` 2, `A` 3, `R` 4, `X` 5, `M` or two letters starting `M` 6, other non-empty 7 | missing or empty |
| `type` | `TransactionType.TransactionTypeId` | missing, or outside 0..255 |
| `amount_cents` | `Amount` | missing, or above `CARDPAY_SALE_MAX_CENTS` in size |
| `tip_cents` | `TipAmount` (null 0) | negative or above the amount's size |
| `commission_cents` | `Commission` (null 0) | negative or too large |
| `terminal` | `SourceTerminalId` (null 0) | outside 0..4294967295 |
| flags `TILL` | `terminal` is in `session.terminals`, or `n_terminals` is 0 | - |
| flags `HAS_PARENT` | `ParentId` is a UUID | `ParentId` neither null nor a UUID |
| - | `CurrencyCode` `"978"` or 978 | another currency (counted in `skipped`) |

`done.newest_utc` is the largest `ins_utc` put. After the rows, when `arg.flags` has `LAST_WINDOW` and
`arg.mark_utc > 0`: `cardpay.put_taken_up_to {arg.mark_utc}` (flag `MARKED`). The mark is issued also when rows
were skipped: a bad row must not stop the backfill; `skipped` reaches `get_sync_status` (ruling 30).

### 8.2 WALLETS

Top level: an array. Per object: `WalletId` integer 1..2^63-1, `CurrencyCode` (string of digits or integer
1..999), `IsPrimary` boolean (null false), `Amount`, `Available`, `Overdraft` money (null 0) within
+-`WALLET_BALANCE_MAX_CENTS` -> `wallet.put_balance {changed_utc = arg.now_utc}`. `FriendlyName` and `Iban` of the
wallet are not used.

### 8.3 BENEFICIARIES

Top level: an array. `parse` collects the valid rows into `arena` first (at most `WALLET_BENEFICIARIES_CAP` 128;
more are skipped), so nothing is issued before the whole list was read. Per object: `BankAccountId` (string or
integer, `wallet_id_from_text`), `Iban` (spaces removed, letters upper-cased, `wallet_iban_ok`), `BeneficiaryName`
and `FriendlyName` (string or null, cut to 52 bytes with the cut flag), `CurrencyCode` (as 8.2, null 0),
`IsArchived` (boolean, null false). Then, in ascending order of the id bytes: `wallet.put_beneficiary {account,
prev_account, iban, flags ARCHIVED, currency}` with `prev_account` the account before it (zero for the first) when no
row was skipped, else the row's own account ("previous unknown": `wallet` marks nothing for a put whose
`prev_account` is not below its account, so a row that fails validation never makes anyone gone),
`wallet.put_beneficiary_name {account, BENEFICIARY, ...}`, `wallet.put_beneficiary_name {account, FRIENDLY, ...}`; and last, **only when no row was skipped**,
the end marker `wallet.put_beneficiary {account zero, prev_account = the last account}` (flag `LIST_COMPLETE`), which lets `wallet`
mark absent beneficiaries as gone (ruling 38: an answer that is not known complete concludes nothing). Two rows with
the same id: the second is skipped.

### 8.4 ACCOUNT_TXNS (configured off today; shape from Viva's documentation, not seen live)

Top level: an array (204 ends the list, 8.0). Per object: `accountTransactionId` (UUID), `created` (time),
`walletId` (integer), `typeId` (0..255), `subTypeId` (0..65535), `amount` (money, signed), `targetAmount` (money,
null 0), `userDescription` else `counterPart` (string, cut to 20 bytes) -> `wallet.put_txn`. Fewer than
`VIVA_TXN_PAGE_ROWS` (500) rows: flag `LIST_COMPLETE`.

## 9. The sync module

### 9.1 Reactors

`viva_react_tick`:

| input | condition | emits |
|---|---|---|
| `CLUB_TICK {now}` | `now <= 0` | nothing |
| | a call in flight and `now >= started_utc + VIVA_GIVE_UP_S` (60) | `viva.ended {call, op, note GIVEN_UP, outcome TIMEOUT, http 0, now}` |
| | idle and `viva_pick(...)` gives a call | `viva.started {call + 1, op, arg}`, then `CLUB_NET_WANTED {call + 1, op, CLUB_ADAPTER_VIVA, 15000, arg}` |
| `CLUB_SYNC_NOW {adapter}` | adapter is `CLUB_ADAPTER_VIVA` and a wanted flag is 0, or `retry_at_utc > 0` and the last outcome is not LIMITED, or `config_retry_utc > 0`, or `account_off` | `viva.sync_requested` |

`viva_react_done`, for `CLUB_NET_DONE` with adapter `CLUB_ADAPTER_VIVA`, a call in flight and the same `call`
(anything else: nothing):

1. `viva.ended`, a copy with `adapter` replaced by `note`: `NOT_CONFIGURED` when outcome REFUSED, status 0,
   `done_arg` zero and op 1..3; `ACCOUNT_OFF` for the same with op 4; else `NONE`.
2. Then, when the outcome is not OK, the note is `NONE`, `viva_failing_due(sync, done.now_utc)` (= `failing_since_utc
   > 0` and `now - failing_since_utc >= VIVA_FAILING_S`, 24 h) and `notify_raised(notify,
   NOTIFY_KIND_ADAPTER_FAILING, subject)` is false: `NOTIFY_RAISE {kind 0x0D01, subsystem 0x0D, night 0,
   raised_utc = done.now_utc, subject, amount 0, title "Viva sync failing"}` (at most one raise per input) with `subject` = `viva_failing_subject(failing_since_utc)`:
   `club_id_from_u32(CLUB_ADAPTER_VIVA)` and bytes 4..7 = `eutime_night(failing_since_utc, CLUB_UTC_OFFSET_S)`, the
   night (noon to noon) in which the failing streak began, as a little-endian int32 (wave3 section 8; notify prints
   it as `since night <date>`). One notification per failure episode (departure 1).

### 9.2 `viva_pick(sync, cardpay, wallet, cal, now, out)`: the next call

False when a call is in flight; when `started_utc - VIVA_CLOCK_BACK_S <= now < started_utc + VIVA_SPACING_S`; when
`now < retry_at_utc`; when `not_configured` and `now < config_retry_utc`. Otherwise the first row that applies. Let
`mark = cardpay_taken_up_to(cardpay)`, `C = eutime_night(mark)`, `start(n) = eutime_night_start_utc(n)`, `win =
window_s` or `VIVA_WINDOW_MAX_S` when 0.

| # | when | call |
|---|---|---|
| 1 | `pass_active` | SALES `{from = pass_cursor, to = min(pass_cursor + win, pass_to), pass_to}`, `LAST_WINDOW` when `to == pass_to`, then `mark_utc = viva_pass_mark(pass_to, pass_started_utc)` when that is above `mark`, else 0 |
| 2 | `account_active` and not `account_off` | ACCOUNT_TXNS `{from = account_from_utc, to 0, wallet, page = account_page}` |
| 3 | `wallets_wanted` or `now >= wallets_done_utc + VIVA_WALLETS_S` (900) | WALLETS |
| 4 | `beneficiaries_wanted` or `now >= beneficiaries_done_utc + VIVA_BENEFICIARIES_S` (21,600) | BENEFICIARIES |
| 5 | `mark == 0` and (`pass_wanted` or `now >= pass_started_utc + VIVA_IDLE_S`) | SALES `{from 0, to 0, pass_to 0}`, `FIRST_WINDOW` and `LAST_WINDOW`: the configured start (9.4) |
| 6 | `mark > 0` and (`pass_wanted`, or `now >= pass_started_utc + period`, or catching up: `start(C + 1) + VIVA_SETTLE_S <= now`) | a new pass: `pass_to = min(now, start(C + VIVA_PASS_NIGHTS_MAX))`; SALES `{from = mark, to = min(mark + win, pass_to), pass_to}`, `FIRST_WINDOW`, and `LAST_WINDOW` plus `mark_utc` as row 1 when `to == pass_to` |
| 7 | (not `account_off` or `now >= account_off_until_utc`) and (`account_wanted` or `now >= account_done_utc + VIVA_ACCOUNT_S` (1,800)) | ACCOUNT_TXNS page 1 `{from = wallet_newest_txn_utc - VIVA_ACCOUNT_OVERLAP_S` (1 day), or 0 when there is none, `to 0`, `wallet` = `wallet_primary(wallet, 978)` or 0`}` |

`period` is `VIVA_RUNNING_S` (300) when `viva_running`, else `VIVA_IDLE_S` (1,800). Every call carries `arg.now_utc
= now`. `viva_pass_mark(pass_to, pass_started) = start(eutime_night(min(pass_to, pass_started - VIVA_SETTLE_S)))`:
the end of every night that had ended at least 6 hours before the pass began and lies within the pass.

**Running** (`viva_running`): a known calendar event (ruling 20) with status published or completed and `start_utc
- VIVA_EVENT_LEAD_S <= now < end_utc + VIVA_EVENT_TAIL_S`, as `icash_running` reads it; or a Viva sale inserted in
the last `VIVA_ACTIVE_S` (1,800 s: `now - cardpay_newest_utc < 1800`).

### 9.3 Folds (`viva_fold`)

Consumes only the three signals; each applied twice gives the bytes of once (`started` with `call <= call` and
`ended` without the matching call in flight are ignored). Other types and NULL change nothing.

**`viva.started`**: `call`, `op`, `arg`, `started_utc = arg.now_utc`. SALES with `FIRST_WINDOW`: `pass_active` 1
(0 when it is also `LAST_WINDOW` and `from_utc` is 0), `pass_wanted` 0, `pass_started_utc`, `pass_from_utc =
arg.from`, `pass_to_utc = arg.pass_to`, `pass_cursor_utc = arg.from`. ACCOUNT_TXNS page 1: `account_active` 1,
`account_wanted` 0, `account_from_utc = arg.from`, `account_page` 1. WALLETS, BENEFICIARIES: the wanted flag 0.

**`viva.ended`** (t = `now_utc`, or `started_utc` when 0): `op` = 0, then the first matching row:

| case | effect |
|---|---|
| note `NOT_CONFIGURED` | `not_configured` 1, `config_retry_utc = t + 900`, `last_failure_utc = t`, `last_outcome` `CLUB_NET_NOT_CONFIGURED`; no back-off streak, `failing_since_utc` unchanged |
| note `ACCOUNT_OFF` | `account_off` 1, `account_off_until_utc = t + VIVA_ACCOUNT_OFF_S` (6 h), `account_active` 0; nothing else (not a failure) |
| answer `TOKEN` | nothing more (the page is asked again) |
| SALES, outcome `TOO_LARGE`, `win > VIVA_WINDOW_MIN_S` | `window_s = max(win / 2, 1800)`; not a failure: the same window start is asked again, smaller |
| outcome OK | success: `last_ok_utc = t`, streaks 0, `failing_since_utc` 0, `not_configured` 0, `skipped += done.skipped` (saturating); then the op row below |
| any other outcome (also `GIVEN_UP`) | failure (9.5) |

On success, by op:

| op | effect |
|---|---|
| SALES | `pass_cursor_utc = done.to_utc` (or `arg.to_utc` when 0); `LAST_WINDOW` or cursor >= `pass_to`: `pass_active` 0. `rows < VIVA_WINDOW_GROW_ROWS` (100) and `win < MAX`: `window_s = min(win x 2, MAX)` |
| WALLETS | `wallets_done_utc = t` |
| BENEFICIARIES | `beneficiaries_done_utc = t` |
| ACCOUNT_TXNS | `account_off` 0; answer `END` or flag `LIST_COMPLETE` or `account_page >= VIVA_ACCOUNT_PAGES_MAX` (20): `account_active` 0, `account_done_utc = t`; else `account_page` + 1 |

**`viva.sync_requested`**: `pass_wanted`, `wallets_wanted`, `beneficiaries_wanted`, `account_wanted` 1;
`config_retry_utc` 0; `account_off_until_utc` 0; `retry_at_utc` 0 and `fail_streak` 0 unless the last outcome is
LIMITED.

### 9.4 Card sales: passes, the mark and the backfill

- **The mark** `cardpay_taken_up_to` is the cursor and lives in `cardpay` (durable): every sale inserted before it
  has been read, and the night ending at it was read again at least `VIVA_SETTLE_S` (6 h) after it ended, which
  catches late status changes (refunds, failed captures) and the commission. A night is final on the Viva side
  when the mark has passed its end (`cardpay_night_final`): normally at 18:00 the next day.
- **First start** (`mark == 0`, row 5): one SALES call for the first half hour of the configured start night;
  `parse` puts the configured start as the mark before the rows. From then on rows 6 and 1 read forward.
- **A pass** reads from the mark to `pass_to` = `min(now, start(C + 3))` in windows of `win` (at most one night;
  Viva allows 72 hours and does not page). The last window carries the new mark. **Backfill**: while the cursor
  night could already be settled, a new pass starts at once (row 6, catching up): three nights per pass, one call
  per night when a night fits one answer; a year with a sale every day is about 365 calls, a quarter of an hour at
  one call per 2 s. **Running**: the cursor stays on the current night; the pass re-reads the current night (and,
  from noon to 18:00, the previous one too) every 5 minutes while the venue is open, every 30 minutes otherwise.
- **Why every 5 minutes, and the whole night each time.** Viva has no "changed since" filter; a refund or a failed
  payment changes an earlier row, and only a re-read sees it. A busy night is about 300 rows, about 400 KB, one call;
  12 calls an hour during open hours. The night view (`get_card_income`) is then at most 5 minutes behind the bar,
  and an unchanged re-read issues commands but no facts (no disk write).
- **Too large.** An answer over 1 MiB (`CLUB_NET_TOO_LARGE`) halves the window down to 30 minutes and asks again;
  windows grow back after answers under 100 rows.
- **72 hours.** No window is longer than 24 h; `build` refuses anything over 72 h.
- **`VIVA_SALES_FROM` later moved earlier** does not re-read the earlier nights (the mark exists); the lead clears
  nothing by hand — such a backfill is a later decision.

### 9.5 Failures and back-off

A failure records `last_failure_utc = t`, `last_outcome`, and `failing_since_utc = t` when it was 0. Then:

- **LIMITED** (429): `limited_streak` + 1; `retry_at_utc = t + min(retry_after_s, VIVA_RETRY_AFTER_MAX_S)` when the
  root saw a `Retry-After` (ruling 27), else `t + min(VIVA_LIMITED_BASE_S x 2^(streak-1), 900)`.
- **every other outcome** (403 counts here: Viva may throttle with it): `fail_streak` + 1 (at most 8) and
  `retry_at_utc = t + min(60 x 2^(streak-1), 900)`: 60, 120, 240, 480, 900 s.
- The cursors of an active pass or transaction pull are kept; the same window or page is asked again later.
- A token answer `TOKEN_REFUSED` is a failure like the others (the account credentials are wrong).

### 9.6 Restart

Slice and session start zeroed. First tick: WALLETS (row 3, due), then BENEFICIARIES, then a pass from the stored
mark (row 6, due because `pass_started_utc` is 0), then the transaction pull (row 7, whose build refuses at once
without an exchange while the keys are absent, setting `account_off` for 6 hours). The lost back-off and window
size cost at most a few calls. The failure clock restarts (a failure episode across a restart is notified 24 h after
the restart at the latest).

### 9.7 Calls per hour

| calls | open night | day |
|---|---|---|
| card pass (one call each) | 12 | 2 |
| wallets | 4 | 4 |
| beneficiaries | 1 every 6 h | 1 every 6 h |
| wallet transactions (when on) | 2 to 4 | 2 |

## 10. Configuration (credentials file)

Values are never printed, logged or put in an event, a slice, a reply or a fixture.

| key | required | value |
|---|---|---|
| `VIVA_MERCHANT_ID` | yes | the Basic user: 1..64 bytes, 0x21..0x7E except `:` |
| `VIVA_API_KEY` | yes | the Basic password: 1..128 bytes, 0x21..0x7E |
| `VIVA_TILL_TERMINALS` | no | the venue's own terminals (`SourceTerminalId`): comma list of 1..16 ids, 1..4294967295, no spaces, no repeats (`viva_terminals_parse`); absent: every terminal is a till |
| `VIVA_SALES_FROM` | no | `YYYY-MM-DD`: the first night to read when `cardpay` has no mark; default 7 days back |
| `VIVA_ACCOUNT_CLIENT_ID` | no | OAuth client of the Account Transactions credentials: 1..128 bytes, 0x21..0x7E except `:` |
| `VIVA_ACCOUNT_CLIENT_SECRET` | no | its secret: 1..128 bytes, 0x21..0x7E |

A missing or invalid required key, or an invalid `VIVA_TILL_TERMINALS` or `VIVA_SALES_FROM`: `build` refuses ops 1
to 3, no outside call is made, the fold records `not_configured`, `build` is tried again every 15 minutes or on
`sync_now`, and the status reads "not configured" (ruling 28). The two account keys missing (either one): op 4 is
off, tried again every 6 hours, which costs no exchange; this is not a failure and raises nothing. **Not
configured raises no notification** (open question 2).

## 11. Status (`viva_status`)

False for NULL arguments. Otherwise `last_ok_utc`, `last_failure_utc`, `last_outcome` (of the last failure),
`waiting_changes` 0 and `failed_changes` 0 (nothing is pushed), `in_flight = op != 0`, `skipped_records = min(skipped,
65535)`, reserved 0.

## 12. Selectors and helpers

| function | returns | bad input |
|---|---|---|
| `viva_status(slice, out)` | section 11 | NULL: false |
| `viva_running(sync, cardpay, cal, now)` | 9.2 | NULL `sync`: false; NULL `cal` or `cardpay`: that rule only |
| `viva_pick(sync, cardpay, wallet, cal, now, out)` | 9.2; fills `out` (`call = sync->call + 1`) | NULL `sync`, `cardpay` or `out`: false; NULL `wallet`: wallet 0 and from 0 in row 7 |
| `viva_pass_mark(pass_to, pass_started)` | 9.2 | values <= 0: 0 |
| `viva_failing_due(sync, now)`, `viva_failing_subject(since, subject)` | 9.1 | NULL: false / nothing |
| `viva_basic_auth`, `viva_terminals_parse`, `viva_start_day`, `viva_cents`, `viva_time_utc`, `viva_status_code`, `viva_cut_text` | sections 6, 8, 10 | false / 0 |
| `viva_local_text(utc, out, cap)`, `viva_offset_text(utc, out, cap)` | 19 / 25 bytes written | `cap` too small or `utc <= 0`: 0 |

## 13. Tests the implementers write

**vivawire** (a fake `club_config_t`, a fake `club_commands_t` that records commands):

- layout of every struct; `viva_types` passes `ev_table_check`; ids and classes of section 3.
- build: each op byte for byte (method, host, path with the local window in summer and winter time, headers, body),
  the Basic value against an independently computed base64 of an invented pair, the start window from
  `VIVA_SALES_FROM` and from the 7-day default, the token substituted (no token, an expired one, inside the 120 s
  margin), the search body with and without `WalletId`; every refusal of section 7 (each key missing and invalid,
  the account keys absent, a window of 72 h + 1 s, small scratch); no secret in the session.
- parse: every row of the table of section 8, including a 200 with `Success` false and `ErrorCode` 400, a 429
  without a body, a 204, keys in any order, a broken document after valid rows (nothing issued); SALES rows: every
  status letter, a tip, a null tip, a refund with `ParentId`, a non-EUR row, an invalid row skipped, the till flag
  with and without a terminal list, the start mark first and the pass mark last; WALLETS with null overdraft;
  BENEFICIARIES unsorted in, sorted out with the `prev` chain, a Cyrillic name cut on a character boundary, a
  duplicate id, one invalid IBAN (no end marker), 129 rows; the token answer and every token failure; transaction
  pages full and short.
- `viva_parse_fuzz` and `viva_build_fuzz` (`c_fuzz`): arbitrary bodies for every op and session state, arbitrary
  config values and wanted bytes; no crash, `done_arg` always written, every command valid for `ev_get` of its row.

**vivasync** (`hub` with `cardpay_module`, `wallet_module`, `cal_module`, a notify module or a fake of it, and
`vivasync_module`):

- layout; the wiring opens in `hub` (fan-out of `CLUB_TICK` 2 from this module, of `CLUB_NET_DONE` 4).
- fold: every row of 9.3 and 9.5, idempotence; a run through `hub` appends no fact of this module.
- pick: each row in priority order; spacing of 2 s; the clock moved back by 6 s; back-off; LIMITED with and without
  `Retry-After`; not configured waits 15 minutes and `sync_now` clears it; account off waits 6 hours.
- passes: first start from `VIVA_SALES_FROM` (the mark put first); a backfill of 10 nights runs pass after pass
  without waiting; the mark never passes a night that ended less than 6 hours before the pass began; running vs idle
  period by calendar and by activity; too large halves the window and a small answer grows it.
- notification: failures for 24 h raise once (through notify), not before, not for not configured or account off,
  again after a success and a new 24 h episode; a stale `CLUB_NET_DONE` gives nothing; `viva_failing_subject` holds
  `eutime_night` of the streak's start: a streak that began at 11:59 local carries the previous night, one that
  began at 12:00 the new night, in summer and winter time.
- one end-to-end test (a `joint` directory as for I-Cash) with the real wire module and a scripted fake Viva:
  start, backfill of a week, a running night with a refund appearing in a re-read, beneficiaries changing, a 429.

## 14. Implementation tasks

| task | paths | depends on |
|---|---|---|
| T301-vivawire | `systems/club/viva/vivawire/**` | `cardpay`, `wallet` headers; `jpull`, `eutime`, `pct`; base64 written inside the module |
| T301-vivasync | `systems/club/viva/vivasync/**` | vivawire header; `cardpay`, `wallet`, `cal` implemented for the hub tests; `systems/club/notify/alerts/alerts.h` (`notify_raised`, `NOTIFY_RAISE`) |
| T301-vivajoint | `systems/club/viva/joint/**` | both merged |

Registration is task T302-registry ([wave3.md](../wave3.md) section 9): `vivasync_module` among the modules,
`viva_adapter` last among the adapters (`synctool` lists it from there).

## 15. Live checklist before go-live (the lead runs it by hand, read-only calls only)

1. [ ] `GET /api/bankaccounts`: is `BankAccountId` a UUID, a number or other text? (`wallet_id_from_text`.)
2. [ ] `GET /api/transactions?dateFrom=...&dateTo=...` with local date-times: are both ends inclusive? Is a row at
   exactly `dateTo` returned twice by adjacent windows (harmless) or lost?
3. [ ] The size of the answer for the busiest night of the year (must stay well under 1 MiB in one window).
4. [ ] A refund made on a terminal: does the original row turn `R`, does a new row appear (which
   `TransactionTypeId`, sign of `Amount`, `ParentId`)?
5. [ ] The `SourceTerminalId` values of the bar's (and door's) terminals and of online sales, for
   `VIVA_TILL_TERMINALS`.
6. [ ] `GET /api/wallets` and `/api/bankaccounts` with a wrong key: HTTP 401, or 200 with `Success` false?
7. [ ] When the Account Transactions credentials exist: the token's scope, the search answer's top-level shape.

## 16. Departures and open questions

Departures (decided here):

1. **The subject of `NOTIFY_KIND_ADAPTER_FAILING`** is the adapter id plus the night the failure began (bytes
   4..7, `eutime_night`, review blocker 3), not the adapter id alone: "one notification per (kind, subject), ever" would otherwise allow a single
   notification for the adapter's whole life. The lead confirms or changes `plan/wave3.md` section 8.
2. The module has two reactors (section 3), to keep `NOTIFY_RAISE` out of the tick's fan-out.
3. Credentials keys: `VIVA_ACCOUNT_CLIENT_ID` / `_SECRET` as `plan/wave3.md` ruling 5 names them.
4. The mark of finished card sales is stored in `bank` (`cardpay.put_taken_up_to`), not in the sync slice, as
   `sales.taken_up_to` is for I-Cash.

Open questions, each with a recommendation:

Answered by the lead: tick caps 32 (ruling 7), notify `alerts` at rank 4 (ruling 6).

1. **Raise "adapter failing" for "not configured"?** A deployment without the Viva keys would otherwise notify every
   day. *Recommendation:* no; `get_sync_status` shows "not configured".
2. **Demo host.** Tests use fakes; a demo account exists at Viva. *Recommendation:* no configuration key for it now.
