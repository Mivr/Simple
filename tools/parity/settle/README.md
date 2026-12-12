# tools/parity/settle: accepted entries generated from a run's settle ends (P751, ruling CU4)

Under the asked clock a step that follows a rest, a restart or a catch-up after a stall runs where that rest ended, so
the stamps it writes are seconds later than the old app's. `parity_settle <test log>` reads the output of a parity kit
test (every failing comparison prints the runner's `settles` line before its report) and writes, for each difference
the run explains, one exact accepted entry with the settle it came from:

```
# settle <case second> to <landed second>
case <id> dump <selector>        (or: case <id> step <n>)
old <old line>
new <new line>
```

Nothing is written by hand and nothing is a range. The **explained** check (`settle_explain`): the two lines are equal
apart from decimal time stamps (10 digits seconds, 13 milliseconds, 16 microseconds), and every stamp that differs moved
forward by exactly the shift of a step of its window, the latest step second at or before the old stamp: a stamp equal
to a step's second moved to the second that step ran at, and a stamp after it in the same window moved by the same
seconds. Any other difference (another value, a non-numeric change, a missing side, a shift no step of its window had,
a difference before any settle line) is a leftover: written to standard error, never accepted. Exit 0 when everything
is explained, 1 with leftovers, 2 on an error.

| File | What it holds |
|---|---|
| `settle.h` | `settle_table_read`, `settle_explain`, `settle_program` |
| `src/settle_explain.c` | the explained check |
| `src/settle_program.c` | the settles line, the walk over a test log, the entry and leftover writers |
| `src/settle_main.c` | `parity_settle` |
| `tests/settle_test.c` | moved and following stamps, other shifts, other differences, the program's output |
