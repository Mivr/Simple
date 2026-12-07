# convert/venue: Venue's mapping for the converter (calendar, people, reservations, feedback, staff)

The pure mapping of `plan/wave5/port.md` 7.1 and 7.2 for Venue's subsystems (tasks T606b: calendar, people,
reservations; T617a: feedback and staff). It plugs into the frame (`tools/convert/frame`, T606a) as one
`convert_mapping` row: `venue_convert_mapping(&context)` claims the 46 stored old kinds of `systems/club/calendar/cal`,
`people/people`, `reservations/resv`, `feedback/requests`, `staff/shifts` and `staff/contracts` and writes every event into
system `VENUE_CONVERT_SYSTEM` (0, `CLUB_VENUE`: system number 1 of `apps/club/app`, ruling AZ1) through
`convert_emit`. It has no second pass (`after` is NULL). `club.called` is the frame's: inside a call it becomes
`people.imported_call` before the first Venue event of the group.

No allocation, no I/O, no writable static data: everything it holds is in the caller's `venue_convert` (about 1.7 MB;
keep it in static storage and clear it with `venue_convert_reset` before a run). It never depends on `systems/club`:
the old payloads are vendored under `old/` with the prefix `old_` and their `_Static_assert`s (D16); the one test that
includes the old headers is `vendored_layouts_equal_old_headers` (ruling AJ3, deleted with them in T698b).

## Kinds

| Old kind | New event | How |
|---|---|---|
| `cal.event_set`, `event_removed`, `rejected`, `event_series_set`, `series_removed` | same names under `calendar.` | the payload as it is (same layouts) |
| `cal.event_named`, `event_slugged`, `series_set` | same names | the 16-byte id, then the text as the tail |
| `cal.brand_set` | `calendar.brand_set` | brand, the name and the url base as the tail; the old `reserved` bytes go to `reserved` |
| `people.added` | `people.added` | name, and the email: the next `people.email_set` of the same person when the person is placeable (joined), else the email the person holds now |
| `people.named`, `email_set` | same | the text as the tail |
| `people.removed` | same | as it is |
| `people.rejected` | same | `command` becomes `request`: `ADD` is `add` inside a call and `caller` outside one (a sign-in add), `RENAME` and `SET_EMAIL` `update`, `REMOVE` `remove` |
| `resv.set` and its `text_set` parts | `reservations.set` | the old core, then the five lengths and the joined texts as the tail |
| `resv.text_set` parts with no held record | `reservations.text_set` | one event with the whole text |
| `resv.requested` and its `request_text_set` parts | `reservations.requested` | the request without `at_utc`, the texts as the tail; the head time is `at_utc` (rule `WHEN`) |
| `resv.cancelled_at`, `removed`, `changed_outside`, `applied`, `failed`, `change_forgotten` | same | as they are |
| `resv.rejected` | same | `command` 0x0400 to 0x0407 becomes 1 to 8 |
| `requests.opened` and its `title_part`, `body_part` | `feedback.opened` | the request without `at`, the title then the body as the tail; `at` is the head time (rule `WHEN`); a text that is not whole sets its `missing` bit and keeps the bytes stored so far (D12) |
| `requests.edited` and its parts | `feedback.edited` | the same, the texts of the bits the edit carries |
| `requests.commented` and its `comment_part` | `feedback.commented` | `id` is `comment`, the text as the tail, `missing` 1 when not whole |
| `requests.status_set` | `feedback.status_set` | `by` is `changer`, `from` is `from_status`, the note as the tail; `at` is the head time |
| `requests.rejected` | `feedback.rejected` | `command` 0x0300 to 0x0304 becomes 1 to 5 |
| `shifts.position_set`, `row_set`, `event_frozen` | `staff.shifts_position_set`, `shifts_row_set`, `shifts_event_frozen` | the payload as it is (same layouts) |
| `shifts.defaults_staged` and `defaults_set` | `staff.shifts_defaults_set` | the staged lines since the last commit of that series joined into one event with the lines as the tail; `since_utc` is the head time (rule `WHEN`); a staged record alone writes nothing |
| `shifts.row_dropped`, `note_set` | same | the key widened to 24 bytes; the note as the tail |
| `shifts.rejected` | `staff.shifts_rejected` | `command` 0x0600 to 0x0607 becomes 1, 2, 2, 3, 4, 5, 6, 7 (stage and commit are both `put_defaults`) |
| `contracts.contract_set`, `role_set` | `staff.contracts_contract_set`, `contracts_role_set` | the first 40 bytes (the old reserved bytes past them must be zero) |
| `contracts.approved` | `staff.contracts_approved` | the fields in the new order; `decided_utc` is the head time (rule `WHEN`) |
| `contracts.planned_set` | `staff.contracts_planned_set` | one batch of the old count (1 or 2) of rows, `index` as it is |
| `contracts.rejected` | `staff.contracts_rejected` | `command` 0x0610 to 0x0613 becomes 1 to 4 |

Every other event takes the frame's time rule `RULES` (the call's time inside a call, else the previous Venue
record's): no other kind of these three subsystems had a removed time field (4.10).

A text is carried up to its last non-zero byte (the feedback texts are carried as the old fold stored them: the bytes of the parts applied), so the folded field holds exactly the old bytes.

## Holding and joining

One record at a time is held: a `people.added`, a `resv.set` or a `resv.requested`. The next record decides:

- a `people.email_set` of the held, placeable person joins it; anything else writes the held `added` first;
- a text part keeps a held `set` or `requested`; a `resv.changed_outside` of the held reservation and any
  `resv.rejected` are queued behind it (at most 8), since neither depends on its texts; anything else writes the held
  record, then its queue, first;
- the end of every group (the frame's `flush`) writes it.

Text parts are staged exactly as the old fold staged them (`resv_texts_fold.c`, `resv_stage.c`): one stage, part 0
starts it, a following part continues it, a part `k > 0` of a record owner primes it from the stored text when that
text has the same number of parts, and a complete text is joined with `textparts_apply`'s rules. The stored text is
the held `set`'s text when it holds a complete one, nothing when the held `set` does not declare the field (the old
`set` cleared it), else the text the new `reservations.resv` fold holds: the mapping folds every Venue event it
writes into its own copies of `venue.people` and `reservations.book` (through the modules' fold tables) and reads the
pool by its documented layout. A complete text goes into the held record when it is that record's and the field is
declared; else a record's text is written as `reservations.text_set` after the held record. A stage stays open
across groups, as the old stage did; a sequence that never completes (cut by another sequence or by the end of the
log) changes nothing, so the record keeps its stored text, or shows the text missing when there is none (D12).

## Feedback requests

One request record is held at a time (`venue_convert_request`): an `opened`, an `edited` or a `commented`. Its parts join it
(`textparts_apply`, with the capacity of the old fold: the declared length at most the field's limit); a
`requests.rejected` between them waits behind it (at most 8, then it is written first and the queue is not kept); anything
else writes the held record. A part is the held record's only when its field is declared by the record (the title and body
of an `opened`, the edited bits of an `edited`, the comment of a `commented`) and its owner is the record's request or
comment number. The mapping also folds every feedback event it writes into its own `requests_state` (the same fold table
as the module) and reads the book through the module's selectors, which is how it knows the pools.

BF1: the texts of a log must fit the book's pools (256 KiB of bodies, 256 KiB of comments). Before it writes an `opened`
that the book would apply, an `edited` of a known request with the body bit, or a `commented` that the book would apply,
the mapping checks the pool: when the bytes do not fit it stops with `CONVERT_MAPPING` and the report names the new kind in
`kind`, `body_pool_bytes` or `comment_pool_bytes` in `field` (in the tail) and the bytes the pool would need in `value`
(the capacity is `REQUESTS_BODY_POOL_BYTES` or `REQUESTS_COMMENT_POOL_BYTES`).

## Staged defaults

The mapping keeps the old staging area (`venue_convert_staging`: the series, the total, the mask of lines held, 12 lines),
changed exactly as the old fold changed it: a stage with `first` 0, another series or another total starts it again. A
`defaults_staged` record writes nothing. The `defaults_set` takes the lines of the staging area: it needs the same series
and total and every line of the total held, between 1 and 12 shifts in all; a total of 0 writes an empty set (it clears
the series). The staging stays across groups, as the old staging area stayed in the slice.

## Stops

The mapping changes no value and drops none: what it cannot carry stops the conversion with the frame's report
(`old_type`, `old_seq`, `old_offset`), and the frame stops every value outside the catalogs' ranges with kind, field
and value (`CONVERT_RANGE`) and every layout fault (`CONVERT_LAYOUT`, for example a non-zero old `reserved` byte that
lands in a `reserved` field).

| Result | When |
|---|---|
| `CONVERT_UNMAPPED` | a record of version other than 1 (the old fold ignored it) |
| `CONVERT_MAPPING` | a non-zero byte past the old payload; non-zero `reserved` bytes of an old people text, a contract past its first 40 bytes, a reserved byte of a feedback record with no place in the new layout, a note byte past its length, a planned row past its count or a count above 2 (the new layout has no place for them); a rejection whose command is none of the old commands; a text part the old fold refused (not a valid part, an unknown field, out of order, too long); a request text that is not its held request's or whose field the request does not declare; a feedback part with no held request, of another request or of a field the request does not declare; a staged line set or a commit the old fold refused or that matches no staging; a feedback text that does not fit its pool (BF1, above) |

## Tests

| File | Proves |
|---|---|
| `tests/venue_calendar_test.c` | one test per calendar kind, a full text, the call time and cause, the folded `venue.calendar` |
| `tests/venue_people_test.c` | one test per people kind, `sign_in_rejects_map_to_caller`, `an_added_then_email_set_folds_as_the_old`, an `added` alone keeps the email, an unplaceable `added` is not joined, `imported_call` |
| `tests/venue_reservations_test.c` | one test per reservations kind, each checked through the folded `reservations.book` |
| `tests/venue_texts_test.c` | text joins and cut sequences: tails, a cut sequence with `text_missing`, a cut keeps the stored text, priming from the stored and from the held text, a sequence across groups, an undeclared text, out of order, a request text without its request, request texts |
| `tests/venue_checks_test.c` | every converted record passes `evcat_layout` and `evcat_values`, system numbers, the eight deliveries of the mixed log along the club's routes in order (`calendar.event_set` and `calendar.event_named` to Money and Outside, `people.added` to Front and Money, `reservations.set` and `reservations.requested` to Outside; one, to Front, before T650c), the claims of the 21 feedback and staff kinds, `a_value_out_of_range_stops_with_kind_field_and_value`, a layout fault, versions, trailing bytes, reserved bytes, unknown commands, the claims |
| `tests/venue_feedback_test.c`, `venue_feedback_more_test.c` | one test per feedback kind: joined texts, long texts, cut texts and `missing`, edits, notes, comments, rejected commands and the queue |
| `tests/venue_feedback_stops_test.c`, `venue_feedback_pool_test.c` | the stops (a part with no record, another request, an undeclared field, refused by the old fold, in another group, reserved and note bytes, unknown commands) and the BF1 pool stops with their kind, field and size, and the sizes that exactly fit |
| `tests/venue_staff_test.c`, `venue_defaults_test.c`, `venue_contracts_test.c` | one test per staff kind; `staged_defaults_fit_one_tail`, joined staging, a restart, a commit that matches nothing; planned batches |
| `tests/venue_feedback_layout_test.c`, `venue_staff_layout_test.c` | the vendored feedback and staff layouts against the old headers (ruling AJ3, deleted with them in T698b) |
| `tests/venue_requests_fuzz.c` | up to 48 old feedback and staff records, raw or shaped (requests with parts and cut parts, foreign parts, comments, staged lines, commits), a pool preset near its capacity: only the expected results, every tail in the shape and letters the shaped records wrote, the missing marks of the cut texts, the lines of a set belonging to its series, and the pool counters of the shadow book equal to a model of the written events |
| `tests/venue_layout_test.c` | `vendored_layouts_equal_old_headers`: every kind number, size and offset of `old/` against the old headers |
| `tests/venue_fuzz.c` | up to 48 old records, raw or shaped (calls, sets, parts, requests, people), on a Venue of the three catalogs only: only the expected results, a file on success, the folded `venue.people` equal to a model of the old people fold, and no `reservations.set` text in a field it does not declare |
