# tools/lake/print

`lakeprint <raw file> <marks file>` prints the rows of a raw event file that the lake does not hold yet, then the
marks that say how far it printed (`plan/wave5/port.md` section 8). `tools/lake/parquet/lake.sh` runs it and turns
the rows into Parquet.

## What it reads and writes

- It opens the raw file with `rawfile_open` and `read_only`: the visit sees committed groups only, nothing is cut, no
  side file is written (ruling AA1). The program opens the directory through `lib/io/posix_fs` with a system table
  whose `mkdir`, `renameat` and `unlinkat` fail and whose `openat` refuses every kind but reading, so it cannot write
  the raw file or its directory. It links `lib/rt/rawfile` and `lib/io` only.
- It never prints the last group of the file. It prints a group only when at least one byte of the file follows it:
  everything up to the end of the last committed group when a torn tail follows it, otherwise up to the start of the
  last group. That last group waits for a later run (runtime.md 12.2 R6, ruling AA2).
- Rows go to standard output, then the new marks. The program never writes the marks file; the caller replaces it.

## Rows

One line per EVENT and RECEIVED record whose `seq` is above the mark of its system, in file order, nine fields
separated by tabs:

| Field | EVENT | RECEIVED |
|---|---|---|
| system | the record's system | the receiving system |
| kind | `head.kind` | the record's own `head.kind` |
| seq | `head.seq` | the record's own `head.seq` |
| cause | `head.cause` | the record's own `head.cause` |
| time_us | `head.time_us`, signed, verbatim | the record's own `head.time_us` |
| received | `0` | `1` |
| origin system | `0` | the origin system the record names |
| origin seq | `0` | the origin `seq` the record names |
| payload | lower-case hex, empty for an empty payload | the payload `rawfile_resolve` gives |

Numbers are decimal; system and kind are printed as numbers, not names. An unknown time (`INT64_MIN`) prints as
`-9223372036854775808`. OPEN and IMPORT records print nothing. Every line starts with a digit.

Every RECEIVED record is passed to `rawfile_resolve` before it prints. In file format 1 the record is a full copy and
the resolve checks that its payload matches the origin's; a copy unlike its origin stops the run as damage. In the
format-2 reference form (`plan/wave5/format2.md`, step P710h) the record holds no payload: it prints exactly what
`rawfile_resolve` fills in: its own head, the origin system and `seq` the reference names, and the origin's payload
(format2.md 1.1 and 1.4). The printer
needs no change for format 2; the test kit's `lakekit_received` writes a format-1 copy and changes with P710h.

## Marks

The marks file is empty before the first run. Otherwise it is exactly:

```
lakemarks 1
commit <offset> <group number> <crc>
system <system> <seq>
...
```

`commit` names the COMMIT record of the last group printed: its offset (at least 64 and a multiple of 8), its group
number (at least 1) and its CRC-32C (at most 4294967295). One `system` line follows for each system printed so far,
systems from 1 to 65535 in increasing order, with the highest `seq` printed. Numbers have no sign and no leading zero;
every line ends with one newline. Any other text is refused. With no group printed yet the marks print as nothing.

At the start of a run the bytes at the marked offset must still be a COMMIT with that group number and CRC (the CRC
covers the file value, so a new file gives another CRC); otherwise the file was replaced under the lake and the run
prints nothing. Printing starts after that COMMIT, and a record whose `seq` is not above its system's mark is skipped,
so no (system, `seq`) is printed twice.

## Exit codes

| Code | Meaning |
|---|---|
| 0 | printed (possibly nothing) |
| 1 | usage |
| 2 | the marks file cannot be read or is not valid |
| 3 | the file was replaced under the marks; nothing printed |
| 4 | the raw file cannot be read, or a committed group is damaged so the open fails |
| 5 | damage found while printing (a RECEIVED record unlike its origin) |
| 6 | the output cannot be written |

On any code but 0 the output is incomplete and must be thrown away with the marks it would have carried.

## Memory

All memory is static. `lakeprint_run` takes one block from the caller, aligned to 8 bytes, of at least
`LAKEPRINT_MIN_MEMORY_BYTES` (200,824): an origin window, a cursor window, a 4 KiB text buffer and the open buffer,
which must hold the file's largest group plus 40 bytes. The program gives `LAKEPRINT_MAX_MEMORY_BYTES`.

## Tests

- `lakeprint_print_test`: the ten tests of section 8 on `lib/sim/simfs`. `an_empty_and_a_64_kb_payload_print` is the
  section's `an_empty_and_a_64_KB_payload_print` in lower case, as test names must be. The day split of
  `rows_out_of_time_order_go_to_their_own_day` is the script's; the printer test shows each row keeps its own time,
  out of order and unknown.
- `lakeprint_edge_test`: damage, a missing file, arguments, memory bounds, a failing output, marks on a group without
  rows, a stale mark.
- `lakeprint_marks_test`: the marks parser and writer.
- `lakeprint_marks_fuzz`: the marks parser on raw bytes and on generated near-valid texts; accepted text must write
  back byte for byte and read back to the same marks. Run:
  `setarch -R <bin> -seed=1 -runs=200000 -reload=0 -artifact_prefix=<dir>/`.
- `tests/test_rdeps.py`: no target outside `tools/lake` depends on it, and no `BUCK` outside names it. Run by hand from
  the repository root: `python3 -I -B -m unittest discover -s tools/lake/print/tests`.
- `lakegen` writes a small raw file with every row shape for the script's tests: `lakegen <dir>/<file> <groups>`.
