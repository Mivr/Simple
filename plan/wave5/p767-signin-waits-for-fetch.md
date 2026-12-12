# P767: a sign-in check waits for the keys fetch in flight (ruling CU7, filed 2026-12-12, sb1)

Post-cutover, with P766. sint2 implements it after its CU6 sync and held redo.

## Why

Under the asked clock a forward `at` lands calm (CU5, CU6). Every overdue binding fires once at the landing second,
and when the keys have aged past their mark the `signin.fetch` tick starts a fetch there. The outcall queue sends it at
its own next tick, one second later, since a binding ticks at most once a second. A call that arrives in the landing
second is checked against the stale or missing keys and refused with "Refused: the server cannot check sign-ins right
now. Try again in a minute." (`lib/view/caller/src/caller_admit.c`, class "cannot check": `no_keys`, `kid_unknown`). The
same happens to the second call of a second when the first call's `kid_unknown` started the fetch. The dense clock hid
it: its 2 s quiet window after every step let the fetch finish before the next call. Refusing while a fetch the check
could wait on is in flight is wrong under either clock (ruling CU7).

Measured on the switch trial (P751 notes, section "CU6"): `new_access` `scripted_answers_reach_the_key_fetch`
(1 test) and the feedback kits `get` (18 differences) and `list` (46) fail on it. They stay failing, with "P767" in the
P751 notes, and are not re-pinned.

## The rule

- A sign-in check whose class is "cannot check" because the keys are missing or stale, or because the token's `kid` is
  unknown, while `signin.fetch` has a call in flight (`signin.pace` `in_flight` not 0), is not answered yet. It waits
  for that fetch, bounded by the fetch's own budget (the `outcall.want` budget, 10 s today), the way `mcpserve`
  already parks a call while its caller is looked up.
- When the fetch ends with keys (`signin.keys_fetched` folded), the waiting checks are judged again against the new
  keys and answered.
- When the fetch fails or its budget runs out (`signin.fetch_status {ended}` not OK, or no end within the budget), the
  waiting checks are refused with today's message, unchanged.
- No fetch in flight: today's behaviour (a `kid_unknown` starts one when the pacing allows it, and that check waits for
  it as above; when the pacing does not allow one, it is refused at once).
- The hourly refresh while the keys are valid is unchanged: no new fetch, no new wake, no change to the pacing.

## Tests

- Two calls in the same second as a landing on stale keys are both answered (the parity runner under the asked clock;
  `new_access` keeps `scripted_answers_reach_the_key_fetch` as it is and passes again).
- A failed fetch still refuses with today's message (a scripted keys answer of 500, and one with no answer until the
  budget ends).
- The hourly refresh while the keys are valid sends exactly the fetches it sends today (same count and seconds over a
  scripted day).
- The feedback `get` and `list` kits pass without new accepted entries.
- `//tools/loggen:loggen_smoke_new_test` (the fourth target, lead ruling CU13): the smoke transcript
  (`tools/loggen/tests/data/smoke.transcript`) is byte-identical to the old one. Before P767 steps 17-31 get "cannot
  check sign-ins right now", which shifts the later R-numbers (4,167 bytes instead of 4,942).

## Where

`lib/view/caller` (admission), `lib/mod/signin` and `lib/mod/signin/fetch` (the in-flight state and the end of a
fetch), `lib/mod/mcpserve` (parking and resuming a call; P766 resumes every parked call on `caller.known`, and P767
adds the keys fetch as a reason to park and to resume). The parity runner needs no change.

## As built (sint2, 2026-12-12; driver design option (a), approved by the lead)

The wait lives in the socket driver, not in `caller`/`mcpserve`: a request is held before its `http.received` is
pushed, so no module and no event changes for a held call, and only the final `http.received` is logged.

- `lib/drv/socket`: state KEYS. Before framing, while `signin.pace` `in_flight` is not 0 and fewer than `hold_slots`
  slots wait, the request is copied into `keep`. An `http.received` whose check is present, checked, in enforce mode
  and has the verdict `no_keys` or `kid_unknown` is not pushed; the slot waits up to 10 s (`SOCK_KEYS_MS`). When the
  fetch is over (`in_flight` 0, keys or failure) or at the deadline, the request is framed again against the keys of
  that moment, with no second wait: admitted when the keys landed, today's refusal when they did not. A malformed
  token never reaches those verdicts (the edge refuses it with 403 at once), so it is never held. A reset while held
  drops the connection with no event and no log line.
- `lib/mod/signin/catalog`: entry 5 `signin.hold {slots u8 0..4}`; `signin_pace.hold_slots` at 54 (one reserved
  byte taken; size unchanged at 328).
- `lib/mod/signin/fetch`: slot 13, folds `signin.hold` into `hold_slots`; `rt.started` keeps it.
- Front (`systems/front`, `systems/demo_front`): `MCP_SIGNIN_HOLD` 4143 appended (48 entries), an input of Front.
- Root: `root_config.pace_selector` ("signin.pace" in clubd and demo); the socket driver reads the pace through it.
- Club: venue setting row 3 posts `signin.hold {1}` at settle (cap 1); the demo has no row, so holding stays off (0).
- Plan sizes: club 508 kinds and 974 references (was 507, 973); demo served 78 kinds (Front 50) and 128 references.

Re-pins (all from the new entry, no behaviour): signin lock (6 entries, head 6, 12 range lines), pace offsets, both
Front catalog and table tests (48 entries, new heads), Front inputs (8), venue settings (4 rows), the club and demo
plan sizes, and the test catalogs of `hostsim` (`fixture_app`, `j1_front`) and the fetch bench.

Tests: `lib/drv/socket/tests/socket_keys_test.c` (held then admitted when keys land; `kid_unknown` held; a failed
fetch releases at that turn; the 10 s deadline; past the cap not held; 0 slots and no fetch in flight not held; a
malformed token refused at once; a reset while held dropped quietly; a half-close while held still answered; after a
restart the file holds one `http.received`), `signin_fetch_stored` `the_hold_setting_lands_in_the_pace`, venue
`the_hold_row_posts_one_slot_to_front_until_the_pace_holds_it`.

### Results on the switch-trial cases

- `new_access` `scripted_answers_reach_the_key_fetch` passes again (it failed on 13117472).
- `loggen_smoke_new` passes, byte-identical, in release and san (it fails on 13117472 without P767): its early
  sign-ins come while the start's fetch is in flight, so option (a) covers it.
- (Superseded by "The root cause of the feedback failures" below: they pass now.) The feedback kits still failed
  with (a) alone: `get` 3 cases, `list` 3 cases, the same counts as on 13117472. Every failing step is
  the refusal "the server cannot check sign-ins right now" (`no_keys` or `kid_unknown`) with **no fetch in flight**
  when the call was framed: a fetch in flight would have held it, since these runs send one call at a time and the
  cap of 1 is free. Refused steps: `get-bug-story-typical` 10, `get-duplicate-typical` 9, `get-feature-story-typical`
  6 (16 differing steps follow from it), and step 6 of `list-duplicate-and-largest`, `list-order-and-comments` and
  `list-status-filters`. Each of the `get` cases jumps the wall clock forward by more than the keys' 24 h age limit
  (`EDGETOKEN_KEYS_MAX_AGE_S` 86,400) at or just before its refused step, read off the settle times (bug-story and
  duplicate +604,799 s; feature-story +93,599 s and +89,999 s). So the keys are already stale when the call comes,
  and no fetch has started yet when the driver frames it: the refusal itself, or the tick of that second, starts the
  fetch. Holding these needs option (b) (hold with nothing in flight and have the driver's side start the fetch); not
  built, as asked.

### The root cause of the feedback failures, fixed in `signin.fetch` (lead, 2026-12-12)

The feedback kits failed because `signin.fetch` did not see the keys as old after a jump. A fetch that ends in the
step after a tick sets the `ok_fresh` mark, and the next tick kept a marked age as it was, whatever its `missed`. So
a 7-day jump right after a good fetch left `ok_age_s` at 0 while `signin.check`'s store counted the 7 days: the edge
said `no_keys`, the tick started no fetch, and only the refusal started one, too late for that call. Fix
(`marked_after` in `src/signin_fetch_pace.c`): a marked age grows by `missed`, without the tick's own second. Now the
landing tick starts the fetch, the call is held by (a), and it is admitted when the keys land.

Test: `signin_fetch_ages_test` (jumps of 7 days, 25 hours and 61 s fail on the old rule; no jump is the control):
after the jump `signin.check`'s `age_s` equals `ok_age_s` + 1. The two counters do not share one function: the
store's first count after a fetch is anchored on the wall clock (`fetched_utc`, at least 1), and the pace's ages lag
one second by design (`signin_pace_ages_at` subtracts the same second for `ok_s`). One function would change one of
the two conventions and every pin on it, so the test pins the relation instead.

With (a) and this fix, the feedback `get` and `list` kits, `loggen_smoke_new` and `new_access` pass in release and
san. `new_access` `scripted_answers_reach_the_key_fetch` is re-pinned to the second key fetch (ruling CW4).

### The stale-keys hold is retired (branch `sint/P767-stale-hold`, kept, not merged)

The smaller (b) held a request on stale keys with nothing in flight, trusting the tick of that second to start the
fetch, and released it at 2 s otherwise. It was not needed: with the age fixed the landing tick starts the fetch, and
(a) holds the call while that fetch is in flight. Without the fix, the hold could not help either, because no tick
started a fetch. The branch stays as a record (094c33e0).

### `SOCK_CONNECTIONS` = 4 is the whole concurrency of the server (not changed)

- Four connections at once (`SOCK_CONNECTIONS`, `PLIS_MAX_CONN`); one held for the keys counts as one of them, which
  is why the cap is 1.
- When all four are busy the driver does not accept (`plis_accept` returns AGAIN with no system call). New
  connections wait in the kernel's accept queue; `listen` is given a backlog of 4 (`PLIS_BACKLOG`). Linux keeps about
  backlog + 1 completed connections there; past that it drops the handshake rather than refusing it
  (`tcp_abort_on_overflow` is 0 by default), so the client (cloudflared on 127.0.0.1) retries with its own backoff.
  Nothing is answered with a refusal. This is from the Linux defaults, not measured here.
- How long one client can keep a slot: at most 10 s of socket time to send its request (`SOCK_REQUEST_MS`, counted
  from accept, not per read; away time and time the driver may not read are added), then up to 10 s to take the
  reply (`SOCK_SEND_MS`) and 2 s of draining after a refusal (`SOCK_DRAIN_MS`). The application's own answer may take
  up to 110 s (`SOCK_HOLD_MS`). A held request adds at most 10 s (`SOCK_KEYS_MS`).
