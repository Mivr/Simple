# tools/parity/cases/reservations: the reservation parity cases (T608b)

The reservation cases of the parity proof of `plan/wave5/port.md` section 6 (rows 6.1 to 6.4, rulings AI4 and BA1): the
conformance script's reservation sections translated by hand into case files, the sweeps of the six `reservations` actions,
the two runners, both state dumps and the comparing program, run after every case, and the coverage of the old `resvtool`
tests by name and string. No case touches the network, a deployed server, its log or its credentials; the callers are the
fixture emails of `tools/parity/keys` (`caller01` to `caller03`, and `raw:garbage` and no credential for two identity checks).

## What runs

`run.sh <work directory under /data> [name part ...]` makes the seeds, then for every case: `parity_old sim` and `parity_new sim`
(the new side converts the same old log after BA1's drop list), `cases_dump_old` on the old log, `cases_dump_new` on the event
file, and `parity_compare` with `tools/parity/accepted/reservations.txt`. A case passes when transcripts and dumps are equal or
matched by exact entries. Build line, from the repository root (every Buck2 command needs the `GIT_DIR` prefix):

```
export BUCK2_BIN=/home/mihail/orca-docker/dev-image/buck2
GIT_DIR=/nonexistent-for-buck2-identity gate/tools/buck2 build --target-platforms toolchains//:linux_release --show-full-output \
    //tools/parity/old:parity_old //tools/parity/new:parity_new //tools/parity/case:parity_compare //tools/parity/sweep:parity_sweep \
    //tools/parity/cases/reservations:cases_dump_old //tools/parity/cases/reservations:cases_dump_new \
    //tools/parity/cases/reservations:cases_seed_top
export PARITY_OLD=... PARITY_NEW=... PARITY_COMPARE=... PARITY_SWEEP=... DUMP_OLD=... DUMP_NEW=... SEED_TOP=...   # the printed paths
tools/parity/cases/reservations/run.sh /data/simple-cache/<task>/run
```

The old and new runners are two programs and are never linked into one. Exit 0 when every case passes.

## Seeds

| Seed | What it is |
|---|---|
| `empty` | no log: the first sign-in adds person 1 |
| `typical` | the first 600 records of the phase 3 seed (`parity_old seed`): the brand, 20 events, 128 people, 141 reservations |
| `full` | the phase 3 seed: 20 events, 128 people, 2,000 reservations, no change waiting |
| `pool` | the full seed after `cases/prep/pool.case` ran on the old runner: 146 updates with 1,020-byte notes, then 109 small ones, so the text pool is full and 255 of the 256 change entries wait |
| `top` | the typical seed with one stored `requested` fact for change 4,294,967,295 (`cases_seed_top`) |

## Cases (`cases/<directory>/<name>.case`, id `<name with dashes>-<seed>`)

| Directory | Runs from | Cases |
|---|---|---|
| `empty` | empty | `empty_mirror` (the conformance script's section 10: a night with no event, the ghost reservation for every tool, a restart) |
| `shared` | typical and full | `book_flow` (section 14: book, read by another caller, taken table, party 9, arrival 25:00, update, cancel with and without a reason, reinstate), `book_forms` (by date and by event, every optional field, UTF-8, notes removed, a taken table, a cancelled one), `argument_checks` (every argument error of the six tools), `every_action_with_no_arguments` (the `{}` call of every action, both names, no credential, a raw header), `restart_keeps_the_book` (section 16: the same reads after two crashes), `ended_event` (a booking on an ended event, a change after it), `text_edges` (lone surrogates, NUL, control bytes in a table, texts at their byte limits) |
| `full` | full | `paging_and_seed_records` (offsets over a 100-reservation event, seed records changed and read), `changes_full` (262 updates: `too many changes are waiting`), `store_full` (52 bookings: `the reservation store is full`, after a restart too) |
| `pool` | pool | `texts_do_not_fit` (D10: texts that do not fit) |
| `top` | top | `last_change_at_the_top` (D10: `CHANGES_FULL` where the old code wrapped) |
| `lists` | empty | `tools_and_initialize`: `tools/list` and `initialize`, checked by `listcheck.py` (below) |
| `prep` | full | `pool`: the old runner makes the `pool` seed from it; it is not a case |

The six sweeps (`parity_sweep` over the golden `tools/list`, `reservations.*`) run from `empty`, `typical` and `full`
(ids `sweep-reservations-<action>-<seed>`). 39 cases in all.

## Accepted differences

`tools/parity/accepted/reservations.txt` holds the ten exact entries of the two D10 cases (four transcript steps and two dump
lines of `texts-do-not-fit-pool`, three steps and one dump line of `last-change-at-the-top-top`); every entry has its line in
`plan/wave5/parity.md`. The cases are built so that both dumps keep the same number of lines: the comparing program accepts a line
only against a line of the same selector, so a difference that adds or removes a record line can never be accepted. In
`texts-do-not-fit-pool` the old side's extra, failed change is forgotten by the next update because the list is full, and both
lists end with 256 entries. Every other case passes with no entry.

## listcheck.py

Phase 3 compares `tools/list` for the tools present only (6.1): `listcheck.py old.txt new.txt` takes the two transcripts of the
`lists` case and requires every tools/list reply to hold the new side's tools (`people`, `reservations`) as the old side's entries
of the same names, in the same order, equal after sorting keys, and every `initialize` reply to be byte for byte equal.

## coverage.py

`coverage.py <repository root>` reads the `CTEST_SUITE`s of `systems/club/reservations/resvtool/tests` and requires each case name
in the tests of `reservations_ask`, `reservations_view`, `resv_change`, `resv` and the catalog, and each expected string of an old
case (a literal of a checking statement or of a constant it names, at least 8 bytes, not a tool or argument name) in the new case of
that name (joined literals, so a text built from pieces is found). One case without counterpart is exempt with its reason (D10) and
four table cases are mapped to the golden-row tests of the catalog. It reports each missing string and whether it occurs in another
new case. Exit 0 only when nothing is missing.

## Layout

`run.sh`, `listcheck.py`, `coverage.py`: the drivers. `src/cases_dump_old_main.c`, `src/cases_dump_new_main.c`: the two dump programs
(`cases_dump_old <directory of club.dlog>`, `cases_dump_new <directory> <event file name>`; the new one leaves the `initial` lines of
starting-empty selectors out, as `tools/dump/new` says a comparison does). `src/cases_seed_top_main.c`: the `top` seed.
`tests/cases_files_test.c`: every case file reads under its id, every call is a reservations call by a fixture caller, no host, token
or address outside `example`, every action is called by both names, the sweep has its six cases.
