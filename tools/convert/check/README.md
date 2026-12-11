# tools/convert/check: the conversion check programs (T691a)

The programs the cutover runs on the final old log (`plan/wave5/port.md` 7, the T691a row), and the full-size checks
recorded in `plan/wave5/convert-report.md`. All three open their files read-only but the converter's own output.

| Program | What it does |
|---|---|
| `convert_check <old directory> <old log name> <new directory> <new file name>` | the converter of 7.1 with all four mappings (Venue, Money, Money's books, Front) on `club_host`: frame, value checks of every record, the verifying replay of the new file, the rename into place. Prints `result`, `old_records`, `old_torn_bytes`, `events`, `deliveries`, `groups`, and on a stop the place (`old_offset`, `old_seq`, `old_type`, `system`, `kind`, `field`, `value`). Exit 0 only on `result OK` |
| `check_dump_old <directory of club.dlog>` | the old state dump of 7.3 with the Venue, notification and Money families |
| `check_dump_new <directory> <event file name> [<derived lines file>]` | the new state dump with the same families (Money through `dump_money_print`); a line with no old counterpart (a derived selector) goes to the optional file instead, the `initial` lines are counted on stderr (`initial lines N, of them initial=1 M`) |

The two dumps of one log are equal byte for byte when the conversion is right (`cmp`), and after a conversion every
starting-empty selector is initial (N = M).

## The day of ticks

`a_converted_log_raises_nothing_new_in_a_day_of_ticks` is run with the parity runners on copies: a case of 25 `ticks 5`
an hour apart and no call, `parity_old run <case> <directory with club.dlog> <transcript>` and `parity_new run <case>
<directory with the converted events.raw> <transcript>`; then the two dumps of the grown files are equal and
`notify.counts` is the same as before the day.

## Results

`plan/wave5/convert-report.md` (counts and times only; no data of a real log is ever committed).
