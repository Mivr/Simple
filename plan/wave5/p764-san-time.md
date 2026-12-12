# P764: tests that fit ctest's 10 s in san

ctest gives every test a fixed 10 s (the gate's `TIMEOUT_S`). Under the sanitizers, and on a loaded host, three tests
went past it in whole-tree san runs while passing alone: phase3's verifying replay of its club file, club_crash_start's
replay of a recovered file and its 24-point crash sweeps.

## Rulings

1. (lead, option b) The gate's fixed limit stays. The tests are cut to fit, with the same coverage: bounded replay
   rounds as separate tests, smaller pieces of the crash sweeps.
2. A Simple-side check times every san test alone. It lists tests over 2 s and over 3 s (30% of the limit). It lands
   report-only; P765 cuts the remaining tests and then turns on `--enforce` at 3 s.
3. The bound is on user CPU time. Wall time counts only while the host is calm. System time is printed apart: the
   gate's #712 lesson is that time swinging with load is usually system time.

## What changed

- `lib/rt/evreplay`: `evreplay_config` gains `verify_from` and `verify_to`, file offsets (0 and 0 verify the whole file).
  A step whose first record lies in a group that begins outside the window is folded like an imported record. Every
  record is still checked, and `evlink` still runs over the whole file, so a changed record outside the window fails
  its link. `evreplay_window_test`: a change is compared in the window where its step starts, outside that window it
  fails its link, and two windows that meet end to end re-run every step once.
- `lib/sim/hostsim`: `hostsim_replay_between(sim, from, to, report)`. `hostsim_replay` is the whole-file case.
- `tools/bench/phase3`: the verifying replay is five round tests over the whole file. Their windows were cut where
  each takes about the same time, and each pins the record count. The same-twice check replays a cut file twice in
  one room.
- `apps/club/app` `club_crash_start_test`:
  - Fresh-start sweeps take 12 points a test, restart sweeps 8, and the points covered are unchanged.
  - The recovered file (crash at point 25) replays `SAME` in four byte windows, each with at least one step. A
    smaller file was tried first: crashing at point 12 left the replay as slow as before, because the recovered host
    runs on to the end of the start.
  - `club_sim_steps_verified` replaces `club_sim_replays_same`.
- `tools/santime.sh [--enforce] <san tree output> [report file]` runs every binary of a whole-tree san build alone and
  times each test in it. ctest forks one child per test and writes results in run order, so the n-th child is the
  n-th result. For each child it reads wall time and the user and system time from `/proc`.

## Measured (user time alone in san, one-minute load about 90 to 120 on 32 cores)

| Test | Before | After |
|---|---|---|
| phase3_replay verifying replay | 3.9 s, one test | 0.71 to 0.89 s, five tests |
| club_crash_start recovered-file replay | 2.7 to 3.0 s | 0.61 to 1.10 s, four tests |
| club_crash_start sweeps | up to 3.0 s (24 points) | 1.18 to 1.34 s |

The first full santime run, on the ee3c7bb6 san tree, listed 45 more tests over 3 s:
- 29 parity group comparisons in bank, cash, feedback, invoices, labour, reservations and shifts;
- 13 d1_crash points;
- 2 labourtool_report;
- 2 labour_old;
- icash_new login_retries.

System time was 0.01 to 0.04 s in every case. On this host the swing with load is in user time, for example
login_retries at 3.7 s and later 4.7 s. P765 cuts these 45, slowest first, under 2 s, then turns on enforcing.
