# tools/parity/cases/viva: the Viva parity kit (T677c)

The Outside parity proof of `plan/wave5/port.md` (T677c) for the Viva connector (card sales, wallets, wallet
transactions, beneficiaries, the account token): cases that run on the old and the new runner with scripted Viva
answers, the old side's answers committed, the crash points of the new side, and the measured size of one idle day. No
case touches the network or a real account; the venue values (`venue.txt`) and every body under `cases/bodies/` are
invented examples shaped as the joint fixtures (the IBAN is the registry's published Bulgarian example).

## How a case is judged

As in `tools/parity/cases/icash`: every request goes through `tools/parity/outside`, which names a Viva request by its
path (`api.transactions`, `api.wallets`, `api.bankaccounts`, `connect.token`,
`dataservices.v2.accounttransactions.search`). `data/golden/<case>.old` is the old side's bundle (`vvcase_golden
<case>`), `viva_old_test` requires it again, and `viva_new_test` compares the new side's bundle with `casecmp_run` and the
entries of `tools/parity/accepted/viva.txt`, and scans the raw file and the lake for the canaries. No Viva secret is in
an exchange line (they travel in headers), so the scan's positive control is the credentials text itself.

The credentials of the new side carry the passage `VIVA_TAKEN_HOSTS=accounts.vivapayments.com,api.vivapayments.com`
(`tools/parity/outside`), so the token taken from `accounts` is the bearer of the account search at `api`. Without that
line every new-side case fails (a mutant that drops it fails `outside_queue_test`, `viva_new_test` and `viva_crash_test`).

The answers of a case are queued first and a `crash` step follows, so both sides start their pull at the same case time.

## Cases (`cases/`)

| Case | What it covers |
|---|---|
| `pull_cold` | the first pull: wallets, beneficiaries, the sales, the token, the account search |
| `restart_want` | Viva unreachable for 5 s, the answers queued, a restart: each request is sent once after it |
| `limited` | a 429 on the first sales read: both sides record the slow-down and go on with the other reads |
| `refused` | a sales read with `Success` false: both sides record the refusal |
| `token_again` | a 401 on the account search: a new token and the search again |
| `token_restart` | a restart after the token was taken: the next account search takes a token again |
| `sales_next` | the second sales pass half an hour later takes a new sale; no sale is kept twice |

## Crash in flight (new side only)

`viva_crash_test` crashes the new side at every write point of the data directory from 15 before to 8 after the serving
of the sales read and of the token (port.md 4.7: reads, and the token, which the driver keeps in memory only), as
`icash_crash_test` does. Under the asked clock (P751) the token's sweep ends 7 points after its serving: the 8th
is the account search's start, which the dense clock's tick records kept out of reach, and a crash there is V1 below,
not the token's life. At every point: one crash, no call open at the end, the operation sent once or twice, nothing
waiting or failed, and the wallet, its one transaction and the beneficiary shown. Viva has no write, so no request
needs the `again` flag as its guard.

The account search is not in the test: crashing around it turns the account transactions off (see below).

## The idle day (`idle_day_records_and_bytes`)

`vvcase_idle [exchanges file]` runs `idle_day` (3 wallets, 20 beneficiaries, no sale and no wallet transaction) and the
same day with no outside service. Each hour's answers are queued at its start, and each answer step moves the new
runner's clock about 2 s, so each hour's `ticks` is 3,600 less 2 s an answer. On 2026-12-11 (release build):

| Day | Bytes | Records | Of Outside | Exchanges |
|---|---|---|---|---|
| with Viva | 87,733,648 | 1,305,359 | 87,264 | 236 |
| no outside service | 87,311,408 | 1,301,596 | 87,184 | 0 |
| Viva adds | 422,240 | 3,763 | | |

The exchanges: 96 wallet reads, 62 sales reads, 48 account searches, 24 tokens, 5 beneficiary reads. The prediction of
4.9 M3b was about 550,000 bytes a day. `viva_idle_test` (`idle_quarter_hour_records_and_bytes`) runs `idle_quarter`.

## Differences found

- Accepted (kind 5, `tools/parity/accepted/viva.txt`, awaiting the lead's initials): the end of a window that is "now"
  (the account search's `DateTo`, the sales read's `dateTo`) is a few seconds apart, since the new side sends a read one
  tick after the one before it and its runner clock drifts from the old one's (P751).
- V1, new side wrong, open: a crash while an account search is in flight (from 15 points before its sending to 8 after)
  turns the account transactions off for 6 hours (`VIVA_SYNC_ACCOUNT_OFF_S`), and `get_wallet` says "Wallet
  transactions: not available yet (Viva has not issued the credentials to read them)". The taken token lives in memory
  only; the search started before the crash is built again after it with no token, the build is refused with no HTTP
  status, and `viva_sync` reads that refusal as credentials never issued (`note_of`, `VIVA_NOTE_ACCOUNT_OFF`). A restart
  between two searches (`token_restart`) takes a token again on both sides. Package to change:
  `systems/outside/viva/viva_sync` (a refused build of the account search for a missing taken token must take a token,
  not turn the account off). Reproduction: the account sweep of `viva_crash_test` (`dataservices.v2.accounttransactions.search`,
  at most 3 sendings) fails at points 440 to 451 of `crash_read`.
