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
of the sales read, the token and the account search (port.md 4.7: reads, and the token, which the driver keeps in memory
only), as `icash_crash_test` does. At every point: one crash, no call open at the end, the operation sent at most twice
(the search three times), nothing waiting or failed, and the wallet, its one transaction and the beneficiary shown. Viva
has no write, so no request needs the `again` flag as its guard. Every account search of `crash_read` answers the same
transaction, as Viva does when a search is sent again: a search answered just before the crash is sent again after it.

`crash_search` (T677e, V1 below) has the cold pull and then only one more token and one more set of reads. The
`search_*` tests crash it at the same 24 points around the account search and ask the same, and that at most two tokens
were taken: after a crash the wallet transactions come back within one token round.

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

- Accepted (kind 5, `tools/parity/accepted/viva.txt`, lead, 2026-12-11): the end of a window that is "now"
  (the account search's `DateTo`, the sales read's `dateTo`) is a few seconds apart, since the new side sends a read one
  tick after the one before it and its runner clock drifts from the old one's (P751).
- V1, new side wrong, fixed by T677e: a crash while an account search was in flight (from 15 points before its sending
  to 8 after) turned the account transactions off for 6 hours (`VIVA_SYNC_ACCOUNT_OFF_S`). The taken token lives in
  memory only; the search started before the crash is built again after it with no token, the build is refused with no
  HTTP status, and `viva_sync` read that refusal as credentials never issued (`VIVA_NOTE_ACCOUNT_OFF`). Now a refused
  build of the search (`viva_ended_token_missing` of the catalog) takes a token and sends the search again, with no
  failure, no raise and no status change; only a second refusal right after a new token turns the search off, since
  then the token cannot reach the search (a credentials file without its passage). Checked by the account sweep of
  `crash_read` and by `crash_search`, which fail without the fix. `crash_read` used to queue empty pages after the
  first search answer, so a search answered just before a crash and sent again after it got an empty page (points 445
  to 451, a case artifact); every search answer now repeats the transaction.
