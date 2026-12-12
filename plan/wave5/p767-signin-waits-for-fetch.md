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

## Where

`lib/view/caller` (admission), `lib/mod/signin` and `lib/mod/signin/fetch` (the in-flight state and the end of a
fetch), `lib/mod/mcpserve` (parking and resuming a call; P766 resumes every parked call on `caller.known`, and P767
adds the keys fetch as a reason to park and to resume). The parity runner needs no change.
