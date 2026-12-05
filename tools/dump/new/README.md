# dump/new: the new side's state as text lines (T607b)

The new side of the state comparison of `plan/wave5/port.md` sections 6 and 7.3 (ruling AI4). `dump_new_run` folds a raw
event file of the club application (`apps/club/app`) with `evreplay_run` in `fold_only` mode, resolves every selector with
`evreplay_selector` and `evreplay_state`, and prints the same lines as `tools/dump/old` (T607a: read its README for the line
format; this package shares it byte for byte) from the new states. The file is opened read-only through
`evreplay_run`: a torn tail is reported (`report.replay.torn_bytes`) and never cut, and nothing is written (the test
`no_side_file_is_written`). The package depends on no old code, so it links into the new runner; the old dump (`dump_old`)
is another program, because the old and the new `resv` symbols clash (port.md 6.1).

## Use

```c
static dump_new_work work;
dump_new_config config = {.application = &club_application, .files = files, .file_name = name, .tables = club_host.tables,
                          .memory = memory, .memory_bytes = sizeof memory, .scratch = club_host.scratch,
                          .scratch_bytes = club_host.scratch_bytes, .group_bytes = club_host.group_bytes,
                          .window_bytes = club_host.window_bytes, .sink = {context, line}, .work = &work};
dump_new_report report;
dump_new_rc result = dump_new_run(&config, &report);
```

`memory` holds a replay (`evreplay_memory_bytes`, 8,757,328 bytes for the club template). `sink.line(context, text)` receives
each line without its newline and returns false to stop (`DUMP_NEW_SINK`). `DUMP_NEW_REPLAY`: the replay did not end `SAME`
(`report.replay.result` says why). `DUMP_NEW_UNCLASSIFIED`: a selector of the application is in no class (`report.system`,
`report.selector`). `DUMP_NEW_SELECTOR`: a selector did not resolve through `evreplay_selector`/`evreplay_state` or has another
size than its declaration. `DUMP_NEW_LINE_TOO_LONG`: a line above 8,192 bytes (never cut).

## What is printed

In this order: the compared selectors (calendar, people, reservations: the lines of the old dump, same keys, same order),
the four `sync.*` lines, then one `initial` line per starting-empty selector.

| Line | Source |
|---|---|
| `calendar.brand`, `calendar.event`, `calendar.series`, `calendar.counts` | `venue.calendar` (`venue_calendar_*` accessors) |
| `people.person`, `people.counts` | `venue.people` |
| `reservations.record`, `reservations.change`, `reservations.counts` | `reservations.book` (`resv_view_text`, `resv_outbound_of`, `resv_counts`) |
| `sync.icash`, `sync.d1`, `sync.access`, `sync.viva` | constants `initial=1`: Money and Outside are placeholders in phase 3 (ruling AZ1) with no state to check; phase 4 replaces each by the check of its selector |
| `initial system="<system>" selector="<subsystem>/<name>" bytes=<n> initial=<0 or 1>` | one per starting-empty selector; `initial=1` when the state equals the instance's initial content (zeroes when it has none) |

An `initial` line is not in the old dump. A comparison with the old dump leaves the `initial` lines out and checks that each
ends `initial=1` (the converted seed has no `rt.started`, so even `call.starts` is initial). After a live run a mark such as
`call.starts` is `initial=0`: that is state, not a difference.

## Selectors and classes (port.md 7.3)

`dump_new_walk` visits every selector of every instance of every system of the application (shared instances included).
`dump_new_classify` stops with `DUMP_NEW_UNCLASSIFIED` on one that is in no row of `dump_new_rows`
(`every_selector_is_classified`); no row may be unused (`every_class_row_names_a_selector_of_the_application`). The money (2) and
outside (3) placeholders have no selector (ruling AZ1). The club application has 36 selectors (20 before Venue's other three subsystems and Front's `notify`):

| Selector | Where | Class | Printed as |
|---|---|---|---|
| `venue.calendar` | Venue, shared | compared | `calendar.*` |
| `venue.people` | Venue, shared | compared | `people.*` |
| `reservations.book` | Venue `reservations/resv` | compared | `reservations.*` |
| `people.seed` | Venue `people/people` | starting empty | `initial` |
| `declare.table`, `declare.progress` | Venue `people` and `reservations`, Front `mcp` (6 of them) | starting empty | `initial` |
| `call.starts` | Venue `people` and `reservations` (`call.unwrap_1`, the marks) | starting empty | `initial` |
| `caller.emails` | Front (`caller.directory`) | starting empty | `initial` |
| `endpoints.table` | Front | starting empty | `initial` |
| `signin.keys`, `signin.limiter`, `signin.pace` | Front (`signin`, `signin.fetch`) | starting empty | `initial` |
| `outcall.calls`, `outcall.blobs` | Front (`outcall`: 7.3's `outcall.queue`) | starting empty | `initial` |
| `mcpserve.calls` | Front | starting empty | `initial` |
| `feedback.book` | Venue `feedback/requests` | compared (7.3: `requests`) | not yet: T617c |
| `staff.roster`, `staff.contracts` | Venue `staff/shifts`, `staff/contracts` | compared (7.3: `shifts`, `contracts`) | not yet: T617c |
| `staff.labourwatch_raises` | Venue `staff/labourwatch` | derived (7.3: a raiser's raised set) | not yet: T617c |
| `venue.money` | Venue, shared | derived (7.3: a copy of another system's facts) | not yet: T617c |
| `notify.list` | Front `notify/alerts` | compared (7.3: the `notify` states) | not yet: T635c |
| `front.people` | Front, shared | derived (7.3: a copy of another system's facts) | not yet: T635c |

The phase 3 selectors have no derived one. The seven selectors of Venue's other subsystems and Front's `notify` take
7.3's classes; their lines come with the dump tasks of their families (T617c, T635c), so until then the dump prints
nothing for them and a comparison does not cover them. `front.people` is not starting empty: a converted or live
`people.added` reaches it by the route Venue to Front (port.md 2.3, 7.1). The row names are the declared names of the
modules; 7.3 names modules (`caller.directory`, `outcall.queue`), not selectors, in two places.

## Tests

| Target | Proves |
|---|---|
| `dump_new_line_test` | the writer (the old writer's cases) |
| `dump_new_frame_test` | `an_empty_file_dumps_initial_states`, `no_side_file_is_written` (no fsync, same file bytes and names, a torn tail kept and reported), a missing file, too little memory, bad arguments, a refusing sink |
| `dump_new_classes_test` | `every_selector_is_classified` (36 selectors, 7 compared, 3 derived, 26 starting empty), no stale row, an application with other selectors stops with `DUMP_NEW_UNCLASSIFIED` |
| `dump_new_seed_test` | `old_and_new_dumps_of_the_phase3_seed_are_equal`: the seed log of `tools/parity/old` converted by `tools/convert` (frame and Venue mapping), dumped new, equal line for line to the old dump |
| `dump_new_rich_test` | the same for a small log made by `fixture/` that fills every kind of line: brands, series, events with and without texts, a removed event, people renamed and removed, reservations with all five texts and a 3-part note, a cancelled one, waiting, failed and applied changes, a booking, a change text, a change from outside, rejections, UTF-8 and escaped bytes |
| `golden/golden_old_test` | the other half: the goldens are what the old runner and the old dump produce |

The old and the new `resv` cannot be linked into one program, so the old half is a committed golden (the precedent of
`tools/parity/golden`): `golden/seed.dlog` (what `parity_old seed <directory>` writes, 449,104 bytes), `golden/seed.dump` (the old
dump of it) and `golden/rich.dump` (the old dump of `fixture/`'s log). `golden/golden_old_test` links old code and proves each
golden against the old programs; the new tests link none and compare with them. To regenerate after a change of the old code:
`parity_old seed <dir>` and copy `club.dlog` to `golden/seed.dlog`, then `golden_old_main seed > golden/seed.dump` and
`golden_old_main rich > golden/rich.dump` (`empty` prints the dump of an empty log).

### The seed's first record

The phase 3 seed written by `parity_old seed` begins with a `notify` record (old kind `0x0B40`, "Unmatched money 2025-05": the
old month check raises it at the import time). T606b maps no notify kind, so `convert_run` stops with `CONVERT_UNMAPPED` on
the whole seed. The tests drop exactly that record before converting and before the old dump of the golden
(`fixture_without_notify_head`: first record of the notify base, `first_seq` raised by one, header CRC recomputed; anything
else is refused). The records left are the 20 events, the brand, the 128 people and the 2,000 reservations. T600c (`starts_from_a_converted_seed`) and the cases that
convert the seed meet the same record.

## Files

`dump_new.h` (the interface), `src/dump_new_line.c` (the writer), `src/dump_new_classes.c` (the table), `src/dump_new_walk.c`
(every selector), `src/dump_new_initial.c` (classification and `initial` lines), `src/dump_new_state.c` (a state by name),
`src/dump_new_calendar.c`, `_people.c`, `_reservations.c` (printers), `src/dump_new_sync.c`, `src/dump_new_run.c`.
`fixture/` is the log builder of the rich test and the notify strip, `golden/` the goldens and their old half, `tests/` the new tests
and `tests/dumpkit.c`, the test kit (converts a log into a simulated file, dumps it, compares with a golden).
