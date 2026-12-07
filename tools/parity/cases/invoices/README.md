# tools/parity/cases/invoices: the invoices parity cases (T652e)

The invoices cases of the parity proof of `plan/wave5/port.md` section 6, in the form of `tools/parity/cases/notifications` (T636a): every test of the old `invtool`
ported to cases, settled by a case block or noted unreachable, the sweeps of the nine `invoices` actions, and the state compared after every case. No case touches the
network, a deployed server, its log or its credentials; callers are the fixture emails of `tools/parity/keys` (`caller01` to `caller06`). All values are invented.
The package has no accepted difference: no entry is needed in `tools/parity/accepted`. Two differences are held (below), not accepted.

## How a case is judged (BB2)

The old and new sides cannot be one program, so the old side's answer is committed: `data/golden/<group>.old` holds, per case, `== <id> transcript` and the old transcript,
then `== <id> dump` and the old dump as a delta against the old dump of the seed (`data/base_<seed>.dump`; lines `=n` keep n lines of the base, `-n` drop n, `+text` adds one).
The dumps hold the Venue and notification families (`DUMP_OLD_VENUE | DUMP_OLD_NOTIFY` on the old side, `DUMP_NEW_VENUE | DUMP_NEW_NOTIFY` on the new one).

- `invoices_old_<group>_test` regenerates every case of the group on the old application and requires the committed transcript and dump byte for byte.
  `invoices_old_seeds_test` proves each `data/base_*.dump`.
- `invoices_new_<group>_test` converts the same seed with the Venue and the Front mappings (`src/ivcase_convert.c`; the first seed record is a notification), runs the case
  on the new application and passes golden and result through `casecmp_run` with an empty list of accepted differences.
- To write the goldens again: build `ivcase_golden_old`; `ivcase_golden_old group <group>` prints a group's bundle, `ivcase_golden_old base <seed>` a base dump (write the
  bases first and build again, the program embeds them). `ivcase_try_old <case> <seed>` and `ivcase_try_new <case> <seed>` run one case file by hand.

## Seeds, clock and groups

Seeds are the phase 3 seeds `empty`, `typical` (the first 600 records) and `full`. The case clock is 2026-12-01 10:00 local (`at 1796119200`). Money watchers raise
"Unmatched money" from day 9 and "Month not closed" from day 11, so no case goes past day 8 of a month. Cases stay within about 20 hours of case time because the old
application refuses sign-ins after about 22 hours of unchanged key age ("cannot check sign-ins"; the new one does not, AG4). Overdue behaviour is reached with a jump of 14 hours
(`at +50400`) and `ticks`.

Groups: `empty`, `args`, `files`, `readings`, `corrections`, `links`, `gets`, `lists`, `examples`, `budget` (a 200-file waiting list cut at the 24,000-byte budget, with the
offset followed; 200 unpaid invoices), `watch` (overdue unpaid invoices raise notifications; paid, credit, debit, requested ones are judged), `held`, `held_text`, and the
sweeps `sweep_empty`, `sweep_typical` and `sweep_full_a` to `sweep_full_i` (the nine actions of the golden `tools/list`, by both names, over argument values; one action per full group, to stay fast).
46 cases in 24 groups; every test target stays under 5 s in the sanitizer build.

## Held differences (found, not accepted)

`held` and `held_text` are expected to differ; `invoices_new_held_test` and `invoices_new_held_text_test` pass only while they do, in exactly the lines below.

1. `held_text` `request_unlink`: after `bank.request_payment` for invoice 1 and `bank.cancel_request`, `invoices.unlink_payment` answers
   old `Unlinked invoice 1; it was unpaid; request 1 was cancelled.` and new `Unlinked invoice 1; it was unpaid; its payment request was cancelled.` The old application is the
   reference, so the new text is wrong; the package to change is `systems/money/invoices` (the unlink text in the view or lines module). Transcript line only.
2. `held` `raise_in_the_write_second`: an invoice paid elsewhere is unlinked after a jump; the invoices watch raise is stamped in the write second T on the old side and T+2 on
   the new one (`raised=1796169603` against `1796169605`). Same cause as the notifications held case: tick scheduling of the new host and runner (`new_move_clock`,
   `evhost_wall_stamp`), not a value rule of the module. Dump line only. The `watch` group avoids it by letting ticks pass before the write.

## Not compared yet

The new Money and invoices dump family does not exist (T651d, rows `NOT_COMPARED_YET` in `tools/parity/golden/rows/invoices.txt`), so the invoices state itself is compared only
through transcripts and the Venue and notification dumps. When the family lands, add it to both sides' families and write the goldens again.

## Coverage of the old `invtool` tests (BB1)

`data/invtool_names.txt` lists the 61 old tests with how each is settled: `case` (a block `# invtool_<suite>/<name>` with `# expect` lines in a case, whose strings occur in the
golden reply; `#` matches digits, `~` a run of characters without a backslash; dates, clock times and overdue day counts are wildcards) or `unreachable` (a note in the block).
`invoices_coverage_test` checks both: **61 old tests: 0 module, 49 case, 12 unreachable**. `coverage.py <repository root>` checks the `module` claims (none here).
