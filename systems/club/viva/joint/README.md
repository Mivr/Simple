# viva joint tests

Test-only. Runs the real `cal`, `cardpay`, `wallet`, `alerts` and `vivasync` modules in one hub against a scripted
Viva Wallet, with the real `viva_adapter.build` and `viva_adapter.parse` in between, so the sync, the codec and the
bank mirror are checked together (`plan/wave3/viva.md` section 13, the end-to-end test).

## How one call runs

The hub's `CLUB_NET_WANTED` signal is queued. The executor in `tests/vjoint_hub.c` does what the root does for one
call (`systems/club/root/app/src/netturn.c`): the real `build` with the invented config and the session memory
(`viva_session_t`); a refused build makes no exchange and answers `CLUB_NET_REFUSED`, status 0, zero done bytes; a
built request goes through the guard, then to the fake (`vj_serve`), then the real `parse` with a command runner that
refuses root-range types; then `CLUB_NET_DONE` with the tick's time. `vj_ticks` sends one tick every 2 seconds
(`VJ_STEP`, the adapter's spacing). Every call is logged (`vj_call_t`: time, op, whether it was built, the path,
the window the fake read, the status and the outcome).

## It never moves money

`vj_path_of` is the guard. It admits exactly three requests: `GET www.vivapayments.com` with an empty body and no
content type on `/api/wallets`, `/api/bankaccounts`, or `/api/transactions?dateFrom=<local>&dateTo=<local>` (both
times parse, the first before the second). Anything else built by `viva_build` counts `forbidden_requests` and is
never served; `vj_quiet`, asserted by every scenario, requires none. The config never holds `VIVA_ACCOUNT_*`, so the
token call and the transaction search (both POST) can never be built; the trouble test proves the guard rejects them.

## The fake Viva

`vj_viva` holds sales, saved beneficiaries and wallets, all invented. It checks the request (the guard, then the
Basic authorization against a value computed outside the code for the invented merchant and key) and answers in the
shape `vivawire` reads: `{"Transactions":[...],"ErrorCode":0,"ErrorText":null,"Success":true}` for sales (rows with
`InsDate` at `+02:00` with a fraction, a null `TipAmount` when 0, a nested `TransactionType`, an unknown key),
top-level arrays for wallets (null `Overdraft`) and beneficiaries (spaced or lower-case IBANs, a Cyrillic name, null
friendly names and currencies, listed in descending order). A sales window returns the rows with
`from <= InsDate <= to` that are already inserted (`InsDate <= now`); both ends are inclusive, which Viva may do
(live checklist item 2), so adjacent windows may repeat a row and the mirror must not care. A wrong request gets 404,
a wrong authorization 401, both counted in `bad_requests`.

Faults (`vj_fault`, a number of answers or `VJ_FOREVER`): `LIMITED` (429 with or without `Retry-After`),
`API_ERROR` (HTTP 200 with `Success` false and `ErrorCode` 400), `DOWN` (503 with an HTML body).

Mirror checks (`tests/vjoint_mirror.c`): every inserted euro sale of the nights asked is in `cardpay` with its id,
time, night, amount, tip, commission, terminal, status, type and flags (`TILL` for the two configured till
terminals, `HAS_PARENT` with a `ParentId`), a sale not yet inserted or in another currency is not; every night's
totals equal the ones computed from the fake's rows with `cardpay`'s rules; every listed beneficiary is in `wallet`
with its plain IBAN, names (cut on a character boundary past 52 bytes, with the cut flag), archive flag and currency.

## Scenarios

The clock starts at `VJ_NOW`, 2026-12-10 14:00 local time (winter). `VIVA_SALES_FROM` is 2026-12-03.

- `vjoint_backfill_test`: a cold start reads wallets, then beneficiaries, then the configured start (one 30-minute
  window, the mark put before any sale), then two passes of three nights each: 9 exchanges, 7 of them sales; the
  six settled nights are final and mirrored exactly, the night that ended 2 hours ago is not read yet; the
  transaction pull is refused without an exchange. The mark is put three times and never again in three hours. A
  restart (a fresh hub, the durable facts replayed, the session lost) reads wallets, beneficiaries, then sales from
  the stored mark. The open night is re-read every 30 minutes (4 passes in 2 hours) and a cancellation in it is
  mirrored; at 18:00 it turns final and the mark moves to its end; a later change to an earlier, final night is not
  read again.
- `vjoint_night_test`: a calendar night 22:00 to 05:00 with 16 sales; each sale is in `cardpay` within 5 minutes
  and 10 seconds of its insertion (23 to 25 passes between 23:00 and 01:00); a refund appears as the status of the
  original row turning `R` in a re-read: one `cardpay.sale_set`, the night's amount drops by the sale; on an idle
  morning 4 passes in 2 hours write no sale fact; a failed capture at 15:00 the next day is caught before the night
  turns final at 18:00.
- `vjoint_payees_test`: the first list mirrored whole (archived, cut name); a rename, an archive, an addition and
  a removal followed after `sync_now`, the removed one marked gone; a row with a bad IBAN withholds the end of the
  list, so a removed account above the last listed one stays, until the list is complete again; a listed
  beneficiary whose row turns malformed for one pull is not marked gone and keeps its stored values; balances read every
  15 minutes (4 per hour, beneficiaries once).
- `vjoint_trouble_test`: the guard; a 429 with `Retry-After` 120 waits exactly 120 s; 429s without it wait 10 then
  20 s; `Success` false three times is `REFUSED` with error code 400 and backs off 60, 120, 240 s, then recovers; 503
  for a day raises exactly one `NOTIFY_KIND_ADAPTER_FAILING` through `alerts`, 24 h after the first failure, with the
  subject of that night, and none more in the next 6 hours or after recovery; without `VIVA_ACCOUNT_*` the
  transaction pull is refused every 6 hours with no exchange, no failure and no notification, and `sync_now` tries it
  at once; without `VIVA_API_KEY` no request is ever built in 25 hours, the status reads not configured, nothing is
  raised, and the key back plus `sync_now` reads at once.

Every scenario asserts `vj_quiet`: no `viva.*` fact, no rejection fact, no failed hub run or command, no second
call in flight, no forbidden request, no request the fake refused, at most 2 events per run. All values are invented.
