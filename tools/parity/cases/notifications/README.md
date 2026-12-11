# tools/parity/cases/notifications: the notifications parity cases (T636a)

The notifications cases of the parity proof of `plan/wave5/port.md` section 6 (6.1 to 6.4, rulings AI4, BA1, BB1, BB2), in the form of
`tools/parity/cases/shifts` (T618b): every test of the old `alerttool` ported to cases, settled by a module test or noted unreachable, the sweeps of the two
`notifications` actions, and the state compared after every case. No case touches the network, a deployed server, its log or its credentials; callers are the fixture
emails of `tools/parity/keys` (`caller01` to `caller06`). The package has no accepted difference: no entry is needed in `tools/parity/accepted`.

## How a case is judged (BB2)

The old and new sides cannot be one program, so the old side's answer is committed: `data/golden/<group>.old` holds, per case, `== <id> transcript` and the old
transcript, then `== <id> dump` and the old dump as a **delta against the old dump of the seed** (`data/base_<seed>.dump`; lines `=n` keep n lines of the base, `-n` drop
n, `+text` adds one). The dumps hold the Venue and notification families (`DUMP_OLD_VENUE | DUMP_OLD_NOTIFY` on the old side, `DUMP_NEW_VENUE | DUMP_NEW_NOTIFY` on the new
one); lines only the new side has (`labour.*`, `money.venue_*`, `front.person`, `front.people_counts`) and the `initial` lines are left out of both.

- `notifications_old_<group>_test` links the old runner and old dump, regenerates every case of the group and requires the committed transcript and dump byte for byte.
  `notifications_old_seeds_test` proves the seeds and each `data/base_*.dump`.
- `notifications_new_<group>_test` links the new runner and dump, converts the same seed with the Venue and the Front mappings (`tools/convert/front`, `ntcase_convert.c`:
  `parity_new_seed` maps only Venue and drops the notify records), runs the case and passes the old golden and the new result through `casecmp_run` with an empty list of
  accepted differences.
- To write the goldens again: build `ntcase_golden_old`; `ntcase_golden_old group <group>` prints a group's bundle, `ntcase_golden_old base <seed>` a base dump (write the
  bases first and build again, the program embeds them). `ntcase_try_old <case> <seed>` and `ntcase_try_new <case> <seed>` run one case file by hand and print the transcript
  and the dump; the new one prints the conversion report when a seed is refused. `coverage.py <repository root>` checks the `module` claims below.

## Seeds

`empty`, `typical` (the first 600 records of the phase 3 seed) and `full` are the phase 3 seeds. Two more are committed as data and proven by `notifications_old_seeds_test`:

- `story` (`data/seed_story.dlog`): the typical seed plus 32 old `notify.opened` facts and 6 `notify.done` facts (`ntcase_story.c`: every kind, hex subjects, amounts, summer
  and winter times, date edges, a long note in parts, two unknown people), written with the old types of `systems/club/notify/alerts`.
- `many` (`data/seed_many.dlog`): the typical seed plus 400 open invoice notifications, for paging.

The new side converts a seed with one `corr` per logical fact; the converter refuses a cut note (`note_incomplete`), so no seed holds one.

The case clock is 2026-12-01 10:00 local (`at 1796119200`), the sweeps included: `SWEEP_CLOCK` (2025-10-09) is replaced by it in `ntcase_text.c`, because the old Money
watcher (`monthcheck`) raises "Unmatched money" from day 9 and "Month not closed" from day 11 of a month, and the new application has no Money raisers yet, so a case at day 9 or
later would differ in a notification only the old side raises (not in Appendix B). The labour case runs on 2027-02-04 for its own reason (below) and raises nothing else.
`ticks N` in the new runner costs about 0.2 ms each and `ticks 86400` fails with a settle error, so a day of ticks is 24 times (`at +3600`, `ticks 5`).

## Groups and cases (`cases/<directory>/<name>.case`, id `<name with dashes><suffix>`)

- `empty` (seed `empty`): `notes_unreachable`, `nothing_raised_yet`, `tools_and_initialize`
- `sweep_empty` (seed `empty`): the two sweeps (`list`, `mark_done`) of the golden `tools/list`
- `sweep_typical` (seed `typical`): the two sweeps (`list`, `mark_done`) of the golden `tools/list`
- `sweep_story` (seed `story`): the two sweeps (`list`, `mark_done`) of the golden `tools/list`
- `sweep_full` (seed `full`): the two sweeps (`list`, `mark_done`) of the golden `tools/list`
- `story_lists` (seed `story`): `list_examples`, `lines_subjects`, `lines_hex`, `lines_kinds`, `list_offsets_and_dates`
- `story_marks` (seed `story`): `mark_done_examples`, `mark_plain`, `mark_long_note`
- `story_args` (seed `story`): `args_list`, `args_mark`
- `many` (seed `many`): `paging`
- `labour` (seed `typical`): `labour_finding_listed`
- `day` (seed `story`): `day_of_ticks`

The group `labour` holds `a_labour_finding_raised_in_venue_is_listed_by_front`: a part-time contract of 4 hours a day, a position and a 6 hour shift put a person on a night
that is past two days later; the tick of Venue's labour watch raises rules 1 and 9 and Front lists them as open notifications 2 and 3, the same text and dump on both sides.
The group `day` holds `a_converted_seed_raises_nothing_new_in_a_day_of_ticks`: the story seed (open and done notifications, converted), a list, 24 simulated hours of ticks and
two lists: 32 notifications before and after, no new one on either side, the dumps equal.

## The held case (a known difference, not accepted)

`held` (`raise_in_the_write_second`) is expected to differ and `notifications_new_held_test` (`a_second_labour_raise_in_the_write_second_is_held_a_second_late`) passes only
while it does, in exactly one dump line and no transcript line: old `notify.record id=3 kind=1537 state=1 raised=1801735201` against new `... raised=1801735202`.
Until P762 the line was `id=2` (rule 1, old `raised=1801735200` against new `1801735202`). Since P762 the host takes a routed record in the group that
wrote it: the shift reaches `labourwatch` in the write's group, rule 1 is raised at the first tick as on the old side, and the second finding (rule 9) waits for
the runner's next tick, T+2, where the old app ticked at T+1. The rest of this section is the analysis from before P762.
Cause: `raised` is the head time of the raising tick on both sides (`alerts_fold.c` takes the time of `notify.opened`, which inherits the tick's). The old app ticks
in the same second as the write, so Venue's labour watch raises rule 1 at once. In the new host the first tick of the step runs before the shift reaches `labourwatch`
(it raises nothing: traced with `NOTHING` at 1801735300, `RAISE` at 1801735302 for a write at 1801735300), the next tick of the same step is stamped two seconds later
(`tools/parity/new/src/new_open.c` `new_move_clock` resets the wall to the case time at each step while the settle runs two simulated seconds, `evhost_wall_stamp` in
`lib/rt/evhost/src/evhost_run.c`), and one tick raises one finding. So it is the tick scheduling of the host and the runner, not a value rule of the module; a fix is a
change of host ordering or of the runner, not of `labourwatch` or `alerts`. Un-hold by moving the case to a group with the plain test when that is fixed.

Every target stays under 5 s in the sanitizer build.

## Coverage of the old `alerttool` tests (BB1)

`data/alerttool_names.txt` lists the 63 old tests with how each is settled: `module` (the new test of the same name in `systems/front/notify/{notify_ask,notify_view,alerts,catalog}` or `systems/front/system`
holds every expected string, checked by `coverage.py`), `case` (a block `# alerttool_<suite>/<name>` with `# expect` lines in a case, whose strings occur in the golden reply;
`#` matches digits, `~` a run of characters without a backslash) or `unreachable` (a note in the block). `notifications_coverage_test` checks the `case` and `unreachable`
ones and `coverage.py` the `module` ones: **63 old tests: 14 module, 44 case, 5 unreachable** (97 expected strings, all found).


### module (14)

- `alerttool_line/a_note_that_did_not_fully_arrive_is_marked_incomplete`
- `alerttool_mark/a_part_refused_mid_note_leaves_the_notification_done`
- `alerttool_mark/a_command_that_produces_no_fact_answers_unchanged`
- `alerttool_mark/a_full_note_pool_refuses_with_the_room_left`
- `alerttool_mark/the_real_reactor_refuses_a_note_larger_than_the_room`
- `alerttool_mark/other_rejections_give_their_code`
- `alerttool_mark/a_failed_submit_is_reported_as_not_marked`
- `alerttool_mark/a_failed_note_part_submit_leaves_the_note_incomplete`
- `alerttool_warning/no_warning_while_a_tenth_of_the_list_is_free`
- `alerttool_warning/the_list_warns_below_a_tenth_free`
- `alerttool_warning/a_full_list_says_so_after_the_paging_line`
- `alerttool_warning/no_note_warning_while_a_tenth_of_the_pool_is_free`
- `alerttool_warning/the_note_pool_warns_below_a_tenth_free`
- `alerttool_warning/both_warnings_can_show_together`

### case (44)

- `alerttool_args/list_refuses_what_is_not_an_object`
- `alerttool_args/unknown_arguments_are_named_and_cut_at_64_bytes`
- `alerttool_args/status_must_be_one_of_three_words`
- `alerttool_args/dates_must_be_real_days_this_century`
- `alerttool_args/offset_is_a_whole_number_up_to_2048`
- `alerttool_args/mark_needs_an_object_and_the_id`
- `alerttool_args/the_id_is_a_whole_number_from_1_to_2048_that_exists`
- `alerttool_args/the_note_is_1_to_160_bytes_of_one_line_text`
- `alerttool_args/the_longest_ascii_note_is_accepted`
- `alerttool_examples/the_open_list_example_is_exact`
- `alerttool_examples/the_done_list_example_is_exact`
- `alerttool_examples/the_mark_done_example_is_exact_and_records_the_note`
- `alerttool_examples/the_repeated_mark_done_example_is_exact_and_submits_nothing`
- `alerttool_line/each_kind_names_its_subject`
- `alerttool_line/a_failing_adapter_names_the_night_its_streak_began`
- `alerttool_line/a_subject_that_is_not_a_number_is_shown_in_hex`
- `alerttool_line/night_and_amount_are_shown_when_they_matter`
- `alerttool_line/times_are_local_in_summer_and_in_winter`
- `alerttool_line/a_done_line_names_who_when_and_the_note`
- `alerttool_mark/marking_done_without_a_note_submits_one_command`
- `alerttool_mark/a_long_note_goes_in_parts_and_is_shown_whole`
- `alerttool_mark/a_done_notification_answers_unchanged_and_submits_nothing`
- `alerttool_paging/a_long_list_stops_within_the_budget_and_names_the_next_offset`
- `alerttool_paging/offsets_continue_exactly_until_the_last_line`
- `alerttool_paging/one_line_left_is_counted_in_the_singular`
- `alerttool_paging/an_offset_at_or_past_the_end_shows_no_lines`
- `alerttool_paging/the_header_counts_by_status`
- `alerttool_paging/dates_bound_by_local_midnight_in_winter_and_summer`
- `alerttool_subject/a_missing_statement_names_the_account_and_month`
- `alerttool_subject/missing_fiscal_reports_name_the_device_and_month`
- `alerttool_subject/unmatched_money_names_the_month`
- `alerttool_subject/a_month_not_closed_names_the_month`
- `alerttool_subject/a_changed_closed_month_names_the_month_and_its_close`
- `alerttool_subject/a_labour_finding_names_the_person_week_and_rule`
- `alerttool_subject/an_unapproved_schedule_names_the_month`
- `alerttool_subject/a_failed_staffing_rule_names_the_night`
- `alerttool_subject/an_account_or_device_zero_is_shown_in_hex`
- `alerttool_subject/a_day_that_is_not_a_month_start_is_shown_in_hex`
- `alerttool_subject/bytes_past_the_layout_are_shown_in_hex`
- `alerttool_subject/a_closed_month_without_a_close_is_shown_in_hex`
- `alerttool_subject/a_finding_without_person_monday_or_rule_is_shown_in_hex`
- `alerttool_subject/a_night_outside_the_century_is_shown_in_hex`
- `alerttool_table/the_toolset_has_two_tools_in_a_fixed_order`
- `alerttool_table/descriptions_and_schemas_are_exact`

### unreachable (5)

- `alerttool_args/an_unbound_list_answers_not_available_after_the_argument_checks`
- `alerttool_args/an_unbound_mark_answers_not_available_after_the_argument_checks`
- `alerttool_table/bind_needs_every_slice_and_a_caller`
- `alerttool_table/a_tool_without_text_or_flag_storage_fails`
- `alerttool_table/a_buffer_too_small_for_the_answer_fails`
