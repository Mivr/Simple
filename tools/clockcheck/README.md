# clockcheck: the asked clock's rules over a log (P728)

`clockcheck_run` reads a raw event file with `rawfile_open` (read-only, visits only) and checks the clock rules
L1–L6 of `plan/wave5/perf-ticks.md` 5.3. It checks them per process (split at `rt.started`) and per binding (a
system's `clock.tick` input and the `clock.wake` outlet of the same scope, read from the application). Where 5.3 is
silent, the readings are those of `plan/wave5/p751-wake-clock.md` ("`tools/clockcheck` readings").

## Use

```c
static clockcheck_work work;
static _Alignas(16) unsigned char buffer[BYTES];
clockcheck_config config = {.application = &application, .files = files, .file_name = name, .buffer = buffer,
                            .buffer_bytes = sizeof buffer, .sink = {context, line}, .work = &work, .controlled = true};
clockcheck_report report;
clockcheck_rc result = clockcheck_run(&config, &report);
```

The buffer must hold the file's largest group plus 40 bytes (`rawfile_open`). `controlled` is true under a
controlled clock (the parity runner, the benches, the demo's exit checks): there a skipped L3 fails
(`CLOCKCHECK_SKIPPED`). `sink.line` gets each line without its newline; returning false stops the check with
`CLOCKCHECK_SINK`.

| Result | Meaning |
|---|---|
| `CLOCKCHECK_OK` | every rule holds; the last line reads `clockcheck: <p> processes, <t> ticks, <w> wakes, <r> refusals, <s> skipped: ok` |
| `CLOCKCHECK_FAILED` | `report.rule` failed at `report.process`, `system`, `scope`, `group`; the line is `clockcheck: L<n> failed: process <p>, system <name>, scope <s>, group <g>` |
| `CLOCKCHECK_SKIPPED` | under a controlled clock, a check needed a stamp that went back or is unknown |
| `CLOCKCHECK_FILE` | the file did not open or read; `report.file` is the `rawfile_rc` |
| `CLOCKCHECK_ARG` | a NULL argument, or an application with more than 64 bindings |

## How it reads a log

Two passes. The survey finds, for each process, the offset: the least `stamp − at_s` over its asked ticks, where the
stamp is the second of the record's `time_us`. It also notes whether the stamps never went back, and the last stamp.
The check pass places a record at clock second `max(0, stamp − offset)` and judges each rule when its record
arrives:

| Rule | Checked as |
|---|---|
| L1 | `at_s` above the last tick's, `missed = at_s − last − 1`, `last < asked_s ≤ at_s`; a hold `at_s − asked_s` is counted and reported (`holds <n>, the longest <s> s`), never failed |
| L2 | a wake with `from_s ≠ 0` names the binding's latest tick; due `from_s + max(1, after_s)`, bound `max(due, D + 1)` with `D` the tick's placed second |
| L3 | a wake with `from_s = 0` is placed at `D`; due and bound `D + max(1, after_s)`. Without a placed second (stamps went back, time unknown) it is skipped with a line, and it fails if still open at a restart |
| L4 | the binding's next tick has `asked_s` at or below the least bound since its previous tick; one still open when the process lived more than one second past it fails |
| L5 | a tick is asked for: a wake since the previous tick with due at or below `asked_s + 1`, or a refusal stored in its system since then |
| L6 | after a refusal (a kind-0 record with a cause) placed at `R`, every binding of its system has a tick with `asked_s ≤ R + 2`; one still owed when the process lived more than one second past `R + 2` fails |

A binding's first tick in a process, `{missed = at_s, asked_s = 0}`, is the first-turn tick of both modes (ruling CT1,
driver rule D0): it is counted in `report.first_ticks`, judged by no rule, and serves every wake and refusal before it.
Later Dense stretches (ticks with `asked_s` 0) are skipped with `clockcheck: process <p>, system <name>, scope <s>: dense,
<n> ticks skipped`. A process past the 4,096th has no survey row and is treated as unsure.

`clockcheck_begin`, `clockcheck_survey`, `clockcheck_rewind`, `clockcheck_feed` and `clockcheck_end` are the same
passes over events the caller supplies (`clockcheck_classify` turns a record into one); the tests use them.

## Tests

`clockcheck_rules_test` (each of L1–L6 on a passing and a failing log, a wake pending at a restart,
`a_hold_is_reported_not_failed`, `a_skipped_l3_fails_under_a_controlled_clock`, a dense stretch, `a_first_turn_tick_serves_the_start_wake`) on
`tests/clockkit.c`, a two-binding application whose events the test writes. `clockcheck_file_test` reads real logs of
the hostsim fixture `lib/sim/hostsim/tests/asked.c`: an asked run passes with exact counts, a restart makes two
processes, a dense run is skipped, a module that stops asking leaves a sound log (that is `hostsim_clock_gap`'s
case, not the log's), and a missing file is `CLOCKCHECK_FILE`.

Wiring the check into the parity runner, both benches and the demo's exit checks comes with the switch (P751), when
their logs turn asked; until then every log is dense and would only print skip lines.
