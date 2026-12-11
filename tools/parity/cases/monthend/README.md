# tools/parity/cases/monthend: the month-end parity cases (T652g)

The `monthend` family of the parity proof of `plan/wave5/port.md` section 6 (6.1 to 6.4, rulings AI4, BA1, BB1, BB2), in the form of `tools/parity/cases/cash` (T652b):
every test of the old `closetool` settled by a module test, a case block or a note, the sweeps of the eleven `monthend` actions on three seeds, scripted sessions of
devices, fiscal reports, supplier classes, the profit and loss, the close, the package and the reopen, and a state probe after every case. No case touches the network,
a deployed server, its log or its credentials; callers are the fixture emails of `tools/parity/keys`.

## How a case is judged (BB2)

`data/golden/<group>.old` holds, per case, the old transcript and the old dump as a delta against `data/base_<seed>.dump` (`=n` keep, `-n` drop, `+text` add). The old dumps hold
the Venue, notification and Money families. `monthend_old_<group>_test` regenerates every case on the old runner and requires the golden byte for byte;
`monthend_new_<group>_test` converts the same seed (Venue, Front, Money mappings), runs the case on the new runner with `DUMP_NEW_VENUE | DUMP_NEW_NOTIFY | DUMP_NEW_MONEY`
(`config.money = dump_money_print`) and passes the golden and the result through `casecmp_run` with the accepted list `tools/parity/accepted/monthend.txt` (one entry, ruling CL, below). **The Money families are
compared line for line (T651d): there is no `unprinted_prefixes` and no state probe is needed for them**; the probe (`status`, `devices`, `fiscal`, `pnl`, `export` of
2026-11) stays as a transcript check.
Goldens: build `mecase_golden_old`; `mecase_golden_old group <group>` prints a bundle, `base <seed>` a base dump. `mecase_try_old|new <case> <seed>` run one file by hand.

## Groups (seed)

`empty` (empty): `empty_months`, `tools_and_initialize`; `args` (empty): argument errors of every action and the old tool names; `flow_devices`, `flow_classes`,
`flow_close` (ledger seed of the cash kit): devices and reports, classes, accounts and waivers, the profit and loss, and the close of 2026-10 and 2026-11 with every export part,
the package, the reopen and a second close; `refused` (ledger seed): two refused closes and the reads after them (ruling CL); `sweep_empty`, `sweep_typical`, `sweep_ledger`: the generated sweep of all eleven actions. Every target stays under 5 s in the sanitizer build.

## Accepted difference (ruling CL): group `refused`

`cases/refused/close_refusals.case` (ledger seed) refuses a close twice: a `monthend.close` of a month that is not ready, and a second `close` of a closed month.
The old tool checks readiness and the closed state before it submits, so nothing is stored; the new `ask_close` submits and Money's month-end module
(the state owner) refuses and stores `monthend.rejected`. Every reply is equal; only the dump line `monthend.counts` differs (`rejected=0` against `rejected=2`).
Ruling CL (T652f, the books kit) accepts this: the entry in `tools/parity/accepted/monthend.txt` accepts exactly that line, and the case checks CL1: `status` and
`export` after the first refused close, `status`, `export` and `reopen` after the second, and the probe after the case print the same text on both sides.
`mecase_new_check.c` reads the accepted list for every group; no other group has an entry.

Another known difference is the tick scheduling of the notifications kit (README of `tools/parity/cases/notifications`, the held case): a finding raised in the step of a
write is stamped two seconds later on the new side. `Fiscal 1 2026-11` (kind 4098) is raised by `set_device` once the fiscal target day has passed, so the cases that
add a device run at 2026-12-01 10:00, before it.

## Coverage of the old `closetool` tests (BB1)

`data/closetool_names.txt` lists the 43 old tests: `module` (a new test of the same name holds every expected string, `coverage.py`), `case` (a block `# closetool_<suite>/<name>`
with `# expect` lines whose strings occur in the golden reply of the block's steps; `#` matches digits, `~` a run without a backslash) or `unreachable` (a note). **43 tests: 7 module,
26 case, 10 unreachable.** The case blocks are adapted: the words are the old ones, the values (names, dates, figures) those of this kit's worlds, since the old fixtures
(`ctfx_*`: statements with files, a hub without a slice, a fake submit that fails) are not reachable through the front. The ten unreachable ones need a missing slice or
store, a forged or silent submit, a missing answer buffer, a direct `bind`, or more rows than one page.

## The rest of row g

The Money border check is `tools/evborders.py` in the merge check (`tools/wave5-check.sh`, 7 of 7 at this kit's merge): it reports no dependency across Money's border
other than external events. The labour cases (`tools/parity/cases/labour`) ran again on the whole tree at the same merge, with the Money families present, and pass.
