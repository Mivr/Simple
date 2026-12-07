# tools/parity/cases/books: the books parity cases (T652f)

The books cases of the parity proof of `plan/wave5/port.md` section 6, in the form of `tools/parity/cases/bank` (T652d): every test of the old `booktool`
(10 actions: `accounts`, `set_account`, `submit_statement`, `submit_lines`, `lines`, `suggest`, `apply_suggestions`, `match`, `unmatch`, `void`; old tool names
`list_bank_accounts` ... `void_bank_entry`) ported to cases or noted unreachable, the sweeps of the ten actions, and the state compared after every case. No case
touches the network, a deployed server, its log or its credentials; callers are the fixture emails of `tools/parity/keys`. All names, hosts, IBANs and amounts
are invented (`example` domains, `BG..EXMP..` IBANs).

## How a case is judged

The old side's answer is committed: `data/golden/<group>.old` holds, per case, `== <id> transcript` and the old transcript, then `== <id> dump` and the old dump
as a delta against the old dump of the seed (`data/base_<seed>.dump`; `=n` keeps n lines of the base, `-n` drops n, `+text` adds one).

- `books_old_<group>_test` regenerates every case of the group on the old runner and requires the committed transcript and dump byte for byte;
  `books_old_seeds_test` proves the seeds and each base dump.
- `books_new_<group>_test` converts the same seed with the Venue, Front, Money and Books mappings, runs the case on the new host and passes the old golden and
  the new result through `casecmp_run` with the entries of `tools/parity/accepted/books.txt`.
- To write the goldens again: build `bocase_golden_old`; `bocase_golden_old base <seed>` writes a base dump (write the bases first and build again, the
  program embeds them), `bocase_golden_old group <group>` a group's bundle. `bocase_try_old <case> <seed>` and `bocase_try_new <case> <seed>` run one case
  file by hand. `bocase_seed_old <case> <seed>` builds the story seed by running `data/script_story.case` on the old application.
  `coverage.py <repository root>` checks the `module` claims below.

## What the dumps compare

The Venue and Money families on both sides (`DUMP_OLD_VENUE | DUMP_OLD_MONEY`, `DUMP_NEW_VENUE | DUMP_NEW_MONEY`), so the books, cash, invoices, bank and
monthend state is compared line for line after every case. The notify family is left out: the new host settles two simulated seconds of ticks after every step,
the old runner ticks once, so findings are raised in a different second and order (the documented tick difference of the notifications kit).

Every transcript line of every case is equal on both sides.

## Accepted difference (ruling CL)

`tools/parity/accepted/books.txt`, reason "refused close is stored as monthend.rejected (owner module refuses; CL)": a `monthend.close` the old tool refused
before submitting is stored by the new owner module as one `monthend.rejected`, so only the dump line `monthend.counts` differs (`rejected=0` against
`rejected=1`). Verified (CL1): no reply differs, and `monthend.status`, `monthend.reopen` and `monthend.export` after the refused close print the same text on
both sides (case `close_refused`); the entry accepts exactly that line. Two cases refuse a close: `close_refused`, `nothing_recorded`.

## Seeds

`empty`, `typical` (first 600 records of the phase 3 seed) and `full` are the phase 3 seeds. `story` (`data/seed_story.dlog`) is the typical seed after
`data/script_story.case` (rule matches, an unmatch, a void and a closed month on invented books), built on the old application and proven by
`books_old_seeds_test`. The case clock is 2026-12-10 (`T1210`) or 2026-12-01; a jump of days inside a case makes the old server refuse sign-ins, so cases keep one
clock. Most cases build their world by calls on `empty` (accounts, statements, lines, cash, invoices, requests, a closed month), as the old tests did.

## Groups (`cases/<directory>/<name>.case`, id `<name with dashes>-<seed>`)

`account`, `statement_a/b`, `lines`, `coverage`, `examples`, `args_a/b/c` (argument tables of every action, in order), `match_args`, `matching_a/b`, `suggest_a/b`,
`unmatch_a/b`, `budget`, `empty` (`notes_unreachable`, `close_refused`, `tools_and_initialize`) and the sweeps: `sweep_<seed>_a/_b` for `empty`, `typical`,
`story`, and one group per action for `full` (each under 5 s in the sanitizer build).

## Coverage of the 72 old test entries (71 distinct names)

`data/booktool_names.txt` settles every name as `case` (61, a `# booktool_<suite>/<name>` block with `# expect` strings that must occur in the golden replies of
its block; `books_coverage_test`) or `unreachable` (11, with the reason in the block). No name is settled by a module claim alone.

Unreachable: sink rejections and failed submits of the account, statement, line and match tools (the old tests forge a failing sink), the bind and
answer-buffer tests of the toolset table (they call C functions of the old application directly), the missing recon slice.

## Differences found

- `books.apply_suggestions` makes at most 32 matches a call on the new side (planner README, ruling BP); the old made at most 200. Minimal case: 40 fee lines of
  one month, then `books.apply_suggestions`: old "40 matches made", new "32 matches made". Wrong side: the new (package `systems/money/books/planner`) unless
  BP is a ruling that stands. The old test `apply_makes_at_most_two_hundred_matches` is therefore noted unreachable and no case holds it.
