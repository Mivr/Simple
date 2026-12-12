# reservations.resv

The reservations state of the Venue system: the mirror of the website's rows and the state machine of the
outbound changes (book, update, cancel, reinstate) sent to the website. Contract: `plan/wave5/port.md` section 4.4,
4.2 (rules), 4.10 (time), D10, D41 and the T604a row of section 11; rulings T1 to T4 and AE1. It replaces the old
`resv` slices and reactors (`systems/club/reservations/resv`) except the request handler, which is `resv_change`
(T604b).

| Part | Content |
|---|---|
| module name | `reservations.resv`; descriptor `resv_module` |
| selector | `reservations.book`, one part `resv_book` (458,784 bytes), state `resv_state` |
| handlers | `reservations.put`, `put_cancelled`, `drop`, `apply`, `fail` (website inputs, routed), its own `clock.tick`, `rt.started` and `reservations.requested` (wake only) |
| folds | own records: `set`, `text_set`, `cancelled_at`, `removed`, `changed_outside`, `requested`, `applied`, `failed`, `change_forgotten`, `rejected`, `clock.tick`, `rt.started`, `clock.wake` |
| emits | `set` (texts tail), `text_set`, `cancelled_at`, `removed`, `changed_outside`, `applied`, `failed`, `rejected`, `clock.wake` |

The book holds 2,048 mirror records, 256 change entries, eight counters and a 229,376-byte text pool. The pool
keeps the old layout and accounting (a 28-byte header per owner, then the five texts back to back), so a put is
refused `TEXTS_FULL` exactly where the old one was. One selector holds all of it so that the fold of `applied`
moves a change's texts into its record in one place.

## Handlers

| Input | Emits | Check order |
|---|---|---|
| `put` | `set` with every text of the record (written or kept), or `text_set` alone when only one text changed; then a `rejected` per refused text; then one `changed_outside` | fields, tail, table, `FULL` (no record and 2,048 counted); per text: undeclared, over its limit or not text → `BAD_TEXT`, no room → `TEXTS_FULL` |
| `put_cancelled` | `cancelled_at` once | as the old reactor |
| `drop` | `removed` for a known id | zero id → `BAD_FIELD` |
| `apply` | `applied` once, `applies` 1 when the mirror takes it | nonzero kind, fields, texts, applies, id or reason → `BAD_FIELD`; unknown change; failed → `NOT_WAITING`; an older waiting change of the same reservation or missing texts → `NOT_READY`; applied → nothing |
| `fail` | `failed` once with the reason | nonzero values → `BAD_FIELD`; reason not text → `BAD_TEXT`; unknown change; applied → `NOT_WAITING`; failed → nothing |
| `clock.tick` | `failed` "texts incomplete" for at most 2 waiting changes, oldest first, then `clock.wake` of the need it leaves | none; no time is read |
| `rt.started` | `clock.wake` of the need | none |
| `reservations.requested` | `clock.wake` of 1 when the pending wake is not 1 | none |

A reply whose kind, fields, texts or applies lie outside the catalog's range (only a stored record can carry one)
gets the old `BAD_FIELD` rejection and also fails its change if it waits, with the reply's reason when that is text
and an empty one otherwise (T3). `applied` and `failed` copy kind, fields and texts from the stored request, each
set to 0 when it is outside the catalog's range, so a stored request with any value can still be answered.

## Wakes

The book keeps the pending wake in `wake_s` (the old reserved word, so the size stays 458,784). Need: 1 while a
waiting change misses a declared text, else none. The tick fails at most 2 such changes and posts the need of the
ones left; `rt.started` posts the need. The fold of `requested` is the only one that can open the need, and a handler
runs before the fold of its record, so the handler of `requested` posts 1 whenever the pending wake is not 1 (BM1
form, `cross_kinds` in the bench); a complete change then costs one tick that fails nothing and posts nothing. Folds:
`clock.tick` and `rt.started` clear `wake_s`, `clock.wake` lowers it.

Tests: `tests/resv_wake_test.c`, and the bench opens the kit with the need hook, so every step of the other tests is
judged too. `resv_change`'s bench, which also runs this module, skips the wake records in its output counts. The
fuzz opens the bench without the hook and checks the same rules itself: a need has `0 < wake_s <= 1` after every step
and stored fold, a tick posts exactly its need, and other steps post nothing. With the hook, which hashes the
458,784-byte book twice a step, 50,000 runs took 61 s, against 16 s for the base; without it they take 17 s.

## Fold rules

A value from a record is checked before it is used as an index, a size or a count (D41, T1); counts saturate
(`resv_count_up`) and `n_records` floors at 0.

| Record | Effect | Counted |
|---|---|---|
| `set` | the record of that id (the first free one when new) takes the core, `SEEN`, and `FRESH` on first sight; an active status clears `cancelled_utc`; each declared text of length 0 keeps the stored one, an undeclared one is cleared | `n_dropped` with no free record; `n_refused` for a bad tail or a text that does not fit |
| `text_set` | one text of an existing record | `n_refused` for a bad field or tail |
| `requested` | the entry of that change (the first free one when new) waits with the request; `at_utc` is the head time in seconds, 0 when unknown | `n_dropped` with no free entry |
| `applied`, `failed` | a waiting entry only; `applied` writes the entry's own request into the mirror and moves its texts | never |
| `change_forgotten` | frees an `APPLIED` or `FAILED` entry and its texts; a waiting one stays | never |
| `rejected` | `n_rejected` up | always |

## Decisions and deviations from the old module

- Texts arrive whole in tails (D10): the old part stages, `TEXT_ORDER` and the restart rules (ruling 34) are gone.
- `changed_outside` is one event per put (the old core and text events merged), masked by the fields of waiting
  changes.
- `change_forgotten` frees only a closed entry; the old fold freed any. The handler never sends another.
- `text_set` and the texts of `set` need an existing record, so no text is kept without an owner.
- The module reads no calendar state: the event checks belong to the request handler (T604b).
- The booking room (`resv_booking_room`) and the forgettable entry (`resv_forgettable`) are selectors for T604b.

## Old tests with no counterpart

`a_part_out_of_order_is_refused_and_clears_the_stage`, the eight restart tests and
`request_text_refuses_malformed_and_unknown_owners`, `settled_changes_take_no_texts` (text parts are gone); the
layout tests (pinned sizes are `_Static_assert`s in `resv.h`; type table and wiring are the catalog's and the
system's); the request tests (T604b); the `rx` and replay tests (`refold_gives_the_same_state` and the kit tests
cover the fold; wiring is T605b).
