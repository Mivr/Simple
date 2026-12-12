# P766: a known caller resumes every parked call (notes)

After the cutover, not in wave5's cutover scope. Ruling CV (lead, 2026-12-12; `rulings.md`). Base: the P751 trial
at 0ccd8c71.

## What changed

- `lib/rt`: shared emit groups. An `ev_emit` row may name `group` and `group_most` after `entry`. Rows of one handler
  row with the same `group` above 0 emit at most `group_most` records together in one call. `evplan` bounds a group
  as `group_most` × the largest record cascade of its rows, never the sum. `evstep` refuses the emit past
  `group_most` as `EV_REFUSED_TOO_MANY_EMITS`. `evwire` refuses a `group_most` of 0 or above 64 (finding 2), and a
  group named by two handler rows, rows of one group that disagree on `group_most`, or a `group_most` without a group
  (finding 1). Group 0 is no group. The club, demo and demo_served plans (every kind row, bound, step bound, instance
  and reference) and the club's phase3 bounds and marks were dumped before and after, and compare byte-identical.
- `lib/mod/mcpserve`: `caller.known` resumes every call parked on that email in arrival order, not the first one.
  The known handler's twelve envelope rows are one group of 4 (`MCPSERVE_ENVELOPE_GROUP`), with 4
  `mcpserve.resumed` and 4 `http.send`. A tick still resumes one call.
- `systems/front/system`: `step_bytes` 4,194,304 (was 2,097,152), from the bound below.
- `tools/parity/new`: `PARITY_NEW_BLOB_STORE_BYTES` 113,311,744 (was 100,728,832), from the push mark below.

## The bound and the marks

The envelope to Front's own tools (`call.request_4`, handled by `notify_ask` inside Front) cascades 730,000 bytes.
The other present slots go out at 65,552 each. Four parked calls may all be for Front's own tools, so the routed
`caller.known` bounds at 4 × 730,000 + 4 sends + 4 resumed + a wake = 3,182,856. That is above `clock.tick`'s
2,048,840, which does not change. Before P766, `caller.known` bounded at 992,648. The next power of two with a
refusal's 80 bytes is 4,194,304, which leaves 1,011,368 bytes of room.

| Mark | Before | P766 |
|---|---|---|
| floor | 15,810,864 | 17,908,016 |
| step | 20,013,400 | 22,110,552 |
| drain | 56,623,104 | 67,108,864 |
| push | 76,636,504 | 89,219,416 |

The blobs driver keeps the push mark free. The parity runner's blob place is the push mark plus
`PARITY_NEW_FILE_ROOM` (16 MiB), and only while the store can hold both; otherwise the 8 MiB default place is used,
where every blob is refused for room. The store grows by the push mark's 12,582,912 bytes. Without that,
`viva_new` says "the answer was too large" and `d1_crash` and `icash_crash` lose served points.

## Why not a routed hop for Front's own calls (option (c))

The lead preferred routing Front's own tool calls back into Front's inbox, which shrinks every step that reaches
them. It is refused for three reasons:

- `evreach` refuses a route whose `from` equals its `into` (finding 20, `route-malformed`), so it needs a runtime
  change.
- Emitting `call.request_4` inside Front cascades straight into `notify_ask`, so Front's slot would need a second,
  unhandled kind to route.
- Every hop would take one of Front's 4 inbox inputs. That is the contention behind the perf_drive question (the
  dense tick took an inbox slot), so it would reintroduce the waits P766 removes.

Candidate for later, no change now: self-routes (a system routing a record of its own back into its inbox) as a
runtime feature, with an inbox-input rule so they cannot starve the socket driver.

## Latency and fsyncs

`perf_drive`'s four first calls of a new caller, all posted together:

| Clock | Before | P766 |
|---|---|---|
| asked | 2,000 ms, 26 fsyncs | 0 ms, 12 fsyncs |
| dense | 1,000 ms, 24 fsyncs | 0 ms, 16 fsyncs |

All four calls are answered in the known's second. The test is now
`four_first_calls_are_all_answered_in_the_known_second`, pinned on the asked clock (0 ms, 12).

## Write order

Every parity case was byte-compared, base (the rt commit alone) against P766, in both clock modes, on transcript,
exchanges, raw event file and exit code: 428 of 428 cases identical in both. No parity case parks more than one
call. perf_drive's event files, base against P766, show the reorders below. The lead accepted both (2026-12-12).

1. Dense: Venue (`people.add`, `people.added`, `people.answered`, `call.reply`), Money (`people.added`) and Front
   (`people.added`). The base added "Perf Four" before "Perf Three", so Four got person 4 and Three person 5. The
   fourth call arrived after the caller was known and ran at once, overtaking the third, which waited parked for a
   tick. P766 adds them in arrival order (Three 4, Four 5), which is also what the asked clock gave before and after.
   This is the fix: base dense had a latent ordering defect. `club_first_calls_test` pins it on both clocks, and its
   dense case fails on the mcpserve before P766.
2. Asked, Front only: the first routed `caller.known` (seq 519) now resumes all four calls (seqs 520 to 527, cause
   519). In the base, a second `caller.known` (base seq 522, now 528) resumed call 2, and ticks resumed calls 3 and 4
   after two `http.closed` records. Venue's, Money's and Outside's non-clock records keep their order and payloads.
3. Timing only: fewer clock ticks and wakes in every system. On the asked clock, three `http.closed` records of Front
   fall after the drive ends.

## Handlers that could use a group (not converted here)

- `mcpserve`'s tick handler: twelve envelope rows of `most` 1, and a tick resumes at most one call. A group of 1
  would bound the envelopes at 730,000 instead of the sum, 926,656, and take 196,656 bytes off `clock.tick`'s
  2,048,840.
- Any other handler with one emit row per slot, where one call takes one slot, has the same shape. I did not survey
  them; each needs its own measurement.

## Failures that predate 0ccd8c71 (left to the P751 trial)

- `club_syncs` ×4;
- `club_crash_start`'s 80/60 points;
- demo `bytes` ×3;
- demo `idle`.

`perf_drive`'s old pin (1,000 ms / 24) also failed on the trial and is replaced above.
