# Conversion report (T691a, T692a)

Measured on 2026-12-11 with the release build of `tools/convert/check` (`convert_check`, `check_dump_old`,
`check_dump_new` with the Venue, notification, Money and Outside families) and the parity runners, on a loaded
machine (load 30 to 55 from other lanes). Synthetic logs come from `tools/loggen` (seed 7). A real log was also
converted; its figures are venue data and are kept out of this repository (private notes), only its outcome is here.

## Results

| Log | Old records | Old bytes | Convert | Events | Deliveries | Groups | New bytes | Dumps | `initial` lines |
|---|---|---|---|---|---|---|---|---|---|
| fill chain (10 files, 36,753 steps) | 173,728 | 18,067,744 | OK, 576 s | 132,285 | 8,848 | 37,087 | 14,454,616 | equal, 111,156 lines | 50 of 50 = 1 |
| 365 days (loggen normal, 4 files) | 35,871 | 3,730,616 | OK, 251 s | 25,543 | 4,140 | 11,777 | 3,236,184 | equal, 11,315 lines | 50 of 50 = 1 |
| a real log copy | | | OK | | | | | equal | all = 1 (Outside included) |

Every record passed the value check (`convert_run` stops on the first that does not) and the verifying replay of every
converted file was `SAME` (a different replay is a stop).

## The real log

The first run on a real log stopped: `MAPPING`, Money, `money.ledger_entry_added`, `text_without_record`. The old
reactor writes a settling count, then its correction entry (kind 5, `FROM_COUNT`, no note), then the count's note parts;
the converter held one record and wrote the count when the entry came, so the parts found no record. Fixed in
`tools/convert/money` (the correction entry is kept behind the held count and written right after it; tests
`a_count_note_after_its_correction_entry_joins`, `an_entry_not_from_the_count_before_its_note_stops`; money fuzz
200,000 runs clean; ruling CP1). After the fix the real log converts, the dumps are equal, every starting-empty
selector is initial.

## A day of ticks (`a_converted_log_raises_nothing_new_in_a_day_of_ticks`)

A case of 25 `ticks 5` an hour apart from one hour after the log's last step, run by `parity_old` on a copy of the
old log and by `parity_new` on a copy of the converted file:

| Log | Transcripts | Dumps after the day | `notify.counts` before, old after, new after |
|---|---|---|---|
| fill chain | equal | equal, 111,156 lines | `records=2048 open=2048` all three (NOTIFY_CAP full, nothing more raised) |
| 365 days | equal | equal, 11,315 lines | `records=66 open=60` all three |
| a real log copy | equal | equal | unchanged |

The old runner wrote no record in the day; the new file grew by the tick records (875,424 bytes for the fill chain,
720,928 for the 365 days).

## The fill chain (CD6, BF1, NOTIFY_CAP)

The fill chain ran again in full on the old runner: 24 steps refused, each with its cap's refusal text, as in the
loggen README (`tools/loggen`, "Caps the fill variant reaches"). The converted file holds every cap's records (dumps
equal), the feedback texts fit the 256 KiB pools (no pool stop), and the 2,048 notifications at NOTIFY_CAP stay open
through the day of ticks.

## Outside's copies (ruling CM2)

With `DUMP_NEW_OUTSIDE` the copies `outside.venue` and `outside.money` are derived. Each copy line was matched to its
owner's line of the old dump (key fields in the owner's order): on the real log every event, series, record, change,
group, category, receipt, wallet, card night and sales night line is held by its owner's line. Item lines are held
once the owner's NAME_CUT bit is masked: the copy does not list `pos.item_named`, so it never learns that an item's
name was shortened, and nothing in Outside reads that bit (ruling CP2). This match was done with a script on the
dumps, not by a committed test.

## Head times

`tools/lake/print` lists every event with its `time_us`. Unknown head times (`INT64_MIN`, frame rule `RULES` with no
call and no earlier record in the system) occur only for facts that come before the first timed record of their
system:

| Log | Venue events, unknown | Money events, unknown | Front events, unknown |
|---|---|---|---|
| fill chain | 21,275, 2,189 (`people.added` 128, `reservations.set` 2,000, `calendar.event_set`, `_named`, `_slugged` 20 each, `calendar.brand_set` 1: the records of the old runner's seed) | 108,962, 0 | 2,048, 0 |
| 365 days | 7,936, 2,189 (the same seed records) | 17,529, 0 | 78, 0 |
| a real log copy | some, of the same calendar and people kinds | some, of `money.sales_receipt_set`, `money.sales_night_figures`, `pos.item_set`, `pos.item_named`, `pos.group_set` | 0 |

The old log has no time for these facts either (no stamp, no call). Exact (own stamp), call and carried times are not
told apart by the file; they were not counted separately.

## The read sweep (T692a)

`tools/parity/readsweep` (`parity_readsweep`) took the ids out of the old dump of each log and wrote every read over
every id, night and month of a range as case files (at most 2,000 calls each). The same files ran on `parity_old` with
a copy of the old log and on `parity_new` with a copy of the converted file; the transcripts were compared byte for
byte.

| Log | Range | Ids (people, events, reservations, feedback, invoices, requests, products) | Calls | Case files | Equal | Error answers (both sides) | Old | New |
|---|---|---|---|---|---|---|---|---|
| 365 days | 2027-01-10 to 2028-01-20 | 128, 20, 2,000, 730, 730, 365, 0 | 5,823 | 3 | 3 of 3 | 98 | 1 s | 480 s |
| fill chain | 2027-01-10 to 2027-02-10 | 128, 20, 2,000, 1,024, 8,192, 2,048, 0 | 13,658 | 7 | 6 of 7; 7 of 7 with the text room masked (ruling CR) | 36 | 5 s | 2,990 s |
| a real log copy | four months around it | | 2,188 | 2 | 2 of 2 | 29 | 0 s | 197 s |

The error answers are the same refusals on both sides (on the 365-day log: 78 "not closed; close it first" of a
month-end read of an open month, 20 "the event has no series"). On the fill chain, 38 answers of one case file differ, each
only in the text room of a "nearly full" warning (`cash.list`, `cash.balance`, `money.get`, `invoices.list`, ...):
the old cash ledger had 902,713 bytes of text left and the new 116,281, the old invoice list 1,373,792 and the new
325,216. Both sides used the same bytes (145,863 and 199,072); the pools are smaller by ruling BF1 (the cash ledger
262,144 bytes, the old 1,048,576; the invoice texts 524,288, the old 1,572,864). With that figure masked every file
is equal (ruling CR). The new runner's time is mostly the replay of the
converted file at the start of each case file.

## Not done here

- Golden files of the full-size logs (T694a).
