# Wave 2 contract: `reservations` (T200)

*2026-11-29 · subsystem contract · modules `systems/club/reservations/resv` and `systems/club/reservations/resvtool`*

## 1. Purpose and scope

Staff read the table reservations of an event, change them, cancel and reinstate them, and book for a guest who
called. Today the website's database owns reservations: `clubd` mirrors its table through an adapter and sends the
changes made here back through the same adapter. Later `clubd` becomes the only place, with no change to this module.

Out of scope: the adapter (wire and sync modules, designed after this, on section 9 of this file); moving a
reservation to another event; editing guest name, phone, email or language of an existing reservation; the
website's own rules that need its data (one active booking per guest email and event, tables held for a series,
nights closed to bookings, party size against the seats of a table, the booking cutoff hour, event published);
announcements and guest e-mails; a retention rule for old reservations (open question 2).

## 2. Assumptions and capacities

| Constant | Value | Why |
|---|---:|---|
| `RESV_CAP` (mirror records) | 2,048 | The outside table grew by 181 rows in its first six months (busiest month 56), it never deletes a row, and cancelled rows stay. At 60 rows a month 2,048 lasts almost 3 years, at the average rate about 5.5. 13 tables mean at most 13 active rows per night. |
| `RESV_CHANGES_CAP` (change entries) | 256 | Waiting changes are normally 0 to 2 (the adapter writes within seconds). A day with the website down and a busy night of edits is a few dozen. Settled entries stay as history until their slot is needed: at about 5 changes a night, 256 slots are about 50 nights of history. |
| `RESV_TEXT_POOL` | 229,376 B | Texts today: name median 14 B (max 59), phone 10 (17), email 22 (51), notes on 3 rows (max 86), reason on cancelled rows (max 49). With the 28-byte blob header a record needs about 85 B: 2,048 records about 174 KB, plus the texts of waiting changes. |
| Text limits (bytes) | name 128, phone 32, email 128, notes 1,024, reason 128 | About twice the longest value today; notes: the website allows 500 characters, 1,024 B hold 500 Cyrillic letters. |
| `RESV_TABLE_BYTES` | 16 | Table ids are short text, not a closed set (longest today 14 B). A 16-byte table id has no terminator. |
| Party | 2 to 6 for changes made here; 1 to 255 accepted from the mirror | The website's database enforces 2 to 6; the mirror stores what it gets. |
| Arrival | minutes after local midnight; 0 to 1,439 (`00:00`..`23:59`) here; 0 to 1,799 (`00:00`..`29:59`) from the mirror | The outside column only checks the shape `[0-2][0-9]:[0-5][0-9]`. |

Slice bytes: core 229,392 B (`resv_slice_t`), texts 230,440 B (`resv_texts_t`); both under 256 KB, pinned by
`_Static_assert`.

## 3. Outside columns: mirrored or not

The adapter maps one row of the outside table to the commands of section 9.1.

| Outside column | Mirrored as |
|---|---|
| `id` (UUID text) | `resv_core_t.id`, 16 raw bytes |
| `event_id` | `resv_core_t.event` |
| `table_id` | `resv_core_t.table`, UTF-8, NUL-padded; longer than 16 bytes is refused (`BAD_TABLE`) |
| `party_size` | `party` |
| `arrival_time` (`HH:MM` local) | `arrival_min` = HH × 60 + MM |
| `status` (`active`, `cancelled`) | `status` 1 or 2 |
| `cancelled_at` | `RESV_PUT_CANCELLED`, Unix seconds (milliseconds dropped) |
| `cancellation_reason` | text field 5 (reason) |
| `created_at`, `updated_at` | `created_utc`, `updated_utc`, Unix seconds (milliseconds dropped) |
| `language` | `lang`, two lowercase ASCII letters |
| `name`, `phone`, `email`, `notes` | text fields 1, 2, 3, 4 |

**Not mirrored:** `manage_token` (a bearer secret: it never enters an event, a slice or a log); `normalized_email`
(derived from `email` by the outside system); `opt_in`; the delivery bookkeeping `published_to_telegram`,
`published_at`, `publish_attempts`, `publish_last_error`, `confirmation_email_sent`, `confirmation_email_sent_at`,
`confirmation_email_attempts`, `confirmation_email_last_error`. A write from `clubd` never changes these on an
existing row; for a booking the adapter sets them (section 9.4).

## 4. Event types

Version 1 and rank 0 on every row. Commands are `EV_EPHEMERAL`, facts `EV_DURABLE`. Base `CLUB_BASE_RESERVATIONS`
(0x0400).

| Id | Name | Kind | Payload | Bytes | Emitted by | Consumed by |
|---|---|---|---|---:|---|---|
| base+0x00 | `resv.put` | command | `resv_core_t` | 72 | adapter | `resv_react` |
| base+0x01 | `resv.put_cancelled` | command | `resv_cancelled_t` | 24 | adapter | `resv_react` |
| base+0x02 | `resv.put_text` | command | `textparts_part_t` | 72 | adapter | `resv_react` |
| base+0x03 | `resv.drop` | command | `resv_id_t` | 16 | adapter | `resv_react` |
| base+0x04 | `resv.request` | command | `resv_request_t` | 72 | `resvtool` | `resv_react` |
| base+0x05 | `resv.request_text` | command | `textparts_part_t` | 72 | `resvtool` | `resv_react` |
| base+0x06 | `resv.apply` | command | `resv_outcome_t` | 72 | adapter | `resv_react` |
| base+0x07 | `resv.fail` | command | `resv_outcome_t` | 72 | adapter | `resv_react` |
| base+0x40 | `resv.set` | fact | `resv_core_t` | 72 | `resv_react` | `resv_fold`, `resv_texts_fold` |
| base+0x41 | `resv.cancelled_at` | fact | `resv_cancelled_t` | 24 | `resv_react` | `resv_fold` |
| base+0x42 | `resv.text_set` | fact | `textparts_part_t` | 72 | `resv_react` | `resv_texts_fold` |
| base+0x43 | `resv.removed` | fact | `resv_id_t` | 16 | `resv_react` | `resv_fold`, `resv_texts_fold` |
| base+0x44 | `resv.changed_outside` | fact | `resv_outside_t` | 32 | `resv_react` | `resv_fold` |
| base+0x45 | `resv.requested` | fact | `resv_request_t` | 72 | `resv_react` | `resv_fold` |
| base+0x46 | `resv.request_text_set` | fact | `textparts_part_t` | 72 | `resv_react` | `resv_texts_fold` |
| base+0x47 | `resv.applied` | fact | `resv_outcome_t` | 72 | `resv_react` | `resv_fold`, `resv_texts_fold` |
| base+0x48 | `resv.failed` | fact | `resv_outcome_t` | 72 | `resv_react`, `resv_tick_react` | `resv_fold` |
| base+0x49 | `resv.change_forgotten` | fact | `resv_change_id_t` | 8 | `resv_react` | `resv_fold`, `resv_texts_fold` |
| base+0x4A | `resv.rejected` | fact | `resv_rejected_t` | 24 | `resv_react` | `resv_fold` |

No signals. The tick reactor consumes the root input `CLUB_TICK`.

`resv.rejected` is durable for the reason `cal.rejected` is: the fold counts it, and the answer to a command is
recorded. **No fact of this module that is not a text part or a request carries guest text.** `resv.rejected`
carries ids and codes only; `resv.failed` carries a reason that the adapter promises is free of guest text
(section 9.3) or the fixed text `texts incomplete`.

### 4.1 Payloads (little-endian, no implicit padding; layouts pinned in `resv.h`)

`resv_core_t` (72): `id[16]` 0, `event[16]` 16, `table[16]` 32, `created_utc` 48, `updated_utc` 56,
`arrival_min` 64 (u16), `party` 66, `status` 67 (1 active, 2 cancelled), `lang[2]` 68 (two `a`..`z`, or both 0),
`texts` 70 (bit per non-empty text: 1 name, 2 phone, 4 email, 8 notes, 16 reason), `reserved` 71 (0).

`resv_cancelled_t` (24): `id[16]`, `cancelled_utc` 16. `resv_id_t` (16): `id[16]`.

`resv_outside_t` (32): `id[16]`, `updated_utc` 16 (of the put that brought the change), `fields` 24, `reserved[7]`.

`resv_request_t` (72): `resv[16]` 0, `event[16]` 16, `table[16]` 32, `at_utc` 48 (the wall time of the call),
`person` 56 (the caller), `change` 60, `arrival_min` 64, `kind` 66 (1 update, 2 cancel, 3 reinstate, 4 book),
`fields` 67, `party` 68, `texts` 69 (bit per text that follows as parts), `lang[2]` 70.
In the command `change` is 0; the fact carries the new change id, the reservation's event, and for a booking the
new reservation id.

`resv_outcome_t` (72): `change` 0, `kind` 4, `fields` 5, `texts` 6, `applies` 7, `resv[16]` 8,
`reason[48]` 24 (UTF-8, NUL-padded). In `resv.apply` only `change` is set; in `resv.fail` `change` and `reason`.
The facts copy `kind`, `fields`, `texts` and `resv` from the change entry; `applies` is 1 when the folds write the
change into the mirror (section 6.4), else 0.

`resv_change_id_t` (8): `change`, `reserved` (0).

`resv_rejected_t` (24): `id[16]` (the reservation, or zero), `change` 16 (or 0), `command` 20 (the type id of the
refused command), `reason` 22, `field` 23 (text field number for text refusals, else 0).

**Field bits** (`fields`, `waiting_fields`, `outside_fields`): `RESV_F_TABLE` 1, `PARTY` 2, `ARRIVAL` 4, `NOTES`
8, `STATUS` 16 (status, cancel time, reason), `EVENT` 32, `GUEST` 64 (name, phone, email, language).
`RESV_F_UPDATABLE` = 15, `RESV_F_BOOK` = 127. A text field belongs to a field bit: name, phone, email → `GUEST`;
notes → `NOTES`; reason → `STATUS`.

**Text fields** (`textparts_part_t.field`): 1 name, 2 phone, 3 email, 4 notes, 5 reason. Text bit = 1 << (field-1).
`owner` is the reservation id for `put_text`, and `club_id_from_u32(change)` for `request_text`.

### 4.2 Rejection reasons

| Code | Name | Meaning |
|---:|---|---|
| 1 | `FULL` | no free mirror record (put of a new id; booking when records plus waiting bookings reach `RESV_CAP`) |
| 2 | `CHANGES_FULL` | all `RESV_CHANGES_CAP` change entries are waiting |
| 3 | `TEXTS_FULL` | the text pool has no room for the completed text |
| 4 | `BAD_FIELD` | a malformed payload: zero id, value out of its set, reserved byte set, masks that do not fit the kind |
| 5 | `BAD_PARTY` | a request's party outside 2..6 |
| 6 | `BAD_ARRIVAL` | a request's arrival above 1,439 |
| 7 | `BAD_TABLE` | a table that is empty, not UTF-8, or has bytes after its first NUL |
| 8 | `TABLE_TAKEN` | another active reservation of the event has this table in the effective view |
| 9 | `NO_EVENT` | `cal_event` does not know the event |
| 10 | `EVENT_ENDED` | booking for an event whose `end_utc <= at_utc` |
| 11 | `UNKNOWN` | no such reservation (or change) |
| 12 | `NOT_ACTIVE` | update or cancel of a reservation that is not active in the effective view |
| 13 | `NOT_CANCELLED` | reinstate of a reservation that is not cancelled; cancel time for an active mirror record |
| 14 | `BAD_TEXT` | a text part that is malformed, of an undeclared or unknown field, already stored, or too long |
| 15 | `TEXT_ORDER` | a text part that does not continue the text being assembled |
| 16 | `NOT_WAITING` | apply of a failed change, fail of an applied change, text for a settled change |
| 17 | `NOT_READY` | apply of a change whose texts are incomplete or that has an older waiting change of the same reservation |

## 5. Slices

### 5.1 Core: `RESV_SLICE_CORE` = `CLUB_SLICE_RESERVATIONS` (12), `resv_slice_t`, 229,392 bytes

`rec[RESV_CAP]` (96 B each: `core`, `cancelled_utc`, `outside_utc`, `outside_fields`, `flags`), `change[RESV_CHANGES_CAP]`
(128 B each: `request`, `reason[48]`, `state`), `n_records`, `last_change`, `n_dropped`, `n_rejected`.
Zero is empty. Record flags: `RESV_REC_USED` 1, `SEEN` 2 (a put has brought it), `FRESH` 4 (its last `resv.set`
was its first sight). Change states: 0 free, 1 waiting, 2 applied, 3 failed. Records and changes occupy any free
slot, lowest index first; only payload layouts are promised, not slot positions.
Full: section 6 refuses before a fact could not be stored; a fact that still finds no room is dropped and counted
in `n_dropped` (unreachable in normal operation, tested by folding facts directly).

### 5.2 Texts: `RESV_SLICE_TEXTS` = `CLUB_SLICE_RESERVATIONS` + 1 (13), `resv_texts_t`, 230,440 bytes

`used`, `n_blobs`, `n_refused`, `reserved`, `stage` (owner, kind, field, `textparts_state_t`, `text[1024]`: the one
text being assembled), `pool[RESV_TEXT_POOL]`.

The pool holds `n_blobs` blobs back to back from offset 0 to `used`, no gaps. A blob: `owner[16]`, `kind` (1 record,
2 change), `reserved` (0), `len[5]` (u16 LE, one per text field), then the five texts concatenated in field order
(28-byte header, `RESV_BLOB_HEADER`). Read the header with `memcpy` (no alignment). At most one blob per
(owner, kind); a blob whose five lengths are all 0 is removed. Writing a text removes the owner's blob (the tail
moves down) and appends the rewritten blob at `used`. Full: refused by the reactor (`TEXTS_FULL`); a commit that still
finds no room is dropped and counted in `n_refused`.

## 6. The reactor `resv_react` (rank `CLUB_RANK_DOMAIN`, reads core, texts, calendar; `max_emit` 2)

Every emitted fact copies `corr` and `mono_ms` of its command. A command whose `ev_get` fails yields nothing. Checks
run in the order listed; the first failure emits `resv.rejected` and nothing else.

### 6.1 Mirror: `resv.put`

1. `BAD_FIELD`: zero `id` or `event`; `status` not 1 or 2; `party` 0; `arrival_min` > 1,799; `lang` not two
   `a`..`z` and not both 0; `texts` & ~31; `reserved` set; `created_utc` ≤ 0; `updated_utc` < `created_utc`.
2. `BAD_TABLE` for the table.
3. `FULL`: the id is new and `n_records` = `RESV_CAP`.
4. The stored core equals the command byte for byte: nothing.
5. Emit `resv.set` (the command's payload). When the record existed with `SEEN`, compute the changed field bits
   (event, table, party, arrival, status, `lang` → `GUEST`, `texts` bits by their field bit) minus the
   `waiting_fields` of the reservation (section 8); if any remain, also emit `resv.changed_outside`
   {id, `updated_utc` of the command, those bits}.

### 6.2 Mirror: `resv.put_cancelled`, `resv.drop`

`put_cancelled`: `BAD_FIELD` (zero id, `cancelled_utc` ≤ 0) → `UNKNOWN` (no record) → `NOT_CANCELLED` (mirror
status not 2) → equal stored value: nothing → emit `resv.cancelled_at`.
`drop`: `BAD_FIELD` (zero id) → unknown id: nothing → emit `resv.removed`. Waiting changes of a dropped reservation
stay; the adapter fails them when it finds the row gone.

### 6.3 Mirror text: `resv.put_text` (part *P*: owner *O*, field *F*, part *k* of *n*)

The adapter sends each non-empty text whole, parts 0..n-1 in order, after the `resv.put` of its row. A put of
unchanged data must append nothing, so the reactor skips leading parts equal to the stored text and emits the rest.
Let *S* be the stored text of (*O*, record, *F*).

1. `BAD_TEXT`: `textparts_part_ok` false, or *F* not 1..5.
2. `UNKNOWN`: no mirror record *O*.
3. `BAD_TEXT`: *F*'s bit is not in the record's `core.texts` (the put must come first).
4. Mode and base length *B*: *continue* when the stage is (*O*, record, *F*) with `next_part` = *k* and
   `n_parts` = *n* (*B* = stage length); else *start* when *k* = 0 (*B* = 0); else *prime* when
   `textparts_count(S)` = *n* (*B* = bytes of parts 0..k-1 of *S*, cut by `textparts_make`); else `TEXT_ORDER`.
5. `BAD_TEXT`: *B* + *P*.`len` > the limit of *F*.
6. In *start* and *prime* mode: when `textparts_count(S)` = *n* and part *k* of *S* equals *P* (same `len` and
   text bytes), emit nothing.
7. `TEXTS_FULL`: *k* = *n*-1 and `used` − |S| + *B* + *P*.`len` (+ 28 when *O* has no record blob) > `RESV_TEXT_POOL`.
8. Emit `resv.text_set` (= *P*). When *k* = *n*-1, the record has `SEEN` and not `FRESH`, and *F*'s field bit is not
   in the reservation's `waiting_fields`, also emit `resv.changed_outside` {*O*, record `updated_utc`, that bit}.

Equal prefixes cut the same way, so *prime* mode reproduces exactly the bytes the skipped parts would have written.

### 6.4 Requests: `resv.request`

1. `BAD_FIELD`: `kind` not 1..4; `at_utc` ≤ 0; `change` ≠ 0; `texts` & ~31; book: `resv` not zero, `lang` not two
   `a`..`z`; other kinds: `resv` zero, `event` or `lang` not zero. Masks by kind:
   update: `fields` ≠ 0 and ⊆ `RESV_F_UPDATABLE`, `texts` ⊆ notes and notes only with `F_NOTES`;
   cancel: `fields` = `F_STATUS`, `texts` = reason; reinstate: `fields` = `F_STATUS`, `texts` = 0;
   book: `fields` = `RESV_F_BOOK`, `texts` has name and ⊆ name, phone, email, notes.
   `table`, `party` and `arrival_min` are zero unless their field bit is set (book sets all three).
2. `UNKNOWN` (not book): no effective view (section 8) of `resv`, or its status is `NOT_BOOKED`.
3. `NOT_ACTIVE` (update, cancel): effective status not active. `NOT_CANCELLED` (reinstate): not cancelled.
4. `BAD_PARTY`, `BAD_ARRIVAL`, `BAD_TABLE` for the values the request sets.
5. `NO_EVENT`: `cal_event(cal, e)` is NULL, *e* = the request's event (book) or the effective event.
   `EVENT_ENDED` (book): `end_utc` ≤ `at_utc`.
6. `TABLE_TAKEN` (update with `F_TABLE`, reinstate with the effective table, book): another reservation (other id)
   whose effective status is active, of the same effective event, has the same 16 table bytes.
7. `FULL` (book): `n_records` + waiting bookings whose id is not in the mirror ≥ `RESV_CAP`.
8. `CHANGES_FULL`: no free change entry and none applied or failed.
9. Emit, when no entry is free, `resv.change_forgotten` for the applied change with the smallest id, else the failed
   one with the smallest id; then `resv.requested`: the command with `change` = `last_change` + 1, `event` = the
   effective event (book: its own), and for a book `resv` = the booking id below.

**Booking id.** No randomness: FNV-1a 64 (offset basis 0xcbf29ce484222325, prime 0x100000001b3) over the 72 bytes
of the `resv.requested` payload with `resv` zero gives *h1*; FNV-1a 64 over the same bytes starting from *h1*
gives *h2*. `id[0..7]` = *h1* big-endian, `id[8..15]` = *h2* big-endian; then `id[6] = (id[6] & 0x0F) | 0x80`
(UUID version 8) and `id[8] = (id[8] & 0x3F) | 0x80` (RFC 9562 variant). The input holds the new change id, the
caller, the wall time, the event, the table and the guest's party, so two bookings never share an id in one log,
and a rebuilt log (counters restart) still differs by wall time. The outside system takes it as its row id in the
canonical lowercase UUID text (`club_id_to_uuid_text`). A clash with a random v4 id would need equal 122 bits.

### 6.5 Request texts: `resv.request_text`

The tool sends them right after `resv.request`, in field order, parts in order. *c* = `club_id_to_u32(owner)`.
1. `BAD_TEXT`: part not ok or *F* not 1..5. 2. `UNKNOWN`: `owner` is not a `club_id_from_u32` value or no change *c*.
3. `NOT_WAITING`: *c* is settled. 4. `BAD_TEXT`: *F* not in the change's `texts`, or already stored for *c*.
5. *continue* or *start* mode as in 6.3 (no *prime*); else `TEXT_ORDER`. 6. `BAD_TEXT`: too long.
7. `TEXTS_FULL` on the last part as in 6.3. 8. Emit `resv.request_text_set`.
Rejections carry the change's reservation id, *c* and *F*.

### 6.6 Outcomes: `resv.apply`, `resv.fail`

`apply`: `BAD_FIELD` (any byte but `change` set) → `UNKNOWN` (no change) → applied: nothing → failed:
`NOT_WAITING` → `NOT_READY` (texts incomplete, or an older waiting change of the same reservation) → emit
`resv.applied` with `applies` = 1 when the reservation is in the mirror, or for a book when it is in the mirror or
`n_records` < `RESV_CAP`.
`fail`: `BAD_FIELD` (`kind`, `fields`, `texts`, `applies` or `resv` set) → `BAD_TEXT` (reason empty, not UTF-8,
bytes after its first NUL) → `UNKNOWN` → failed: nothing → applied: `NOT_WAITING` → emit `resv.failed`
(`applies` 0). A waiting change that is not ready may fail.

### 6.7 `resv_tick_react` (consumes `CLUB_TICK`, reads core and texts, `max_emit` 8)

Every waiting change whose declared texts are not all stored, smallest id first, at most 8 per tick, gets
`resv.failed` with reason `texts incomplete`. This ends a request whose tool call stopped between its record and
its texts. **Assumption for `hub` and `root`:** no `CLUB_TICK` runs between the commands of one tool call.

## 7. Change requests

**Decision: queue.** Each request keeps its own id, person, time and outcome, so history and the lifecycle stay one
to one with what staff asked. A request writes absolute values of named fields, so a later one does not depend on
an earlier one's success. The adapter writes them one at a time, oldest first, and never a change while an older
change of the same reservation waits. Merging would need revisions so a change merged while the adapter writes the
earlier version is not lost, and it blurs who asked what. Refusing would block staff whenever the website is slow.

| State | Input | Output | Next |
|---|---|---|---|
| none | valid `request` | [`change_forgotten`] `requested` | waiting (texts pending when declared) |
| waiting | valid `request_text` part | `request_text_set` | waiting |
| waiting | `apply`, ready | `applied` | applied |
| waiting | `apply`, not ready | `rejected` `NOT_READY` | waiting |
| waiting | `fail` | `failed` | failed |
| waiting, texts incomplete | `CLUB_TICK` | `failed` "texts incomplete" | failed |
| applied | `apply` | nothing | applied |
| applied | `fail`, `request_text` | `rejected` `NOT_WAITING` | applied |
| failed | `fail` | nothing | failed |
| failed | `apply`, `request_text` | `rejected` `NOT_WAITING` | failed |
| applied or failed | slot needed by a new request | `change_forgotten` | none |
| none | `apply`, `fail`, `request_text` | `rejected` `UNKNOWN` | none |

**Capacity.** Waiting changes are never forgotten. A new request takes a free entry, else forgets the oldest applied,
else the oldest failed; when all 256 wait it is refused `CHANGES_FULL`. A forgotten failed change takes its
"last change failed" mark with it.

## 8. Effective view and folds

**Effective view of reservation *X*.** Base: the mirror record, else the booking change of *X* that is waiting or
failed (core from the request: `created_utc` = `updated_utc` = `at_utc`, status active, or `RESV_NOT_BOOKED` (3)
when that booking failed). No base: no view. On top, every waiting change of *X* in id order (a booking that is the
base is not applied twice): update sets its fields (notes: the `texts` bit follows the change); cancel sets status
2, `cancelled_utc` = `at_utc`, the reason bit; reinstate sets status 1, `cancelled_utc` 0, clears the reason bit;
book sets every field. `waiting_fields` = OR of `fields` of the waiting changes. `last_change` = highest change id of
*X* in the table. **Mark:** `RESV_MARK_WAITING` if a change of *X* waits; else `RESV_MARK_FAILED` if the settled
change of *X* with the highest id failed; else `RESV_IN_SYNC`.
**Effective text** of field *F*: the newest waiting change whose `fields` cover *F*'s field bit (its text, empty
when not in its `texts`); else the base booking's text; else the mirror text (empty when *F*'s bit is not in
`core.texts`).

**Core fold `resv_fold`.** `set`: find or claim the record, copy the core, `cancelled_utc` = 0 when active, flags =
`USED | SEEN | (FRESH when it had no SEEN)`. `cancelled_at`: store. `removed`: zero the record. `changed_outside`:
`outside_utc`, `outside_fields`. `requested`: claim a free entry (state waiting), `last_change` = max. `applied`:
state applied; when `applies`: update writes its fields and the notes bit; cancel status 2, `cancelled_utc` =
`at_utc`, reason bit; reinstate status 1, `cancelled_utc` 0, reason bit cleared; book creates or overwrites the
record with the booking's values and flags `USED` only. `failed`: state failed, copy `reason`.
`change_forgotten`: zero the entry. `rejected`: `n_rejected`++ (saturating).

**Text fold `resv_texts_fold`.** `text_set` / `request_text_set`: *start* resets the stage to (*O*, kind, *F*) and
applies; *continue* applies; *prime* (`text_set` only) copies parts 0..k-1 of the stored text into the stage, sets
its state to {length, *k*, *n*} and applies; any other part, or `TEXTPARTS_REFUSED`, counts in `n_refused` and
zeroes the stage. `TEXTPARTS_COMPLETE` commits the stage to the owner's blob and zeroes the stage. `set`: clear the
record's texts whose bit is not in `core.texts`. `removed`: remove the record blob. `applied` with `applies`: copy the
change's texts into the record blob for the text fields its `fields` cover (empty when not in `texts`), then remove
the change blob; without `applies` only remove it. `change_forgotten`: remove the change blob. Failed changes keep
their texts (a failed booking still shows its guest) until forgotten.

Both folds ignore other types, wrong versions and NULL arguments, never fail, and give byte-identical slices when
replayed. `set` twice equals once.

## 9. Adapter-facing interface

### 9.1 Mirror in

Per outside row, in this order: `resv.put`; `resv.put_cancelled` when `cancelled_at` is set; then each non-empty
text in field order (name, phone, email, notes, reason) as `resv.put_text` parts 0..n-1 made by `textparts_make`,
`owner` = the row id. Texts over the limit are cut by the adapter on a UTF-8 boundary to the limit. An unchanged
row appends nothing. A row that no longer exists outside (found by a full id reconcile; never for an id that is a
waiting booking) gets `resv.drop`. Every command is answered by facts or by `resv.rejected`; the adapter counts
rejections in its status and goes on.

### 9.2 Changes out

```c
bool resv_next_change(const resv_slice_t *s, const resv_texts_t *t, resv_outbound_t *out);
bool resv_outbound(const resv_slice_t *s, const resv_texts_t *t, uint32_t change, resv_outbound_t *out);
```

A change is **ready** when it waits, all its declared texts are stored, and no older change of the same
reservation waits. `resv_next_change` writes the ready change with the smallest id and returns true; false when
none (or NULL arguments). `resv_outbound` does the same for one change id (false when not ready); `build` uses it
with the change id the sync module put into `CLUB_NET_WANTED.arg`. `out->request` is the `resv.requested` payload
(kind, reservation id, event, table, party, arrival, language, `fields`, `texts`, `at_utc`, person, change);
`out->text[f-1]` is text field *f* of the change, empty when not in `texts`; the pointers are valid until the text
slice is next folded.

### 9.3 Outcomes

`resv.apply` {change} when the outside write took effect; `resv.fail` {change, reason} when the outside refused
it. The reason is at most 48 bytes of UTF-8 and must hold no guest text (for example `website: table taken`,
`website: guest already booked`, `website: no such row`). Network errors are not outcomes: the change stays waiting
and the adapter retries with back-off; after repeated server errors on one change it may fail it with a reason.
`apply` and `fail` are idempotent for a change already in that state.

### 9.4 What each kind means outside

- **update:** write only the columns its `fields` name: `table_id`, `party_size`, `arrival_time` (`HH:MM`), `notes`
  (NULL when the change has no notes text); bump `updated_at`; only on an active row.
- **cancel:** `status` cancelled, `cancelled_at` = `at_utc`, `cancellation_reason` = the reason text, bump
  `updated_at`; only on an active row. A row already cancelled counts as applied.
- **reinstate:** `status` active, `cancelled_at` and `cancellation_reason` NULL, bump `updated_at`; only on a
  cancelled row. A row already active counts as applied.
- **book:** insert a row with `id` = the UUID text of `request.resv`, `event_id`, `table_id`, `party_size`,
  `arrival_time`, `name`, `phone`, `email`, `notes`, `language`, `status` active, and the columns this module does
  not mirror as the adapter decides (normalized email, consent 0, the delivery flags set so that nothing is
  announced or mailed twice, a manage token made outside the log: open question 3). A row with this id already
  there counts as applied. The first put after the booking is treated as first sight, so the adapter's own
  conventions (a marked name, a placeholder email) do not show as changed on the website.

### 9.5 Status

```c
void resv_counts(const resv_slice_t *s, resv_counts_t *out);
```

`records` = `n_records`; `waiting` = changes waiting; `failed` = reservations whose mark is failed;
`bookings_waiting` = waiting bookings not yet in the mirror. For `club_sync_status_t.waiting_changes` and
`failed_changes`. NULL `out`: nothing; NULL `s`: all zero.

## 10. Selectors for the tools

| Function | Returns |
|---|---|
| `resv_list_event(s, event, with_cancelled, out, cap)` | The number of reservations whose effective event is `event` and whose effective status is active or not booked (and cancelled when `with_cancelled`); writes the first `cap` views into `out`, ordered by arrival, then table bytes, then id bytes. 0 for NULL `s` or `event`; `out` may be NULL when `cap` is 0. |
| `resv_view(s, id, out)` | The effective view; false when none or NULL arguments. |
| `resv_view_text(s, t, id, field)` | The effective text (section 8); empty for no view, field outside 1..5 or NULL arguments. Valid until the next fold. |
| `resv_history(s, id, out, cap)` | The number of change entries (any state but free) of reservation `id`; writes the first `cap` pointers, oldest first. 0 for NULL arguments. |
| `resv_change(s, change)` | The entry of that change id, or NULL. |
| `resv_next_change`, `resv_outbound`, `resv_counts` | Section 9. |

The tools read the calendar only through `cal_event` and `cal_events_between` (wave2.md section 7).

## 11. Tools (`resvtool`)

`resvtool_toolset`: name `reservations`, six tools, `ctx_bytes` = `sizeof(resvtool_ctx_t)`. `bind` copies the
`club_env_t` and returns false when `env`, `env->call`, `env->slices.slice` or `env->sink.submit` is NULL. Each call
reads slices 12, 13 and `CLUB_SLICE_CALENDAR` through `club_slice`; one missing is the tool error
`the reservations are not available`.

### 11.1 Common rules

- Ids are UUID text (`club_id_from_uuid_text`); output prints them in canonical lowercase form.
- Times are printed as ISO 8601 UTC (`2026-12-05T20:00:00Z`); arrival as `HH:MM` local wall time.
- In printed text values a byte below 0x20 is written as a space; an empty text is printed as `-`.
- Mark words: `in sync`, `change waiting`, `last change failed`. Status words: `active`, `cancelled`, `not booked`.
- Field words, in this order: `event`, `table`, `party`, `arrival`, `notes`, `status`, `guest`; joined by `, `.
- "N reservations", but "1 reservation".
- Argument errors and unknown ids are tool errors (`is_error` true) with one line naming the argument. A refusal by
  the reactor is a normal answer.
- A write tool submits `resv.request` with `person` and `at_utc` from `env->call`, reads the produced facts
  (buffer `RESVTOOL_FACTS_CAP`), then, if accepted, each declared text in field order, parts in order, owner
  `club_id_from_u32(change)`. `club_submit` not OK, or no `resv.requested` / `resv.rejected` among the facts: tool
  error `the change could not be recorded`.

**The record block** (get_reservation, and after every write answer):

```
Reservation 2b7e1516-28ae-4d2a-9f15-88094f3c4a01: change waiting.
event: 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f "Winter Opening", starts 2026-12-05T20:00:00Z
table: booth-1
party: 4
arrival: 21:30 local
status: active
name: Ana Example
phone: +10 555 0100
email: ana@example.com
language: en
notes: Window seat if possible.
created: 2026-11-20T18:04:11Z
updated: 2026-11-21T09:12:40Z
cancelled: -
waiting for the website: party, arrival
changed on the website: 2026-11-21T09:12:40Z (notes)
history: 2 changes
change 9 | 2026-11-21T20:15:00Z | person 3 | update table | failed: website: table taken
change 12 | 2026-11-22T19:40:03Z | person 3 | update party, arrival | waiting
```

- `event:` line without a calendar entry: `event: <id> (not in the calendar)`.
- `cancelled:` when cancelled: `<ISO> (<reason>)`, or `time unknown (<reason>)` when `cancelled_utc` is 0.
- `waiting for the website:` the field words of `waiting_fields`, or `-`.
- `changed on the website:` `<ISO outside_utc> (<field words>)`, or `-` when `outside_fields` is 0.
- `history:` `none`, or `<n> change(s)` and one line per entry, oldest first:
  `change <id> | <ISO at_utc> | person <n> | <kind> | <state>`, kind `update <field words>`, `cancel`,
  `reinstate`, `book`; state `waiting`, `applied`, `failed: <reason>`. With more than `RESVTOOL_HISTORY_CAP`
  entries only the newest 32 are printed, after a line `<m> older not shown.`

### 11.2 `list_reservations` (flags `MCP_TOOL_READ_ONLY | MCP_TOOL_IDEMPOTENT`)

Title: `List table reservations`. Description:

> Lists the table reservations of one event (event_id) or of every event of one night (date, YYYY-MM-DD, the local
> date the night starts). One line per reservation: id, arrival (local time HH:MM), table, party size, guest name,
> status (active; cancelled; not booked = a booking made here that the website refused) and sync mark (in sync;
> change waiting = a change made here is not yet on the website; last change failed). Shows reservations as they
> will be once waiting changes reach the website. Cancelled reservations are left out unless include_cancelled is
> true. Read-only. Phone, email, notes and history are in get_reservation.

Schema:
`{"type":"object","properties":{"event_id":{"type":"string","description":"The event, as a UUID."},"date":{"type":"string","description":"A night as YYYY-MM-DD, the local date the night starts."},"include_cancelled":{"type":"boolean","default":false,"description":"Also list cancelled reservations."}},"additionalProperties":false}`

By event (`resv_list_event`, cap `RESVTOOL_LIST_CAP`):

```
2 reservations for event 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f "Winter Opening", starts 2026-12-05T20:00:00Z.
2b7e1516-28ae-4d2a-9f15-88094f3c4a01 | 21:30 | table booth-1 | party 4 | Ana Example | active | change waiting
9d0c3b2a-1f4e-4a6b-8c7d-5e6f7a8b9c0d | 22:00 | table terrace-3 | party 2 | Ben Sample | active | in sync
```

More than 64: the 64 lines, then `<m> more not shown.` An event not in the calendar: header
`<n> reservations for event <id> (not in the calendar).`
By date: night *d* from `eutime_day_from_text`; events from `cal_events_between(eutime_night_start_utc(d, off),
eutime_night_start_utc(d + 1, off), …, RESVTOOL_EVENTS_CAP)` with `off` = `CLUB_UTC_OFFSET_S`; first line
`<total> reservations on <date> in <k> events.`, then for each event its header and lines as above. No event that
night: `No events on 2026-12-05.`

Errors: `event_id: expected a UUID such as 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f`; `date: expected YYYY-MM-DD`;
`give event_id or date, not both`; `give event_id or date`; `include_cancelled: expected true or false`;
`unknown argument <name>`.

### 11.3 `get_reservation` (flags `MCP_TOOL_READ_ONLY | MCP_TOOL_IDEMPOTENT`)

Title: `Show a table reservation`. Description:

> Shows one table reservation by reservation_id (UUID): event, table, party size, arrival (local time), status,
> guest name, phone, email, language, notes, created/updated/cancelled times (UTC), which values are still waiting
> to reach the website, the last change seen on the website, and the history of changes requested here with who
> asked, when, and the outcome. Read-only. Holds the guest's personal data: show it only to staff who need it.

Schema: `{"type":"object","properties":{"reservation_id":{"type":"string","description":"The reservation, as a UUID."}},"required":["reservation_id"],"additionalProperties":false}`

Output: the record block. Errors: `reservation_id: expected a UUID such as 2b7e1516-28ae-4d2a-9f15-88094f3c4a01`;
`reservation_id: no reservation with this id`; `unknown argument <name>`.

### 11.4 `update_reservation` (flags 0)

Title: `Change a table reservation`. Description:

> Requests a change to one active reservation: table, party_size (2 to 6), arrival (local time HH:MM) and/or notes
> (an empty string removes them). Give reservation_id and at least one of these. Checked here first: the table must
> not be taken by another active reservation of the same event. The change then waits until it is written to the
> website's reservation system; the answer shows the reservation as it will be, marked change waiting. Rules only
> the website can check come back later as a failed change in get_reservation. Does not move a reservation to
> another event and does not change guest details.

Schema: `{"type":"object","properties":{"reservation_id":{"type":"string","description":"The reservation, as a UUID."},"table":{"type":"string","description":"The new table id, for example booth-1."},"party_size":{"type":"integer","minimum":2,"maximum":6,"description":"The new number of guests."},"arrival":{"type":"string","description":"The new arrival time, local, HH:MM."},"notes":{"type":"string","description":"New staff notes; an empty string removes them."}},"required":["reservation_id"],"additionalProperties":false}`

Request: kind update, `fields` = the given ones, `texts` = notes when notes is non-empty.
Answer: `Requested; not yet on the website.` then the block. Example:

```
Requested; not yet on the website.
Reservation 2b7e1516-28ae-4d2a-9f15-88094f3c4a01: change waiting.
...
```

Errors: the `reservation_id` errors of 11.3; `table: 1 to 16 bytes`; `party_size: an integer from 2 to 6`;
`arrival: expected HH:MM from 00:00 to 23:59`; `notes: at most 1024 bytes`; `give at least one of table,
party_size, arrival, notes`; `unknown argument <name>`.

### 11.5 `cancel_reservation` (flags `MCP_TOOL_DESTRUCTIVE`)

Title: `Cancel a table reservation`. Description:

> Requests the cancellation of one active reservation, with a reason kept on the record (reason, for example
> "Guest called to cancel"). The table is free here at once; the cancellation then waits until it is written to the
> website's reservation system. Undo with reinstate_reservation.

Schema: `{"type":"object","properties":{"reservation_id":{"type":"string","description":"The reservation, as a UUID."},"reason":{"type":"string","description":"Why it is cancelled, 1 to 128 bytes."}},"required":["reservation_id","reason"],"additionalProperties":false}`

Errors: the `reservation_id` errors; `reason: 1 to 128 bytes`; `unknown argument <name>`.

### 11.6 `reinstate_reservation` (flags 0)

Title: `Reinstate a table reservation`. Description:

> Requests that one cancelled reservation becomes active again, with the same event, table, party size and
> arrival. Refused when that table is now taken by another active reservation of the event. The change waits until
> it is written to the website's reservation system.

Schema: `{"type":"object","properties":{"reservation_id":{"type":"string","description":"The reservation, as a UUID."}},"required":["reservation_id"],"additionalProperties":false}`

### 11.7 `book_reservation` (flags 0)

Title: `Book a table`. Description:

> Requests a new table reservation for a guest who contacted the club, for example by phone. Needs the event
> (event_id, or date when that night has exactly one event), table, party_size (2 to 6), arrival (local time HH:MM)
> and guest_name; phone, email, notes and language (two letters, default en) are optional. Checked here first: the
> event is in the calendar and has not ended, and the table is not taken by another active reservation of the
> event. The booking gets its reservation id at once and then waits until it is written to the website's
> reservation system; the answer shows it marked change waiting.

Schema: `{"type":"object","properties":{"event_id":{"type":"string","description":"The event, as a UUID."},"date":{"type":"string","description":"The night, YYYY-MM-DD, when it has one event."},"table":{"type":"string","description":"The table id, for example booth-1."},"party_size":{"type":"integer","minimum":2,"maximum":6},"arrival":{"type":"string","description":"Arrival time, local, HH:MM."},"guest_name":{"type":"string","description":"The guest's name, 1 to 128 bytes."},"phone":{"type":"string","description":"At most 32 bytes."},"email":{"type":"string","description":"At most 128 bytes."},"notes":{"type":"string","description":"Staff notes, at most 1024 bytes."},"language":{"type":"string","default":"en","description":"Two lowercase letters."}},"required":["table","party_size","arrival","guest_name"],"additionalProperties":false}`

Request: kind book, `fields` = `RESV_F_BOOK`, `texts` = name plus each non-empty optional text. Refused booking:
the refusal line only (no record exists). Errors: event and date errors of 11.2, `event_id: no event with this id`,
`date: no event on 2026-12-05`, `date: 2026-12-05 has 2 events; give event_id`, the value errors of 11.4,
`guest_name: 1 to 128 bytes`, `phone: at most 32 bytes`, `email: at most 128 bytes`,
`language: two lowercase letters such as en`.

### 11.8 Refusal lines (write tools; then the record block, except for a refused booking)

| Reason | Line |
|---|---|
| `TABLE_TAKEN` | `Refused: table <table> is taken at this event.` |
| `NOT_ACTIVE` | `Refused: the reservation is cancelled.` |
| `NOT_CANCELLED` | `Refused: the reservation is not cancelled.` |
| `NO_EVENT` | `Refused: the event is not in the calendar.` |
| `EVENT_ENDED` | `Refused: the event has ended.` |
| `UNKNOWN` | `Refused: the reservation is not booked.` when its view says not booked, else `Refused: no such reservation.` |
| `FULL` | `Refused: the reservation store is full.` |
| `CHANGES_FULL` | `Refused: too many changes are waiting for the website.` |
| `TEXTS_FULL` | `Refused: no room left for texts.` |
| `BAD_PARTY` | `Refused: party size must be 2 to 6.` |
| `BAD_ARRIVAL` | `Refused: arrival must be between 00:00 and 23:59.` |
| `BAD_TABLE` | `Refused: the table id is not valid.` |
| other | `Refused: the change is not valid (code <n>).` |

A text part refused after `resv.requested`: `Refused: the <guest name|phone|email|notes|reason> could not be stored
(code <n>); the change will not be sent.` then the block (the tick fails that change).

Example: `Refused: table terrace-3 is taken at this event.` followed by the block of the reservation unchanged.

## 12. Tests

`resv` (through `resv.h` only; a calendar slice built by folding `cal` facts):
- layout: sizes and offsets of every payload, record, change, view and both slices; `ev_table_check(resv_types)`;
  every id in its range; a wiring of `resv_module`, the `cal` module and `CLUB_TICK` passes `rxwire_validate`.
- fold per fact (all 11), including `n_dropped` and `n_refused` paths.
- reactor per command, one test per rejection reason of each command, in check order.
- mirror: a row put twice (core, cancel time, three texts) appends nothing the second time and leaves both slices
  byte-identical; clearing a text by its `texts` bit; a 3-part note whose third part changed emits only that part
  and stores the right bytes (prime mode); out-of-order part → `TEXT_ORDER`.
- changed outside: emitted for a field without a waiting change; not for a covered field; not on first sight; not
  for the texts of a new record; not for the echo of an applied change; not for the first put after a booking.
- lifecycle: request → waiting → applied (mirror updated) or failed (mark); idempotent apply and fail;
  `NOT_WAITING`; `NOT_READY` for incomplete texts and for an older waiting change; the tick fails incomplete
  changes, at most 8 per tick.
- queue: two waiting changes of one reservation apply in order in the view; `resv_next_change` yields the older
  first, the newer after it is applied; a failed head does not block the next.
- effective view: waiting booking occupies its table; waiting cancel frees it; waiting table move frees the old
  table; list order and `with_cancelled`; failed booking listed as not booked; marks.
- validation: party 1 and 7, arrival 1440, bad tables, `NO_EVENT`, `EVENT_ENDED` at `end_utc` = `at_utc`.
- capacity: the last free record, then `FULL` for put and for book (counting waiting bookings); the 256th change,
  forgetting the oldest applied, then the oldest failed, then `CHANGES_FULL`; text pool exactly full, then
  `TEXTS_FULL`; each text limit and limit + 1.
- booking id: version and variant bits; differs for two bookings; same on replay; usable by
  `club_id_to_uuid_text`.
- no guest text: after a refused text and a tick failure, no `resv.rejected` or `resv.failed` payload contains the
  guest name bytes.
- replay: the facts of a mixed scenario folded into zeroed slices give the same bytes.
- runtime: one test through `rx` with the real wiring (slices 0, 12, 13; others one-byte dummies).
- fuzz `resv_react_fuzz`: random command sequences through the reactors and folds; no crash, invariants
  (`n_records` equals used records, `used` equals the sum of blob sizes).

`resvtool` (slices built by folding `resv` and `cal` facts; a fake sink that runs `resv_react` and the folds):
- `bind` with each NULL member; missing slice error.
- each tool: normal output exactly as in section 11 for an invented scenario; every argument error message;
  every refusal line; submit failure; text-part refusal; list by date with two events, no event, more than 64 lines;
  history lines for waiting, applied and failed changes; control bytes printed as spaces.
- fuzz `resvtool_args_fuzz`: random JSON arguments into every tool; no crash, valid UTF-8 output.

## 13. Implementation tasks

| Task | Paths | Depends on |
|---|---|---|
| T200a `resv` | `systems/club/reservations/resv/**` | `kit` (id helpers implemented), `textparts` (implemented), `cal` with `cal_event` (calendar wave-2 task) |
| T200b `resvtool` | `systems/club/reservations/resvtool/**` | T200a, T201 (`mcp_tool_t.flags`), `kit` (`club_slice`, `club_submit`), `eutime`, `cal_event` and `cal_events_between` |

T200b can start against the header with its own text formatting and argument parsing; its scenario tests need
T200a.

## 14. Departures from `plan/wave2.md`

1. Section 8 asks for plain text "built like `caltool`", but `caltool` writes JSON. This contract specifies plain
   lines as section 8 describes them.
2. Section 3 rule 7 stores a counter born in `clubd` with `club_id_from_u32`. Change ids do so (as text owners);
   booking ids do not: they become the outside row id and must stay unique after a log rebuild, so they are a
   deterministic UUID version 8 hash (section 6.4).
3. `resv_tick_react` turns `CLUB_TICK` into facts; it depends on the assumption in 6.7.
4. This module adds 19 type rows; with the other subsystems the system wiring needs T20B (256 types).

## 15. Open questions (with recommendations)

1. **Person names in history.** `people` is not in the tree, so history prints `person <id>`. Recommend:
   `resvtool` prints `people_name` once `people` lands (one line of change, no contract change here).
2. **Retention.** Past reservations and their guest texts stay until `RESV_CAP`. Recommend: the owner sets a period
   (for example a year after the event); then a `resv.forget` command drops record and texts, and the adapter
   stops mirroring older rows.
3. **Manage token for bookings.** It needs 18 secret random bytes, and `build` is pure. Recommend: the adapter
   derives it as base64url of the first 18 bytes of HMAC-SHA256(a key from the credentials file, the reservation
   id): deterministic, secret, never in the log.
4. **Reinstate after the event ended.** Not checked here (not asked); the website refuses it, so it ends as a
   failed change. Recommend: keep.
