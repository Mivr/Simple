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
  rest to <rest end>`. A stamp outside the rest, or moved by any other amount, stays a leftover. A formatted minute
  (`YYYY-MM-DD HH:MM` not followed by seconds, ruling CU11 point 3) is read the same way in the venue's local time: the
  runner also writes `zone:<seconds east of UTC>` (the venue offset at the first boot), and the new minute must be the
  floor-to-minute of a second inside the start rest while the old minute is the floor-to-minute of that second moved by
  exactly `case second - boot second`. A minute one off, a minute holding no rest second, or a settles line without a
  zone stays a leftover.
- **Poll phase.** The `exchange` dump lines of a case are judged, when the case ends, as blocks of adjacent differing
  lines. Each call (service and operation) in a block is one series (CU7: the two iCash lists, for example, take their
  window starts from two clocks, the sales cursor and their own start): the old and new series must be the same calls in the same order, each line equal apart from time
  stamps (10, 13 or 16 digit stamps and `YYYY-MM-DD` `T`, space or `%20` `HH:MM:SS` with `:` or `%3A`, the same
  separators on both sides) that moved by one offset for the whole series, or did not move. Two calls may change order only when both are GET reads (CU1). One extra or missing poll is allowed at either end of a series
  when it repeats a call of the series and the offset explains it: a series running later gains one at its start or
  loses one at its end, a series running earlier the other way; of the alignments that fit, the one with the smallest
  offset is taken. An explained block writes `# poll <case> <call> offset <microseconds> us` lines and one entry per
  line; a line one side lacks becomes a `poll-edge` entry (casecmp, CU7). A moved call that is not a read stays on
  standard error as `poll, a moved call that is not a read`. A block that does not fit is judged line by line as above.
- **Unanswered repeat** (CU9, CU10). When an exchange block of a case fits no class above and the case has no other
  leftover, the first new-side status-0 exchange of a D1 series (`query.select.*`) that differs is written as one
  `unanswered-repeat <line>` entry for the whole case; casecmp checks the neighbour and the rest. A step line whose only
  differences beyond the known classes are the website's `last successful pull` and `last failure` times is held to the
  end of the case and written as a plain entry only when the case takes an unanswered repeat, else it is a leftover.
- **Restart cut** (CU7). A block whose new side has exactly one status-0 exchange (and no status-0 on the old side), in
  a case whose settles line names a restart (`restart:<second>`) and that has no leftover outside its exchange lines, is
  judged again without that exchange; it is explained when the rest fits the poll phase and the cut call is retried
  later in the block with the same call, method and path and a status other than 0. Every line of the block is then a
  `restart-cut` entry, under `# restart cut <case> <call> cut at the restart and retried with the same method and path`.

| File | What it holds |
|---|---|
| `settle.h` | `settle_table_read`, `settle_explain`, `settle_offset`, `settle_poll_judge`, `settle_program` |
| `src/settle_explain.c` | the explained check: moved stamps and boot-lead stamps |
| `src/settle_time.c` | digit runs, formatted times, the offset of two lines |
| `src/settle_poll.c` | the poll-phase judge of one block |
| `src/settle_cut.c` | the restart-cut finder: one status-0 exchange and its retry |
| `src/settle_repeat.c` | the unanswered-repeat finder and the website-time mask |
| `src/settle_write.c` | the entry, leftover and offset writers |
| `src/settle_program.c` | the settles line, the walk over a test log, the entry and leftover writers |
| `src/settle_main.c` | `parity_settle` |
| `tests/settle_test.c` | moved and following stamps, other shifts, other differences, the program's output, boot-lead stamps, boot-lead formatted minutes (moved by the shift; one minute beyond it; outside the rest, in UTC or without a zone), formatted-time offsets, poll series (shifted, reordered reads and writes, two offsets, an edge poll, two calls of one service), restart cuts (retried alike, not retried, retried otherwise, another leftover in the case, no restart), unanswered repeats (one entry and its website step; a website step without a repeat stays a leftover) |
