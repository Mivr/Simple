# vivawire

The stateless codec of the Viva Wallet adapter (`plan/wave3/viva.md` sections 4 to 8). `viva_build` writes one
HTTPS request into the caller's scratch; `viva_parse` reads one answer and issues `cardpay.*` and `wallet.*`
commands through `club_commands_t`. Both are pure: their only memory is the root-owned `viva_session_t`
(4,192 bytes) and the arena the root hands to `parse`.

**It never moves money.** The only requests it can write:

| op | method, host | path |
|---|---|---|
| `VIVA_OP_SALES` | GET `www.vivapayments.com` | `/api/transactions?dateFrom=<local>&dateTo=<local>` |
| `VIVA_OP_WALLETS` | GET `www.vivapayments.com` | `/api/wallets` |
| `VIVA_OP_BENEFICIARIES` | GET `www.vivapayments.com` | `/api/bankaccounts` |
| token (for op 4) | POST `accounts.vivapayments.com` | `/connect/token`, body `grant_type=client_credentials` |
| `VIVA_OP_ACCOUNT_TXNS` | POST `api.vivapayments.com` | `/dataservices/v2/accounttransactions/Search?PageSize=500&Page=<n>&OrderBy=Ascending` |

`viva_build_fuzz` asserts that every request it accepts is one of these five shapes.

## Configuration

| key | required | rule |
|---|---|---|
| `VIVA_MERCHANT_ID` | yes | 1..64 bytes 0x21..0x7E, no `:` |
| `VIVA_API_KEY` | yes | 1..128 bytes 0x21..0x7E |
| `VIVA_TILL_TERMINALS` | no | 1..16 ids 1..4294967295, comma separated, no spaces, no leading zero, no repeats |
| `VIVA_SALES_FROM` | no | `YYYY-MM-DD`; absent: the local day 7 days before now |
| `VIVA_ACCOUNT_CLIENT_ID` | op 4 only | 1..128 bytes 0x21..0x7E, no `:` |
| `VIVA_ACCOUNT_CLIENT_SECRET` | op 4 only | 1..128 bytes 0x21..0x7E |

Keys are read from the config on every build and never enter the session, a command or the done bytes.

## Build refusals

`viva_build` returns false, writes nothing to the request and changes nothing in the session when: an argument is
NULL; the adapter is not `CLUB_ADAPTER_VIVA`; the op is not 1..4; `now_utc <= 0`; a required key is missing or
invalid, or the terminal list or start date is invalid; for op 4 either account key is missing or invalid, or
`page` is 0; a SALES window with `from_utc < 0`, `to_utc <= from_utc` or longer than 72 h; the request does not fit
the scratch. A refusal makes no outside call.

`from_utc` 0 (SALES and op 4) is the noon of the start day; SALES then asks 30 minutes. Op 4 `to_utc` 0 is now.
Times in the query are Sofia wall time `YYYY-MM-DDTHH:MM:SS`; in the search body they carry the offset
(`+02:00` or `+03:00`). Op 4 sends the token request instead while the session token is missing, malformed or
within 120 s of expiry, and then forgets the old token.

## Answers

| case | answer | outcome |
|---|---|---|
| HTTP 429 | `HTTP_ERROR` | `LIMITED` |
| token call: 400, 401 | `TOKEN_REFUSED` | `UNAUTHORIZED` |
| token call: 200 with `access_token` (1..4,096 bytes 0x21..0x7E) and `expires_in` (300..86,400) | `TOKEN` | `OK` |
| token call: anything else | `MALFORMED` | `BAD_ANSWER` |
| 401, 403 (a 401 on op 4 forgets the token) | `HTTP_ERROR` | `UNAUTHORIZED` |
| 204 on op 4 | `END` | `OK` |
| other non-200 | `HTTP_ERROR` | `BAD_ANSWER` |
| not one JSON value, wrong top-level shape, a command refused, arena too small | `MALFORMED` | `BAD_ANSWER` |
| a top-level object with `Success` false or `ErrorCode` not 0 | `API_ERROR` (+ `error_code`) | `REFUSED` |
| otherwise | `DATA` | `OK` |

Every token call that does not end in `TOKEN` leaves the token state `NONE`. The done bytes are always written:
zero, then `from_utc`/`to_utc` from the session, then the counts and the answer byte.

The body is read twice with `jpull` (depth 16, overlong tokens skipped, 4,096 bytes of string scratch from the
arena): pass 1 checks the whole document and the envelope keys (`Success`, `ErrorCode`, `Transactions`,
`access_token`, `expires_in`; any order, a repeated one is malformed), pass 2 issues commands. A broken document
issues nothing.

Values: integers are JSON integers or strings of digits; money is `-?[0-9]{1,13}(\.[0-9]{1,6})?`, rounded half
away from zero to cents; times are `YYYY-MM-DDTHH:MM:SS`, an optional fraction of 1..7 digits, then `Z` or
`+HH:MM`/`-HH:MM`, a real date after 1970. A row with a repeated known key, or that is not an object, is skipped.
Texts are cut on a character boundary, control bytes turned into spaces.

- **SALES**: when `arg.from_utc` was 0 the configured start is issued first as `cardpay.put_taken_up_to`; each
  row becomes `cardpay.put_sale` (required: UUID `TransactionId` not all zero, `InsDate` on a night within the
  cardpay range, non-empty `StatusId`, `TransactionType.TransactionTypeId` 0..255, `Amount` within
  `CARDPAY_SALE_MAX_CENTS`, `CurrencyCode` 978; optional: `TipAmount`, `Commission`, `SourceTerminalId`,
  `ParentId`); last, with `LAST_WINDOW` and `mark_utc > 0`, the pass mark.
- **WALLETS**: `wallet.put_balance` per object; `WalletId` and `CurrencyCode` and `Amount` required, `Available`
  and `Overdraft` absent or null are 0.
- **BENEFICIARIES**: valid rows are collected (at most 128), sorted by account bytes and issued as
  `put_beneficiary` plus both names, chained by `prev_account`, and the end marker, only when no row was
  skipped. After a skipped row every put carries its own account as `prev_account` (previous unknown) and no end
  marker follows, so `wallet` marks no beneficiary gone from an incomplete list.
- **ACCOUNT_TXNS**: `wallet.put_txn` per object; fewer than 500 rows sets `LIST_COMPLETE`.

## Layout

`src/vivawire_build.c` (plan and commit), `vivawire_request.c` (request bytes), `vivawire_config.c` (keys,
base64, terminals, start day), `vivawire_text.c` (money, times, texts), `vivawire_ids.c` (UUIDs; account ids and
IBANs through `wallet_id_from_text` and `wallet_iban_ok`), `vivawire_parse.c` (verdicts), `vivawire_survey.c` (pass 1), `vivawire_read.c` and
`vivawire_walk.c` (JSON walking and issuing), `vivawire_sales.c`, `vivawire_wallets.c`, `vivawire_payees.c`
(rows). Tests use the fixture `tests/vivafx.*`; `tests/viva_*_fuzz.c` are the `c_fuzz` targets.
