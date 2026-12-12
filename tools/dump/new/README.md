# dump/new: the new side's state as text lines (T607b, T617c, T635c, T651d, T678b)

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
then, only when the writer's families hold `DUMP_NEW_VENUE` (`dump_new_config.families`, `dump_new_families`), Venue's other
families (T617c: `feedback.*`, `shifts.*`, `contracts.*`, the same lines as `tools/dump/old` prints with `DUMP_OLD_VENUE`, then the derived
`labour.*` and `money.venue_*` lines, which have no old counterpart), then `notify.*` and `front.*` with `DUMP_NEW_NOTIFY`, then
Money's lines with `DUMP_NEW_MONEY` (T651d: printed by `money/`, set as `dump_new_config.money`; without it `DUMP_NEW_ARG`), the
`viva_sync.*`, `outside_venue.*` and `outside_money.*` lines with `DUMP_NEW_OUTSIDE` (T678b), the four `sync.*` lines, then one `initial` line per
starting-empty selector. The default (`DUMP_NEW_PHASE3`, 0) prints what T607b printed, because the committed golden texts are pinned to it.

| Line | Source |
|---|---|
| `calendar.brand`, `calendar.event`, `calendar.series`, `calendar.counts` | `venue.calendar` (`venue_calendar_*` accessors) |
| `people.person`, `people.counts` | `venue.people` |
| `reservations.record`, `reservations.change`, `reservations.counts` | `reservations.book` (`resv_view_text`, `resv_outbound_of`, `resv_counts`) |
| `feedback.request`, `feedback.comment`, `feedback.change`, `feedback.counts` | `feedback.book` (`requests_*` accessors): keys, order and escapes of the old dump (`tools/dump/old/README.md`) |
| `shifts.position`, `shifts.defaults`, `shifts.line`, `shifts.event`, `shifts.row`, `shifts.note`, `shifts.counts` | `staff.roster` |
| `contracts.contract`, `contracts.role`, `contracts.approval`, `contracts.row`, `contracts.staged`, `contracts.counts` | `staff.contracts`; `approved_on` is the stored local day (the old side derives it from `decided_utc`); the shifts staging is old only and is printed by neither side |
| `labour.raised` (kind, subject as hex), `labour.counts` (raised, pending, raised_full, pending_full, ignored) | `staff.labourwatch_raises`: the raised set, sorted by kind then subject (derived; no old line: its old side is `notify_raised` of the notify slice) |
| `money.venue_night`, `money.venue_hour`, `money.venue_device`, `money.venue_counts` | `venue.money` (derived copy of Money's facts; compared with its owner's old lines `money.sales_hour` and `books.device` by `the_venue_copy_of_money_matches_the_old_money_lines`) |
| `money.*`, `cash.*`, `pos.*`, `bank.*`, `invoices.*`, `books.*`, `monthend.*` | Money's 12 compared selectors (T651d, `money/README.md`): keys, order and escapes of the old dump with `DUMP_OLD_MONEY` |
| `payreq.raised`, `watch.raised`, `monthcheck.raised`, `monthchange.raised` (kind, subject as hex) and their `*.counts` (raised, pending, pending_full, ignored) | `bank.payreq_raises`, `invoices.watch_raises`, `books.monthcheck_raises`, `books.monthchange_raises`: the raised sets (derived; their old side is `notify_raised`) |
| `viva_sync.raised` (kind 3329, subject: adapter 4 and the night, as hex), `viva_sync.counts` (raised, pending, ignored, `rest_initial`) | `viva.sync` (T678b, only with `DUMP_NEW_OUTSIDE`): the raised nights in night order (derived; the old side is `notify_raised`); `rest_initial` is 1 when every byte of the state but the raised book, its counts and the pending raises is zero (7.3: the sync state apart from the raised set starts empty) |
| `outside_venue.event`, `.series`, `.record`, `.change`, `.counts` | `outside.venue` (T678b, derived copy of Venue's calendar and reservations): the event, series and change lines have the keys of `calendar.event`, `calendar.series` and `reservations.change`; a record line has the keys of `reservations.record` up to `texts` (the copy keeps no record texts, cancel or outside marks, flags) |
| `outside_money.item`, `.group`, `.category`, `.change`, `.receipt`, `.sales_night`, `.card_night`, `.wallet`, `.counts` | `outside.money` (T678b, derived copy of Money's POS, sales, card and wallet facts): an item line has `key`, `pos_id`, `flags`, `inv` of `pos.item`; group, category, change, receipt and wallet lines have the keys of `pos.group`, `pos.category`, `pos.change`, `money.sales_receipt`, `bank.wallet`; a night line has the `night` of `money.sales_night` (receipt nights only) or `bank.card_night` |
| `money_venue.event`, `money_venue.person`, `money_venue.counts` | `money.venue` (derived copy of Venue's calendar and people; the event and person lines have the keys of `calendar.event` and `people.person`) |
| `notify.record`, `notify.counts` | `notify.list` (`alerts_*` accessors; T635c, only with `DUMP_NEW_NOTIFY`): keys, order and escapes of the old dump (`tools/dump/old/README.md`); `rejected` is the list's `n_refused` |
| `front.person`, `front.people_counts` | `front.people` (derived copy of Venue's people; T635c, only with `DUMP_NEW_NOTIFY`): `front.person` has the keys of `people.person`, `front.people_counts` has people and rejected (the copy's own unapplied count); no old line, the person lines are compared with `people.person` |
| `sync.icash`, `sync.d1`, `sync.access`, `sync.viva` | constants `initial=1`: Money and Outside are placeholders in phase 3 (ruling AZ1) with no state to check; phase 4 replaces each by the check of its selector |
| `initial system="<system>" selector="<subsystem>/<name>" bytes=<n> initial=<0 or 1>` | one per starting-empty selector; `initial=1` when the state equals the instance's initial content (zeroes when it has none) |

An `initial` line is not in the old dump. A comparison with the old dump leaves the `initial` lines out and checks that each
ends `initial=1` (the converted seed has no `rt.started`, so even `call.starts` is initial). After a live run a mark such as
`call.starts` is `initial=0`: that is state, not a difference.

## Selectors and classes (port.md 7.3)

`dump_new_walk` visits every selector of every instance of every system of the application (shared instances included).
`dump_new_classify` stops with `DUMP_NEW_UNCLASSIFIED` on one that is in no row of `dump_new_rows`
(`every_selector_is_classified`); no row may be unused (`every_class_row_names_a_selector_of_the_application`). The club
application has 91 selectors: Venue 24, Money 32, Outside 23, Front 12 (36 before Money and Outside replaced their placeholders, T650c).
Of Money's and Outside's 54, the 24 of shared modules (`declare.*` and `call.starts` of each Money subsystem and of Outside `sync`,
`outcall.*` of `icash`, `d1`, `viva`) are rows already there; Money's other 16 are compared or derived since T651d; of Outside's 14, `viva.sync` and the copies
`outside.venue` and `outside.money` are derived and 11 start empty since T678b (ruling CM2); the fourth class, not compared yet,
is empty:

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
| `feedback.book` | Venue `feedback/requests` | compared (7.3: `requests`) | `feedback.*` (T617c) |
| `staff.roster`, `staff.contracts` | Venue `staff/shifts`, `staff/contracts` | compared (7.3: `shifts`, `contracts`) | `shifts.*`, `contracts.*` (T617c) |
| `staff.labourwatch_raises` | Venue `staff/labourwatch` | derived (7.3: a raiser's raised set) | `labour.*` (T617c) |
| `venue.money` | Venue, shared | derived (7.3: a copy of another system's facts) | `money.venue_*` (T617c) |
| `notify.list` | Front `notify/alerts` | compared (7.3: the `notify` states) | `notify.*` (T635c) |
| `front.people` | Front, shared | derived (7.3: a copy of another system's facts) | `front.*` (T635c) |
| `money.sales_shared`, `money.forecast`, `money.ledger_shared`, `pos.menu`, `money.bank`, `bank.wallet`, `bank.payreq_reasons`, `money.invoices`, `books.book`, `books.matches`, `books.fiscal`, `books.months` | Money (12) | compared | `money.sales_counts`, `money.forecast_counts`, `cash.counts`, `pos.counts`, `bank.card_counts`, `bank.wallet_counts`, `bank.request_counts`, `invoices.counts`, `books.bank_counts`, `books.recon_counts`, `books.fiscal_counts`, `monthend.counts` (T651d) |
| `bank.payreq_raises`, `invoices.watch_raises`, `books.monthcheck_raises`, `books.monthchange_raises` | Money | derived (7.3: a raiser's raised set) | `payreq.counts`, `watch.counts`, `monthcheck.counts` (T651d), `monthchange.counts` (P744) |
| `money.venue` | Money, shared | derived (7.3: a copy of another system's facts) | `money_venue.counts` (T651d) |
| `icash.sync`, `icash.session`, `icash.menu`, `icash.receipts`, `icash.tills`, `d1.sync`, `d1.walk`, `d1.brands`, `viva.walk`, `viva.config`, `outside.status` | Outside | starting empty (7.3: the sync states, parse walks, configuration; none stored, 7.2) | `initial` (T678b) |
| `viva.sync` | Outside `viva` | derived (7.3: a raiser's raised set) | `viva_sync.counts` (T678b) |
| `outside.venue`, `outside.money` | Outside, shared | derived (7.3: a copy of another system's facts; ruling CM2) | `outside_venue.counts`, `outside_money.counts` (T678b) |

A row not compared yet (`DUMP_NEW_NOT_COMPARED_YET`) names, in its fourth field `compared_by`, the task that compares it; it has
no `printed` line and the dump prints nothing for it, neither a counts line nor an `initial` line. Only those rows name a task
(`only_a_row_not_compared_yet_names_the_task_that_compares_it`), and the class holds no selector of Venue or Front, so none of
`notify` (`the_not_compared_yet_class_is_empty_for_venue_notify_and_front`, which since T651d also requires none of Money). T677a–d move
Outside's rows to compared.

Each row of `dump_new_rows` has a third field, `printed`: the name of the first line (a counts line) its printer always
prints, or NULL for a starting-empty selector and for the two Front selectors that have no printer yet. Ruling BN4 named seven
selectors without a printer; Venue's are the five rows above (`feedback.book`, `staff.roster`, `staff.contracts`,
`staff.labourwatch_raises`, `venue.money`; BN4 says six, there are five in the application), and each now has its printer.
The two left, Front's `notify.list` and `front.people`, have their printers since T635c (`dump_new_notify.c`, `dump_new_front_people.c`):
every compared and derived row now has a `printed` line, and the Front selectors are walked by `every_front_selector_is_classified_and_has_a_printer`.
`front.people` is not starting empty: a converted or live `people.added` reaches it by the route Venue to Front (port.md 2.3, 7.1). The row names are the declared names of the
modules; 7.3 names modules (`caller.directory`, `outcall.queue`), not selectors, in two places.

## Tests

| Target | Proves |
|---|---|
| `dump_new_line_test` | the writer (the old writer's cases) |
| `dump_new_frame_test` | `an_empty_file_dumps_initial_states`, `no_side_file_is_written` (no fsync, same file bytes and names, a torn tail kept and reported), a missing file, too little memory, bad arguments, a refusing sink |
| `dump_new_classes_test` | `every_selector_is_classified` (91 selectors, 19 compared, 11 derived, 61 starting empty, 0 not compared yet), no stale row, an application with other selectors stops with `DUMP_NEW_UNCLASSIFIED`; `every_venue_selector_is_classified_and_has_a_printer` (24 selectors of the Venue system found by the walk, each in a class, the 8 compared or derived ones each with a printer whose counts line the dump holds); `every_front_selector_is_classified_and_has_a_printer` (12 Front selectors); the class not compared yet, empty for Venue, `notify`, Front and Money, and now empty; no key left out of the comparison is the counts line of a compared row or a key of any old golden |
| `dump_new_outside_test` (T678b) | `old_and_new_dumps_equal_for_viva_raises` (a log of `fixture_viva_raises(3)`: three failing nights of adapter 4, one of adapter 2, one done; dumped new with `DUMP_NEW_NOTIFY | DUMP_NEW_OUTSIDE`, equal line for line to `golden/viva.dump`), `viva_syncs_raised_set_is_derived_and_equals_notify_raised` (every old `notify.record` of kind 3329 and adapter 4 is a raised line and there is no other; the adapter 2 record is counted ignored), 64 nights all raised, `every_outside_selector_is_classified` (23: 20 starting empty, 3 derived), `other_outside_selectors_are_initial_after_a_conversion` (the 20 `initial` lines of Outside equal 1 after the viva, Money, rich and Venue logs) |
| `dump_new_outside_copy_test` (T678b) | every `outside_venue.*` line of the rich log held field for field by a `calendar.event`, `calendar.series`, `reservations.record` or `reservations.change` line of `golden/rich.dump`, as many as the owner's; every `outside_money.*` line of the Money log held by a `pos.*`, `money.sales_receipt`, `money.sales_night`, `bank.card_night` or `bank.wallet` line of `golden/money.dump` (all but the sales nights as many as the owner's); the copies' counts equal the owners' old counts |
| `dump_new_money_test` (T651d) | `old_and_new_dumps_equal_for_money` (a log of `fixture_sales`, `fixture_ledger`, `fixture_pos`, `fixture_bank`, `fixture_invoices`, `fixture_books`, `fixture_recon`, `fixture_month_end` and `fixture_money_raises`, converted by `tools/convert/money` and `tools/convert/books` (and `front` for the notify records), dumped new with `DUMP_NEW_NOTIFY | DUMP_NEW_MONEY`, equal line for line to `golden/money.dump`), pins per family, `every_money_selector_is_classified_and_has_a_printer` (32 selectors, 17 printable, each printed), a missing Money printer |
| `dump_new_money_derived_test` (T651d) | `raised_sets_equal_notify_raised_of_the_old_dump` (every `notify.record` of the old dump of a payreq, watch, monthcheck or monthchange kind is a raised line, and each family has no other; the counts equal), the venue copy of Money against `money.sales_hour` and `books.device`, the Money copy of the venue against `calendar.event` and `people.person` of `golden/rich.dump` |
| `dump_new_seed_test` | `old_and_new_dumps_of_the_phase3_seed_are_equal`: the seed log of `tools/parity/old` converted by `tools/convert` (frame and Venue mapping), dumped new, equal line for line to the old dump |
| `dump_new_venue_test` | `old_and_new_dumps_equal_for_feedback_shifts_and_contracts` (a log of `fixture_feedback`, `fixture_shifts`, `fixture_contracts` and the people, converted by `tools/convert/venue`, dumped new with `DUMP_NEW_VENUE`, equal line for line to `golden/venue.dump`), one pin test per family, a cut text, the families left out by default, an empty log |
| `dump_new_labour_test` | `labourwatchs_raised_set_is_derived_and_equals_notify_raised`, the derived lines, a pair neither side holds |
| `dump_new_notify_test` (T635c) | `old_and_new_dumps_equal_for_notifications` (a log of `fixture_people`, `fixture_notifications` and `fixture_notify_states`: six opened (five listed, a duplicate ignored), three done (one with a note of three parts), a repeated done ignored, two rejections; converted by `tools/convert/venue` and `tools/convert/front`, dumped new with `DUMP_NEW_NOTIFY`, equal line for line to `golden/notify.dump`), the pinned records and counts, the note of several parts, `the_front_copy_holds_the_owners_person_lines`, the families left out by default, an empty log, the file unchanged |
| `dump_new_rich_test` | the same for a small log made by `fixture/` that fills every kind of line: brands, series, events with and without texts, a removed event, people renamed and removed, reservations with all five texts and a 3-part note, a cancelled one, waiting, failed and applied changes, a booking, a change text, a change from outside, rejections, UTF-8 and escaped bytes |
| `golden/golden_old_test` | the other half (now also `venue.dump`, the old dump with `DUMP_OLD_VENUE` of the log of the Venue fixture, and `notify.dump`, the old dump with `DUMP_OLD_NOTIFY` of the log of `fixture_people`, `fixture_notifications` and `fixture_notify_states`; `golden_old_main notify > golden/notify.dump`, `viva.dump`, the old dump with `DUMP_OLD_NOTIFY` of `fixture_viva_raises(3)`'s log (`golden_old_main viva`), and `money.dump`, the old dump with `DUMP_OLD_NOTIFY | DUMP_OLD_MONEY` of the Money fixture's log, `golden_old_main money > golden/money.dump`): the goldens are what the old runner and the old dump produce |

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
`src/dump_new_calendar.c`, `_people.c`, `_reservations.c`, `_feedback.c`, `_shifts.c`, `_roster.c`, `_contracts.c`, `_labour.c`, `_money.c` (printers; `src/dump_new_staff.h` is shared by the two roster files), `src/dump_new_sync.c`, `src/dump_new_run.c`.
`money/` (T651d) holds Money's printers in a package of its own (it keeps `dump_new` under the module size; read `money/README.md`).
`fixture/` is the log builder of the rich test and the notify strip (and of Money's log, `dumpfixture_money.c`, `_pos.c`, `_bank.c`, `_books.c`, `_recon.c`, `_close.c`), `golden/` the goldens and their old half, `tests/` the new tests
and `tests/dumpkit.c`, the test kit (converts a log into a simulated file, dumps it, compares with a golden).

## Venue's families (T617c)

`golden/venue.dump` is the old dump (`golden_old_main venue > golden/venue.dump`, families `DUMP_OLD_VENUE`) of the log that
`fixture_people`, `fixture_feedback`, `fixture_shifts` and `fixture_contracts` write (invented data only: four requests, one of
them cut in its body; two positions, two default sets, a frozen event, notes; two contracts, two approvals, a staged third
month). The new side converts the same log plus four notification records (`fixture_notifications`, old kind `0x0B40`):
`tools/convert/front` writes each as a Front `notify.opened`, and the frame delivers it to
`staff.labourwatch` by the routes of the club application (7.1). They change no compared line.
`labourwatch_raised_set` is compared with the notify side's lines since T635c: `labourwatchs_raised_set_is_derived_and_equals_notify_raised`
reads the `labour.raised` lines and the `notify.record` lines of the dump (families `DUMP_NEW_VENUE | DUMP_NEW_NOTIFY`) and requires every raised
pair to be listed by a notify record and every labour-kind record to be a raised pair. The four notifications of that log are real old
records for `tools/convert/front` now (`fixture_notifications`, old kind `0x0B40`; same kinds, subjects and titles), no longer a kind of the kit.

The lines `labour.*` and `money.venue_*` are new only: the kit keeps them apart from the compared lines
(`dumpkit_derived_count`, `dumpkit_derived_line`) so the byte comparison with the old text covers what the old dump prints.

### Lines left out of the byte comparison

The kit leaves out of the comparison exactly the lines whose key (the text before the first space) is in `dump_new_no_old_keys`
(`dump_new_has_no_old_line`): `labour.raised`, `labour.counts`, `money.venue_night`, `money.venue_hour`, `money.venue_device`,
`money.venue_counts`, `front.person`, `front.people_counts`, `payreq.raised`, `payreq.counts`, `watch.raised`, `watch.counts`,
`monthcheck.raised`, `monthcheck.counts`, `monthchange.raised`, `monthchange.counts`, `money_venue.event`, `money_venue.person`, `money_venue.counts`. These are classed derived
with no old line: the old dump prints no `labour.*` or `*.raised` (their old side is `notify_raised` of the notify slice), and
no copy line (a copy is compared with its owner's lines by the derived tests). Any other line, `money.other` or `labour.other` included, is compared
(`only_lines_classed_without_an_old_line_are_left_out`), and the list holds no counts key of a compared selector and no key of any
old golden (classes test). The old Money dump prints no `money.venue_*` line, so those keys stay in the list.

## Outside (T678b)

Every Outside selector is in a class. The sync, session, walk, configuration and status states start empty (none is stored, 7.2;
D14), and after a conversion of each fixture log their `initial` lines end `initial=1`. `viva.sync` is derived: its raised book
(`viva_sync_raised`) is compared with the old notify slice's records of kind `0x0D01` whose subject is adapter 4 and a night (the
only pairs `viva_sync` raises). Ruling CM:

- CM1: `viva_sync` keeps 64 raised nights and replaces the oldest, where the old `vivasync` asked `notify_raised`, which holds every
  record. The cap is accepted because `tools/convert/front` stops on a 65th distinct adapter-4 failing night
  (`viva_failing_nights`), so 7.3 holds for every log the converter accepts; 64 nights convert and are all raised
  (`sixty_four_failing_nights_are_all_raised` here, `sixty_four_viva_failing_nights_convert` there).
- CM2: `outside.venue` and `outside.money` are not initial after a conversion (they copy the converted calendar, reservation and
  Money facts); they are derived copies, printed with the subset of their owners' lines they hold and compared with the old
  lines (`dump_new_outside_copy_test`).
