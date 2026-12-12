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

Two more classes (ruling CU6):

- **Boot lead.** The asked runner boots a fresh start at its case second less the lead and writes `boot:<case second>:<boot
  second>:<rest end>` into the settles line. A stamp that moved back by exactly `case second - boot second` and that the
  new run wrote inside the start rest (from the boot second to the rest end) is explained, under `# boot <case> at <boot>
  rest to <rest end>`. A stamp outside the rest, or moved by any other amount, stays a leftover.
- **Poll phase.** The `exchange` dump lines of a case are judged as blocks of adjacent differing lines. Each service in a
  block is one series: the old and new series must be the same calls in the same order, each line equal apart from time
  stamps (10, 13 or 16 digit stamps and `YYYY-MM-DD` `T`, space or `%20` `HH:MM:SS` with `:` or `%3A`, the same
  separators on both sides) that moved by one offset for the whole series, or did not move. Calls of two services may
  change order only when all of them are GET reads (CU1). One extra or missing poll is allowed at either end of a series
  when it repeats a call of the series and the offset explains it: a series running later gains one at its start or
  loses one at its end, a series running earlier the other way; of the alignments that fit, the one with the smallest
  offset is taken. An explained block writes `# poll <case> <service> offset <microseconds> us` lines and one entry per
  line. casecmp never accepts a line one side lacks or a moved call that is not a read, so those lines stay on standard
  error as `poll edge, a line one side lacks` or `poll, a moved call that is not a read`. A block that does not fit is
  judged line by line as above.

| File | What it holds |
|---|---|
| `settle.h` | `settle_table_read`, `settle_explain`, `settle_offset`, `settle_poll_judge`, `settle_program` |
| `src/settle_explain.c` | the explained check: moved stamps and boot-lead stamps |
| `src/settle_time.c` | digit runs, formatted times, the offset of two lines |
| `src/settle_poll.c` | the poll-phase judge of one block |
| `src/settle_write.c` | the entry, leftover and offset writers |
| `src/settle_program.c` | the settles line, the walk over a test log, the entry and leftover writers |
| `src/settle_main.c` | `parity_settle` |
| `tests/settle_test.c` | moved and following stamps, other shifts, other differences, the program's output, boot-lead stamps, formatted-time offsets, poll series (shifted, reordered reads and writes, two offsets, an edge poll) |
