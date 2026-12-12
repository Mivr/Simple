# P770: outside calls back to back (ruling CU10, filed 2026-12-12, sb1)

Post-cutover, after P766 to P769. Background sync latency, not a correctness change: today a pass of N outside calls
takes at least 2N seconds; the old app took N.

## Why

Traced in the P751 notes (section "CU9") on receipt_in_the_drift: in the parity runner a call's go, request, answer,
result, done and the asker's `ended` all fall in one second, yet each call costs two seconds, two waits for a clock
tick that the production clock driver has too (a wake at second N is due at N + 1 at the earliest, `lib/drv/clock` D2):

- The sync modules start a call only in their `clock.tick` handler: `icash_sync_tick_emits`
  (`systems/outside/icash/icash_sync/src/icash_sync_glue.c`), `d1_sync_tick_emits` (`d1_sync_glue.c`) and
  `viva_sync_tick_emits` (`viva_sync_glue.c`) are the only emit lists holding the call's `started` and `outcall.want`.
- `outcall.queue` sends a want only at a tick (`lib/mod/outcall/src/outcall_on.c`, `outcall_tick_decide`), and a want
  made in a tick step misses that tick.

## The rule

- `outcall.queue` sends a want in the step it is folded in when its service is free (no call in flight) and no wait
  is due (the service's hold, the call's `hold_s`, the service's minimum interval below). The tick stays the way a
  held or repeated call goes out once its wait ends.
- Each sync module (iCash, D1, Viva) starts its next call from its `outcall.done` handler, as events, not from
  `clock.tick`. The tick stays for periodic work (a pass falling due, a back-off ending).
- A per-service minimum interval between two sends, configured as events (a setting record each sync system folds),
  defaulting to 1 s per call, the old app's pace, because iCash, D1 and Viva may rate-limit and that pace is the proven
  one. The goal is the old app's pace, not faster, unless a service's limits are known; 0 is allowed only by setting.
- A 429 or a `Retry-After` still backs the service off as today; the minimum interval never shortens a back-off.
- Replay stays byte-identical: the new sends are folded records like today's.

## Tests

- A pass of N calls takes N seconds at a 1 s floor, and under one second at a 0 floor (an outcall test and one per sync
  module, on the asked clock).
- A 429 with and without `Retry-After` still backs off, and the interval does not shorten it.
- A replay of a pass is byte-identical to the run.
- The parity kits pass. Acceptance check: the three lead entries (icash receipt_in_the_drift, icash login_retries and
  sync now_all, `tools/parity/accepted/icash.txt` and `sync.txt`, CU8 and CU10) turn back into plain matches and are
  removed, so the lead-entry count drops to 0.

## Where

`lib/mod/outcall` (want decide, need, README table), `systems/outside/icash/icash_sync`, `systems/outside/d1/d1_sync`,
`systems/outside/viva/viva_sync` (done handlers, emit lists, the interval setting), their catalogs if a setting record
is new, and their tests.
