# tools/parity/cases/money: the money parity cases (T652a)

The money cases of the parity proof of `plan/wave5/port.md` section 6 (6.1 to 6.4, rulings AI4, BA1, BB1, BB2), in the form of
`tools/parity/cases/notifications` (T636a): every test of the old `moneytool` ported to cases, settled by a module test or noted unreachable, the sweeps of the three
`money` actions, the conformance script's money section, and the state compared after every case. No case touches the network, a deployed server, its log or its
credentials; callers are the fixture emails of `tools/parity/keys` (`caller01`, `caller02`). The package has no accepted difference: no entry is needed in
`tools/parity/accepted`. **Old and new answered every case the same, in every transcript line and every dump line.**

## How a case is judged (BB2)

The old and new sides cannot be one program, so the old side's answer is committed: `data/golden/<group>.old` holds, per case, `== <id> transcript` and the old transcript,
then `== <id> dump` and the old dump as a **delta against the old dump of the seed** (`data/base_<seed>.dump`; lines `=n` keep n lines of the base, `-n` drop n, `+text` adds
one). The dumps hold the Venue and notification families (`DUMP_OLD_VENUE | DUMP_OLD_NOTIFY` on the old side, `DUMP_NEW_VENUE | DUMP_NEW_NOTIFY` on the new one); lines only the new
side has (`labour.*`, `money.venue_*`, `front.person`, `front.people_counts`) and the `initial` lines are left out of both.

**What the dumps do not hold: Money's own state.** The new dump has no Money family yet (T651d, `tools/dump/new`, is not merged: the 30 Money selectors are "not compared yet"), so a
forecast that `set_forecast` stores is compared only through the replies of the calls that read it back (`get`, `list`, the next `set_forecast`), which every set case does. When
T651d lands, the old side's `DUMP_OLD_MONEY` family can be added to the two `families` assignments (`mocase_old.c`, `mocase_new.c`, `mocase_golden_main.c`, the two dump
programs, `money_old_seeds_test.c`) and the goldens and bases written again.

- `money_old_<group>_test` links the old runner and old dump, regenerates every case of the group and requires the committed transcript and dump byte for byte.
  `money_old_seeds_test` proves the seeds and each `data/base_*.dump`.
- `money_new_<group>_test` links the new runner and dump, converts the same seed with the Venue, Front and Money mappings (`mocase_convert.c`), runs the case and passes the old
  golden and the new result through `casecmp_run` with an empty list of accepted differences.
- To write the goldens again: build `mocase_golden_old`; `mocase_golden_old group <group>` prints a group's bundle, `mocase_golden_old base <seed>` a base dump (write the bases
  first and build again, the program embeds them). `mocase_try_old <case> <seed>` and `mocase_try_new <case> <seed>` run one case file by hand and print the transcript and the
  dump. `cases_seed_facts <typical log> <directory> week|running|unmarked|crowd` writes a seed (the typical log is the first 600 records of `tools/dump/new/golden/seed.dlog`).
  `coverage.py <repository root>` checks the `module` claims below.

## Seeds

`empty`, `typical` (the first 600 records of the phase 3 seed) and `full` are the phase 3 seeds. Four more are committed as data and proven by `money_old_seeds_test`
(`mocase_walk.c`, `mocase_week.c`, `mocase_crowd.c`, `mocase_notice.c`: old facts of `calendar`, `sales`, `forecast` and `notify`, written with the old types):

- `week` (`data/seed_week.dlog`, 328 facts): typical plus, in December 2026, Friday 12-04 (118 receipts, 2 voided) and Saturday 12-05 (131 receipts, 3 voided, 2 open) with their
  events and forecasts, imported night totals (2025-03-14, 2026-11-30), a night whose imported totals a receipt replaced (12-03), receipts on 12-01, 12-06 and 12-08, a
  night of six events (12-08) and one of three (12-12: one cancelled, one unnamed), forecasts for 12-07 and 12-12, the text nights of November (a refund above sales, 3 receipts of
  100000 euro, five nights whose difference rounds, a forecast of 0, a summer night in 2027) and the mark "receipts taken up to 2026-12-06 12:00".
- `running` (328 facts): as `week` with the mark 2026-12-06 03:12, so Saturday's night is not final.
- `unmarked` (327 facts): as `week` without a mark ("nothing taken in yet").
- `crowd` (745 facts): typical plus 62 nights from 2027-01-01 with a receipt, a forecast and 5 long event names each, for the budget of `list`.

The week seeds also hold 16 old `notify.opened` "Staffing" facts for every night that has receipts (11-20 to 11-27, 12-01 to 12-08). Reason: Venue's staffing watch raises one
"Staffing" notification per tick for a final night with receipts and no declared staff; the old runner ticks at the start and after a write, the new host ticks in every step, so
the two would raise a different number of them (the tick scheduling the notifications package describes under "the held case"). With the pair already raised, neither side raises.

Case clocks are inside 2026-12-01 to 2026-12-08 (the old Money watcher `monthcheck` raises from day 9), and no case spans more than 24 hours (the old key store of the fixture's
JWKS is not trusted after 86,400 seconds and the scripted transport has no second answer; the new host's AG4 differs only at that one second): a case that needs two times
of one night is two cases (`get_started`, `get_past`; `get_unmarked_early`, `get_unmarked_late`).

## Groups and cases (`cases/<directory>/<name>.case`, id `<name with dashes><suffix>`)

- `empty` (seed `empty`): `notes_unreachable`, `nothing_recorded_yet`, `tools_and_initialize` (the `money` entry of the new `tools/list` equals the old one byte for byte)
- `sweep_empty`, `sweep_typical`, `sweep_week`: the three sweeps (`money.get`, `money.list`, `money.set_forecast`) of the golden `tools/list` on that seed; `sweep_full_get`, `sweep_full_list`, `sweep_full_set`: the same on the full seed, one target per action so each stays under the sanitizer time limit
- `week_get` (seed `week`): `get_final`, `get_started`, `get_past`, `get_text`
- `week_list` (`week`): `list_week`, `list_lines`
- `week_set` (`week`): `set_first_and_replace`, `set_import_and_refusal`, `set_amounts`
- `week_args` (`week`): `args_get`, `args_list`, `args_set`, `args_all`
- `running` (`running`): `get_running`; `unmarked` (`unmarked`): `get_unmarked_early`, `get_unmarked_late`; `crowd` (`crowd`): `list_budget`
- `conformance` (`typical`): `conformance_money`: section 9 of `tools/mcp-conformance.sh` (a forecast set and read back by two callers, the tool errors, the replaced forecast, the
  range list) and the event-id night of section 14, on the typical seed's first event; it also holds the three texts that only the script covers (`money.set_forecast`
  `date`, `money.list` `from_date` and `to_date`, arguments rows 114, 184, 653)

Every case calls each action by both names (`money.get` and `get_night_income`, and so on). Every target stays under 5 s in the sanitizer build.

## Coverage of the old `moneytool` tests (BB1)

`data/moneytool_names.txt` lists the 54 old tests with how each is settled: `module` (the new test of the same name in `systems/money/money/{ask_money,view_money}` holds every
expected string, checked by `coverage.py`), `case` (a block `# moneytool_<suite>/<name>` with `# expect` lines in a case, whose strings occur in the golden reply; `#` matches
digits, `~` a run of characters without a backslash) or `unreachable` (a note in the block). `money_coverage_test` checks the `case` and `unreachable` ones and `coverage.py` the
`module` ones: **54 old tests: 4 module, 48 case, 2 unreachable** (strings all found).

Module (4): `get/refused_corrections_are_counted_on_their_night` (4,096 kept receipts), `get/full_income_table_adds_the_warning` (1,024 nights),
`set/a_full_table_refuses_a_new_night_and_still_replaces` (1,024 forecasts), `set/a_rejection_for_another_reason_names_its_code` (a reason the application cannot produce).
Unreachable (2): `args/bind_needs_every_slice_and_a_call` (the application binds every slice), `set/a_failed_submit_is_not_set_and_changes_nothing` (the host stores before it
replies; port.md 6.4 difference 1).
The two table tests are settled by `tools_and_initialize`, where the new `tools/list` holds the old `money` entry.
