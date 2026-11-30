# Wave 3 contract: `notify` (`alerts`, `alerttool`)

*2026-11-30 · T300-notify · binds the implementers of T300-alerts, T300-alerttool and T302-registry, and every
subsystem that raises a notification*

[plan/wave3.md](../wave3.md) (all of it) and [plan/wave2.md](../wave2.md) (sections 2, 3, 4, 7, 8, 9 and the rulings
of section 11) bind this file. Where this file adds to them it says so in section 10.

## 1. Purpose and scope

`notify` keeps the notifications the system raises for the team: something a person has to look at (an invoice not
paid, a payment request past its due date, a night whose card income does not match the receipts, an adapter that
keeps failing). Subsystems raise them with one signal; any person, or an agent acting for one, lists them and marks
them done.

Out of scope: deciding when a condition holds (the raising subsystem owns the rule, wave3 section 3); sending
anything (no e-mail, chat or push; a later wave may add delivery); reopening, editing, deleting or assigning a
notification; roles; priorities; reminders.

## 2. Where things live

| Thing | Path |
|---|---|
| state module | `systems/club/notify/alerts/` (header `alerts.h`, target `//systems/club/notify/alerts:alerts`) |
| tool module | `systems/club/notify/alerttool/` (header `alerttool.h`, target `//systems/club/notify/alerttool:alerttool`) |

**Header name.** plan/wave3.md section 8 names "`notify.h`"; section 5 names the state module `alerts`. The
directory and module stay `alerts` (wave3 section 5); its one public header is therefore
`systems/club/notify/alerts/alerts.h`. Every name wave3 fixes lives there unchanged: `notify_slice_t`,
`notify_raised`, `NOTIFY_RAISE`, `NOTIFY_KIND_*` with their values. Every other public name of the module uses the
subsystem prefix `notify_` / `NOTIFY_` too, except the two objects whose names follow the module rule of wave2
section 4: `alerts_module`. The tool module uses `alerttool_` / `ALERTTOOL_`. A raising subsystem includes
`"systems/club/notify/alerts/alerts.h"` and depends on `//systems/club/notify/alerts:alerts`.

## 3. Event types

Seven types of the budget of ten. Version `NOTIFY_TYPE_VERSION` (1) for all.

| Id | Name (`ev_type_t.name`) | Kind | Class | Payload | Emitted by | Consumed by |
|---|---|---|---|---|---|---|
| `NOTIFY_MARK_DONE` = base + 0x00 (0x0B00) | `notify.mark_done` | command | `EV_EPHEMERAL` | `notify_done_t` (24) | `alerttool` | `notify` reactor |
| `NOTIFY_PUT_NOTE` = base + 0x01 (0x0B01) | `notify.put_note` | command | `EV_EPHEMERAL` | `textparts_part_t` (72) | `alerttool` | `notify` reactor |
| `NOTIFY_OPENED` = base + 0x40 (0x0B40) | `notify.opened` | fact | `EV_DURABLE` | `notify_opened_t` (72) | `notify` reactor | records fold |
| `NOTIFY_DONE` = base + 0x41 (0x0B41) | `notify.done` | fact | `EV_DURABLE` | `notify_done_t` (24) | `notify` reactor | records fold, notes fold |
| `NOTIFY_NOTE_SET` = base + 0x42 (0x0B42) | `notify.note_set` | fact | `EV_DURABLE` | `textparts_part_t` (72) | `notify` reactor | notes fold |
| `NOTIFY_REJECTED` = base + 0x43 (0x0B43) | `notify.rejected` | fact | `EV_DURABLE` | `notify_rejected_t` (8) | `notify` reactor | records fold |
| `NOTIFY_RAISE` = base + 0x80 (0x0B80) | `notify.raise` | signal | `EV_EPHEMERAL` | `notify_raise_t` (72) | raising reactors of other subsystems | `notify` reactor |

The module keeps no clock and folds no root type: the time of a notification is the raise's `raised_utc`, the time
of marking done is the command's `done_utc` (wave3 section 3).

### 3.1 Payloads

All little-endian, no implicit padding, pinned by `_Static_assert` in `alerts.h`.

**`notify_raise_t`** (72, fixed by wave3 section 3): `kind` u16 @0, `subsystem` u8 @2, `reserved[5]` @3, `night`
i32 @8, `raised_utc` u32 @12 (Unix seconds, from the tick or command being handled), `subject[16]` @16, `amount_cents` i64 @32, `title[32]` @40.

**`notify_opened_t`** (72): `raised_utc` i64 @0, `amount_cents` i64 @8, `subject[16]` @16, `title[32]` @32, `night` i32
@64, `kind` u16 @68, `reserved` u16 @70 (zero). The `subsystem` byte of the raise is not stored: a valid raise has
`subsystem == kind >> 8`. **The payload carries no id**: the records fold gives the notification its id (4.5), so
that two raises answered in one input get two ids (lead ruling on review blocker 2). `NOTIFY_CAP` (2048) stays far
below 65,535, the largest id a 16-bit index slot holds, which a `_Static_assert` pins.

**`notify_done_t`** (24, command and fact alike): `id` u32 @0, `person` u32 @4, `done_utc` i64 @8, `note_len` u16 @16
(bytes of the note that will follow, 0 for none), `reserved[6]` @18 (zero).

**`textparts_part_t`** (72) for `NOTIFY_PUT_NOTE` / `NOTIFY_NOTE_SET`: `owner` = `club_id_from_u32(id)`, `field` =
`NOTIFY_FIELD_NOTE` (1); the rest as `lib/ds/textparts`.

**`notify_rejected_t`** (8): `id` u32 @0 (0 when the command named none that could be read), `command` u16 @4 (the
command's type id), `reason` u8 @6 (`notify_reject_t`), `reserved` u8 @7.

### 3.2 Kinds (`notify_kind_t`)

| Kind | Value | Words (`notify_kind_words`) | Subject words (`notify_subject_words`) | Raised by | Subject |
|---|---|---|---|---|---|
| `NOTIFY_KIND_PAYMENT_OVERDUE` | `CLUB_BASE_BANK + 1` = 0x0C01 | `payment overdue` | `payment request` | bank | `club_id_from_u32(request)` |
| `NOTIFY_KIND_CARD_GAP` | `CLUB_BASE_BANK + 2` = 0x0C02 | `card income gap` | `night` | bank | `club_id_from_u32(night)` |
| `NOTIFY_KIND_ADAPTER_FAILING` | `CLUB_BASE_VIVA + 1` = 0x0D01 | `adapter failing` | `adapter` | viva sync | bytes 0..3 the adapter id (u32 little-endian), bytes 4..7 the night the failing streak began (i32 little-endian), rest zero (wave3 section 8) |
| `NOTIFY_KIND_INVOICE_UNPAID` | `CLUB_BASE_INVOICES + 1` = 0x0E01 | `invoice unpaid` | `invoice` | invoices | `club_id_from_u32(invoice)` |

Only these kinds are accepted. A new kind is a change to `alerts.h` (the enum and the two word tables) made by the
lead together with the raising subsystem's task.

### 3.3 Rejection reasons (`notify_reject_t`)

| Code | Name | When |
|---|---|---|
| 1 | `NOTIFY_REJECT_BAD_FIELD` | a field outside its range (4.2, 4.3) |
| 2 | `NOTIFY_REJECT_UNKNOWN` | no notification with that id |
| 3 | `NOTIFY_REJECT_NOTES_FULL` | the note does not fit the free bytes of the note pool |
| 4 | `NOTIFY_REJECT_NOT_DONE` | a note part for a notification that is still open |
| 5 | `NOTIFY_REJECT_NO_NOTE` | a note part for a notification marked done without a note |
| 6 | `NOTIFY_REJECT_NOTE_ORDER` | a note part out of order |
| 7 | `NOTIFY_REJECT_NOTE_LENGTH` | the parts would make the note longer, or end it shorter, than `note_len` |
| 8 | `NOTIFY_REJECT_NOTE_DONE` | a note part after the note is complete |

A raise is never rejected with a fact (4.1).

## 4. `alerts`

### 4.1 Raises: the `notify` reactor on `NOTIFY_RAISE`

Checked in this order; the first that holds ends the handling **with no event at all**:

1. `ev_get` of the payload fails.
2. `notify_raise_ok(&raise)` is false (4.8).
3. `notify_raised(slice, raise.kind, raise.subject)` is true: the pair was raised before, open or done.
4. `n_records == NOTIFY_CAP` (the list is full).

Otherwise it emits one `NOTIFY_OPENED`: `raised_utc` widened from the raise, `kind`, `night`, `subject`,
`amount_cents` and the 32 `title` bytes copied from the raise, `reserved` zero. Header: `corr` and `mono_ms` copied
from the raise. The reactor assigns no id. Why: the facts of one input are folded only after its whole cascade, so
when `bank.watch` and `invoices.unpaid` both raise on one `CLUB_TICK`, the reactor answers both raises against the
same `n_records`; an id taken from it would be the same for both facts, and the second would be lost. The fold
numbers the facts in log order instead (4.5).

Why no rejection fact: a raise is not a command. The raiser raises again on every tick while the condition holds
and `notify_raised` is false, so a refusal written to the log would add a fact every second. Cases 1 and 2 are bugs
of the raiser, caught by its own tests with `notify_raise_ok`; in case 4 nothing frees room (4.4) and the list
tool warns. The raise is simply tried again by its owner.

### 4.2 `NOTIFY_MARK_DONE`

Checks in order, first failure wins:

| # | Check | Outcome |
|---|---|---|
| 1 | `ev_get` fails, or `id == 0`, `person == 0`, `done_utc <= 0`, `note_len > NOTIFY_NOTE_MAX` (160), or `reserved` not all zero | `NOTIFY_REJECTED` `BAD_FIELD` |
| 2 | `id > n_records` | `NOTIFY_REJECTED` `UNKNOWN` |
| 3 | the record is already done | no event (wave2 rule 1: a repeat changes nothing) |
| 4 | `note_len > notify_note_room(notes)` | `NOTIFY_REJECTED` `NOTES_FULL` |
| 5 | - | `NOTIFY_DONE` with the command's payload |

`person` and `done_utc` are in the payload because the list shows who marked each notification done and when
(wave2 section 3, "who and when"). The tool fills them from `env.call`.

### 4.3 `NOTIFY_PUT_NOTE`

The note of a done notification travels as text parts right after its `NOTIFY_DONE` (wave2 section 4: the record
first). Checks in order, first failure wins (`ref` = the note reference of the id, `record` = the record):

| # | Check | Outcome |
|---|---|---|
| 1 | `ev_get` fails, `textparts_part_ok` false, `field != NOTIFY_FIELD_NOTE`, or `club_id_to_u32(owner)` fails | `REJECTED` `BAD_FIELD` (id 0 when the owner cannot be read) |
| 2 | `id > n_records` | `REJECTED` `UNKNOWN` |
| 3 | `record.state == NOTIFY_STATE_OPEN` | `REJECTED` `NOT_DONE` |
| 4 | `record.note_len == 0` | `REJECTED` `NO_NOTE` |
| 5 | `textparts_complete(&ref.state)` | `REJECTED` `NOTE_DONE` |
| 6 | `part != 0` and (`part != ref.state.next_part` or `n_parts != ref.state.n_parts`) | `REJECTED` `NOTE_ORDER` |
| 7 | (`part == 0` ? 0 : `ref.state.len`) + `len` > `note_len`, or `part == n_parts - 1` and that sum != `note_len` | `REJECTED` `NOTE_LENGTH` |
| 8 | - | `NOTIFY_NOTE_SET` with the same part |

Part 0 always restarts an incomplete note (as wave2 ruling 34). A complete note never changes: done is final,
note included. The tool never sends parts for a notification that was already done before its call.

### 4.4 Slices

| Slice id | Struct | Bytes | Folded from |
|---|---|---|---|
| `NOTIFY_SLICE` = `CLUB_SLICE_NOTIFY` (40) | `notify_slice_t` | 188,432 | `NOTIFY_OPENED`, `NOTIFY_DONE`, `NOTIFY_REJECTED` |
| `NOTIFY_NOTES_SLICE` = 41 | `notify_notes_t` | 155,656 | `NOTIFY_DONE`, `NOTIFY_NOTE_SET` |

Slices 42 and 43 stay free. Total 344,088 bytes.

**`notify_slice_t`**: `records[NOTIFY_CAP]` of `notify_record_t` (88 bytes: `raised_utc`, `done_utc`, `amount_cents`,
`subject[16]`, `title[32]`, `night`, `done_by`, `kind`, `state`, `reserved`, `note_len`, `reserved2[2]`); record
`id` lives at index `id - 1`; `index[NOTIFY_INDEX_SLOTS]` (4096 × u16, 4.7); `n_records`, `n_open`, `n_rejected`,
`n_ignored`.

**`notify_notes_t`**: `used` (pool bytes reserved), `n_ignored`, `refs[NOTIFY_CAP]` of `notify_note_ref_t` (`at`,
`note_len`, `assigned`, `reserved`, `state`), `pool[NOTIFY_NOTE_POOL]` (131,072 bytes).

**Capacities and what they assume.** A small venue: about 25 supplier invoices a month, a few payment requests a
month, 150 to 200 open nights a year, three adapters. Realistic volume 150 to 250 notifications a year; the worst
case (every invoice late, a gap every night) about 600. `NOTIFY_CAP` 2048 gives 8 or more years at the realistic
rate and 3.4 at the worst. The pool holds 819 notes of the full 160 bytes, or about 3,000 notes of 40 bytes. Both
slices stay under 256 KB. Slices live in memory and are rebuilt from the log at every start, so a later wave raises
the constants without any migration.

**When full.** `NOTIFY_CAP` reached: new raises are dropped (4.1, case 4) and nothing is ever evicted. A ring of
done records was considered and refused: replay would stay deterministic, but an evicted pair would make
`notify_raised` false again and the condition would raise a second notification, breaking "one per (kind, subject),
ever" (wave3 section 3). Pool full: `mark_notification_done` with a note is refused `NOTES_FULL`; without a note it
still works. The list tool warns from 10 % free (6.2).

**Time.** `raised_utc` comes in the raise (the raiser copies `now_utc` of the `CLUB_TICK`, or the time in the
command it handles) and goes into `NOTIFY_OPENED` as an `int64_t`; `done_utc` comes in `NOTIFY_MARK_DONE`, filled by
the tool from `env.call->now_utc`. Both slices are therefore functions of the facts alone, and replay into zeroed
slices gives the same bytes.

### 4.5 Fold rules

Records fold (`notify_fold`, slice 40):

- `NOTIFY_OPENED`: ignored (`n_ignored` + 1, nothing else changes) when `n_records == NOTIFY_CAP`, when `reserved`
  is not zero, or when the index already holds (`kind`, `subject`). Otherwise **the fold assigns `id = n_records +
  1`**: `records[id - 1]` gets the payload's fields, `state = NOTIFY_STATE_OPEN`, `done_utc = 0`, `done_by = 0`,
  `note_len = 0`, reserved bytes zero; the index gets the id (4.7); `n_records` + 1, `n_open` + 1. Ids are
  therefore dense, in log order, and replay gives every notification the id it had live.
- **When the (kind, subject) check fires.** Never in a log the module wrote: the reactor drops a raise whose pair
  `notify_raised` already finds (4.1, case 3), the facts of earlier inputs are folded before the next input is
  handled, and within one input a pair cannot be raised twice (each raiser raises at most once per input, section
  5.1, and each kind has exactly one raiser, 3.2). Two raises of **different** pairs in one input are both opened,
  with consecutive ids. The check stays so that a duplicated log record cannot open a second notification.
- `NOTIFY_DONE`: ignored (`n_ignored` + 1) when `id` is 0 or above `n_records`, or the record is already done.
  Otherwise `state = NOTIFY_STATE_DONE`, `done_by = person`, `done_utc`, `note_len`; `n_open` - 1.
- `NOTIFY_REJECTED`: `n_rejected` + 1.

Notes fold (`notify_notes_fold`, slice 41):

- `NOTIFY_DONE` with `note_len > 0`: ignored (`n_ignored` + 1) when `id` is 0 or above `NOTIFY_CAP`, the ref is
  already `assigned`, or `used + note_len > NOTIFY_NOTE_POOL`. Otherwise `ref = {at = used, note_len, assigned = 1,
  state zero}` and `used += note_len`. With `note_len == 0`: nothing.
- `NOTIFY_NOTE_SET`: ignored (`n_ignored` + 1) when the owner gives no id in 1..`NOTIFY_CAP`, the ref is not
  assigned, or `textparts_apply(&ref.state, pool + ref.at, ref.note_len, part)` answers `TEXTPARTS_REFUSED`.

A fact applied twice changes nothing the second time (each rule above ignores it; a second `NOTIFY_OPENED` of a
pair is caught by the index), so a duplicated log record cannot double a notification.

### 4.6 Wiring (`alerts_module`, defined in the stub as it must stay)

| Part | Value |
|---|---|
| name | `"notify"` |
| types | `notify_types` (7 rows, in the order of the table of section 3) |
| folds | `notify.records` (slice 40), `notify.notes` (41) as in 4.4 |
| reactor | `notify`: in `NOTIFY_MARK_DONE`, `NOTIFY_PUT_NOTE`, `NOTIFY_RAISE`; reads 40, 41; emits `NOTIFY_OPENED`, `NOTIFY_DONE`, `NOTIFY_NOTE_SET`, `NOTIFY_REJECTED`; `max_emit` `NOTIFY_MAX_EMIT` (1); rank `NOTIFY_RANK` |

`NOTIFY_RANK` is `CLUB_RANK_ROOT + 1` (4): it must exceed the rank of every raiser, and the viva sync reactor that
raises `ADAPTER_FAILING` has `CLUB_RANK_SYNC` (2). The root has no reactor in the hub, so nothing else is ordered
after it. Every input the reactor takes yields at most one event, so the fan-out weight of `NOTIFY_RAISE` is 1.

### 4.7 The index

`index` is an open-addressing table of `NOTIFY_INDEX_SLOTS` (4096) slots; 0 is empty, otherwise the slot holds a
record id. Hash: 32-bit FNV-1a (offset basis 2166136261, prime 16777619) over 18 bytes: `kind & 0xFF`, `kind >> 8`,
then `subject[0..15]`. The first slot is `hash & (NOTIFY_INDEX_SLOTS - 1)`; probing goes to the next slot, wrapping
at the end. Insert writes the first empty slot. Lookup probes until an empty slot, comparing the kind and subject of
the record each slot names. At most 2048 of 4096 slots are used, so every probe ends.

### 4.8 Functions

Names and signatures are in `alerts.h`. NULL arguments give the failure value shown; nothing is ever written
through a NULL pointer.

| Function | Returns |
|---|---|
| `notify_kind_known(kind)` | true for the four kinds of 3.2 |
| `notify_kind_words(kind)` | the words of 3.2; empty for an unknown kind |
| `notify_subject_words(kind)` | the subject words of 3.2; empty for an unknown kind |
| `notify_raise_ok(raise)` | true iff: `notify_kind_known(kind)`; `subsystem == kind >> 8`; `reserved` all zero; `night >= 0`; `raised_utc > 0`; `subject` not all zero; `title` holds 1 to 32 bytes before its first zero byte (32 when none), every byte after that zero is zero, the bytes are valid UTF-8 (`lib/fmt/jutf8`) and none is below 0x20 or 0x7F. Any amount, also negative or 0, is valid. NULL: false |
| `notify_raise_make(out, kind, night, raised_utc, subject, amount_cents, title)` | builds a complete `NOTIFY_RAISE` event with `ev_put` (header fields zero; the caller then copies `mono_ms` and `corr` from its input) whose payload has `subsystem = kind >> 8`, zero reserved bytes and `title` cut to at most 32 bytes on a UTF-8 character boundary, zero padded; true when that payload passes `notify_raise_ok`. False, `*out` untouched, otherwise (also for NULL `out` or `subject`) |
| `notify_raised(slice, kind, subject)` | true iff a record with that kind and subject exists, open or done (fixed by wave3). NULL: false |
| `notify_get(slice, id)` | the record for id 1..`n_records`; NULL otherwise |
| `notify_title(record)` | the title bytes before the first zero (at most 32); empty for NULL |
| `notify_count(slice)` / `notify_open_count(slice)` | `n_records` / `n_open`; 0 for NULL |
| `notify_free(slice)` | `NOTIFY_CAP - n_records`; 0 for NULL |
| `notify_list(slice, filter, skip, out, cap, matched)` | see below |
| `notify_note(notes, id)` | the note when complete; empty when none, incomplete, bad id or NULL |
| `notify_note_complete(notes, id)` | true iff the ref is assigned and complete |
| `notify_note_room(notes)` | `NOTIFY_NOTE_POOL - used`; 0 for NULL |

`notify_list`: the records that match `filter`, **newest first** (descending id): `state` is in `filter.show`
(`NOTIFY_SHOW_OPEN` 1 = open, `NOTIFY_SHOW_DONE` 2 = done, `NOTIFY_SHOW_ALL` 3) and the local date of `raised_utc`
(`eutime_local_day(raised_utc, CLUB_UTC_OFFSET_S)`) is in `[from_day, to_day]` (days since 1970-01-01; 0 and
`INT32_MAX` mean no bound). It skips the first `skip` matches, writes up to `cap` ids to `out`, returns how many it
wrote and sets `*matched` (when not NULL) to the number of all matches. Returns 0 with `*matched` 0 when `slice` or
`filter` is NULL, `show` is 0 or above 3, `reserved` is not zero, `from_day > to_day`, or `out` is NULL with
`cap > 0`.

### 4.9 Life of a notification

| State | Input | Output | Next state |
|---|---|---|---|
| none | valid raise, room left | `NOTIFY_OPENED` | open |
| none | raise not valid, or list full | nothing | none |
| open or done | raise of the same (kind, subject) | nothing | unchanged |
| open | `MARK_DONE` valid, note fits | `NOTIFY_DONE` | done (note expected when `note_len > 0`) |
| open | `MARK_DONE` note too long for the pool | `REJECTED NOTES_FULL` | open |
| done | `MARK_DONE` | nothing | done |
| done, note expected | `PUT_NOTE` parts in order | `NOTIFY_NOTE_SET` each | done, note complete after the last |
| open | `PUT_NOTE` | `REJECTED NOT_DONE` | open |

There is no way back from done.

## 5. Raising a notification from another subsystem

### 5.1 What the raising subsystem writes

1. Its module depends on `//systems/club/notify/alerts:alerts`.
2. The raising reactor consumes **only commands and signals** (usually `CLUB_TICK`), never a fact (wave2 rule 2 and
   ruling 32). A fact-fed raise would raise again on replay; the hub does not catch this case because the raise is
   a signal, so the raiser's tests must.
3. Its `club_reactor_t` lists `NOTIFY_SLICE` in `reads`, `NOTIFY_RAISE` in `emits`, rank `CLUB_RANK_DOMAIN` or
   `CLUB_RANK_SYNC` (below `NOTIFY_RANK`). It emits **at most one `NOTIFY_RAISE` per input** (wave3 section 3);
   its `max_emit` counts that one raise plus whatever else it emits.
4. For each condition it owns, in a fixed order (ascending record id): skip it when
   `notify_raised(notify_slice, kind, subject)` is true; the first one left is raised: build the event with
   `notify_raise_make` (`raised_utc` = `now_utc` of the tick, or the time carried by the command handled), copy
   `h.mono_ms` and `h.corr` from its input and `rx_emit` it. The rest wait for the next tick, one per tick.
5. The title is short English, at most 32 bytes, and tells what the record is ("Invoice 0000123 not paid").
   `amount_cents` is the amount a person needs (the invoice gross, the gap), `night` is the night concerned or 0.
6. Tests of the raiser: `notify_raise_ok` holds for every event it emits; a condition already raised is not raised
   again; one test through the hub with `alerts_module` registered next to the raiser's module, showing a tick that
   ends with one `NOTIFY_OPENED` fact.

Without `alerts_module` in the hub, a raiser's wiring names an undeclared type and `hub_open` fails, so the registry
always holds `alerts_module` once any raiser is there.

### 5.2 How the hub routes the raise

Checked against `lib/rt/rx/rx.h`, `lib/rt/rxwire/rxwire.h` and `systems/club/base/hub/src/` and proven with a
throw-away test through `hub_open` / `hub_run` (not committed):

- The hub builds one wiring from all modules, so a type declared by `alerts` may be emitted by any module's reactor
  and consumed by `alerts`' reactor. The rank check (`RXW_RANK_CYCLE`) needs the consumer's rank above the emitter's:
  4 above 1 and 2.
- The raise is appended to the cascade of the input being processed and handled after the reactors of that input,
  in FIFO order. A reactor consumes it, it is ephemeral, so it is **not an effect**: it is not logged and never
  reaches the root's signal handler. The `NOTIFY_OPENED` it causes is an effect and a fact; it goes to the log with
  the other facts of the same input, in one batch (wave2 ruling 6).
- On replay the raise does not exist; `NOTIFY_OPENED` is folded again from the log. The `notify` reactor consumes
  no fact, so replay emits nothing (hub `HUB_E_FACT_FROM_FACT` is not triggered; checked).
- Throw-away test result: a domain reactor on `CLUB_TICK` emitting `NOTIFY_RAISE` and a rank-4 reactor answering
  with `NOTIFY_OPENED` gave `HUB_OK`, one fact, zero signals for one tick.

### 5.3 The cost of a raise in the tick budget

`hub_check_fanout` refuses a wiring in which an input type can cause more than `RX_EFFECTS_CAP` events. It
weighs a reactor as `max_emit × (1 + heaviest weight of what it emits)`. `NOTIFY_RAISE` weighs 1 (the fact), so
**each raise a reactor may emit costs 2** in the weight of its input type. Measured with the current registry
(`app_modules`) plus `alerts_module` and one test raiser on `CLUB_TICK`: `max_emit` 2 opens (`CLUB_TICK` weight 16),
`max_emit` 3 is refused `HUB_E_FANOUT`. Today's tick weight is 12 (d1 sync 3, iCash sync 3, access sync 2, shifts 2,
reservations 2); `alerts` adds nothing to it (a fold carries no weight).

With `RX_EFFECTS_CAP` 16 the tick had room for only two raises in total. Lead ruling (wave3 ruling 7, task
T301-rx): `RX_CASCADE_CAP` and `RX_EFFECTS_CAP` go to 32, and each raiser emits at most one raise per input. Two
reactors raise on `CLUB_TICK` (`bank.watch` and `invoices.unpaid`, 2 each); the viva sync raises on `CLUB_NET_DONE`,
not on the tick (its tick reactor adds 2 without a raise). Measured with every wave 3 module composed from the
stubs: **`CLUB_TICK` weighs 18** (12 + 2 + 2 + 2), `CLUB_NET_DONE` 12 and `CLUB_SYNC_NOW` 10, all within the caps
of 32 (16 gives `HUB_E_FANOUT`). T302-registry waits for T301-rx.

## 6. `alerttool`

`alerttool_ctx_t` holds the records, notes and `CLUB_SLICE_PEOPLE` slices, a copy of the `club_env_t`, and working
memory (ruling 33): ids of one page, the facts of one submit, a note buffer. `bind` zeroes the context, reads the
three slices with `club_slice` and returns false (context zeroed) when `ctx` or `env` is NULL, `env->call` is NULL
or a slice is missing. `alerttool_toolset.name` is `"notifications"`. "Now" is `env.call->now_utc`; the caller is
`env.call->person`.

### 6.1 Common text rules

- Every line ends with `\n`. No answer exceeds `ALERTTOOL_TEXT_BUDGET` (24,000 bytes); the list stops after a whole
  line, keeping `ALERTTOOL_NOT_SHOWN_RESERVE` (128) bytes, and ends with `<k> more notifications not shown; call
  again with offset <m> to see them.` (`1 more notification not shown`). An offset past the end shows no lines and
  no such line.
- Counted words agree with the number: `1 open notification`, `2 open notifications`.
- Times local `YYYY-MM-DD HH:MM` (`lib/fmt/eutime`, `CLUB_UTC_OFFSET_S`); dates `YYYY-MM-DD`; a night is shown as its
  date. Money as wave2 section 8 and the other wave 3 tools: euro with two decimals, a minus sign when negative, no
  thousands separator, then ` EUR` (`23.50 EUR`, `-4.00 EUR`). A person is
  `people_name`, or `person <id>` when that is empty.
- **Notification line** N, fields in this order, separated by ` | `:
  `<id> | <open|done> | <kind words> | for <subject> | night <date or -> | amount <amount or -> | <title> | raised <time>[ | done by <person> <time>][ | note: <note>| note incomplete]`
  - `<subject>`: when `subject[8..15]` are zero and bytes 0..3 (u32 little-endian) give n > 0: `<subject words> <n>`
    (for `card income gap`: `night <date of night n>`), followed by `, since night <date>` when bytes 4..7 (i32
    little-endian) hold a night > 0 (the adapter-failing subject of wave3 section 8). Otherwise `subject <32 lowercase hex digits>`.
  - `night -` when `night` is 0; `amount -` when `amount_cents` is 0.
  - The done segment only for a done record; the note segment only when `note_len > 0`: the note when complete,
    otherwise `note incomplete`.
- **Warning** lines (last lines of `list_notifications`), each only when it holds:
  `Warning: the notification list is full (2048); new notifications are not recorded.` (no room), else
  `Warning: room for <n> more notifications; when the list is full, new ones are not recorded.` (free below
  `ALERTTOOL_NEARLY_FULL_PERCENT`, 10 %, of `NOTIFY_CAP`), and
  `Warning: room for <b> more bytes of notes.` (pool room below 10 % of `NOTIFY_NOTE_POOL`).
- Argument errors (`is_error` true, one line, nothing submitted), checked in this order: `arguments: give a JSON
  object.`; `unknown argument: <name>.` (cut to 64 bytes on a character boundary); then each tool's own in schema
  order; `notifications are not available.` when not bound.
- Numbers are read exactly from the number text: digits only, no sign, no `.`, no exponent, not a string. Text: a
  JSON string of valid UTF-8 with no byte below 0x20 and no 0x7F; lengths in bytes.
- The numbers in descriptions, schemas and texts (2048, 160, 24,000) come from the constants and are pinned with
  `_Static_assert` in `src/`.

### 6.2 `list_notifications`

Title `List notifications`. Flags `MCP_TOOL_READ_ONLY`. Submits nothing. Description (exact):

> Lists the notifications the system raised for the team, newest first: an invoice unpaid after its due date, a
> payment request past its due date, a card income gap (a night whose card payments exceed the card payments on
> its fiscal receipts) and an adapter that keeps failing to reach an outside system. By default only open ones;
> give status done or all to see the others, and from_date / to_date (YYYY-MM-DD, the local date on which it was
> raised) to narrow the range. Each line gives the notification id to pass to mark_notification_done, whether it
> is open or done, what it is about and for which record, its night and amount when they matter, its title and
> when it was raised, and for a done one who marked it done, when and the note. At most 24000 bytes per answer;
> the rest is fetched with offset. Reads only; changes nothing.

Schema:

```json
{"type":"object","properties":{"status":{"type":"string","enum":["open","done","all"],"description":"open (default), done or all"},"from_date":{"type":"string","description":"YYYY-MM-DD, first local date raised"},"to_date":{"type":"string","description":"YYYY-MM-DD, last local date raised"},"offset":{"type":"integer","minimum":0,"maximum":2048,"description":"notifications to skip, from a previous answer"}},"additionalProperties":false}
```

Argument errors, in this order:

| case | text |
|---|---|
| `status` | `status: give open, done or all.` |
| `from_date`, `to_date` | `<arg>: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` |
| `to_date` before `from_date` | `to_date: must not be before from_date.` |
| `offset` | `offset: give a whole number from 0 to 2048.` |

Answer: first line `<n> open notifications`, `<n> done notifications` or `<n> notifications` (status all), then
` raised <from> to <to>`, ` raised from <from>` or ` raised up to <to>` when dates were given, then `, newest first.`
(only `.` when n is 0). Then line N for each shown record, then the paging line, then the warnings. Never `is_error`.

Example (invented), `{}`:

```
2 open notifications, newest first.
14 | open | card income gap | for night 2026-12-04 | night 2026-12-04 | amount 23.50 EUR | Card income above receipts | raised 2026-12-05 12:00
12 | open | invoice unpaid | for invoice 31 | night - | amount 412.80 EUR | Invoice 0000123 not paid | raised 2026-12-03 09:15
```

Example (invented), `{"status":"done","from_date":"2026-11-01","to_date":"2026-11-30"}`:

```
1 done notification raised 2026-11-01 to 2026-11-30, newest first.
9 | done | adapter failing | for adapter 4 | night - | amount - | Card payments not synced 24 h | raised 2026-11-20 06:00 | done by Ana Petrova 2026-11-20 10:42 | note: key renewed in the portal
```

### 6.3 `mark_notification_done`

Title `Mark a notification done`. Flags `MCP_TOOL_DESTRUCTIVE | MCP_TOOL_IDEMPOTENT` (6): done is final and cannot
be undone; a repeat has no further effect. Description (exact):

> Marks one notification done: a person has dealt with it. Give notification_id (from list_notifications) and,
> optionally, a note of at most 160 bytes saying what was done. Done is final: it cannot be reopened, and the same
> record (that invoice, payment request, night or adapter) never raises a notification of the same kind again.
> Marking a done notification again changes nothing and answers Unchanged. The change is immediate and lives only
> in this system; it does not pay, fix or send anything.

Schema:

```json
{"type":"object","properties":{"notification_id":{"type":"integer","minimum":1,"maximum":2048,"description":"id from list_notifications"},"note":{"type":"string","description":"what was done, at most 160 bytes"}},"required":["notification_id"],"additionalProperties":false}
```

Argument errors, in this order:

| case | text |
|---|---|
| missing | `notification_id: required.` |
| not a whole number 1..2048 | `notification_id: give a whole number from 1 to 2048.` |
| no such record | `notification_id: no notification <n>.` |
| `note` empty, too long, line break or control byte | `note: give 1 to 160 bytes of text without line breaks.` |

Then:

1. When the record is already done, nothing is submitted: the Unchanged answer.
2. Otherwise one `notify.mark_done` (`id`, `person` = caller, `done_utc` = now, `note_len` = bytes of the note or 0).
3. After `NOTIFY_DONE` with a note: the parts of `textparts_make`, one `notify.put_note` each, in order, stopping at
   the first part not answered by `NOTIFY_NOTE_SET`.

| outcome | first line | `is_error` |
|---|---|---|
| `NOTIFY_DONE` (and every part saved) | `Done: notification <id>.` | false |
| `NOTIFY_DONE`, a part not saved | `Done: notification <id>; the note was not saved completely.` | false |
| already done, or the command produced no fact | `Unchanged: notification <id> was already done by <person> <time>.` | false |
| `NOTES_FULL` | `Refused: there is no room left for notes (<room> bytes free); mark it done without a note or with a shorter one. Nothing changed.` | true |
| other rejection | `Refused: the change is not valid (reason <code>); nothing changed.` | true |
| submit not OK | `Not marked: the change could not be recorded.` | true |

After `Done` and `Unchanged`: line N as the record now is; for `Unchanged` with a note given, `The note was not
saved: a done notification keeps what it has.`; last `<n> open notifications left.` (`1 open notification left.`).

Example (invented), `{"notification_id":12,"note":"paid by transfer on 2026-12-04"}`:

```
Done: notification 12.
12 | done | invoice unpaid | for invoice 31 | night - | amount 412.80 EUR | Invoice 0000123 not paid | raised 2026-12-03 09:15 | done by Boris Kolev 2026-12-05 11:02 | note: paid by transfer on 2026-12-04
1 open notification left.
```

The same call again:

```
Unchanged: notification 12 was already done by Boris Kolev 2026-12-05 11:02.
12 | done | invoice unpaid | for invoice 31 | night - | amount 412.80 EUR | Invoice 0000123 not paid | raised 2026-12-03 09:15 | done by Boris Kolev 2026-12-05 11:02 | note: paid by transfer on 2026-12-04
The note was not saved: a done notification keeps what it has.
1 open notification left.
```

### 6.4 No third tool

A `get_notification` was considered: every field is in the list line, `status all` with a date range finds an old
one, and `mark_notification_done` answers with the line. Two tools are enough.

## 7. Who may do what

Any caller admitted by the root may list notifications and mark any of them done, as every wave 2 tool (no roles).
The invoice reader's service person (wave3 section 4) can too; nothing in this contract treats it differently.

## 8. Tests

**alerts** (wave2 section 9): layout of every payload, record and slice; `notify_types` passes `ev_table_check`; the
module validates in `hub`; kind words and subject words for each kind and an unknown one; `notify_raise_ok` for
each rule (each reserved byte, subsystem mismatch, negative night, zero subject, empty title, a 32-byte title with no
zero, a byte after the zero, broken UTF-8, a control byte, an unknown kind) and a valid raise with a negative
amount; `notify_raise_make` cutting a 40-byte Cyrillic title on a character boundary and refusing what `raise_ok`
refuses, `*out` untouched; the reactor on raises: the first raise emits a `NOTIFY_OPENED` with the raise's fields and
`reserved` zero, which the fold opens as id 1, a second raise of the same pair (open, then done) emits nothing, the same subject with another kind opens a new one, an
invalid raise (also `raised_utc` 0) and the list full each emit nothing; `MARK_DONE` with one test per rejection in check
order, "first failure wins", done again giving no event, `note_len` exactly the pool room accepted and one more
refused; `PUT_NOTE` with one test per rejection in check order, a 160-byte Cyrillic note in its parts, part 0
restarting an incomplete note, a last part leaving the note short; each fold rule including a fact applied twice, a duplicated `NOTIFY_OPENED` (ignored by the index, `n_ignored` + 1),
a non-zero `reserved`, `n_open` after open and done; **fold-assigned ids**: two `NOTIFY_OPENED` of different pairs
produced by two raises handled in one input (the reactor called twice on the same slice, as the hub does within one
cascade) are folded as ids 1 and 2, in that order; the index with colliding hashes
(construct two subjects in the same slot) and wrap-around at the last slot; capacity: record 2048 opened and the
2049th raise emitting nothing; `notify_list` per show value, date bounds at both ends (local midnight edges in
summer and winter time), `skip`, `cap`, `matched`, newest first, and each bad input; every other selector with bad
input; replay: all facts of a mixed history into zeroed slices give the same bytes of the records and notes slices;
one test through the real runtime (`hub`) with `alerts_module` and an invented raiser module on `CLUB_TICK`, showing
a tick producing exactly one `NOTIFY_OPENED` and no signal for the root, then a second tick producing nothing;
**the replay test of blocker 2**: through `hub`, `alerts_module` and two invented raiser modules of different kinds
on `CLUB_TICK` (as `bank.watch` and `invoices.unpaid`); one tick yields two `NOTIFY_OPENED` facts in one batch and
the records slice holds ids 1 and 2 with the two pairs, `n_ignored` 0; a second tick yields nothing; replaying the
logged facts into a zeroed slice gives the same bytes, ids included; then a mark-done of id 2 marks the second
pair.

**alerttool**: every argument error of 6.1 to 6.3 in order; each outcome row of 6.3 with a fake sink (each
rejection, submit failure, a part refused mid-note, a command producing no fact); the four examples checked whole
with the same invented data; the subject text for each kind, a `since night` subject and a hex subject; `night -`
and `amount -`; a negative amount; paging at the 24,000-byte budget with `offset` continuing exactly and the last
line; an offset past the end; the three warnings at their edges; `bind` with each slice missing; a `c_fuzz` target
driving both tools with arbitrary and templated JSON that checks every call returns, writes valid UTF-8 lines and
stays within the budget.

## 9. Implementation tasks

| Task | Paths | Depends on |
|---|---|---|
| T300-alerts | `systems/club/notify/alerts/**` | kit, `lib/ds/textparts`, `lib/fmt/eutime`, `lib/fmt/jutf8` (all merged) |
| T300-alerttool | `systems/club/notify/alerttool/**` | T300-alerts merged; `people`, `lib/fmt/mcp` (merged) |
| T302-registry | one task for all of wave 3, [wave3.md](../wave3.md) section 9 | both merged; appends `alerts_module` first among the wave 3 modules (before any raising module) and `alerttool_toolset` first among the wave 3 toolsets |

The headers are the contract; each module task writes its sources, tests and `README.md`. T300-alerttool may add
working-memory fields to `alerttool_ctx_t` (ruling 33), nothing else. The raising reactors belong to the bank, viva
and invoices tasks and follow section 5.

## 10. Departures and notes for the lead

- **Header path**: `systems/club/notify/alerts/alerts.h`, not `notify.h` (section 2). Names and values are as fixed.
- **Raises are dropped, not rejected**, when invalid or when the list is full (4.1); a
  rejection fact would be written every second.
- **`NOTIFY_OPENED` carries no id**: the records fold assigns `n_records + 1` (3.1, 4.5; review blocker 2).
- **`NOTIFY_RANK` is 4**, above `CLUB_RANK_ROOT`, so that sync reactors can raise.
- **`notify_raised`** is declared with the parameter name `slice` instead of `s` (no two-letter names); the type and
  order are as fixed.
- The `mcp_tool_t` table stays empty in the stub (`n_tools` 0); the descriptions above are exact.

## 11. Rulings received (2026-11-30)

The lead's rulings closed every open question of the first draft: the raise carries `raised_utc` at offset 12 and
`notify` keeps no clock; one raise per input, with `RX_CASCADE_CAP` / `RX_EFFECTS_CAP` raised to 32 in T301-rx; the
adapter-failing subject holds the streak's first night in bytes 4..7; the header path above; capacity 2048, drop
when full, flags 6 for `mark_notification_done`, notes only when marking done, rank 4 and silent dropping of invalid
raises are accepted. After the review (T300-fix): the fold assigns the id (blocker 2); the adapter-failing subject's
bytes 4..7 are the night (blocker 3); the list filter argument is `status`, as in the other wave 3 tools; money
prints with ` EUR`; one registry task, T302-registry. No question is open.
