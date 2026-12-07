# tools/parity/cases/books: the bank parity cases (T652d)

The bank cases of the parity proof of `plan/wave5/port.md` section 6 (6.1 to 6.4, rulings AI4, BA1, BB1, BB2), in the form of `tools/parity/cases/notifications`
(T636a): every test of the old `banktool` ported to cases, settled by a module test or noted unreachable, the sweeps of the six `bank` actions, and the state
compared after every case. No case touches the network, a deployed server, its log or its credentials; callers are the fixture emails of `tools/parity/keys`
(`caller01`, `caller02`). The package has no accepted difference: no entry is needed in `tools/parity/accepted`.

## How a case is judged (BB2)

The old side's answer is committed: `data/golden/<group>.old` holds, per case, `== <id> transcript` and the old transcript, then `== <id> dump` and the old dump as a
delta against the old dump of the seed (`data/base_<seed>.dump`; `=n` keeps n lines of the base, `-n` drops n, `+text` adds one).

- `bank_old_<group>_test` links the old runner and old dump, regenerates every case of the group and requires the committed transcript and dump byte for byte.
  `bank_old_seeds_test` proves the seeds and each base dump.
- `bank_new_<group>_test` links the new runner and dump, converts the same seed with the Venue, Front, Money and Books mappings (`ntcase`-style `bocase_convert.c`),
  runs the case and passes the old golden and the new result through `casecmp_run` with an empty list of accepted differences.
- To write the goldens again: build `bocase_golden_old`; `bocase_golden_old base <seed>` writes a base dump (write the bases first and build again, the program
  embeds them), `bocase_golden_old group <group>` a group's bundle. `bocase_try_old <case> <seed>` and `bocase_try_new <case> <seed>` run one case file by hand.
  `cases_seed_facts <typical log> <output directory> story|bare|many` writes a seed log (the typical seed is the first 600 records of the phase 3 seed).
  `coverage.py <repository root>` checks the `module` claims below.

## What the dumps compare (a limit, not an accepted difference)

The dumps hold the Venue family only (`DUMP_OLD_VENUE`, `DUMP_NEW_VENUE`). Two reasons, both found by running the cases:

- The new dump prints no Money state yet: `dump_new_rows` marks the bank, invoices and sales selectors "not compared yet, compared by T651d". The old Money
  families (`DUMP_OLD_MONEY`) exist since T651c, so the bank state (card nights, wallet, payment requests) is NOT compared line for line by this kit. The
  transcripts hold every reply; a wrong stored fact that no reply prints would pass. When T651d lands, add the Money families to the four places that name
  `DUMP_*_VENUE` (`bocase_old.c`, `bocase_new.c`, `bocase_golden_main.c`, `bank_old_seeds_test.c`), write the bases and goldens again.
- The notify family is left out: the new host settles two simulated seconds of ticks after every step, the old runner ticks once, so the Money and Venue watchers
  raise their findings in a different second and order (`Card gap`, `Staffing`, `Month not closed`, `Unmatched money`) on the two sides. The set of notifications
  is the same after a few ticks (checked by hand with `ticks`), only their numbers, order and raise second differ; this is the documented host and runner
  tick difference of the notifications kit's `held` case (port.md 6.4 row 3), not a bank difference.

Every transcript line of every case is equal on both sides.

## Seeds

`empty`, `typical` (first 600 records of the phase 3 seed) and `full` are the phase 3 seeds. Three more are committed as data and proven by `bank_old_seeds_test`,
all written with the old types of `systems/club/{bank,money,invoices}` (`bocase_facts*.c`):

- `story` (`data/seed_story.dlog`): the typical seed plus 2,046 facts: a week of card nights with receipts and the Viva and receipt read marks (final nights, a not
  final Sunday with a tipped, an "other source" and a refunded payment), a night of 71 paired payments, a summer and a winter night, a night of 1,025 payments
  (paging) and a night of 200 payments with 600 receipts; two wallets, four beneficiaries (one archived, one with equal names, one gone) and three wallet transactions;
  ten invoices (unread, credit note, payable, no IBAN, other IBAN, printed paid, four payable).
- `bare` (`data/seed_bare.dlog`): the typical seed plus one receipt and no Viva read (a side never read).
- `many` (`data/seed_many.dlog`): the typical seed plus 128 beneficiaries (the cap).

The case clock is 2026-11-30 14:30 local (`at 1796041800`), the old test fixtures' time, the sweeps included. Cases use absolute `at` lines only (`at +n` is not
a step, and `bocase_coverage.c` counts it as one). A jump of days makes the old server refuse sign-ins (key age), so the overdue case moves by hours.

## Groups (`cases/<directory>/<name>.case`, id `<name with dashes>-<seed>`)

- `empty`: `nothing_read`, `notes_unreachable`, `tools_and_initialize` (tools/list and initialize, compared by the listing check)
- `bare`: `side_never_read`
- `sweep_<seed>_a`, `sweep_<seed>_b` for the seeds `empty`, `typical`, `story` (three actions each), `sweep_full_a`, `_b`, `_c` (two each): the six actions (`card_income`, `wallet`, `request_payment`, `list_requests`, `mark_paid`, `cancel_request`) from the golden `tools/list`
- `card` (story): `week_list`, `nights`; `card_paging` (story): `paging` (captured offsets)
- `wallet` (story): `flags`, `transactions`, `blocks`; `many` (many): `many_payees`
- `requests_close_a` (story): `example`, `close_mark`, `close_refused`; `requests_close_b`: `close_cancel`, `close_one`, `close_overdue`, `close_filters`
- `requests_long_a`: `close_long` (60 requests); `requests_long_b`: `close_budget` (300 requests)
- `requests_invoices` (story): `unpayable`, `links`, `gone`, `reason_parts`
- `args_a`: `args_common`, `args_read`; `args_b`: `args_payee`, `args_amount`; `args_c`: `args_invoices`, `args_close`

The groups are cut so that each test target stays well under 5 s in the sanitizer build (the full sweep of one action costs about 1.7 s on the new side).

Every target stays under 5 s in the sanitizer build.

## Coverage of the old `banktool` tests (BB1)

`data/banktool_names.txt` lists the 54 old tests with how each is settled: `module` (a new test of the same name under `systems/money/bank/*/tests` holds every
expected string, checked by `coverage.py`), `case` (a block `# banktool_<suite>/<name>` with `# expect` lines in a case, whose strings occur in the golden reply;
`#` matches digits, `~` a run of characters without a backslash) or `unreachable` (a note in the block). **54 old tests: 3 module, 45 case, 6 unreachable.**

- module: `banktool_card/a_night_older_than_the_kept_window_shows_totals_only` (12,000 facts), `banktool_request/dead_links_are_accepted_and_relinked` (needs a cash entry), `banktool_request/a_full_list_is_refused_before_submitting` (2,048 requests)
- unreachable: `every_tool_says_when_a_slice_is_missing`, `bind_needs_a_context_an_environment_and_a_caller` (the application binds every slice), and four tests that forge a refused or failed submit (`rejections_and_failures_are_reported`, `a_refused_link_is_a_warning_and_the_next_is_tried`, `rejections_and_failures_of_the_request_are_reported`, `a_reason_part_lost_is_a_warning`)
- the case expectations are the first lines of the golden replies of the block, not the old test's own strings (the worlds differ from the old fixtures: the seeds are facts, the old tests built them with commands)

## Notes on the seeds

A beneficiary that left the Viva list is a `beneficiary_set` fact with the `GONE` flag, not the end marker: the end marker is a command and is never stored.
