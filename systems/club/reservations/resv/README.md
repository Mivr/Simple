# resv: table reservations of the club system

The state module of the `reservations` subsystem. It mirrors one outside reservations table (idempotent puts, text
parts that repeat what is stored are skipped, edits made outside are recorded), keeps the change requests made here in
a queue per reservation with their lifecycle (waiting, then applied or failed), and shows the effective view: the
mirror with the waiting changes applied on top, each record marked. Pure: no allocation, no globals, no recursion, no
I/O. The contract is `plan/wave2/reservations.md` with `plan/wave2.md` sections 3, 5, 7, 9 and 11 (rulings 8, 9, 13,
15, 20, 29 and 32). This file records the limits and what was decided where the plan is silent.

## Limits

| what | constant | value |
|---|---|---|
| mirror records (outside rows and applied bookings) | `RESV_CAP` | 2,048 |
| change entries (waiting and settled) | `RESV_CHANGES_CAP` | 256 |
| text pool, bytes | `RESV_TEXT_POOL` | 229,376 |
| name, phone, email, notes, cancel reason, bytes | `RESV_*_MAX` | 128, 32, 128, 1,024, 128 |
| party here / from the mirror | `RESV_PARTY_MIN..MAX` | 2..6 / 1..255 |
| arrival here / from the mirror, minutes | `RESV_ARRIVAL_LOCAL_MAX`, `RESV_ARRIVAL_MIRROR_MAX` | 1,439 / 1,799 |
| facts per command / per tick | `RESV_MAX_EMIT`, `RESV_TICK_FAILS` | 2 / 2 |

Every full case is a rejection: `FULL` (a new mirror id, or a booking when records plus waiting bookings reach
`RESV_CAP`), `CHANGES_FULL` (all 256 entries wait), `TEXTS_FULL` (the completed text does not fit the pool). A new
request takes a free entry, else forgets the applied change with the smallest id, else the failed one.

## Slices

| slice id | struct | bytes |
|---|---|---|
| `RESV_SLICE_CORE` (12) | `resv_slice_t`: 2,048 records of 96, 256 changes of 128, four counters | 229,392 |
| `RESV_SLICE_TEXTS` (13) | `resv_texts_t`: counters, the stage (one text being assembled), the pool | 230,440 |

A zero slice is the empty state. Records and changes take the lowest free slot; only payload layouts are promised.
The pool holds `n_blobs` blobs back to back from 0 to `used`; every byte from `used` on is zero. A blob is
`owner[16]`, `kind` (1 record, 2 change), `reserved`, five `u16` LE lengths (name, phone, email, notes, reason), then
the texts in that order (`RESV_BLOB_HEADER` = 28). A change's owner is `club_id_from_u32(change)`.

## Events

Nineteen rows, version 1, rank 0: eight commands (`EV_EPHEMERAL`, `0x0400..0x0407`) and eleven facts
(`EV_DURABLE`, `0x0440..0x044A`). Layouts are pinned in `resv.h` and `tests/resv_layout_test.c`. No fact carries guest
text except the text parts and the requests; `resv.rejected` carries ids and codes, `resv.failed` the adapter's reason
or the fixed text `texts incomplete`.

## Reactors

`resv_react` (reads core, texts, calendar; `max_emit` 2) answers each command with its facts, nothing when nothing
would change, or one `resv.rejected` with the first failing check in the order of `reservations.md` section 6. Every
fact copies `corr` and `mono_ms` of its command. A command whose type row, version or size does not match, and NULL
arguments, yield nothing; a full emit buffer gets the overflow mark (`n = cap + 1`). `resv_tick_react` (reads core and
texts; `max_emit` `RESV_TICK_FAILS`) fails at most two waiting changes with incomplete texts per `CLUB_TICK`, smallest
id first; a second tick emits nothing for a change it already failed. No reactor consumes a fact.

What the rejection carries: puts and drops the reservation id; `put_text` the owner and the field; `request` the
reservation (zero for a booking); `request_text`, `apply` and `fail` the change's reservation (zero when the change is
unknown), the change id (0 when the owner does not decode) and, for text, the field.

A known event is a calendar entry with a core (`core.brand != 0`, ruling 20). `NO_EVENT` applies to every kind, with
the effective event of the reservation for update, cancel and reinstate.

The booking id is FNV-1a 64 twice over the 72 bytes of the `resv.requested` payload with `resv` zero, big-endian, with
the UUID version 8 and RFC 9562 variant bits set.

## Folds: decisions where the plan is silent

- A `resv.set` equal to the stored core of a record that has `SEEN` changes nothing, so `set` twice equals once
  (otherwise the second would clear `FRESH`).
- `resv.changed_outside` with the same `updated_utc` as the stored one adds its fields (one outside update can bring a
  core field and a text); a different `updated_utc` replaces them.
- `cancelled_at`, `removed` and `changed_outside` of an unknown id change nothing; `applied` and `failed` change only a
  waiting change, so a repeated outcome is a no-op. A fact with no room is counted in `n_dropped` (core) or
  `n_refused` (texts).
- `applied` with `applies`: the change's texts are moved into the record's blob in place (the two blobs are rotated
  next to each other and each text is rotated across), so it needs no free pool bytes and no buffer; covered fields the
  change has no text for are cleared. An `applied` whose change declared texts but has no change blob any more was
  already folded and is skipped.
- Writing a text equal to the stored one changes nothing; a blob whose lengths are all zero is removed.
- A waiting booking on top of a mirror record (its row was pulled before the apply) replaces the whole core in the
  view, timestamps included.

## Selectors

As `reservations.md` sections 9 and 10, plus `resv_record_ids` (ruling 29): the ids of all used records (outside rows
and applied bookings; never a booking that still waits) greater than `after`, ascending by bytes, at most `cap`.
Pointers and strings point into the slices and stay valid until the next fold. Every selector takes NULL slices.
Cost: a view scans the 256 change entries per change of the reservation; `resv_list_event` and the `TABLE_TAKEN` check
build the view of every record and waiting booking (about 2,048 x 256 entry visits).

## Layout

- `resv.h`: the public header. `src/resv_internal.h`: helpers shared by the sources.
- `src/resv_types.c`: the type table and `resv_module`. `src/resv_util.c`: lookups, field bits, emit and reject.
- `src/resv_blob.c`: the text pool. `src/resv_stage.c`: continue, start and prime modes of a text part.
- `src/resv_effect.c`: the effective view, readiness and the table rule.
- `src/resv_react.c` (dispatch, put, put_cancelled, drop), `src/resv_react_text.c`, `src/resv_react_request.c`,
  `src/resv_react_outcome.c` (apply, fail, tick): the reactors.
- `src/resv_fold.c`, `src/resv_texts_fold.c`: the folds. `src/resv_view.c`, `src/resv_select.c`: the selectors.
- `tests/rvfx.h`, `tests/rvfx*.c`: a store of the core, text and calendar slices (the calendar built by `cal`'s own
  commands through its reactor and fold), builders, a runner that reacts and folds, and the composed wiring.
- Tests: `resv_layout_test`, `resv_fold_test`, `resv_mirror_test`, `resv_request_test`, `resv_lifecycle_test`,
  `resv_view_test`, `resv_capacity_test`, `resv_scenario_test` (pulls and changes interleaved), `resv_replay_test`,
  `resv_restart_test` (ruling 34),
  `resv_rx_test` (`cal_module` and `resv_module` in `lib/rt/rx` with `RX_VERSIONS_BY_CALL`), and `resv_react_fuzz`.

## A text restarts at its first part (ruling 34)

`reservations.md` 6.3 step 4 prefers *continue*; ruling 34 overrides it for part 0. A `resv.put_text` part 0 that
repeats the stored text is skipped only when no half-received text of that record and field is staged. If one is
staged (a pull stopped between parts), part 0 is emitted, so the fold's start mode discards the stale stage and the
whole text is assembled again from this pull: a text is never made of parts of two pulls. The first re-pull after an
interruption therefore writes every part once, even of an identical text; that commit changes no stored byte and
emits no `resv.changed_outside`, because the completed text is compared with the stored one. Without an
interruption the stage is empty after every completed text, so a re-pull of an unchanged row still appends nothing.
A change's texts already restart at part 0: `resv.request_text` has no skipping and part 0 always opens a new stage.
