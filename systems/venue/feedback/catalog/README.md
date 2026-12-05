# venue.feedback catalog

The subsystem catalog of the `feedback` subsystem of the `venue` system of the club application (scope 5, kinds from
20480; slot 5 of Venue, fixed from phase 3; `plan/wave5/port.md` sections 4.1, 4.5 (feedback row), D8, D9, D10, D12,
D33, D34, D35, D50 and the T610b row of 11.2 are the contract). It lists the libraries `clock`, `call` (`call.asked`,
`call.reply`) and `declare` (`declare.row`), so their entries have kinds in this subsystem. Its `call.request_1` and
`endpoints.verdict` are in `systems/venue/foreign`. The old family `requests` is the subsystem's only old event
module, so it is replaced by the subsystem (D34): `requests.opened` is `feedback.opened`.

The design names the facts only (`opened`, `edited`, `status_set`, `commented`, `rejected`, port 7.2) and the
requests of the tests of T615a to T615c; the field layouts below are this task's choice where the design is silent
(see "Choices"). Nothing outside Venue reads a feedback fact, so no entry is external (D5, D6).

| Index | Kind | Entry | Fixed part | Tail (most) |
|---|---|---|---|---|
| 0 | `FEEDBACK_OPEN` 20480 | `feedback.open` | 40 (`feedback_open`) | title, body: 4,256 |
| 1 | `FEEDBACK_EDIT` 20481 | `feedback.edit` | 48 (`feedback_edit`) | title, body: 4,256 |
| 2 | `FEEDBACK_SET_STATUS` 20482 | `feedback.set_status` | 48 (`feedback_set_status`) | note: 48 |
| 3 | `FEEDBACK_COMMENT` 20483 | `feedback.comment` | 40 (`feedback_comment`) | text: 1,024 |
| 4 | `FEEDBACK_OPENED` 20484 | `feedback.opened` | 16 (`feedback_opened`) | title, body: 4,256 |
| 5 | `FEEDBACK_EDITED` 20485 | `feedback.edited` | 16 (`feedback_edited`) | title, body: 4,256 |
| 6 | `FEEDBACK_STATUS_SET` 20486 | `feedback.status_set` | 16 (`feedback_status_set`) | note: 48 |
| 7 | `FEEDBACK_COMMENTED` 20487 | `feedback.commented` | 16 (`feedback_commented`) | text: 1,024 |
| 8 | `FEEDBACK_REJECTED` 20488 | `feedback.rejected` | 8 (`feedback_rejected`) | none |
| 9 | `FEEDBACK_ANSWERED` 20489 | `feedback.answered` | 56 (`feedback_answered`) | text: 4,096 |
| 10 | `FEEDBACK_CLOCK_TICK` 20490 | `clock.tick` | library | |
| 11 | `FEEDBACK_CALL_ASKED` 20491 | `call.asked` | library | |
| 12 | `FEEDBACK_CALL_REPLY` 20492 | `call.reply` | library | |
| 13 | `FEEDBACK_DECLARE_ROW` 20493 | `declare.row` | library | |

All ten own entries are internal and consumed. The four requests and `feedback.answered` start with the 32-byte
`call_request` (nine rows, ranges as the counter's); the caller's person is the ticket's `person`, so no request
carries an author. There is no `imported_call` (only `people` carries the converter's group record in Venue, port 7.2)
and no state conversation (port 4.5: feedback holds none).

## Ranges

- Ids: `request`, `comment`, `author`, `editor` and `changer` are 1..4,294,967,295 in every request and fact (a stored person 0 is
  the old `NOBODY` rejection, so no fact holds it); `answered.request` and `rejected.subject` take any value, and
  `duplicate_of` is 0 (none) or any id.
- Texts: title 0..160, body 0..4,096, comment 0..1,024, note 0..48 bytes (a minimum of 1 for a title or a comment is
  the ask's and the handler's rule, as for `people.add`'s name). The title is the first tail part, the body the
  second; a request that carries one of them has the other length 0. `a_4096_byte_body_fits` pins the longest tail,
  160 + 4,096 = 4,256, far below `EV_MAX_PAYLOAD_BYTES`.
- `kind` 1..2 (feature, bug); `status` and `from_status` 1..8 (idea or reported, accepted or confirmed, planned, in
  progress, implemented or fixed, declined, duplicate, withdrawn); `edits` 1..3 (bit 1 title, bit 2 body);
  `missing` 0..3 (bit 1 title, bit 2 body, `text_missing` of D12) and 0..1 in `commented` and 0..3 in `answered`.
- `rejected`: `command` 1..5 (open, put_text, edit, set_status, comment, the old command order; `put_text` exists
  only for converted rejections), `reason` 1..16 (the old codes of `requests.h`), `field` 0..3 (none, title, body,
  comment).
- `answered`: `outcome` 1..4 (read, changed, refused, bad arguments), `reason` 0..16 (0 is the internal-failure text
  of a refused outcome), `position` 0..4,096 (the list's offset or the get's `comments_from`), `word` 0..12 (the
  status word the list was asked with, in the old table's order: any, open, idea, reported, accepted, confirmed,
  planned, in_progress, implemented, fixed, declined, duplicate, withdrawn), `kind` 0..2 (0 any), `mine` 0..1,
  `missing` 0..3 (the partial-store variants of the replies). The tail is the argument error text.

## Choices where the design is silent

- Withdraw is `feedback.set_status` with status 8, as the old tool submitted it; the ticket's tool index
  (`FEEDBACK_TOOL_*`) tells the view which reply to write.
- The old inline status note (48 bytes) and the text-part sequences become tails (D10); a cut sequence is a record with
  its `missing` mark and the part that was stored (D12). The old `at` fields are gone: the time is the head's (4.10).
- A new request's id is the handler's (count + 1), so `feedback.open` carries none.
- `answered` carries the list filters (`word`, `kind`, `mine`, `position`), the duplicate named by a status change
  (for its refusal text) and `request` (the id a create reply prints); everything else the view reads from state.

## Tool rows

`feedback_table` holds the eight tool rows byte for byte as `tools/parity/golden/rows/feedback.txt` (`request_feature`,
`report_bug`, `list_requests`, `get_request`, `comment_on_request`, `edit_request`, `withdraw_request`,
`set_request_status`); its row index is the call ticket's `tool` (`FEEDBACK_TOOL_*`). It has no family, action or
endpoint row (Front's table has them).

## `clock.wake`

`clock.wake` (`FEEDBACK_CLOCK_WAKE` 20494, index 14) is appended after the last entry, so no kind listed before it
moves; `clock.tick` is now 16 bytes (`at_s`, `asked_s`), so its line and the head of `feedback.lock` changed and the
lock was produced again with `tools/evlock.py write`. `tests/feedback_wake_test.c` checks both against
`tests/feedback_before_wake.lock`, this catalog's lock before the wake (`no_listed_kind_moves`,
`every_listing_lock_is_produced_again`). No module emits or folds the wake yet.

## Files

| File | Content |
|---|---|
| `feedback_catalog.h`, `feedback_catalog.c` | structs, constants, field rows, entries and the catalog |
| `feedback_table.c` | the eight tool rows |
| `feedback.lock` | produced by `python3 -I -B tools/evlock.py write systems/venue/feedback/catalog` |
| `tests/feedback_lock_test.c` | layout and the lock against the catalog through `lib/rt/evcat` |
| `tests/feedback_catalog_test.c` | name, scope, kind numbers, libraries, lock lines and head |
| `tests/feedback_rows_test.c`, `tests/feedback_call_rows_test.c` | every row against its struct, borders, tails |
| `tests/feedback_payload_test.c`, `tests/feedback_call_payload_test.c` | every range at its edge and one past, lengths, reserved bytes, `a_4096_byte_body_fits` |
| `tests/feedback_table_test.c` | the tool rows against the golden file and `declare_table_check` |
| `tests/feedback_values_fuzz.c` | layout and value check of every own entry against a model in standard C |
