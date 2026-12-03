# convert/venue: Venue's mapping for the converter (calendar, people, reservations)

The pure mapping of `plan/wave5/port.md` 7.1 and 7.2 for Venue's phase 3 subsystems (task T606b). It plugs into the
frame (`tools/convert/frame`, T606a) as one `convert_mapping` row: `venue_convert_mapping(&context)` claims the 25
stored old kinds of `systems/club/calendar/cal`, `people/people` and `reservations/resv` and writes every event into
system `VENUE_CONVERT_SYSTEM` (0, `CLUB_VENUE`: system number 1 of `apps/club/app`, ruling AZ1) through
`convert_emit`. It has no second pass (`after` is NULL). `club.called` is the frame's: inside a call it becomes
`people.imported_call` before the first Venue event of the group.

No allocation, no I/O, no writable static data: everything it holds is in the caller's `venue_convert` (about 480 KB;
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

Every other event takes the frame's time rule `RULES` (the call's time inside a call, else the previous Venue
record's): no other kind of these three subsystems had a removed time field (4.10).

A text is carried up to its last non-zero byte, so the folded field holds exactly the old bytes.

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

## Stops

The mapping changes no value and drops none: what it cannot carry stops the conversion with the frame's report
(`old_type`, `old_seq`, `old_offset`), and the frame stops every value outside the catalogs' ranges with kind, field
and value (`CONVERT_RANGE`) and every layout fault (`CONVERT_LAYOUT`, for example a non-zero old `reserved` byte that
lands in a `reserved` field).

| Result | When |
|---|---|
| `CONVERT_UNMAPPED` | a record of version other than 1 (the old fold ignored it) |
| `CONVERT_MAPPING` | a non-zero byte past the old payload; non-zero `reserved` bytes of an old people text (the new layout has no place for them); a rejection whose command is none of the old commands; a text part the old fold refused (not a valid part, an unknown field, out of order, too long); a request text that is not its held request's or whose field the request does not declare |

## Tests

| File | Proves |
|---|---|
| `tests/venue_calendar_test.c` | one test per calendar kind, a full text, the call time and cause, the folded `venue.calendar` |
| `tests/venue_people_test.c` | one test per people kind, `sign_in_rejects_map_to_caller`, `an_added_then_email_set_folds_as_the_old`, an `added` alone keeps the email, an unplaceable `added` is not joined, `imported_call` |
| `tests/venue_reservations_test.c` | one test per reservations kind, each checked through the folded `reservations.book` |
| `tests/venue_texts_test.c` | text joins and cut sequences: tails, a cut sequence with `text_missing`, a cut keeps the stored text, priming from the stored and from the held text, a sequence across groups, an undeclared text, out of order, a request text without its request, request texts |
| `tests/venue_checks_test.c` | every converted record passes `evcat_layout` and `evcat_values`, system numbers, `a_value_out_of_range_stops_with_kind_field_and_value`, a layout fault, versions, trailing bytes, reserved bytes, unknown commands, the claims |
| `tests/venue_layout_test.c` | `vendored_layouts_equal_old_headers`: every kind number, size and offset of `old/` against the old headers |
| `tests/venue_fuzz.c` | up to 48 old records, raw or shaped (calls, sets, parts, requests, people), on a Venue of the three catalogs only: only the expected results, a file on success, the folded `venue.people` equal to a model of the old people fold, and no `reservations.set` text in a field it does not declare |
