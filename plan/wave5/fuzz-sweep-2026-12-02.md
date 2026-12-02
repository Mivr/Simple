# Fuzz sweep of wave5 tip 641bbdd (worktree FZ1)

## How fuzz targets run
`c_fuzz(name)` (gate/rules/c.bzl) defines `name__bin` (libFuzzer + ASan + UBSan) and `name` (rule `fuzz_run`, gate/rules/ctest.bzl). Platform: `toolchains//:linux_fuzz` only. Building `name` runs the binary once as a cacheable remote-execution action with `-seed=1 -runs=200000`; there is no separate run step. The action always succeeds. The verdict is `pass` only when the exit status is 0 and the log has `Done 200000 runs`, otherwise `fail rc=N`. It is written to `name[report]` (first line `fuzz: ... verdict: pass`) and a `verdict` file; the reproducer is `name[crash]`. `buck2 test` on the target turns a non-pass into a test failure.
Command used per target: `GIT_DIR=/nonexistent-for-buck2-identity gate/tools/buck2 build '<label>[report]' --target-platforms toolchains//:linux_fuzz --show-full-output`, read line 1 of report.txt. Three at a time via `xargs -P3`, timeout 3000 s each.

## Result
40 c_fuzz targets (50 changed BUCK files). 40 pass, 0 fail, 0 timeout, 0 build errors. No sanitizer report or crash file to analyze, so step 4 is empty. The crash the lead saw is not reproduced on this tip (seed 1, 200000 runs).
Caveat: the action cache is keyed on inputs. The ~26 targets with 0-1 s wall were remote-cache hits: the identical action (same binary, same seed) already passed on the farm, so the verdict is valid but the time is not a real run time. Real runs (remote > 0): evhost, evlink_model, desk, evplan, evreplay, evinbox, roll, counter, evlink_open, argcode. Wall times include queueing on the shared farm.

| target | verdict | wall s | actions cached/remote |
|---|---|---|---|
| //lib/rt/evhost:evhost_fuzz | pass | 2258 | 0/10 |
| //lib/rt/evlink:evlink_model_fuzz | pass | 862 | 0/8 |
| //systems/demo_kiosk/desk/desk:desk_fuzz | pass | 729 | 8/5 |
| //lib/rt/evplan:evplan_build_fuzz | pass | 438 | 6/2 |
| //lib/rt/evreplay:evreplay_replay_fuzz | pass | 325 | 0/20 |
| //lib/rt/evinbox:evinbox_fuzz | pass | 98 | 2/2 |
| //lib/mod/roll:roll_fuzz | pass | 61 | 20/3 |
| //systems/demo_tally/counts/counter:counter_fuzz | pass | 48 | 4/5 |
| //lib/rt/evlink:evlink_open_fuzz | pass | 15 | 0/3 |
| //lib/view/argcode:argcode_fuzz | pass | 9 | 5/10 |
| //lib/view/argtext:argtext_fuzz | pass | 3 | 11/1 |
| //lib/view/rows:rows_model_fuzz | pass | 1 | 9/0 |
| //lib/view/declare:declare_read_fuzz | pass | 1 | 16/0 |
| //lib/rt/rawfile:rawfile_open_fuzz | pass | 1 | 3/0 |
| //lib/rt/evtest:evtest_kit_fuzz | pass | 1 | 7/2 |
| //lib/rt/evtest:evtest_fuzz | pass | 1 | 9/0 |
| //lib/fmt/mcpwrap:mcpwrap_fuzz | pass | 1 | 12/0 |
| //lib/fmt/keyset:keyset_fuzz | pass | 1 | 7/0 |
| //lib/fmt/cred:cred_writer_fuzz | pass | 1 | 4/0 |
| //lib/fmt/cred:cred_fill_fuzz | pass | 1 | 4/0 |
| //lib/fmt/cred:cred_capture_fuzz | pass | 1 | 20/0 |
| //lib/edge/tokencheck:edgetoken_token_fuzz | pass | 1 | 4/0 |
| //lib/edge/tokencheck:edgetoken_records_fuzz | pass | 1 | 155/0 |
| //lib/drv/loop:drvloop_fuzz | pass | 1 | 125/0 |
| //lib/view/rows:rows_render_fuzz | pass | 0 | 3/0 |
| //lib/view/declare:declare_write_fuzz | pass | 0 | 3/0 |
| //lib/view/caller:caller_admit_fuzz | pass | 0 | 11/0 |
| //lib/view/args:args_fuzz | pass | 0 | 3/0 |
| //lib/view/argpick:argpick_fuzz | pass | 0 | 13/0 |
| //lib/view/argnum:argnum_fuzz | pass | 0 | 8/0 |
| //lib/view/argday:argday_fuzz | pass | 0 | 10/0 |
| //lib/rt/rawfile:rawfile_parse_fuzz | pass | 0 | 3/0 |
| //lib/rt/evwire:evwire_check_fuzz | pass | 0 | 8/0 |
| //lib/rt/evstep:evstep_input_fuzz | pass | 0 | 12/0 |
| //lib/rt/evreach:evreach_check_fuzz | pass | 0 | 7/0 |
| //lib/rt/evcat:evcat_lock_fuzz | pass | 0 | 20/0 |
| //lib/rt/evcat:evcat_layout_fuzz | pass | 0 | 5/0 |
| //lib/fmt/keyset:keyset_differential_fuzz | pass | 0 | 48/0 |
| //lib/fmt/httproute:httproute_fuzz | pass | 0 | 13/0 |
| //lib/fmt/credfile:credfile_fuzz | pass | 0 | 8/0 |

## Slower than 10 minutes
evhost_fuzz 2258 s (about 38 min), evlink_model_fuzz 862 s, desk_fuzz 729 s. Next: evplan_build_fuzz 438 s, evreplay_replay_fuzz 325 s.

## Recommendation
A sweep with a warm cache takes seconds. A cold one is dominated by evhost (about 38 min, alone), evlink_model, desk, evplan and evreplay, so about 40 min with three in parallel. Script outline, run from a clean worktree at the tip:
`export BUCK2_BIN=...; export GIT_DIR=/nonexistent-for-buck2-identity; targets=$(gate/tools/buck2 uquery 'kind(cxx_binary, //...)' ...)` or simply the target list from `grep -h 'c_fuzz(' BUCK`; start the 5 slow ones first, then `xargs -P3 -n1 sh -c 'gate/tools/buck2 build "$0[report]" --target-platforms toolchains//:linux_fuzz'`; fail if any `report.txt` line 1 is not `verdict: pass`. Simplest equivalent: `gate/tools/buck2 test --target-platforms toolchains//:linux_fuzz //... -j3` (docs/toolchain.md). Run it after every merge batch; to measure real times use a fresh cache.
Per-target logs: /data/simple-cache/FZ1/out/. Table: /data/simple-cache/FZ1/table.txt.
