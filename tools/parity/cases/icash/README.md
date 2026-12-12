# tools/parity/cases/icash: the iCash parity kit (T677a)

The Outside parity proof of `plan/wave5/port.md` (T677a) for the iCash connector: cases that run on the old and the
new runner with scripted iCash answers, the old side's answers committed, and the measured size of one idle day. No
case touches the network or a real back office; the venue values (`venue.txt`) and every body under `cases/bodies/`
are invented examples shaped as the joint fixtures.

## How a case is judged

- Both runners route every request that is not a key fetch through `tools/parity/outside` (`parity_outside_route_of`):
  an `answer icash <operation> <status> <body>` step of the case queues an answer, and the next request of that
  operation takes it; a request with no queued answer is unreachable. Each request is logged as an exchange line.
- `data/golden/<case>.old` is the old side's bundle, written by `iccase_golden <case>`: the transcript, then
  `== dump`, then the old dump with Money (families venue, notify, money) and the exchange lines. An exchange line is
  `exchange <service> <operation> <status> <method> <path> <body>` with the step number left out (the new side does its
  work inside other steps) and the nonce and signature masked (they follow the clock).
- `icash_old_test` runs every case on the old side again and requires the golden bytes.
- `icash_new_test` runs every case on the new side and passes the golden bundle and the new one through `casecmp_run`
  with the entries of `tools/parity/accepted/icash.txt`. It also scans the raw file and the lake rows (hex) for every
  canary of `parity_outside_credentials`, and checks the scan finds a canary in the exchange log (a positive control).

To write the golden files again, run the built `iccase_golden <case>` and keep its standard output in
`data/golden/<case>.old`. `iccase_try_new <case>` prints the new side's bundle and its scan report.

## Cases (`cases/`)

| Case | What it covers |
|---|---|
| `pull_menu` | log in, the groups, the items, the completed receipts and one receipt pulled |
| `push_add` | an item added on the server and the answer taken |
| `push_refused` | an add the server refuses |
| `push_add_restart` | an add asked, then a restart: the add is sent once |
| `push_add_unknown` | an add asked while the sync has no answer to take, then answered on a later round |
| `session_expired` | an expired session and the login again |
| `limited` | a 429 with an HTML body |
| `restart_want` | a pull wanted across a restart before the first sync: sent once after it |
| `login_retries` | no answer at all for an hour: a login on every step of the retries, the last failure at each `sync.status` |
| `receipt_in_the_drift` | a receipt between the two sides' first window starts, listed by two passes: fetched once, kept once |
| `push_add_landed` | an add that cannot reach iCash but landed: the listing before the next push links it, the item is updated by key, no second add |

The answers of a case are queued first and a `crash` step follows, so both sides log in at the same case time.

## The first start after conversion

The cutover converts the old log and starts the new side; it never does a first pass of its own. `convert_prep` is
`pull_menu` and a second pass a quarter of an hour later, so the old side stores its taken mark (`sales.taken_up_to`, the
first pass start less 120 s); its old log is committed as `data/convert_prep.dlog`, written by `iccase_old_log`.
`icash_convert_old_test` requires the committed log byte for byte and runs `convert_whole` (the prep, then a restart an hour
later): the old side lists completed receipts from the mark less 1,800 s. `icash_convert_new_test` converts the log with the
venue, Front and Money mappings (`iccase_new_seed`), runs `convert_after` (the second half of `convert_whole`) and requires
its first listing to start there too, and 7 days back on a store without the log.

## The idle day (`idle_day_records_and_bytes`)

`iccase_idle [exchanges file]` runs `idle_day` (30 logins, the menu of 30 groups and 300 items pulled 170 times, 120
receipt lists, one day of ticks) and the same day with no outside service, each on a store of its own, and prints the
bytes of the file, the records, the records of Outside, the exchanges and both scans. On 2026-12-11 (release build):

| Day | Bytes | Records | Of Outside | Exchanges |
|---|---|---|---|---|
| with iCash | 112,793,568 | 1,524,757 | 89,288 | 838 |
| no outside service | 89,341,176 | 1,332,348 | 0 | 0 |
| iCash adds | 23,452,392 | 192,409 | | |

The prediction of 4.9 M3b was about 31 MB a day. Each answer step of the new runner moves its clock about 2 s, so the
day with iCash covers about 1.025 days. `icash_idle_test` (`idle_quarter_hour_records_and_bytes`) runs `idle_quarter`,
a quarter of an hour, because a test has 10 s.

## Differences found

- Accepted (kind 5, lead, 2026-12-11, on the condition that the windows overlap: `iccase_windows_check`): the `OperationCompleteDateFrom` and
  `OperationCreateDateFrom` of a receipt listing differ by a few seconds, since the new side's connector clock drifts
  from the old one's.
  `iccase_windows_check` reads the new side's exchange log: every receipt listing must start at or before the local
  time of the previous listing of its status (`icash_new_test` in every case, `icash_idle_test` over a quarter hour,
  `icash_windows_test`, and the fuzz target `icash_windows_fuzz`, whose counts must stay consistent on any bytes).
- The new runner moves its clock about 2 s on every answer step and rests about 9 s at a start, so the connectors'
  times drift up to 9 s from the old side's. For P751 (the wake-based clock), which replaces this ticking; not fixed here.
- F1, fixed: the new side logged in at 0, 51, 176, 421 and 1797 s of an iCash outage where the old one logs in at 0,
  60, 180, 420, 900, 1800, 2700 and 3600 s. The request module now wants a login on every step of the retries
  (`systems/outside/icash/icash_request`), and the sync module does not count its "log in first" answer as a relogin
  (`systems/outside/icash/icash_sync`). `login_retries` is the case.

## Crash in flight (new side only)

`icash_crash_test` crashes the new side at every write point of the data directory from 15 before to 8 after the
serving of one exchange per class of port.md 4.7 (a `simfs` `DIE`, armed through the runner's crash hook,
`parity_new_crash_*`): the item listing (read only), the login (read only, the session), `add-sale-item` (can be
asked, does not deduplicate) and `update-sale-item` (deduplicates by key). The cases are in `cases/crash/`; the add has
two, since the listing after the restart must show the item only when the add went out before the crash. At every
point: the crash happened once, no request was sent twice byte for byte (a request delivered again is never sent), the
watched operation went out at least once and at most as its class allows (the add once, a read or an update twice,
the login three times), no call is open at the end, nothing is waiting for the POS, and the product holds its final
value. The old side cannot crash inside an exchange, so this half has no old reference.

The sweeps of the add and the update start 12 write points before their serving, not 15 (P751, the asked clock), as
the d1 check's sweep does. Their points must come after the change call is committed, since every point's premise is a
change the venue already holds. Under the asked clock the log between that commit and the sending holds only the steps
the wake rule asks for; dense mode also wrote every other binding's tick for each second in between, so the commit lay
more than 15 points back. Measured on the trial (8873c6fb): at 13 points back and earlier the crash comes before the
call's change is durable, the call step gets no answer (`http 0`), nothing is sent and the add's item is absent (the
update's price comes from the scripted listing); from 12 back to the serving the change is sent once and kept. That is
the lost call `club_crash_call_test` covers, not a crash in flight of the push, so those points are left out.
