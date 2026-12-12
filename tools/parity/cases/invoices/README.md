# tools/parity/cases/invoices: the invoices parity cases (T652e)

The invoices cases of the parity proof of `plan/wave5/port.md` section 6, in the form of `tools/parity/cases/notifications` (T636a): every test of the old `invtool`
ported to cases, settled by a case block or noted unreachable, the sweeps of the nine `invoices` actions, and the state compared after every case. No case touches the
network, a deployed server, its log or its credentials; callers are the fixture emails of `tools/parity/keys` (`caller01` to `caller06`). All values are invented.
The package has no accepted difference: no entry is needed in `tools/parity/accepted`. One difference is held (below), not accepted.

## How a case is judged (BB2)

The old and new sides cannot be one program, so the old side's answer is committed: `data/golden/<group>.old` holds, per case, `== <id> transcript` and the old transcript,
then `== <id> dump` and the old dump as a delta against the old dump of the seed (`data/base_<seed>.dump`; lines `=n` keep n lines of the base, `-n` drop n, `+text` adds one).
The dumps hold the Venue, notification and Money families (`DUMP_OLD_VENUE | DUMP_OLD_NOTIFY | DUMP_OLD_MONEY` on the old side, `DUMP_NEW_VENUE | DUMP_NEW_NOTIFY | DUMP_NEW_MONEY` with `dump_money_print` on the new one).

- `invoices_old_<group>_test` regenerates every case of the group on the old application and requires the committed transcript and dump byte for byte.
  `invoices_old_seeds_test` proves each `data/base_*.dump`.
- `invoices_new_<group>_test` converts the same seed with the Venue, Front, Money and Books mappings (`src/ivcase_convert.c`; the first seed record is a notification), runs the case
  on the new application and passes golden and result through `casecmp_run` with an empty list of accepted differences.
- To write the goldens again: build `ivcase_golden_old`; `ivcase_golden_old group <group>` prints a group's bundle, `ivcase_golden_old base <seed>` a base dump (write the
  bases first and build again, the program embeds them). `ivcase_try_old <case> <seed>` and `ivcase_try_new <case> <seed>` run one case file by hand.

## Seeds, clock and groups

Seeds are the phase 3 seeds `empty`, `typical` (the first 600 records) and `full`. The case clock is 2026-12-01 10:00 local (`at 1796119200`). Money watchers raise
"Unmatched money" from day 9 and "Month not closed" from day 11, so no case goes past day 8 of a month. Cases stay within about 20 hours of case time because the old
application refuses sign-ins after about 22 hours of unchanged key age ("cannot check sign-ins"; the new one does not, AG4). Overdue behaviour is reached with a jump of 14 hours
(`at +50400`) and `ticks`.

Groups: `empty`, `args`, `files`, `readings`, `corrections`, `links`, `gets`, `lists`, `examples`, `budget` (a 200-file waiting list cut at the 24,000-byte budget, with the
offset followed; 200 unpaid invoices), `watch` (overdue unpaid invoices raise notifications; paid, credit, debit, requested ones are judged), `held`, `held_iban`, and the
sweeps `sweep_empty`, `sweep_typical` and `sweep_full_a` to `sweep_full_i` (the nine actions of the golden `tools/list`, by both names, over argument values; one action per full group, to stay fast).
46 cases in 24 groups; every test target stays under 5 s in the sanitizer build.

## Held difference (found, not accepted)

`held` (`raise_in_the_write_second`) is expected to differ and `invoices_new_held_test` passes only while it does: an unpaid-invoice raise after an unlink is stamped in the
write second T on the old side and T+1 on the new one (`raised=1796169603` against `1796169604`; T+2 before CU3, when the loop slept with the raising tick queued), one dump line and one transcript line. The transcript line is step 7, the list made in second T: the old side lists the new notification (2 notifications), the new side does not yet (1), since under the asked clock the list step runs in its own second, before the raise. Same cause as the notifications held case
(6.4 row 3): the tick scheduling of the new host and runner (`new_move_clock`, `evhost_wall_stamp`), not a value rule of a module. The `watch` group avoids it by letting ticks
pass before the write.

`held_iban` (`readings/check_lines`, an invoice read with an IBAN that fails its check digits) is no longer held: the transcripts were always equal, and one dump
line differed (old `iban="BG31XMPL96611012345679"`, new `iban=""`) because the new Money dump printed `money_invoices_iban_of`, which hides an invalid IBAN. The old dump
prints what is stored, and the old side is the reference, so `tools/dump/new/money/src/dump_money_invoices.c` now prints the stored code (`stored_iban`), and
`invoices_new_held_iban_test` is a plain comparison of the group. The group keeps its name.

The unlink text for a cancelled payment request differed ("request 1 was cancelled" against "its payment request was cancelled"); the new reply now names the request
number from the answer (`answered_list.request`), tested by value in `systems/money/invoices/view_list`, and `links/request_unlink` is a plain equal case.

## Coverage of the old `invtool` tests (BB1)

`data/invtool_names.txt` lists the 61 old tests with how each is settled: `case` (a block `# invtool_<suite>/<name>` with `# expect` lines in a case, whose strings occur in the
golden reply; `#` matches digits, `~` a run of characters without a backslash; dates, clock times and overdue day counts are wildcards) or `unreachable` (a note in the block).
`invoices_coverage_test` checks both: **61 old tests: 0 module, 49 case, 12 unreachable**. `coverage.py <repository root>` checks the `module` claims (none here).
