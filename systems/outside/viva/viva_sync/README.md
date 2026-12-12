# outside.viva sync

The sync module of the `viva` subsystem of Outside (T674a; `plan/wave5/port.md` shape C for the raise, 4.7; rulings T1,
T3, T4, D14, D39, BJ5, BK, BL). It is the old `vivasync` (pass plan, periods, retries, holds, the failing raise) and the
token side of `vivawire`, as one pure module. It chooses the next Viva call on each `clock.tick`, emits `viva.started`
with its `outcall.want`, ends the call on its `outcall.done` with `viva.ended` (and, after a day of failures,
`notify.raise`), and answers a routed refusal of its own raise with `viva.raise_refused`. Everything else happens in
the folds.

| Part | Content |
|---|---|
| module | `viva.sync`; descriptor `viva_sync_module`; C prefix `viva_sync` |
| selector | `viva.sync` (`viva_sync_sync`, 552 bytes), the one member of `viva_sync_state` |
| handlers | `clock.tick` → `viva.started` + `outcall.want`, or `viva.ended` (give-up); `outcall.done` → `viva.ended` (+ `notify.raise`); `rt.step_refused` → `viva.raise_refused`; each of these, `rt.started`, `viva.pull_again`, `notify.opened` and `notify.rejected` also posts its own `clock.wake` (see The wake); the slot `sync.run_wanted`, `bank.cardpay_sale_set`, `bank.cardpay_taken_up_to`, `calendar.event_set` and `calendar.event_removed` post only a wake of 1 |
| folds | `viva.started`, `viva.ended`, `viva.pull_again`, `viva.raise_refused`, `clock.tick`, own `clock.wake`, `outcall.done`, `rt.started`, the slot `sync.run_wanted`, `notify.raise`, `notify.opened`, `notify.rejected`, `viva.account_set` |
| reads | `viva.sync`, `outside.money` (card mark and newest sale, primary EUR wallet, newest wallet transaction), `outside.venue` (calendar) |
| slot | `sync.run_wanted` (fold, and a wake-only handler) |

## The pass plan

One call at a time, at most one started per tick, never more than four calls in flight: a call stays in the asked
table from its `viva.started` until its `outcall.done` (a give-up does not free it), and no call starts while the
table is full (`never_more_than_four_viva_calls_in_flight`; the parser's go table holds four). The order:

1. the running sales pass, one window at a time (1,800 s to a day; halved on `TOO_LARGE`, doubled under 100 rows);
2. the running account page (unless the account is off);
3. wallets (every 900 s) and beneficiaries (every 21,600 s);
4. a new sales pass from the card mark (`outside.money` `card_taken_up_to`) to now, at most three nights: due when
   wanted, when the mark's night has settled (next night start + 6 h), or after the period (300 s while selling or
   while a calendar event is open, from 1 h before its start to 1 h after its end; 1,800 s otherwise). Without a mark
   the first call is a start-only pass (`FIRST|LAST`, from 0);
5. the account transactions from the newest wallet transaction less a day, page 1, every 1,800 s, up to 20 pages.

Steps 2 and 5 run only while `account_keys` is set (CW8): the club's start posts `viva.account_set` with `keys` 1 only
when the credentials give both `VIVA_ACCOUNT_CLIENT_ID` and `VIVA_ACCOUNT_CLIENT_SECRET` for `accounts.vivapayments.com`.
Without them no token or account call is planned and the account counts wake nothing, as the old binary never called
without the keys; a fold of keys 0 also ends an open account pull. `rt.started` keeps `account_keys`
(`without_account_keys_a_day_asks_no_token`, `without_account_keys_no_account_call_is_picked`).

## The token

The account calls need the account token. The driver holds the token; the module holds only its lifetime: an
answered op `TOKEN` (5) sets the count `TOKEN` to its `expires_in`. An account call is replaced by `TOKEN` with the
same argument while the count's seconds left are 120 or fewer
(`the_token_is_renewed_when_its_seconds_left_reach_the_margin`). A failed token call sets the count to 0, a 401 on
the account search sets it to 0, a 403 keeps it, and `rt.started` forgets it. The done handler rebuilds a token
answer with only `expires_in_s`, `error_code`, `answer` and `flags`, so no token byte is ever in an event
(`token_never_in_an_event`).

## Failure and the raise (shape C)

A failed call starts a failing episode: the age (ticks, not the wall clock) starts at 0 with a fresh mark, and the
night is that of the head time (if known). `RETRY` is 60 doubling to 900; `LIMITED` uses `Retry-After` (at most
3,600) or 10 doubling to 900. Any success ends the episode. A failed `outcall.done` when the age is at least a day
emits `notify.raise` (kind `0x0D01`, title "Viva sync failing", subject: adapter 4 and the night, little-endian) once
per night: the fold of the raise holds it pending (four slots), `notify.opened` marks the night raised (64 nights, the
oldest replaced), `notify.rejected` and `viva.raise_refused` release it, so the next failure raises again. A routed
`rt.step_refused` from this system whose `origin_seq` is a pending raise makes the module emit `viva.raise_refused`.
Not configured and account-off answers never raise.

**The 64-night cap (ruling CM1).** The raised book holds 64 nights and replaces the oldest; the old `vivasync` asked the notify
slice (`notify_raised`), which holds every notification. So a log with more than 64 distinct adapter-4 "Viva sync failing" nights
would leave a raised set smaller than the old one. The cap is accepted, never silently: `tools/convert/front` stops with
`CONVERT_MAPPING`, field `viva_failing_nights`, value 65, on the 65th distinct night (`a_sixty_fifth_viva_failing_night_stops`;
64 convert and are all raised, `sixty_four_viva_failing_nights_convert`), so for every log the converter accepts the raised set
equals the old one (port.md 7.3, `tools/dump/new`'s `viva_syncs_raised_set_is_derived_and_equals_notify_raised`).

## Times in the state (4.7, D39, BJ5)

Counts are `left_s[11]`, lowered by `1 + missed` on each tick; expiry is level-triggered (`left ≤ 1 + missed`). A count
set outside a tick step has its `fresh` bit, and the next tick does not lower it; bit 11 marks the failing age.
`viva.started` is emitted only in tick steps, so the counts its fold sets are plain.

| Count | Set by | Value | Fresh |
|---|---|---|---|
| `CALL` | `viva.started` | 60 (the give-up) | no |
| `SPACING` | `viva.started` | 2 | no |
| `RETRY` | failed `viva.ended` | 60 doubling to 900; limited 10 doubling or `Retry-After` ≤ 3,600 | yes |
| `CONFIG` | `NOT_CONFIGURED` or a build refusal of ops 1–3 | 900 | yes |
| `WALLETS`, `BENEFICIARIES` | their success | 900, 21,600 | yes |
| `ACCOUNT` | the last account page | 1,800 | yes |
| `ACCOUNT_OFF` | a build refusal of ops 4–5 | 21,600 | yes |
| `PASS_RUNNING`, `PASS_IDLE` | `viva.started` of a first window | 300, 1,800 | no |
| `TOKEN` | `viva.ended` of op 5 or a 401 | `expires_in`, or 0 | yes |
| failing age | each tick while failing | + `1 + missed` | bit 11 at its start |

Data times: `pass_*_utc` (the pass window, from the tick that chose it), `account_from_utc`, `viva_arg.now_utc`, and
the reads' card mark, newest sale, newest wallet transaction and event times.

`viva_sync_need(state, money, venue, time_us)` returns the seconds until the tick handler could next act, and whether they are a data time (`viva_sync_need_s(state, reads, time_known)` is its seconds): 1 for a fresh
mark or a continuation (a running pass or account page), the give-up count while a call is in flight, none without
reads or with four calls in flight, 60 while the time is unknown, otherwise the largest gate (`SPACING`, `RETRY`,
`CONFIG` when not configured) against the soonest work (the list counts, the account count and hold, the pass period
or a data time capped at 3,600: the settled night, the mark, an event's opening). Tests `viva_sync_need_test.c` (one
per gate), `a_scene_woken_by_need_matches_one_ticked_every_second`, and the fuzz (no tick sooner than `need_s` acts).

## The wake (P751, `perf-ticks.md` K)

The state ends with `wake_s`, the ask still pending (552 bytes). The folds of `clock.tick` and `rt.started` clear it; the
fold of the module's own `clock.wake` keeps the least (`clockwake_fold`). The probe is `viva_sync_clock_probe` on
`viva.sync`, `wake_s`, with `viva_sync_need_view`.

- Each handler computes the need on a scratch copy of the state (`VIVA_SYNC_SCRATCH_BYTES`, 1,024) with its input folded and
  then every record it emits (`viva.started`, `viva.ended`, `notify.raise`, `viva.raise_refused`) folded in order, so the
  need is that of the state the step leaves. Without a scratch the handler still decides and posts no wake.
- A tick posts one wake of the need from its `at_s` (M2); `rt.started` posts the need (M7).
- `outcall.done`, `rt.step_refused`, `viva.pull_again`, `notify.opened` and `notify.rejected` post only when the need fell
  below the pending wake: the seconds of a data time, else 1 (M9).
- `sync.run_wanted` (BK4) and the routed kinds that change what the need reads (ruling BM1: the card sale and mark of
  `outside.money`, the calendar events of `outside.venue`) post a wake of 1, and nothing when the pending wake is 1. Wallet
  balances and transactions feed only the tick's choice of an account call, never the need, and are not bound.
- Tests: `viva_sync_wake_test.c`; every bench step is judged by the kit's need hook (P, M9, the tick and start rules).

| Record that opens a wait or lifts a gate | From |
|---|---|
| `viva.started`, `viva.ended`, `viva.raise_refused` | this module |
| `viva.pull_again` | `viva_parse` (this subsystem) |
| `outcall.done` | the outcall queue (frees an asked slot) |
| `sync.run_wanted` | Sync (asks everything again, lifts `CONFIG`, `ACCOUNT_OFF` and, unless limited, `RETRY`) |
| `notify.raise`, `notify.opened`, `notify.rejected` | Front (notify) |
| `rt.step_refused` (routed), `rt.started` | the runtime; `rt.started` keeps an open call with its `CALL` count (its duty) and the asked table, pending and raised nights |
| `outside.money`, `outside.venue` (reads) | Money (bank card pay and wallets), Venue (calendar) |

## Choices

- A `viva.started` is taken only when its call is the next number (wraps to 1) and no call is open.
- The token is renewed on demand before an account call. The token count starts at 0, so the first account call is
  `TOKEN`; this changes the old expectations of a fresh start and of a transaction pull (`TOKEN` then
  `ACCOUNT_TXNS`), and `a_restart` now sees one `TOKEN` and no `ACCOUNT_TXNS`.
- Counts set outside a tick fire one tick later: account off at 21,601 s, `CONFIG` at 901 s, a `Retry-After` of 120 at
  +121 s with 1 s ticks, not configured within [900, 910] s with 10 s ticks; a not-configured day makes at least 90
  calls (old: 100).
- "None without configuration": a not-configured module waits on its `CONFIG` count; `need_s` is none only without
  reads or with the asked table full.
- `need_s` uses the smaller of `PASS_RUNNING` and `PASS_IDLE` while running, so it is never late when selling stops.

## Old cases with no counterpart

| Old case | Why |
|---|---|
| `status_reports_the_slice` | the status module reads `outside.money` |
| the clock-back guard of a call | calls start only in ticks; no started time is held |
| `the_end_time_falls_back_to_the_start_time` | the calendar is `outside.venue`'s |
| `other_types_and_null_change_nothing`, `bad_arguments_emit_nothing` | the kit refuses malformed records |
| `sync_now_asks_only_when_it_would_change_something` | the slot `sync.run_wanted` |
| layout and hub tests | `selector_sizes_and_offsets_are_pinned` and the declaration tests |
| `vivawire` build and parse cases | T674b and T674c (the 500 transactions in 8 steps are `viva_parse`'s) |

## Files

| File | Content |
|---|---|
| `viva_sync.h` | constants, the state, the module, the pure functions |
| `src/viva_sync_glue.c`, `.h` | declarations, thunks, emits |
| `src/viva_sync_pick.c`, `_window.c`, `_tick.c` | the choice of the next call; the tick handler |
| `src/viva_sync_done.c`, `_raise.c` | the done handler; the raise and the refusal |
| `src/viva_sync_fold_call.c`, `_fold_marks.c`, `_end.c`, `_again.c`, `_book.c` | the folds |
| `src/viva_sync_count.c`, `_need.c`, `_part.h` | counts and helpers; the need |
| `src/viva_sync_wake.c` | the handlers that post `clock.wake`, the scratch copy, the probe |
| `tests/viva_sync_bench*.c`, `.h` | the kit bench, records, Money and venue fixtures, the scene host |
| `tests/viva_sync_*_test.c` | 14 test files, 160 tests |
| `tests/viva_sync_fuzz*.c`, `.h` | `viva_sync_fuzz`: a compact state (counts near their boundaries, flags, tables tied to the call and the failing night) or a raw one, up to 12 stored records with extreme fields (some tied to the state's call, operation, pending raises or night) through every fold row, then one tick, done or routed refusal to its handler over one of three worlds, each fold and the outputs checked against independent models; then the wake: a tick posts one wake of the need of the state it leaves from its `at_s` (none without a need), any other step one wake only when that need is below the pending wake (its seconds for a data time, else 1), and after the wake folds `wake_s` holds P; or a tick sooner than `need_s`, which must emit nothing but its wake. Some inputs shape the state toward an account call near the token margin, or a quiet state near the end of an event, so the boundaries are reached within the standard run |

The fuzz calls the handlers through a small host of its own (the view's three reads, an `ev_out` that holds the
handler to its emit table and checks each output's layout and values), as `icash_sync`'s does; the kit path is the
directed tests'.

The run is the same for the same seed only when libFuzzer is given no address or wall-clock input: its comparison
tracing records pointer operands (the null and entry checks), which move with ASLR, and `-reload` (default 1) rereads
the corpus directory every second. With `-use_cmp=0`, or with ASLR off and `-reload=0`, two runs give the same
coverage line and the same corpus (`icash_sync_fuzz` behaves the same way):

    mkdir c1 c2
    setarch "$(uname -m)" -R ./viva_sync_fuzz__bin -seed=1 -runs=200000 -reload=0 c1
    setarch "$(uname -m)" -R ./viva_sync_fuzz__bin -seed=1 -runs=200000 -reload=0 c2
    diff <(ls c1) <(ls c2)
