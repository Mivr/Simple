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
