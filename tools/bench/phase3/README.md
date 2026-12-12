# tools/bench/phase3: the phase 3 measurement (T609a)

Measures phase 3 of the port against the old code and writes `plan/wave5/phase3-measure.md`: the tables of
`plan/wave5/port.md` 4.9 (M1 to M4 and the prediction of M3b), filled, and nothing else. Contract: the T609a row of
port.md 11.1, section 4.9, rulings AW4, AY1, AZ1 and BA1.

The old and the new side always run as two processes. `bench.py` starts the twin runners of section 6.1
(`tools/parity/old`, `tools/parity/new`) and the two programs of this package, each pinned to one core with
`taskset -c`, times them from outside and reads what they write; nothing here links the runners, and no program of
this package links old and new code together (`phase3_old` links the old dump, `phase3_new` the club application).

## Programs

| Program | Command | Prints |
|---|---|---|
| `phase3_new` | `plan` | `system <n> <name> step_bytes <b> inbox_inputs <i> bound <b>` per system (the largest static step bound of `evplan` over `rt.started`, the inputs, a routed refusal and the routed kinds, as `club_wiring_test`); `marks floor <F> step <S> drain <D> push <P>` (host 7.3's formulas over the declared budgets, as `club_host_test`); `tick <system> <subsystem>` per `clock.tick` input; `kind <system> <kind> <entry>` per kind of the plan |
| `phase3_new` | `replay <event file> verify\|fold\|refold <rounds>` | loads the file into `simfs` once and runs `evreplay_run` verifying (`verify`), `evreplay_run` with `fold_only` (`fold`) or `evhost_open` and `evhost_close` with the club's template (`refold`, the file cut back to its length after each round) `rounds` times; `replay <pass> rounds <k> bytes <b> records <n> result <code>` |
| `phase3_old` | `replay <old log> <rounds>` | loads the log into `simfs` once and replays it `rounds` times into a hub of the old modules through `tools/dump/old` (its sink stops at the first line); `replay old rounds <k> bytes <b> records <n> torn <t> result <code>` |

Exit 0, 1 when a round failed (the line is printed on standard error), 2 for usage or a file that cannot be read.
Files up to 16 MiB; at most 100,000 rounds. A program reads the clock nowhere: `bench.py` times it with and without
its rounds.

## The driver

```
python3 tools/bench/phase3/bench.py --work /data/simple-cache/T609a/work --core <n> \
    --parity-old <parity_old> --parity-new <parity_new> --phase3-old <phase3_old> --phase3-new <phase3_new>
```

Release binaries of `//tools/parity/old:parity_old`, `//tools/parity/new:parity_new`,
`//tools/bench/phase3:phase3_old` and `//tools/bench/phase3:phase3_new`. The work directory lies under `/data`; the
seed is `parity_old seed`. Steps, in order (`--only <step>` runs some, the measures are kept in
`<work>/measures.json`):

| Step | What it measures |
|---|---|
| `plan`, `lines` | M4's bounds and marks and the tick bindings (`phase3_new plan`); M1 (`lines.py`) |
| `w1_sim` | W1: 400 runs from the seed, each of 250 calls (`cases.py`), on `simfs`; each run less its base case (the seed's opening, conversion and one tick); best of 5 sweeps |
| `files` | one W1 run and its base kept on each side: stored records per call, nanoseconds per record, the largest step |
| `w1_real` | one W1 run on a real directory under the work directory (the old log copied from the seed, the new file converted once beforehand), less its base case; best of 5 |
| `w2_sim` | W2: 100,000 reads as 100 runs of 1,000 (a case holds at most 4,096 steps and a transcript 8 MiB), half `people.list`; best of 5 sweeps |
| `replay` | replay and refold of the kept W1 files: `(time of k rounds − time of 0 rounds) / k`, best of 5 |
| `samples` | M3: 1,000 calls of each of the 10 actions; the old log's growth, and on the new side each call's records from its `http.received` to its last `http.send` with its share of COMMIT records (`eventfile.py`) |
| `idle` | M3: the growth in one simulated hour of ticks after the seed, scaled to a day and to the 15 tick bindings of the whole application |
| `report` | writes the report (`report.py`) |

The load average is written beside every timed figure into `<work>/load.txt`.

## Tests

- `tests/test_lines.py`: `test_reproduces_the_inventory` (555, 541, 1,788 and 1,444 code lines, and the test lines of
  inventory section 1), comments and tests, glue counted apart.
- `tests/test_report.py`: `test_the_report_has_every_row_and_every_figure` on `plan/wave5/phase3-measure.md`, and the
  check's refusals.
- `tests/test_processes.py`: `test_old_and_new_run_as_two_processes` (two pids, both pinned to the core, old before
  new), old and new code never in one program, a failing program or a refused call stops the measurement.
- `tests/test_eventfile.py`, `tests/test_cases.py`: calls, steps and COMMIT shares; the workloads.
- C: `phase3_plan_test` (the pinned bounds and marks, fifteen tick bindings, a name for every kind),
  `phase3_replay_test` and `phase3_old_test` (on `tests/data/small.raw` and `small.dlog`, written by the two runners
  from `tests/data/small.case`), `phase3_new_program_test`, `phase3_old_program_test`. `small.raw` replays only on the
  application that wrote it (ruling BF2): after any change of `apps/club/app` or a system's subsystems it is written
  again with `parity_new sim tools/bench/phase3/tests/data/small.case - <transcript> tools/bench/phase3/tests/data/small.raw`
  (`//tools/parity/new:parity_new`, release), which gives the same bytes on every run; then its size and record count
  are pinned again in the replay tests. With Money and Outside (T650c) it went from 131,392 bytes and 450 records to
  406,800 bytes and 1,611 records (1,610 folded); the embed bound `max_bytes` and the damage test's copy room went from
  262,144 to 524,288. With Money's inbox of five inputs (ruling CI1) it was written again: 407,848 bytes, 1,628 records
  (1,627 folded). With the iCash request session of 80 bytes (T677a) it was written again: the same size and records, 117 bytes changed. With the wakes of `shifts` (P741) it was written again: 409,232 bytes, 1,652 records (1,651 folded). With the wakes of `staff.labourwatch` (P742) it was written again: 410,576 bytes, 1,676 records (1,675 folded). With the wakes of `bank.payreq` (P743) it was written again: 411,920 bytes, 1,700 records (1,699 folded). With the wakes of `viva_sync` (P751) it was written again: 413,320 bytes, 1,725 records (1,724 folded). With the wakes of `books.monthcheck` and `books.monthchange` (P744) it was written again: 416,008 bytes, 1,773 records (1,772 folded). With the wakes of `invoices.watch` (P745) it was written again: 417,352 bytes, 1,797 records (1,796 folded). With the wakes of `d1_sync` (P746) it was written again: 417,576 bytes, 1,801 records (1,800 folded). `d1_parse` (P747) left it byte-identical. With the wakes of `icash_sync` (P748) it was written again: 419,032 bytes, 1,827 records (1,826 folded). With the wakes of `outcall` (P734) it was written again: 419,648 bytes, 1,838 records (1,837 folded). With the wakes of `signin` (P736) it was written again: 420,936 bytes, 1,861 records (1,860 folded). With the wakes of `declare` (P735) it was written again: 423,064 bytes, 1,899 records (1,898 folded). With the wakes of `signin.fetch` (P737) it was written again: 424,296 bytes, 1,921 records (1,920 folded). With the wakes of `mcpserve` (P738) it was written again: 424,464 bytes, 1,924 records (1,923 folded). The wakes of `people.seed` (P739) left it byte-identical (its directory fits one batch, so the seed is done at the start). `a_verifying_replay_of_a_club_file_is_same` (ruling CI3) verifies the whole file once (its bytes the
  file's length and its record count pinned and equal to a fold-only replay's, so the first round cannot stop covering
  the file) and then, as the same-twice check, the file's first 260,000 bytes in the same room: a cut inside a group, so
  the replay stops at the last whole commit, 517 records; both `SAME`, the same in release and san. The fold-only
  replay runs last: run first, it doubled the verifying replay after it (2.1 to 4.0 s in release).

Python tests: `TMPDIR=<directory under /data> python3 -I -B -m unittest discover -s tools/bench/phase3/tests`.

## Layout

`phase3_new.h`, `phase3_old.h`, `phase3_new_program.h`, `phase3_old_program.h`: the interfaces. `src/phase3_plan.c`,
`src/phase3_marks.c`: the plan. `src/phase3_replay.c`: replay and refold. `src/phase3_old_replay.c`: the old replay.
`src/phase3_files.*`: reading a file and a count. `src/*_program.c`, `src/*_main.c`: the programs. `bench.py`,
`cases.py`, `eventfile.py`, `lines.py`, `report.py`: the driver.
