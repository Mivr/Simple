# dump/old: the old server's state as text lines (T607a)

The old side of the state comparison of `plan/wave5/port.md` sections 6 and 7.3 (ruling AI4). `dump_old_run` replays
an old log (`club.dlog` in one directory) into a hub of the old modules (`app_modules`, the registry of
`systems/club/root/app`) and prints one canonical line per record of each slice fed by stored facts, through the old
selector functions where they exist. Phase 3 prints the calendar, people and reservations; T617b adds Venue's feedback, shifts and contracts; T635b adds the notify family (`DUMP_OLD_NOTIFY`); the other
subsystems add a printer to `src/dump_old_printers.c` (the table `dump_old_printers`, in this order: calendar, people,
reservations, feedback, shifts, contracts, notify, sync). The four sync slices are checked, not
printed as state: each must be initial (all bytes zero, the empty state of the hub), and a line says so.

The package links old code and is deleted with it (T695b). The new side, `tools/dump/new`, prints the same lines
from the new states.

## Use

The Venue families (feedback, shifts, contracts) are printed only when asked: `dump_old_families(writer, DUMP_OLD_VENUE)` on the
writer, before `dump_old_run` (which keeps it) or `dump_old_print`; zero, the default, is phase 3 alone. The default run prints exactly the phase 3 lines, so the pinned dumps of other packages (the goldens of
`tools/dump/new`, the parity cases) stay as they are until their tasks ask for the new families (T617c).

```c
static hub_t hub;
static _Alignas(64) unsigned char memory[DUMP_OLD_MEMORY_BYTES];
static dump_old_writer writer;
dump_old_config config = {&hub, memory, sizeof memory, files, sink, &writer};
dump_old_report report;
dump_old_rc result = dump_old_run(&config, &report);
```

`files` is the `ports_kfs_t` of the directory that holds `club.dlog`; `sink.line(context, text)` receives each line
without its newline and returns false to stop (`DUMP_OLD_SINK`). Nothing else is written: the log is read with
`read_at` only. A torn tail is cut in memory (the dlog open is given a `truncate` that changes nothing, `append_sync`
and `remove` that refuse), so a torn log dumps the whole records and `report.torn_bytes` says how much was left out.
A missing log is not created: `DUMP_OLD_OPEN` with `report.files == PORTS_KFS_E_NOT_FOUND`. A corrupt record or an
unknown type is `DUMP_OLD_OPEN` with `report.log`; a hub that does not open (`memory_bytes` below
`dump_old_memory_bytes()`) with `report.hub`. `dump_old_print(writer, report)` prints from any `dump_old_slices` (a
function giving a slice by its sparse id), which is how the printers are tested on folded state and how a dump of
the new runner's slices can be made.

The writer is the dump's working memory (8 KB line, 1,664 bytes of log window): the caller provides it because a
stack frame of the package may not pass 512 bytes. Memory: `hub_t` and `DUMP_OLD_MEMORY_BYTES` (32 MiB, the app's
slice bytes) in static storage. No allocation, no recursion, no writable static data.

## Line format (both sides share it)

A line is a name, then ` key=value` pairs, in the order below; no trailing space. Numbers are decimal (signed ones
with `-` for a negative), ids are lower-case hex of all 16 bytes, a text is in double quotes and every byte outside
`0x20..0x7e`, and the quote and the backslash, is `\xNN` (so UTF-8 is escaped byte by byte, and one NUL inside a
string is `\x00`). A fixed char array is cut at its first NUL (the old fields are NUL padded); a length-carrying
string keeps every byte. A line of more than 8,192 bytes is `DUMP_OLD_LINE_TOO_LONG`, never cut. Within a kind the
lines are sorted by their key (id, person, change number), never by slot, so slot reuse does not show.

| Line | Keys, in order | Source |
|---|---|---|
| `calendar.brand` | brand, name, url_base | brand slots with a non-zero brand, by brand |
| `calendar.event` | id, start, end, brand, extra_brands, status, kind, flags, name, slug, [series] | used entries by id; `series` only when set (`cal_event_series`) |
| `calendar.series` | id, name | series with a non-zero id, by id (`cal_series`) |
| `calendar.counts` | events, series, rejected | `n_events`, `n_series`, `n_rejected` |
| `people.person` | id, active, name, email | persons `1 .. people_count` (`people_exists`, `people_active`, `people_name`, `people_email`) |
| `people.counts` | people, rejected | `people_count`, `n_rejected` |
| `reservations.record` | id, event, table, created, updated, arrival, party, status, lang, texts, cancelled, outside, outside_fields, flags, name, phone, email, notes, cancel_reason | used records by id; the five texts are `resv_view_text` (the record's text, or the newest waiting change's text that covers the field) |
| `reservations.change` | change, state, resv, event, table, at, person, arrival, kind, fields, party, texts, lang, outcome, ready, [name, phone, email, notes, cancel_reason] | change entries not free, by change number then slot; `ready` is `resv_outbound`, the five texts only when it is 1 |
| `reservations.counts` | records, last_change, dropped, rejected, waiting, failed, bookings_waiting, texts_refused | `n_records`, `last_change`, `n_dropped`, `n_rejected`, `resv_counts`, `texts.n_refused` |
| `feedback.request` | id, kind, status, prev_status, author, changed_by, duplicate_of, created, changed, edited, commented, comments, title_complete, title, body_complete, body | requests `1 ..` (`requests_get`), by id; the texts are `requests_title` and `requests_body` (empty when incomplete), the flags `requests_title_complete`, `requests_body_complete` |
| `feedback.comment` | id, request, author, at, complete, text | comment slots in order (id is slot + 1); `requests_comment_complete`, `requests_comment_text` |
| `feedback.change` | index, request, at, by, from, status, duplicate_of, edits, note | history entries in order (index is slot + 1): a status change has `status`, `from` and the note, an edit has `edits` |
| `feedback.counts` | requests, comments, changes, rejected | `n_requests`, `n_comments`, `n_changes`, `n_rejected` |
| `shifts.position` | number, pay_cents, name | positions set (`shifts_position`), by number |
| `shifts.defaults` | series, since, lines, heads | default sets with lines, by series id |
| `shifts.line` | series, index, position, count, start_offset, end_offset | the lines of one default set, in order |
| `shifts.event` | id, start, end, state, rows | roster entries not free, by id; `state` is the stored entry state (open or frozen), not the calendar state |
| `shifts.row` | event, position, slot, flags, person, start_offset, end_offset, pay_cents | the rows of an entry, by position then slot |
| `shifts.note` | event, position, slot, text | notes with a position, by event, position, slot |
| `shifts.counts` | events, series, notes, rejected, unapplied | the slice's counts |
| `contracts.contract` | id, kind, reference_months, person, start_day, end_day, daily_minutes, break_minutes, flags, register_day, medical_day, period_start_day, position | `contracts_get`, by number |
| `contracts.role` | position, role | roles set (position not 0), by position; a role of 0 (none) is printed |
| `contracts.approval` | month, person, shifts, minutes, hash, late, approved_on | approvals, ascending by month; `approved_on` is the local day (offset 7,200 s) of the stored `decided_utc`, 0 if that is not positive |
| `contracts.row` | month, index, start, end, person, position, slot, event_first | the approved rows of each month (`contracts_approved_rows`), in order |
| `contracts.staged` | index, start, end, person, position, slot, event_first | the staging area (rows planned and not yet approved), in order |
| `contracts.counts` | contracts, approvals, rows, rejected, approvals_made, staged, staging_month | the slice's counts |
| `notify.record` | id, kind, state, raised, done, amount, night, done_by, subject, title, note | notifications `1 .. notify_count` (`notify_get`), by number; `title` is `notify_title`, `note` is `notify_note` (empty when none or incomplete), `subject` is hex |
| `notify.counts` | records, open, rejected, ignored | `n_records`, `n_open`, `n_rejected`, `n_ignored` of the list plus `n_ignored` of the note slice |
| `sync.icash`, `sync.d1`, `sync.access`, `sync.viva` | initial=1 | printed when the slice is all zero; otherwise `DUMP_OLD_SYNC` and no line |

Left out on purpose: the `reserved` bytes, the text pool's layout (`used`, `n_blobs`, the stage), the slot an entry
lives in. The text of a change that is not ready cannot be read through a selector, so a text-less change prints
`ready=0` and nothing more.

## Venue's other families: what is old only (T617b)

Port.md 7.3 classes: `requests`, `shifts` and `contracts` are compared. A value held only by the old side is not printed as
it is, or is printed as the value the new state keeps:

- `decided_utc` of an approval is old only (the new approval has no such field); `approved_on` is the new state's local day,
  which the old side derives from it, so the two lines can be equal.
- the staging of default sets (`shifts_staging_t`, rows staged and not yet committed) is old only: the converter joins staged
  rows into the committed `defaults_set` (port.md 7.2), so a log that ends inside a staging has no new counterpart. It is
  not printed. The staging of contracts (`contracts.staged`) is state of both sides and is printed.
- the raised set of `labourwatch` (class derived) has no old slice of its own: today's raiser asks `notify_raised` of the notify
  slice (`contracts_watch.c`). Its old side is the notify dump (T635b) over every (kind, subject) of that slice, so this
  package prints no `labour.*` line; T617c compares the derived set with `notify_raised` through that dump.
- `n_unapplied` of the new feedback book and the textual pools are new only; the old counts are printed.

## The notify family (T635b)

Printed only with `dump_old_families(writer, DUMP_OLD_NOTIFY)` (flag 2; `DUMP_OLD_VENUE` alone does not print it), after the
Venue families and before `sync`. Two slices feed it: the list (`NOTIFY_SLICE`) and the notes (`NOTIFY_NOTES_SLICE`). Port.md 7.3 classes
the notify states as compared; the same lines are also what `notify_raised` answers, since the raised set of a raiser is the pairs
(kind, subject) of the `notify.record` lines (T617b: `labourwatch` has no old line of its own).

- The old list counts every `notify.rejected` in `rejected`; the new list counts them in `refused` (the converter maps a rejection
  of a command to `notify.refused`, T635a), so the new side prints its `refused` under the key `rejected`.
- A note arriving for a `done` that the list ignored (a second `done` of the same notification) is kept by the old notes slice,
  which does not look at the list; the new list keeps no such note. A real log has none (the reactor never emits that `done`),
  and the converter would write a `done` the new fold ignores; this is the one place where old state is larger than the new.
- `notify.counts` `ignored` adds the note slice's `n_ignored` to the list's, because the new list counts both in one place.

## Limits of what is proved

- An unset calendar brand slot (brand 0) and an entry that exists only through a name fact (no core) print as the old
  slice holds them (zero fields); a new side that stores such state differently shows it as a difference to accept.
- Duplicate ids or duplicate change numbers cannot occur in state the old folds build; a change number repeated is
  printed once per slot, its texts read by the first slot with that number.

## Tests

`tests/dumpfx.c` folds generated facts into the old slices (never a production log) and writes them as an old log
through `dlog_append` on `lib/sim/simfs`. `dump_old_line_test` (the writer), `dump_old_calendar_test`,
`dump_old_people_test`, `dump_old_reservations_test`, `dump_old_feedback_test`, `dump_old_shifts_test` and `dump_old_contracts_test` (printers over folded slices; `dumpfx_venue.c` holds the Venue facts) `dump_old_notify_test` (the notify seed through the old hub: an empty log, left out unless asked, an open and a done record, a note of several parts, the counts, a log dump equal to the dump of the folded facts, the log's bytes unchanged; `dumpfx_notify.c` holds the facts) and `dump_old_venue_test` (the Venue seed through the old hub: an empty log, one test per family, a log dump equal to the dump of the folded facts, the log's bytes unchanged) and `dump_old_frame_test` (the
whole run over a generated log: an empty log, one line per record, the sync slices, a torn tail and a healthy log
left byte for byte as they were, a missing, a corrupt log, bad arguments, too little memory, a refusing sink).
