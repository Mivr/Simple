# Fuzz sweep, 2026-12-03

Every fuzz target of the wave at `4b522d0` (60 targets, `/data/simple-cache/FZ2/targets.txt`) was built on
`toolchains//:linux_fuzz` and run once with the standard flags `-seed=1 -runs=200000` through its `[report]` target,
three at a time, while up to six task agents built beside it.

## Result

**60 of 60 pass.** No crash, no leak, no timeout.

## Time against the standard (under 10 minutes)

The sweep's wall times include the build and the build farm's queue, so the slowest targets were timed again from
their built binaries, locally, two at a time and with agents building (so on the high side):

| Target | Local, 200,000 runs | Standard |
|---|---|---|
| `//lib/rt/evhost:evhost_fuzz` | 1,039 s | **over: task TF1** |
| `//lib/drv/socket:socket_fuzz` | 527 s | within |
| `//lib/mod/call:call_fuzz` | 386 s (346 s alone, T558b) | within |
| `//lib/rt/evlink:evlink_model_fuzz` | 375 s | within |
| `//lib/drv/https:https_fuzz` | 320 s | within |
| `//lib/edge/access:access_request_fuzz` | 296 s | within |
| `//lib/mod/caller:caller_fuzz` | 271 s | within |
| `//lib/mod/mcpserve:mcpserve_fuzz` | 241 s | within |

Every other target finished its build and run in under 10 minutes of wall time. Targets merged after the sweep were
run by their own tasks (T557's `declare` fuzz 31 s after its rework; T566b's `signin_fetch_answer_fuzz` 525 s, near
the line).

## Follow-up

- **TF1:** bring `evhost_fuzz` under 10 minutes without losing what it catches (as T557 did: a bound on operations per
  input, the expensive whole-state checks only where a directed test cannot reach), with a mutation check of its
  key guards before and after.
- The phase 2 exit re-sweeps the targets changed since this sweep.

## Phase 2 exit re-sweep (at 51e75d0)

The 30 fuzz targets in packages changed or added since `4b522d0` (`/data/simple-cache/FZ3/targets.txt`), built on
`toolchains//:linux_fuzz` and run from their binaries locally, `-seed=1 -runs=200000`, three at a time with task
agents building beside them. **30 of 30 pass**, every one under 10 minutes:

| Target | Seconds |
|---|---|
| `//lib/mod/signin/fetch:signin_fetch_answer_fuzz` | 541 |
| `//lib/drv/socket:socket_fuzz` | 432 |
| `//lib/mod/call:call_fuzz` | 382 |
| `//lib/mod/outcall:outcall_fuzz` | 364 |
| `//systems/venue/people/people:people_fuzz` | 363 |
| `//lib/drv/https:https_fuzz` | 335 |
| `//lib/mod/mcpserve:mcpserve_fuzz` | 236 |
| `//lib/rt/evhost:evhost_fuzz` | 231 |
| `//lib/drv/loop:drvloop_fuzz` | 181 |
| `//systems/venue/shared/venue_people:venue_people_fuzz` | 163 |
| `//systems/venue/people/people_view:people_view_fuzz` | 139 |
| `//systems/venue/people/people_ask:people_ask_fuzz` | 137 |
| `//systems/demo_tally/counts/counts_ask:counts_ask_fuzz` | 117 |
| `//systems/venue/shared/venue_calendar:venue_calendar_fuzz` | 113 |
| `//systems/demo_tally/counts/counts_members:members_fuzz` | 110 |
| `//lib/rt/evtest:evtest_kit_fuzz` | 109 |
| `//lib/mod/signin:signin_keys_fetched_fuzz` | 109 |
| `//systems/demo_tally/counts/counter:counter_fuzz` | 84 |
| `//systems/demo_tally/counts/counts_view:counts_view_fuzz` | 81 |
| `//lib/drv/root:root_args_fuzz` | 76 |
| `//lib/mod/declare:declare_fuzz` | 31 |
| `//lib/rt/evtest:evtest_fuzz` | 12 |
| `//tools/parity/sweep:sweep_load_fuzz` | 8 |
| `//tools/parity/case:case_read_fuzz` | 7 |
| `//systems/venue/reservations/catalog:reservations_values_fuzz` | 7 |
| `//lib/rt/evcat:evcat_lock_fuzz` | 7 |
| `//tools/parity/old:old_reply_fuzz` | 2 |
| `//lib/rt/evcat:evcat_layout_fuzz` | 1 |
| `//systems/venue/people/catalog:people_values_fuzz` | 0 |
| `//systems/venue/calendar/catalog:calendar_values_fuzz` | 0 |

`signin_fetch_answer_fuzz` (541 s) is the closest to the line; it is listed for the next sweep. The six `evhost`
mutants the fuzz does not catch are caught by directed tests or are equivalent (TF2).
