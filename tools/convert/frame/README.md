# convert/frame: the converter's frame (old log to raw event file)

The frame of the offline converter of `plan/wave5/port.md` section 7 (task T606a): it reads the old server's log
without ever writing it, hands each old record to the mapping that claims its kind, writes the new events through
`lib/rt/rawfile` into a new file that begins with the begun IMPORT mark, adds the deliveries the application's
routes make, closes the file with the ended IMPORT mark, checks it with a verification replay and only then moves it
to its name. It stops on anything it cannot map; it never drops or changes a value. The mappings
(`tools/convert/venue`, `money`, `books`, `front`) are separate tasks; this package holds no club kind but
`club.called`.

Allocation free, no writable static data, no recursion. All I/O goes through `ports_kfs_t` and the mover of the
configuration. Depends on `lib/base/core`, `lib/base/ports`, `lib/rt/evcat`, `lib/rt/evwire`, `lib/rt/evreplay`,
`lib/rt/rawfile` and their headers; not on `systems/club`, not on `lib/rt/dlog` or `lib/rt/ev` (the old reader is
vendored, so the old runtime can be deleted).

## Use

```c
static convert frame;
convert_config config = {.application = &app, .old_files = old_dir, .old_name = old_name, .files = dir,
                         .name = name, .mover = mover, .random = random, .mappings = rows, .mapping_count = n,
                         .group_bytes = group, .window_bytes = window, .tables = tables, .scratch = scratch,
                         .scratch_bytes = bytes, .memory = memory, .memory_bytes = convert_memory_bytes(&config)};
convert_rc result = convert_run(&frame, &config, &report);
```

`convert_memory_bytes` is two areas of `round8(group_bytes + 40)` (the group being written and the deliveries
staged for the next group), the old log window (64 records, 6,656 bytes) and `evreplay_memory_bytes` for the
replays; `memory` is 8-aligned. `tables` and `scratch` are passed to `evreplay`. `convert` is large (it holds an
`evreplay`); keep it in static storage.

A mapping row (`convert_mapping`) has `claims` (which old kinds it maps), `record` (one old record),
`flush` (the end of every group: emit what it held, for instance a text joined from parts), `after` (the second
pass, below) and its `context`. Inside `record`, `flush` and `after` it calls `convert_emit` with the system index,
the kind, the payload and a time rule; the frame assigns `seq`, `cause` and `time_us`, checks and writes the event,
stages its deliveries and returns the head it wrote. A failed emit is remembered: the frame stops after the
callback whatever the callback returns.

## The old log (vendored reader)

The layout of `lib/rt/dlog`: a 32-byte header (`DLOG1` and three zero bytes, version 1, record size 104,
`first_seq` in `1 .. UINT64_MAX - 1`, a zero word, CRC-32C of bytes 0 to 27), then 104-byte records: the 96 bytes of
the old `ev_t` (`type u16`, `ver u8`, `flags u8`, `corr u32`, `seq u64`, `mono_ms u64`, a 72-byte payload), the
CRC-32C of those 96 bytes and the low 32 bits of `seq`. Record `i` carries `first_seq + i`.

The file is read twice, both times with `read_all` (a size probe) and `read_at` only, through `old_files`:

1. **Scan**, before anything is written: the header, then every record. A partial record at the end, or a last whole
   record whose trailer does not match with no byte after it, is the torn tail: it is left out **in memory** and its
   size reported in `old_torn_bytes`; the file is not cut. Any other bad trailer, a sealed record whose `seq` is not
   the next one, a bad header or a file shorter than the header is `CONVERT_OLD_CORRUPT` with `old_offset`. Every
   record's kind must be claimed by exactly one mapping (`club.called` by the frame itself): none is
   `CONVERT_UNMAPPED`, two are `CONVERT_CLAIMS`, with `old_type`, `old_seq` and `old_offset`.
2. **Conversion**: the same records again, each checked again (a file changed between the passes is
   `CONVERT_OLD_CORRUPT`).

## Groups, `club.called`, `seq`, `cause`, time

- **Groups.** A run of consecutive old records with one `corr` is one old group and becomes one group of EVENT
  records. A run of `corr` 0 (plain facts, which have no group of their own in the old log) is cut where its next
  event or its staged deliveries would not fit `group_bytes`; a run with a `corr` that does not fit is
  `CONVERT_FULL`. At the end of every run each mapping's `flush` runs, then the group is committed, then its
  deliveries are written as the next group, so every delivery is in a later group than its origin.
- **`club.called`** (old kind `0x0F40`, version 1, payload `person u32`, `toolset u16`, `tool u16`, `now_utc i64`,
  the rest zero) must be the first record of its run and its `corr` must equal the low 32 bits of its `seq`;
  otherwise `CONVERT_CALL`. It is not written itself: the first event a run writes into a system is preceded by
  that system's `<subsystem>.imported_call` with `{person, toolset, tool}`, `cause` 0 and the call's time; every
  later event of the run in that system takes its `seq` as `cause`. Events outside a call run have `cause` 0.
  The frame finds each system's `imported_call` kind itself: the entry named `<subsystem>.imported_call` in one of
  its subsystem catalogs, with the fixed 8-byte layout `person u32` at 0, `toolset u16` at 4, `tool u16` at 6 and no
  tail (`convert_call`). A second such entry or another layout is `CONVERT_CALL_ENTRY`; a call run with an event in
  a system without one is `CONVERT_NO_CALL_KIND`.
- **`seq`** starts at 1 in every system and grows by one for every EVENT and RECEIVED record of that system.
- **Time** (`convert_time`): `WHEN` gives the old record's own stamp in seconds; `RULES` takes the call's `now_utc`
  inside a call run, else the time of the previous record written in the same system (a delivery included), else
  `INT64_MIN` (unknown); `EXACT` gives `time_us` as it is (the second pass uses it). Seconds become microseconds by a
  checked multiplication: a stamp outside `INT64_MIN / 10^6 .. INT64_MAX / 10^6` is `CONVERT_TIME` with the stamp
  in `value`. A delivery keeps its origin's time. Times need not grow.
- **Deliveries.** For every EVENT and every route of the application whose `from` and `from_kind` match, a RECEIVED
  record in the target system: the route's `into_kind`, the origin's system, `seq` and offset, the same payload and
  time, `cause` 0, in the next group, in the order of their origins.
- **Checks.** Every record written (events, `imported_call`, deliveries against the target kind's entry, the second
  pass) passes `evcat_layout` (`CONVERT_LAYOUT`, with `validity`) and `evcat_values` (`CONVERT_RANGE`, with
  `system`, `kind`, the field's name, `in_tail` and the raw value in `value`: unsigned, or the two's complement of
  a signed field). The fix is a catalog change that widens the range; the data is never changed. A kind of the
  runtime scope or with no entry in its system is `CONVERT_KIND`.
- No byte of the raw file reaches an event: payloads come from the mappings only, and a delivery copies its
  origin's payload from the frame's own staging area.

## The file

`<name>.part<k>`, the first `k` from 1 to 9999 with no file of that name (`CONVERT_NAMES` when none is free), so a
rerun never opens a file an earlier run left: `name` is at most 46 bytes. `name` itself must not exist
(`CONVERT_EXISTS`, checked before the scan and again before the move); the frame never replaces a file.

1. `rawfile_open` with `import`: the header and the group of the begun IMPORT mark in the one `replace` that creates
   the file (ruling Q3).
2. The converted groups and their delivery groups.
3. **Second pass** (only when some mapping has `after`): with every group committed, `evreplay_run` in `fold_only`
   mode reads the temporary file (read-only, nothing cut, no side file) with the application; each `after` reads
   `evreplay_selector` and `evreplay_state` and emits (night figures, `port.md` 7.2); those events form their own
   group, their deliveries the next. A replay that is not `EVREPLAY_SAME` is `CONVERT_PASS` with `replay`.
4. The ended IMPORT mark alone in the last group: the system count of the application and each system's last `seq`.
5. A verification `evreplay_run` (strict, not `fold_only`) of the closed file must be `EVREPLAY_SAME` and fold
   exactly the records written, else `CONVERT_REPLAY`.
6. The mover renames the file to `name` (`CONVERT_MOVE` when it fails). `ports_kfs_t` has no rename, so the binary
   gives one (`renameat` in one directory).

| The converter dies | Left behind | Next |
|---|---|---|
| before step 1 completes | nothing | a rerun starts at the same temporary name |
| between the begun mark and the ended mark | `<name>.part<k>` with the begun mark and maybe more groups or a torn group | a host refuses it (`EVHOST_LINKS`), replay is `EVREPLAY_IMPORT`; a rerun writes `<name>.part<k+1>` and never opens it |
| after the ended mark, before the rename | a whole converted file under the temporary name | `name` does not exist; a rerun converts again |
| in the rename | `name` absent or whole (an atomic rename) | as above, or done |

The temporary file is never removed by the frame; the operator removes what a failed run left (`report.temporary`
names it).

One plan per run (ruling CJ1). Setup builds the replay plan once with `evreplay_plan` (strict `evplan_build`:
`evreach_check`, `evwire_check`, `evcat_check` of every catalog) into the frame's own `evreplay`; the fold-only pass
of step 3 and the verification of step 5 reuse it, each clearing the states first. A run that reaches both replays
now checks the catalogs once instead of three times (once instead of twice without an `after`). When the plan cannot
be built, setup falls back to `evwire_check` alone and each replay builds its own plan, so every result and report
is what it was: a broken wiring is still `CONVERT_WIRING` with the `evwire_check` report, a plan that fails beyond
the wiring still fails the replay. Proof of equal outputs: the result, the report (every field, `field` by its
text) and the bytes of the converted file, folded into one digest per `convert_run`, were identical before and after
over 1,995 runs: the venue, money and books fuzz corpora of 200,000 runs (1,152 inputs) and every converter test
that converts through a kit (35 test programs, 843 runs).

## Results

| Result | When |
|---|---|
| `CONVERT_ARG` | NULL frame or configuration, a name empty or too long, a missing port or mover, group or window sizes `evreplay` refuses, memory short or unaligned, more than 16 mappings, a mapping without `claims` or `record`, `convert_emit` outside a callback or with a NULL payload of non-zero length, an unknown time rule |
| `CONVERT_WIRING` | the application fails `evwire_check` in strict mode (`report.wiring`) |
| `CONVERT_CALL_ENTRY`, `CONVERT_EXISTS`, `CONVERT_NAMES` | as above |
| `CONVERT_OLD_MISSING`, `CONVERT_OLD_IO`, `CONVERT_OLD_CORRUPT` | the old log is absent, unreadable or damaged |
| `CONVERT_UNMAPPED`, `CONVERT_CLAIMS` | a kind no mapping claims or two claim (scan), or a mapping refuses a record |
| `CONVERT_CALL`, `CONVERT_NO_CALL_KIND`, `CONVERT_KIND`, `CONVERT_LAYOUT`, `CONVERT_RANGE`, `CONVERT_TIME`, `CONVERT_FULL` | as above |
| `CONVERT_MAPPING` | a mapping's own refusal |
| `CONVERT_FILE` | a `rawfile` failure (`report.file`) |
| `CONVERT_PASS`, `CONVERT_REPLAY`, `CONVERT_MOVE` | as above |

Every failure before step 1 writes nothing in `files`; every failure after it leaves the temporary file and no file
called `name`. `report.events`, `deliveries` and `groups` (the begun group included) count what was committed.

## Tests (on the fixture application of `tests/fixture_app.c`: systems `east` and `west`, routes from `east`)

| File | Proves |
|---|---|
| `tests/convert_old_test.c` | `cuts_a_torn_tail_of_the_old_log_in_memory` (a partial record, a whole last record with a bad trailer), `the_old_log_is_never_written` (no step on the old log's port, bytes equal, on success and on failure), `a_corrupt_record_stops` (nothing written), a sealed record out of sequence, a bad header, a missing log, an empty log, a record past the first window |
| `tests/convert_groups_test.c` | `seq_starts_at_one_per_system`, `called_becomes_imported_call_per_system`, `deliveries_are_in_a_later_group`, `head_time_is_the_old_stamp`, a stamp out of range, a plain run split, a call group too large |
| `tests/convert_file_test.c` | `the_file_is_created_with_the_begun_mark`, `ended_mark_last`, `a_file_cut_before_the_ended_mark_is_refused_by_a_host`, `the_result_replays_same` (and a host opens it), `no_raw_file_bytes_in_any_event` |
| `tests/convert_check_test.c` | `every_record_is_value_checked` (`imported_call`, a held record at the flush, the second pass, a short payload), `a_value_out_of_range_stops_with_kind_field_and_value`, `an_unmapped_kind_stops_with_its_id`, misplaced calls, `imported_call` entries, claims, arguments, an existing output |
| `tests/convert_pass_test.c` | `a_fold_only_pass_reads_the_file_being_written`, a pass that emits nothing, the pass memory |
| `tests/convert_crash_test.c` | `a_crash_at_every_write_point_leaves_no_output` (`SIMFS_FAULT_DIE` at every step of a run; the output is absent or equal to a clean run's, byte for byte), `a_rerun_never_opens_an_earlier_temporary_file` |
| `tests/convert_fuzz.c` | the old log from fuzz bytes (raw, behind a valid header, or built from records with damage): the old log is never written, the scan accounts for every byte, only the expected failures occur, a file exists exactly on success and then replays `SAME` with every delivery folded |
