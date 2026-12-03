# tools/parity/cases/reservations: the reservation parity cases (T608b)

The reservation cases of the parity proof of `plan/wave5/port.md` section 6 (6.1 to 6.4, rulings AI4, BA1, BB1, BB2), in the form of
`tools/parity/cases/people` (T608a): the conformance script's reservation sections translated by hand, the sweeps of the six
`reservations` actions, the state compared after every case, and the coverage of the old `resvtool` tests. No case touches the network,
a deployed server, its log or its credentials; callers are the fixture emails of `tools/parity/keys` (`caller01` to `caller03`; `raw:garbage`
and no credential for two identity checks).

## How a case is judged (BB2)

The old and new sides cannot be one program, so the old side's answer is committed: `data/golden/<group>.old` holds, per case,
`== <id> transcript` and the old transcript, then `== <id> dump` and the old dump as a **delta against the old dump of the seed**
(`data/base_<seed>.dump`; lines `=n` keep n lines of the base, `-n` drop n, `+text` adds one). The delta keeps the 620 KB dump of the
full seed out of the repository once per case.

- `reservations_old_<group>_test` links the old runner and old dump (`tools/dump/new/golden:golden_old`), regenerates every case of the group and
  requires the committed transcript and dump byte for byte. `reservations_old_seeds_test` proves the seeds: the `pool` seed is what
  `cases/prep/pool.case` makes on the old runner from the full seed (committed as `data/seed_pool.dlog`), the `top` seed is the typical seed
  and one stored `requested` fact (committed as `data/seed_top.dlog`, made by `cases_seed_top`), and each `data/base_*.dump` is the old dump of its seed.
- `reservations_new_<group>_test` links the new runner and dump, converts the same seed (BA1's list), runs the case and passes the old golden and the
  new result through `casecmp_run` with the entries of `tools/parity/accepted/reservations.txt` (embedded by `tools/parity/accepted/BUCK`).
- To write the goldens again: build `rvcase_golden_old`; `rvcase_golden_old group <group>` prints a group's bundle, `rvcase_golden_old base <seed>` a base dump.
- `run.sh` (with `listcheck.py`, `cases_dump_old`, `cases_dump_new`) runs the same cases from shell on the two runner programs; a convenience, not the proof.

## Seeds (`empty`, `typical`, `full`, `pool`, `top`)

`typical` is the first 600 records of the phase 3 seed (brand, 20 events, 128 people, 141 reservations), `full` the whole seed (2,000
reservations), `pool` the full seed after 146 updates with 1,020-byte notes and 109 small ones (text pool full, 255 of 256 change entries waiting), `top` the typical seed
with change 4,294,967,295 stored.

## Groups and cases (`cases/<directory>/<name>.case`, id `<name with dashes><suffix>`)

`empty`: `empty_mirror` (script section 10), `tools_and_initialize` (compared for the tools present only: the new `tools/list` holds the old `people` and
`reservations` entries byte for byte). `typical_a`, `typical_b`, `full_*`: `book_flow` (section 14), `book_forms`, `argument_checks`,
`every_action_with_no_arguments`, `restart_keeps_the_book`, `ended_event`, `text_edges`; typical also `resvtool_blocks`. `full_paging`, `full_changes`,
`full_store`: `paging_and_seed_records`, `changes_full` (262 updates), `store_full` (52 bookings, 527). `pool`: `texts_do_not_fit` and
`top`: `last_change_at_the_top`, the two D10 cases. `sweep_<seed>*`: the six sweeps of the golden `tools/list`. Every target stays under 5 s in the sanitizer build.

## Accepted differences

Ten exact entries, all D10 (texts that do not fit refuse before any change; a stored `last_change` at the top refuses `CHANGES_FULL`), in
`tools/parity/accepted/reservations.txt`, each with its line in `plan/wave5/parity.md`. A line only one side has can never be accepted, so the two D10 cases keep both
dumps the same length: the old side's extra failed change is forgotten by the next update because its list is full.

## Coverage of the old `resvtool` tests (BB1)

`data/resvtool_names.txt` lists the 60 old cases with how each is settled: `module` (the new test of the same name holds every expected string, or the
case has no counterpart for a documented reason), `case` (a block `# resvtool_<suite>/<name>` with `# expect` lines in `cases/blocks/resvtool_blocks.case`
whose strings occur in the golden reply; `#` matches digits, `~` a run of characters without a backslash, because the seed's events, people and times are not the old
tests' invented ones) or `unreachable` (a note in the block file and a line in `parity.md`). `reservations_coverage_test` checks the `case` and `unreachable` ones;
`coverage.py <repository root>` reads the old and new test sources, checks the `module` claims and prints, per old name, what settles it
(45 module, 8 case, 7 unreachable).

## Layout

`rvcase_cases.h`, `rvcase_bundle.h`, `rvcase_old.h`, `rvcase_new.h`, `rvcase_goldens.h`, `rvcase_coverage.h` and `src/`: the case table and text, the bundle and its delta, the two sides,
the golden writer, the coverage scan. `tests/`: the group tests and kits. `src/cases_*_main.c`: the dump and seed programs of `run.sh`.
