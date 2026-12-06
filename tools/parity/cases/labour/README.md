# tools/parity/cases/labour: the labour parity cases (T618c)

The labour cases of the parity proof of `plan/wave5/port.md` section 6 (6.1 to 6.4, rulings AI4, BA1, BB1, BB2), in the form of
`tools/parity/cases/shifts` (T618b), `people` (T608a) and `reservations` (T608b): every test of the old `labourtool` ported to cases or
settled by name, the sweeps of the seven `labour` actions, the state compared after every case, and the coverage of the old tests. No case
touches the network, a deployed server, its log or its credentials; callers are the fixture emails of `tools/parity/keys` (`caller01` to
`caller05`; `raw:garbage` and no credential for the listing checks). The package has no accepted difference: no entry is needed in
`tools/parity/accepted`. **It has one defect, found and held, not accepted: see "The held group".**

## How a case is judged (BB2)

The old and new sides cannot be one program, so the old side's answer is committed: `data/golden/<group>.old` holds, per case,
`== <id> transcript` and the old transcript, then `== <id> dump` and the old dump as a **delta against the old dump of the seed**
(`data/base_<seed>.dump`; lines `=n` keep n lines of the base, `-n` drop n, `+text` adds one). The dumps hold the Venue families
(`DUMP_OLD_VENUE` on the old side, `DUMP_NEW_VENUE` on the new one); lines only the new side has (`labour.raised`, `labour.counts`,
`money.venue_*`) and the `initial` lines are left out of both.

- `labour_old_<group>_test` links the old runner and old dump (`tools/dump/new/golden:golden_old`), regenerates every case of the group and
  requires the committed transcript and dump byte for byte. `labour_old_seeds_test` proves the seeds (below) and each `data/base_*.dump`.
- `labour_new_<group>_test` links the new runner and dump, converts the same seed (BA1's list), runs the case and passes the old golden and the
  new result through `casecmp_run` with an empty list of accepted differences. The group `held` has no new test.
- To write the goldens again: build `lbcase_golden_old`; `lbcase_golden_old group <group>` prints a group's bundle, `lbcase_golden_old base <seed>` a base dump
  (write the bases first and build again, the program embeds them).
- `coverage.py <repository root>` reads the old and new test sources and checks the `module` claims below and the markers of the other claims;
  `cases_dump_old` and `cases_dump_new` dump a runner's directory by hand, `cases_seed_facts <log> <directory> scene|busy` appends the calendar facts of a seed.

## Seeds

`empty`, `typical` (the first 600 records of the phase 3 seed) and `full` (the whole seed: 128 people, 20 events, 2,000 reservations) are the phase 3 seeds.
The old tests have a world of nights, people, contracts and shifts that the phase 3 seed lacks, so two seeds are committed as data and proven by
`labour_old_seeds_test`:

- `scene` (`data/seed_scene.dlog`): the typical seed, plus the old calendar facts of 23 events in 2026 (`cases_seed_facts <log> <directory> scene`: the nights of
  the old test worlds, at 22:00 for 8 hours, with a few evening and afternoon events), then `cases/prep/scene.case` on the old runner: people 1 to 4 named and
  three positions (`Bar`, `Door`, `Booth`). Contracts, roles and shifts are made by each case itself, so a case sees what the old test saw.
- `busy` (`data/seed_busy.dlog`): the typical seed, plus 120 events of 4 hours from 2026-11-01 (`cases_seed_facts <log> <directory> busy`), then `cases/prep/busy.case`:
  two declared people placed on every night (240 shifts), so that a report over four months is cut at its budget.

The case clock is 2026-12-01 12:00 local unless a case sets its own (`at`); the invented names are `Alex Example`, `Sam Sample`, `Kim Sample` and so on, the emails
`callerNN@example.org`.

## What the runners do and the cases avoid

- A step later than the case clock needs `ticks`: the old runner ticks once only after a write, and the old sign-in keys are good for one day, so a step a day
  later is refused ("the server cannot check sign-ins right now") unless a tick comes first. A case that moves its clock by days sets `at` and then `ticks 6`.
- The shifts freeze (`SHIFTS_FREEZE_PER_TICK` 2 events a tick, events started in the last 31 days) is the other place where the runners differ: the new host ticks
  more than the old runner between steps, so an event the old side has not yet frozen is frozen on the new side. A case either leaves enough ticks after a jump or
  works on events that started more than 31 days before its clock, which neither side freezes (the cases that show `planned, not confirmed` use 2027-01 and 2027-04).
- A reply over the old side's body limit (about 20 KB) is `http 500` on the old side and whole on the new side (host.md section 1.1, 60 KiB bodies). The busy seed's events
  are 4-hour shifts on a 4-hour contract, so no finding line grows the reply.
- Receipts and fiscal devices (Money's and Books' facts) are not in a seed: the converter maps Venue only (BA1), so a coverage report has no receipts on either side.

- `empty`: `notes_unreachable`, `tools_and_initialize`
- `sweep_empty`: the sweeps of `contracts`, `set_contract`, `set_role`, `report`, `coverage`, `approve_schedule`, `export` of the golden `tools/list`, on the `empty` seed
- `sweep_typical`: the sweeps of `contracts`, `set_contract`, `set_role`, `report`, `coverage`, `approve_schedule`, `export` of the golden `tools/list`, on the `typical` seed
- `sweep_scene`: the sweeps of `contracts`, `set_contract`, `set_role`, `report`, `coverage`, `approve_schedule`, `export` of the golden `tools/list`, on the `scene` seed
- `scene_args`: `args_shape_and_names`, `args_set_contract_order`, `args_set_contract_days`, `args_set_contract_requires`, `args_set_role`, `args_report`, `args_coverage`, `args_approve_export`, `range_of_thirty_one_nights`
- `scene_contract`: `contract_change_keeps_given`, `contract_same_again_unchanged`, `contract_person_cannot_change`, `contract_overlap_first_shared_day`, `contract_kind_without_hours`, `role_set_clear_stay`
- `scene_examples`: `example_owner_record`, `example_set_contract`, `example_set_role_and_list`, `example_approve`, `approve_refusal_example`, `example_export_schedule`
- `scene_schedule`: `approve_stages_rows`, `approve_after_the_month_started`, `approve_month_without_shifts`, `export_without_approval`, `export_hours_declared_only`, `export_quotes_a_semicolon`
- `scene_report`: `report_whole_team`, `report_person_without_contract`, `report_range_with_to_month`, `report_default_month`, `report_unconfirmed_past_nights`, `report_period_not_ended`
- `scene_coverage`: `coverage_night_without_receipts`, `coverage_default_range`
- `busy`: `busy_report_cut_at_the_budget`, `busy_next_page_starts_at_the_cut`
- `held`: `held_approval_stages_rows`, `held_approval_after_the_month_started`, `held_export_keeps_the_approved_rows`, `held_report_example`
- `sweep_full_a`: the sweeps of `contracts`, `set_contract` of the golden `tools/list`, on the `full` seed
- `sweep_full_b`: the sweeps of `set_role`, `report` of the golden `tools/list`, on the `full` seed
- `sweep_full_c`: the sweeps of `coverage`, `approve_schedule` of the golden `tools/list`, on the `full` seed
- `sweep_full_d`: the sweeps of `export` of the golden `tools/list`, on the `full` seed

Every target stays under 5 s in the sanitizer build.

## The held group: a defect, not an accepted difference

The report prints the schedule line of an approved month as `Schedule 2026-11: approved 2026-10-28 by Alex Example; unchanged since.` on the old side and as
`Schedule 2026-11: approved by Alex Example; unchanged since.` on the new side (`view_report`; the day is `contracts_approved_on`, which T613f made; `decisions.md`, notes
of T613f, "Left"). It is the only difference found: every other line of the four held cases is equal, and so are the dumps. It is not in Appendix B, so it is not an
accepted difference. The four cases of `cases/held/` hold the old tests that print it (`report_example` and three schedule tests); `labour_old_held_test` proves the old side's text,
and the new side's test is left out, so that the tree stays green. When `view_report` prints the day, add `held` to `labour_new_<group>_test` (one line in `tools/parity/cases/labour/BUCK`
and a test source) and move the four names from `held` to `case` in `data/labourtool_names.txt`.

## Coverage of the old `labourtool` tests (BB1)

`data/labourtool_names.txt` lists the 60 old tests with how each is settled: `module` (the new test of the same name in `systems/venue/staff/{ask_labour,view_report,view_records,contracts,labourwatch}`
holds every expected string), `case` (a block `# labourtool_<suite>/<name>` with `# expect` lines in a case, whose strings occur in the golden reply; `#` matches digits, `~` a run
of characters without a backslash), `held` (the same, in a case of the held group) or `unreachable` (a note in the block). `labour_coverage_test` checks the `case`, `held` and `unreachable` ones;
`coverage.py` checks the `module` ones and prints the counts: **60 old tests: 7 module, 38 case, 4 held, 11 unreachable**. The three tests of the toolset table that a client can see are settled by
`tools_and_initialize`, where the new `tools/list` holds the old `labour` entry byte for byte.

### module (7)

- `labourtool_contract/rejections_print_their_words`
- `labourtool_coverage/an_unmirrored_device_makes_the_register_incomplete`
- `labourtool_coverage/nobody_declared_fails_presence_and_turnover`
- `labourtool_coverage/a_range_lists_failing_nights_first`
- `labourtool_coverage/the_default_range_is_the_last_seven_nights`
- `labourtool_coverage/high_turnover_per_staff_hour_fails`
- `labourtool_examples/coverage_example`

### case (38)

- `labourtool_args/the_shape_of_the_arguments_comes_first` (`args_shape_and_names.case`)
- `labourtool_args/set_contract_checks_each_argument_in_schema_order` (`args_set_contract_order.case`)
- `labourtool_args/set_contract_day_errors_name_the_argument` (`args_set_contract_days.case`)
- `labourtool_args/set_contract_requires_and_combines_after_merging` (`args_set_contract_requires.case`)
- `labourtool_args/set_role_arguments` (`args_set_role.case`)
- `labourtool_args/report_arguments` (`args_report.case`)
- `labourtool_args/coverage_arguments` (`args_coverage.case`)
- `labourtool_args/approve_and_export_arguments` (`args_approve_export.case`)
- `labourtool_args/a_range_of_thirty_one_nights_and_four_months_is_accepted` (`range_of_thirty_one_nights.case`)
- `labourtool_contract/a_change_keeps_what_is_not_given_and_clears_with_empty_text` (`contract_change_keeps_given.case`)
- `labourtool_contract/the_same_contract_again_is_unchanged` (`contract_same_again_unchanged.case`)
- `labourtool_contract/the_person_of_a_contract_cannot_change` (`contract_person_cannot_change.case`)
- `labourtool_contract/overlapping_records_are_refused_with_the_first_shared_day` (`contract_overlap_first_shared_day.case`)
- `labourtool_contract/a_kind_without_hours_clears_the_hours` (`contract_kind_without_hours.case`)
- `labourtool_contract/roles_set_clear_and_stay` (`role_set_clear_stay.case`)
- `labourtool_coverage/a_night_without_receipts_says_so` (`coverage_night_without_receipts.case`)
- `labourtool_examples/the_owner_record_is_added` (`example_owner_record.case`)
- `labourtool_examples/set_contract_example` (`example_set_contract.case`)
- `labourtool_examples/set_role_and_list_examples` (`example_set_role_and_list.case`)
- `labourtool_examples/export_schedule_example` (`example_export_schedule.case`)
- `labourtool_examples/approve_example` (`example_approve.case`)
- `labourtool_examples/approve_refusal_example` (`approve_refusal_example.case`)
- `labourtool_report/the_whole_team_report_lists_people_without_a_contract_apart` (`report_whole_team.case`)
- `labourtool_report/a_person_without_a_contract_gets_their_findings_and_shifts` (`report_person_without_contract.case`)
- `labourtool_report/a_range_with_to_month_shows_each_month_and_the_rest_across_it` (`report_range_with_to_month.case`)
- `labourtool_report/the_report_defaults_to_the_current_month` (`report_default_month.case`)
- `labourtool_report/times_count_as_unconfirmed_only_for_past_nights` (`report_unconfirmed_past_nights.case`)
- `labourtool_report/a_period_that_has_not_ended_says_so_and_has_no_norm_finding` (`report_period_not_ended.case`)
- `labourtool_report/a_long_report_is_cut_at_the_budget_and_continues_with_offset` (`busy_report_cut_at_the_budget.case`)
- `labourtool_report/the_next_page_starts_where_the_cut_was` (`busy_next_page_starts_at_the_cut.case`)
- `labourtool_schedule/a_month_without_declared_shifts_is_refused` (`approve_month_without_shifts.case`)
- `labourtool_schedule/a_month_without_approval_exports_the_header_and_not_approved` (`export_without_approval.case`)
- `labourtool_schedule/the_hours_export_holds_declared_shifts_and_periods_only` (`export_hours_declared_only.case`)
- `labourtool_schedule/a_field_with_a_semicolon_is_quoted` (`export_quotes_a_semicolon.case`)
- `labourtool_table/the_toolset_is_labour_with_seven_tools_in_contract_order` (`tools_and_initialize.case`)
- `labourtool_table/every_schema_is_a_closed_object_without_action` (`tools_and_initialize.case`)
- `labourtool_table/shared_properties_have_one_sub_schema` (`tools_and_initialize.case`)
- `labourtool_table/the_merged_family_schema_lists_and_runs` (`tools_and_initialize.case`)

### held (4)

- `labourtool_examples/report_example` (`held_report_example.case`)
- `labourtool_schedule/an_approval_stages_the_rows_then_approves` (`held_approval_stages_rows.case`)
- `labourtool_schedule/an_approval_after_the_month_started_is_late` (`held_approval_after_the_month_started.case`)
- `labourtool_schedule/the_schedule_export_keeps_the_approved_rows_after_a_change` (`held_export_keeps_the_approved_rows.case`)

### unreachable (11)

- `labourtool_contract/a_failed_submit_is_not_recorded`: a failed submit is made by the test; the host stores before any reply (port.md 6.4, difference 1)
- `labourtool_contract/role_refusals_and_failures`: forged refusals and a failed submit, as the two tests above
- `labourtool_coverage/without_the_fiscal_records_every_register_is_incomplete`: binds the old tool without the fiscal slice; the new view_report test without_the_money_copy_no_night_counts holds the case
- `labourtool_coverage/a_clock_change_night_says_hours_are_counted_from_noon`: needs receipts, and a seed holds none (the converter maps Venue only, ruling BA1; sales come from Outside); the new view_report tests hold the text
- `labourtool_schedule/refusals_while_approving_print_their_words`: the old test forges the staging and refusal reasons of the submit
- `labourtool_schedule/an_approval_by_nobody_is_refused_by_the_reactor`: the old test calls the tool with no caller person, which no signed-in call has
- `labourtool_schedule/a_failed_submit_approves_nothing`: a failed submit is made by the test; the host stores before any reply (port.md 6.4, difference 1)
- `labourtool_table/bind_needs_a_context_an_environment_and_a_caller`: calls the toolset function bind directly
- `labourtool_table/a_missing_slice_makes_every_tool_unavailable`: binds the toolset without a slice, which the club application never does
- `labourtool_table/a_tool_without_an_answer_buffer_fails`: calls the tool function without a text buffer
- `labourtool_table/an_unbound_context_is_not_available`: calls a tool function of an unbound context

## Layout

`lbcase_cases.h`, `lbcase_bundle.h`, `lbcase_old.h`, `lbcase_new.h`, `lbcase_goldens.h`, `lbcase_coverage.h`, `lbcase_facts.h` and `src/`: the case table and text, the bundle and its delta,
the two sides, the golden writer, the coverage scan, the calendar facts of the seeds. `tests/`: the group tests and kits.
