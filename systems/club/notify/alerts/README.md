# alerts: the notifications of the club system

The state module of the `notify` subsystem. Other subsystems raise a notification with the `NOTIFY_RAISE` signal
when a condition they own needs a person (an invoice unpaid, a payment request overdue, a card income gap, an
adapter failing); any person marks one done, optionally with a note. Pure: no allocation, no globals, no recursion,
no I/O, no clock. The contract is `plan/wave3/notify.md` section 4 and `plan/wave3.md` sections 3 and 8; this file
records the limits and what was decided where the contract is silent.

## Limits

| what | constant | value |
|---|---|---|
| notifications, ever | `NOTIFY_CAP` | 2,048 |
| index slots (open addressing, at most half full) | `NOTIFY_INDEX_SLOTS` | 4,096 |
| title, bytes of UTF-8 | `NOTIFY_TITLE_BYTES` | 32 |
| note, bytes | `NOTIFY_NOTE_MAX` | 160 |
| note pool, all notes together | `NOTIFY_NOTE_POOL` | 131,072 |

Nothing is ever evicted. A full list drops new raises silently; a full pool refuses a mark-done with a note
(`NOTIFY_REJECT_NOTES_FULL`), never one without.

## Kinds

A raise of any other kind is dropped. The subsystem byte of a raise is `kind >> 8`.

| kind | value | words | subject words | subject bytes | longest title |
|---|---|---|---|---|---|
| `NOTIFY_KIND_PAYMENT_OVERDUE` | 0x0C01 | payment overdue | payment request | 0..3 request | |
| `NOTIFY_KIND_CARD_GAP` | 0x0C02 | card income gap | night | 0..3 night | |
| `NOTIFY_KIND_ADAPTER_FAILING` | 0x0D01 | adapter failing | adapter | 0..3 adapter, 4..7 first night | |
| `NOTIFY_KIND_INVOICE_UNPAID` | 0x0E01 | invoice unpaid | invoice | 0..3 invoice | |
| `NOTIFY_KIND_STATEMENT_MISSING` | 0x1001 | statement missing | account | 0 account, 1..4 month | `Statement 255 2026-12` (21) |
| `NOTIFY_KIND_FISCAL_MISSING` | 0x1002 | fiscal reports missing | device | 0 device, 1..4 month | `Fiscal 255 2026-12` (18) |
| `NOTIFY_KIND_UNMATCHED` | 0x1003 | unmatched money | month | 0..3 month | `Unmatched money 2026-12` (23) |
| `NOTIFY_KIND_MONTH_OPEN` | 0x1004 | month not closed | month | 0..3 month | `Month 2026-12 not closed` (24) |
| `NOTIFY_KIND_CLOSED_CHANGED` | 0x1005 | closed month changed | month | 0..3 month, 4 close count | `Closed month 2026-12 changed` (28) |
| `NOTIFY_KIND_LABOUR_FINDING` | 0x0601 | labour rule broken | person | 0..3 person, 4..7 week, 8 rule | `Labour rule 255 2026-12-28` (26) |
| `NOTIFY_KIND_SCHEDULE_UNAPPROVED` | 0x0602 | schedule not approved | month | 0..3 month | `Schedule 2026-12 not approved` (29) |
| `NOTIFY_KIND_COVERAGE` | 0x0603 | staffing rule failed | night | 0..3 night | `Staffing 2026-12-31` (19) |

Numbers are little-endian; a month is its first day and a week its Monday (days since 1970-01-01, i32). The words
of the last eight are this module's choice: `plan/wave4.md` section 10 fixes their values, subjects and titles only.
Adding kinds changed no fold: a log written before them replays to the same bytes.

## Slices

| slice id | struct | bytes | folded from |
|---|---|---|---|
| `NOTIFY_SLICE` (40) | `notify_slice_t`: records at `id - 1`, the index, four counters | 188,432 | opened, done, rejected |
| `NOTIFY_NOTES_SLICE` (41) | `notify_notes_t`: pool use, one note reference per id, the pool | 155,656 | done, note set |

A zero slice is the empty state. Replay of the facts into zeroed slices gives the same bytes.

## Events

Version 1. Commands and the signal are `EV_EPHEMERAL`, facts `EV_DURABLE`.

| id | name | payload | bytes |
|---|---|---|---|
| 0x0B00 | `notify.mark_done` | `notify_done_t` | 24 |
| 0x0B01 | `notify.put_note` | `textparts_part_t` | 72 |
| 0x0B40 | `notify.opened` | `notify_opened_t` | 72 |
| 0x0B41 | `notify.done` | `notify_done_t` | 24 |
| 0x0B42 | `notify.note_set` | `textparts_part_t` | 72 |
| 0x0B43 | `notify.rejected` | `notify_rejected_t` | 8 |
| 0x0B80 | `notify.raise` | `notify_raise_t` | 72 |

A note part's `owner` is `club_id_from_u32(id)` and its `field` is `NOTIFY_FIELD_NOTE` (1).

## Reactor (`notify`, rank 4, at most one event per input)

- **Raise.** Dropped with no event when unreadable, invalid (`notify_raise_ok`), already raised (open or done) or
  the list is full. Otherwise `NOTIFY_OPENED` with the raise's fields, `corr` and `mono_ms` copied. The fact
  carries no id.
- **Mark done.** `BAD_FIELD` (unreadable, id 0, person 0, time not positive, note over 160, reserved bytes),
  `UNKNOWN` (id above the count), nothing for a record already done, `NOTES_FULL` (note above the pool room),
  else `NOTIFY_DONE` with the command's payload.
- **Put note.** `BAD_FIELD` (unreadable, bad part, wrong field, owner not a number; id 0 when no owner),
  `UNKNOWN`, `NOT_DONE`, `NO_NOTE`, `NOTE_DONE` (note complete), `NOTE_ORDER`, `NOTE_LENGTH` (longer than
  announced, or the last part leaves it short), else `NOTIFY_NOTE_SET` with the same part. Part 0 restarts an
  incomplete note.

Every rejection is `NOTIFY_REJECTED` with the id, the command's type id and the reason; the first failing check wins.

## Folds

- **Opened** gets the id `n_records + 1`, so two raises answered in one input get consecutive ids in log order.
  Ignored (`n_ignored` + 1) when the list is full, `reserved` is not zero, the pair is already indexed or the
  payload cannot be read.
- **Done** marks the record; ignored for id 0, an id above the count or a record already done.
- **Rejected** counts.
- **Done with a note** reserves `note_len` pool bytes in log order; ignored for an id outside 1..2,048, a reference
  already assigned or a pool that cannot hold it.
- **Note set** applies the part with `textparts_apply`; ignored when the owner gives no id, the reference is not
  assigned, the note is already complete, or `textparts` refuses the part.

## Index

FNV-1a (32 bits) over `kind` low byte, `kind` high byte and the 16 subject bytes; the first slot is the hash masked
to 4,096 slots; linear probing with wrap-around; a slot holds a record id, 0 is empty.

## Decisions where the contract is silent

- The notes fold also ignores a note part once the note is complete. Without it, a duplicated part 0 after the
  last part would restart a finished note on replay; the contract promises that a complete note never changes.
- An unreadable `NOTIFY_OPENED`, `NOTIFY_DONE` or `NOTIFY_NOTE_SET` (wrong version) counts as ignored.
