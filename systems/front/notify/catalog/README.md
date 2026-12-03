# front.notify catalog

The subsystem catalog of the `notify` subsystem of the `front` system of the club application (slot 2 of Front, scope 2,
kinds from 8192; `plan/wave5/port.md` sections 4.1, 4.5 and 4.7, decisions D7, D13, D34, D36, D40 and D50, rulings T1
and AE1). It is the contract the three modules of `notify` are built on: `alerts` (state and handlers of the raise and
of the mark-done), `notify_ask` and `notify_view`. It lists no library: Front's `notify` has no tick, no `declare.rows`
and no `call.unwrap`, its `ask` handles `mcp`'s `call.request_4` and its view emits `mcp`'s `call.reply` (host D36), and
its tool rows are in Front's table (`systems/front/system`), so this catalog holds no tool rows.

The old family `notify` is the subsystem's only old event module, so its names stay (D34). Every "when" field left the
payloads (section 4.10): `raised_utc` of the raise and of `opened`, and `done_utc` of `done`; the head time of the record
is the time. A fixed part with a tail is a multiple of 8 bytes, so `notify.done` is 16 bytes (six reserved bytes). The old `notify.put_note` and `notify.note_set` are gone: a note is the tail of `notify.mark_done` and of
`notify.done` (section 7.2, text joins). The title, a NUL-padded 32-byte field before, is a text tail.

| Index | Kind | Entry | Border | Fixed part | Tail (most) |
|---|---|---|---|---|---|
| 0 | `NOTIFY_RAISE` 8192 | `notify.raise` | external | 32 (`notify_raise`) | title: 32 |
| 1 | `NOTIFY_OPENED` 8193 | `notify.opened` | external | 32 (`notify_opened`) | title: 32 |
| 2 | `NOTIFY_REJECTED` 8194 | `notify.rejected` | external | 24 (`notify_rejected`) | none |
| 3 | `NOTIFY_REFUSED` 8195 | `notify.refused` | internal | 8 (`notify_refused`) | none |
| 4 | `NOTIFY_DONE` 8196 | `notify.done` | internal | 16 (`notify_done`) | note: 160 |
| 5 | `NOTIFY_MARK_DONE` 8197 | `notify.mark_done` | internal | 40 (`notify_mark_done`) | note: 160 |
| 6 | `NOTIFY_ANSWERED` 8198 | `notify.answered` | internal | 56 (`notify_answered`) | text: 4,096 |
| 7 | `NOTIFY_IMPORTED_CALL` 8199 | `notify.imported_call` | internal, recorded only | 8 (`notify_imported_call`) | none |

`notify.raise`, `notify.opened` and `notify.rejected` are the entries the raising systems (Venue, Money and Outside)
list in their foreign catalogs: the raise goes to Front, the two answers come back (D13, D40). Every raise is answered
in its step by `opened` or by `rejected`, which carries the pair (kind, subject) the raiser's pending mark names. Ruling
BC1: `notify.rejected` answers a refused raise only and has no request field; a refused mark-done or put-note is Front's
own internal `notify.refused`, which no raiser receives, and the caller gets its reply through `notify.answered`.

## Ranges

| Entry | Field | Range |
|---|---|---|
| raise, opened | `kind` | 0x0601..0x1005 (the twelve kinds below lie inside; the module knows the exact set) |
| raise, opened | `title_bytes` | 1..32 |
| raise, opened | `night` | 0..2,147,483,647 (the old check: not negative) |
| raise, opened | `amount_cents`, `subject` | any value (a subject all zero is refused by the module, as `notify_raise_ok` did) |
| rejected | `kind` | 0x0601..0x1005 |
| refused | `request` | 1 mark-done, 2 put-note (old stored refusals only) |
| rejected | `reason` | 1..9: 1 bad field, 9 list full (the raise answers; the old codes 1 to 8 are shared with `refused`) |
| rejected | `notification`, `subject` | any value (a raise has no notification: the module sets 0) |
| refused | `reason` | 1..8: the old codes (bad field, unknown, notes full, not done, no note, note order, note length, note done); `notification` any value |
| done | `notification` 1..2,048, `person` 1..4,294,967,295, `note_bytes` 0..160 | |
| mark_done | `notification` 1..2,048, `note_bytes` 0..160 | and the 32-byte `call_request` of host 11.1 |
| answered | `notification` 0..2,048, `from_day` and `to_day` 0..2,147,483,647 (the old defaults 0 and `INT32_MAX`), `offset` 0..2,048 | |
| answered | `outcome` 1..5 (read, changed, unchanged, refused, bad arguments), `reason` 0..9 (0: the internal-failure text of a refused outcome), `show` 0..3 (none, open, done, all), `note_given` 0..1, `text_bytes` 0..4,096 | |
| imported_call | any value (the converter's record, nothing consumes it) | |

The kinds of a raise, by raising system (values from `systems/club/notify/alerts`, fixed by `plan/wave3.md` section 8 and
`plan/wave4.md` section 10): Venue `staff` 0x0601 labour finding, 0x0602 schedule unapproved, 0x0603 coverage; Money `bank`
0x0C01 payment overdue, 0x0C02 card gap, `invoices` 0x0E01 invoice unpaid, `books` 0x1001 statement missing, 0x1002 fiscal
missing, 0x1003 unmatched, 0x1004 month open, 0x1005 closed changed; Outside `viva` 0x0D01 adapter failing. 0x0D01 lies
inside the range, so the range holds all twelve.

## Files

| File | Content |
|---|---|
| `notify_catalog.h`, `notify_catalog.c` | structs, constants, field rows, entries and the catalog |
| `notify.lock` | produced by `python3 -I -B tools/evlock.py write systems/front/notify/catalog` |
| `tests/notify_lock_test.c` | layout and the lock against the catalog through `lib/rt/evcat` |
| `tests/notify_catalog_test.c` | name, scope, no library, kind numbers, borders, lock lines and head |
| `tests/notify_rows_test.c`, `tests/notify_call_rows_test.c` | every row against its struct, borders, tails |
| `tests/notify_payload_test.c`, `tests/notify_call_payload_test.c` | every range at its edge and one past, lengths, reserved bytes |
| `tests/notify_raise_test.c` | `a_raise_from_each_system_validates`: the twelve kinds of Venue, Money and Outside |
| `tests/notify_values_fuzz.c` | layout and value check of every entry against a model in standard C |
