# convert/front: Front's mapping for the converter (notify)

The pure mapping of `plan/wave5/port.md` 7.1 and 7.2 for Front's `notify` subsystem (task T635a). It plugs into the frame
(`tools/convert/frame`, T606a) as one `convert_mapping` row: `front_convert_mapping(&context)` claims the four stored old
kinds of `systems/club/notify/alerts` and writes every event into system `FRONT_CONVERT_SYSTEM` (3, `CLUB_FRONT`: system
number 4 of `apps/club/app`; `front_convert_reset(&context, system)` takes the number, so a test application may place
Front elsewhere) through `convert_emit`. It has no second pass (`after` is NULL). `club.called` is the frame's: inside a call
it becomes `notify.imported_call` before the first Front event of the group.

No allocation, no I/O, no writable static data: everything it holds is in the caller's `front_convert` (about 400 bytes;
clear it with `front_convert_reset` before a run). It never depends on `systems/club`: the old payloads are vendored under
`old/` with the prefix `old_` and their `_Static_assert`s (D16); the one test that includes the old headers is
`vendored_layouts_equal_old_headers` (ruling AJ3, deleted with them in T698b).

## Every old kind of the notify family

`systems/club/notify/alerts/src/notify_types.c` declares seven kinds. Four are stored (`EV_DURABLE`) and are claimed; three are
ephemeral (`EV_EPHEMERAL`, never written to the old log) and are not claimed.

| Old kind | Stored | New record | How |
|---|---|---|---|
| `notify.opened` 0x0B40 | yes | `notify.opened` (Front), then its delivery to Venue by the application's route | kind, night, amount, subject as they are; the title (NUL padded, 32 bytes) becomes the tail up to its first NUL and `title_bytes` its length; `raised_utc` becomes the head time (rule `WHEN`) |
| `notify.done` 0x0B41 | yes | `notify.done` (Front) | notification, person, the note joined from its `note_set` parts as the tail with `note_bytes` its length; `done_utc` becomes the head time (rule `WHEN`); a note of length 0 writes at once |
| `notify.note_set` 0x0B42 | yes | nothing alone: the parts of the held `done` are its note | joined with `textparts_apply`'s rules (order, length, whole UTF-8); the `done` is written when the last part arrives |
| `notify.rejected` 0x0B43 | yes | `notify.refused` (Front, internal) | `id` becomes `notification`, `reason` as it is, `command` becomes `request`: mark-done 0x0B00 is 1, put-note 0x0B01 is 2; time rule `RULES`; never delivered (ruling BC1) |
| `notify.mark_done` 0x0B00 | no (a command) | none | never in a log; a log that holds one stops with `CONVERT_UNMAPPED` |
| `notify.put_note` 0x0B01 | no (a command) | none | the same |
| `notify.raise` 0x0B80 | no (a signal, `notify_types.c` line 10) | none | the same: no converted raise exists, a raiser's raised set comes from the delivered `opened` alone (port 7.1) |

The three sets of kinds are exactly the old type table (`_Static_assert(... == 7)`), and `the_four_stored_kinds_are_claimed_and_no_other`
checks the claims.

## opened_is_delivered_to_the_raiser

The record that carries it is the converted `notify.opened` itself. The frame writes, in the group after it, one RECEIVED copy
of it in Venue for the route `front notify.opened -> venue venue.foreign notify.opened` of `apps/club/app` (same payload, same
head time), so Venue's `staff.labourwatch` folds it as it would a live one: the pair (kind, subject) is in its raised set
(`staff.labourwatch_raises`), its pending slot is free, and the next tick does not raise it again. This is the whole mechanism;
the mapping adds nothing of its own. Only a labour kind in the form `labourwatch_subject_fits` accepts counts there; the other
nine kinds are delivered the same way and ignored by `labourwatch`. Since T650c the club also routes `notify.opened` to
Money (`money.foreign notify.opened`) and Outside (`outside.foreign notify.opened`), so one converted `opened` makes three
deliveries, one RECEIVED copy in each of Venue, Money and Outside, in the same group. The old `notify.rejected` never held a refused raise
(a raise was never refused: `react_raise` emitted nothing when it did not apply), so no `notify.rejected` is ever converted.
`notify.done` and `notify.refused` have no route and no delivery. `tests/front_delivery_test.c` proves it on the merged club
application: the RECEIVED copy, its group and time, the three deliveries, the folded raised set of `labourwatch`, a pair that is not in the log
staying free, a done notification still raised, and another raiser's pair delivered and ignored.

## Stops (the mapping changes no value and drops none)

| Result | When |
|---|---|
| `CONVERT_UNMAPPED` | a record of a kind not claimed, or of a version other than 1 (the old fold ignored it) |
| `CONVERT_MAPPING` | a byte past the old payload; field `reserved` (an `opened`, `done` or `rejected` with a non-zero reserved byte: the new layouts have no place for it); field `kind` (an `opened` of a kind that is none of the twelve raisers' kinds); field `title` (empty, a byte after the first NUL, a control byte or 0x7F, malformed UTF-8); field `subject` (all zero); field `note_bytes` (a note above 160); field `command` (a rejection of neither mark-done nor put-note; a raise was never refused, so BC1's `notify.rejected` conversion never arises); field `note_without_done`, `note_part` (a part with no held `done`, of another notification or field, out of order, longer than the note, a last part that leaves it short); field `note_incomplete` (below); field `note_pool_bytes` (BF1, below); field `viva_failing_nights`, value 65 (ruling CM1, below) |
| `CONVERT_RANGE` | the frame's value check: a negative night, a notification outside 1 to 2,048, a person 0, a reason outside 1 to 8, a note field outside its range |
| `CONVERT_TIME` | a stamp outside `INT64_MIN / 10^6 .. INT64_MAX / 10^6` |

The fold of Front's `alerts` ignores what its handlers would refuse (kind of the twelve, subject not zero, printable title,
night not negative); the old fold applied whatever the old reactor had validated. So the mapping refuses what the old fold
would have applied and the new one would ignore, which keeps the two states equal (the old reactor never stored such a record,
so a real log has none).

**BF1, the note pool.** The new pool holds `ALERTS_NOTE_POOL` (131,072) bytes of whole notes, the old one the same. The mapping
adds the note length of every `done` it writes; a `done` that would take the sum past the pool stops with `CONVERT_MAPPING`,
kind `notify.done`, field `note_pool_bytes` (in the tail) and the bytes the pool would need in `value`. It never truncates. The
old reactor checked the room before it stored a `done`, so a real log never reaches it.

**CM1, the viva raised book.** `viva_sync` keeps 64 raised nights (`VIVA_SYNC_RAISED_CAP`, the oldest replaced) where the old
`vivasync` asked the notify slice, which holds every notification. The mapping keeps the distinct nights of the `opened` records
of kind `0x0D01` whose subject is adapter 4 (little-endian), a night, and eight zero bytes (the pairs `viva_sync` folds; done or
open alike, since the old `notify_raised` and the new book both count a done record); a repeated night is not counted again, and
an `opened` of another adapter is not counted (`viva_sync` ignores it). The 65th distinct night stops with `CONVERT_MAPPING`, kind
`notify.opened`, field `viva_failing_nights`, value 65 (`FRONT_CONVERT_VIVA_NIGHTS` is pinned equal to `VIVA_SYNC_RAISED_CAP`), so a
log the converter accepts gives a raised set equal to the old one. Tests: `sixty_four_viva_failing_nights_convert` (64 nights, a
repeated one, another adapter's, one with a byte past the night and one of another kind convert; `viva.sync` holds the 64 nights raised and two ignored) and
`a_sixty_fifth_viva_failing_night_stops`.

**A cut note** (design choice, ambiguity). Old `done` with `note_len` above 0 reserved pool room and its text arrived in
`note_set` parts; the old tool printed `note incomplete` when the parts never completed (`alerttool_put_notification`). The new
`notify.done` has no `text_missing` mark (the catalog has none, T630a) and `alerts` never stores half a note, so a cut note has no
representation. The mapping holds the `done` until its parts complete and stops with `CONVERT_MAPPING`, field `note_incomplete`,
`value` the declared length, when anything else arrives, the group ends or the log ends first. It does not drop the note or turn
it into a `done` without one. If the owner prefers to convert it as a plain `done`, that is one line in
`front_convert_cut`; the report names the notification's old record.

## Time

The head time of an `opened` is its `raised_utc` and of a `done` its `done_utc`, both seconds times 1,000,000 (rule `WHEN`; the
removed "when" fields of 4.10); the folds read them back as `raised_utc` and `done_utc`. A `refused` has no removed field and
takes the frame's `RULES`.

## Tests

| File | Proves |
|---|---|
| `tests/front_kind_test.c` | one test per old kind (`opened_becomes_notify_opened`, `done_becomes_notify_done_without_a_note`, `done_with_note_parts_becomes_one_done_with_the_note`, `rejected_of_mark_done_becomes_refused_request_one`, `rejected_of_put_note_becomes_refused_request_two`), a 160-byte note, the call group, the time rules, the claims and the three ephemeral kinds |
| `tests/front_delivery_test.c` | `opened_is_delivered_to_the_raiser` and its neighbours (above) |
| `tests/front_fold_test.c` | the folded `notify.list` of the club application: numbers, fields, person, time, note text, repeated pair and second done ignored as the old fold did, refusals counted |
| `tests/front_stops_test.c`, `tests/front_note_test.c` | every stop above with its field and value, the pool to the byte |
| `tests/front_layout_test.c` | `vendored_layouts_equal_old_headers`: every kind number, size and offset of `old/` against the old header (ruling AJ3) |
| `tests/front_fuzz.c` | up to 48 old records, raw (random bytes, a version, trailing bytes) or shaped (valid and damaged `opened`, `done` with whole, cut and misordered parts, stray parts, rejections, calls), on a Front of the `mcp` and `notify` catalogs only: the result is `OK` exactly when a model in plain C of the old behaviour (`tests/front_model.c`, written from the old reactor and fold, never calling the mapping) finds no fault, and every Front event written equals the model's in kind, bytes, payload and time |

The package has 66 tests (release and san). The fuzz feeds at most 48 records, so it never reaches the 65 distinct nights of CM1;
the two directed tests and five mutants of `front_convert_viva.c` (bound, repeated night, tail bytes, adapter, kind) cover that stop. The fuzz runs most inputs through a direct path (the frame's rows called
without the kit) and one in sixteen through the kit; it also compares the name of each stop with the model's.
Repeatable run, 200,000 runs in about 30 seconds:
`setarch -R <binary> -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048`, the binary built with
`gate/tools/buck2 build '//tools/convert/front:front_fuzz__bin' --target-platforms toolchains//:linux_fuzz --show-full-output`.

Mutation: `tools/convert/front/tests/mutate.sh` (from the repository root) breaks one guard at a time and prints
whether the directed tests and the fuzz each kill it; its last line is `SURVIVORS 0`. The order of the parts is not
guarded here: `textparts_apply` refuses a part that does not follow, and the converter maps that refusal to the stop
`note_part`; the overshoot of the done's length is refused by `textparts_apply` too (the note buffer is as long as the
done says); the last part's exactness (a note left short) is checked here, and the fuzz covers both.
