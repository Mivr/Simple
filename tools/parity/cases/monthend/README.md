# tools/parity/cases/monthend: the cash parity cases (T652b)

The cash family of the parity proof of `plan/wave5/port.md` section 6 (6.1 to 6.4, rulings AI4, BA1, BB1, BB2), in the form of
`tools/parity/cases/notifications` (T636a): every test of the old `closetool` settled by a module test, a case block or a note, the sweeps of the eight
`cash` actions on four seeds, scripted sessions of the ledger, and a state probe after every case. No case touches the network, a deployed server, its log or its
credentials; callers are the fixture emails of `tools/parity/keys` (`caller01` to `caller06`). The package has no accepted difference: no entry is needed in
`tools/parity/accepted`, and no difference was found between the old and the new application in any of its cases.

## How a case is judged (BB2)

The old and new sides cannot be one program, so the old side's answer is committed: `data/golden/<group>.old` holds, per case, `== <id> transcript` and the old
transcript, then `== <id> dump` and the old dump as a **delta against the old dump of the seed** (`data/base_<seed>.dump`; lines `=n` keep n lines of the base, `-n` drop
n, `+text` adds one). The old dumps hold the Venue, notification and Money families (`DUMP_OLD_VENUE | DUMP_OLD_NOTIFY | DUMP_OLD_MONEY`).

- `cash_old_<group>_test` links the old runner and old dump, regenerates every case of the group and requires the committed transcript and dump byte for byte.
  `cash_old_seeds_test` proves the ledger seed and each `data/base_*.dump`.
- `cash_new_<group>_test` converts the same seed with the Venue, Front and Money mappings (`mecase_convert.c`, as in the notifications kit), runs the case and passes the old golden and the
  new result through `casecmp_run` with an empty list of accepted differences.
- To write the goldens again: build `mecase_golden_old`; `mecase_golden_old group <group>` prints a group's bundle, `mecase_golden_old base <seed>` a base dump (write the bases
  first and build again, the program embeds them). `mecase_try_old <case> <seed>` and `mecase_try_new <case> <seed>` run one case file by hand. `coverage.py <repository root>` checks
  the `module` claims below.

### What the new dump cannot compare yet

`tools/dump/new` prints no Money family at this base (T651d is not merged: its rows `money.sales_shared`, `money.ledger_shared` and the others are `NOT_COMPARED_YET`).
So the old golden dumps hold the `cash.*` and `money.*` lines (and the empty `pos.*`, `bank.*`, `invoices.*`, `books.*`, `monthend.*` counts), and `mecase_new_check.c` drops
exactly those prefixes (`unprinted_prefixes`) from the old side before it compares; the Venue and notification lines are compared as in the notifications kit. To keep the cash
state compared nevertheless, **every case ends with a state probe** appended by `mecase_text.c` (`cash.list` and `cash.counts` over 2026, `cash.balance`, `cash.summary` of
November), so the two sides must agree on every entry, void and count in the replies. When T651d lands, delete `unprinted_prefixes`, add `DUMP_NEW_MONEY` to the new
runner's families (`mecase_new.c`) and the old golden lines compare directly; no golden changes.

## Seeds

`empty`, `typical` (the first 600 records of the phase 3 seed) and `full` are the phase 3 seeds. One more is committed as data and proven by `cash_old_seeds_test`:

- `ledger` (`data/seed_ledger.dlog`): the typical seed plus 29 old facts (`mecase_story.c`, `mecase_facts.c`, written with the old types of `systems/club/money/{ledger,sales}`): 8 ledger
  entries (an opening, an imported entry, a count correction, door and bar till income, a staff advance, one entry voided), 2 counts (one imported, one with pieces and coins),
  1 void, 6 receipts on two nights (one final with a refund and an other-register receipt, one not final with an open receipt), the totals of one imported night and the
  taken-up-to mark. Only one night with receipts is final: Venue's staffing rule raises one finding per tick, and the new host ticks more often than the old runner in a step
  (the tick scheduling difference of `tools/parity/cases/notifications`, the held case), so a seed with two final nights would differ in the raised time of the second finding.

The case clock is 2026-12-01 10:00 local (`at 1796119200`), the sweeps included (`SWEEP_CLOCK` is replaced as in the notifications kit).

## Groups and cases (`cases/<directory>/<name>.case`, id `<name with dashes><suffix>`)

- `empty` (seed `empty`): `empty_ledger`, `tools_and_initialize` (the listing check: the `cash` entry of the old `tools/list` is in the new one, byte for byte)
- `sweep_empty`, `sweep_typical`, `sweep_ledger`: the eight actions of the golden `tools/list` on that seed
- `sweep_full_lists`, `sweep_full_sums`, `sweep_full_entries`, `sweep_full_counts`: the eight actions on the full seed, two a group (the full seed takes seconds to load in the sanitizer build)
- `writes` (seed `typical`): `entry_rules`, `counts_and_corrections`, `before_count_and_voids`, `long_notes`
- `page` (seed `typical`): `paging` (240 entries and 130 counts, the cut line, offsets at, past and beyond the end)
- `reads` (seed `ledger`): `lists_and_filters`, `balances_and_summaries`
- `till` (seed `ledger`): `till_booking`
- `args` (seed `ledger`): `args_reads`, `args_writes` (every refusal of every argument, both name forms of every action)

## Coverage of the old `closetool` tests (BB1)

`data/closetool_names.txt` lists the 131 old tests with how each is settled: `module` (the new test of the same name in `systems/money/money/{ask_cash,view_cash_books,view_cash_write,ledger,catalog}`
or `systems/front/system` holds every expected string, checked by `coverage.py`; seven map to a new name, `MAPPED` in `coverage.py`, as `view_cash_write/README.md` lists them),
`case` (a block `# closetool_<suite>/<name>` with `# expect` lines whose strings occur in the golden reply; `#` matches digits, `~` a run without a backslash) or `unreachable`
(a note in the block). **131 old tests: 122 module, 7 case (the `_meta` tests of the tool table, in `tools_and_initialize.case`), 2 unreachable** (`bind_needs_every_slice_and_a_caller`,
`a_tool_without_text_or_flag_storage_fails`: they call the old toolset functions directly).

Every target stays under 5 s in the sanitizer build.
