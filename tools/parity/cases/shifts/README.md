# tools/parity/cases/shifts: the shifts parity cases (T618b)

The shifts cases of the parity proof of `plan/wave5/port.md` section 6 (6.1 to 6.4, rulings AI4, BA1, BB1, BB2), in the form of
`tools/parity/cases/people` (T608a) and `tools/parity/cases/reservations` (T608b): every test of the old `shifttool` ported to cases, the
sweeps of the ten `shifts` actions, the state compared after every case, and the coverage of the old tests. No case touches the network,
a deployed server, its log or its credentials; callers are the fixture emails of `tools/parity/keys` (`caller01` to `caller05`; `raw:garbage`
and no credential for two identity checks). The package has no accepted difference: no entry is needed in `tools/parity/accepted`.

## How a case is judged (BB2)

The old and new sides cannot be one program, so the old side's answer is committed: `data/golden/<group>.old` holds, per case,
`== <id> transcript` and the old transcript, then `== <id> dump` and the old dump as a **delta against the old dump of the seed**
(`data/base_<seed>.dump`; lines `=n` keep n lines of the base, `-n` drop n, `+text` adds one). The dumps hold the Venue families
(`DUMP_OLD_VENUE` on the old side, `DUMP_NEW_VENUE` on the new one); lines only the new side has (`labour.raised`, `labour.counts`,
`money.venue_*`) and the `initial` lines are left out of both.

- `shifts_old_<group>_test` links the old runner and old dump (`tools/dump/new/golden:golden_old`), regenerates every case of the group and
  requires the committed transcript and dump byte for byte. `shifts_old_seeds_test` proves the seeds (below) and each `data/base_*.dump`.
- `shifts_new_<group>_test` links the new runner and dump, converts the same seed (BA1's list), runs the case and passes the old golden and the
  new result through `casecmp_run` with an empty list of accepted differences.
- To write the goldens again: build `shcase_golden_old`; `shcase_golden_old group <group>` prints a group's bundle, `shcase_golden_old base <seed>` a base dump
  (write the bases first and build again, the program embeds them).
- `coverage.py <repository root>` reads the old and new test sources and checks the `module` claims below; `cases_dump_old` and `cases_dump_new`
  dump a runner's directory by hand (as in the reservations package).

## Seeds

`empty`, `typical` (the first 600 records of the phase 3 seed) and `full` (the whole seed: 128 people, 20 events, 2,000 reservations) are the phase 3 seeds.
The old tests have a scene of events with series, which the phase 3 seed lacks, so three seeds are committed as data and proven by `shifts_old_seeds_test`:

- `scene` (`data/seed_scene.dlog`): the typical seed, plus the old calendar facts of eight events and two series (`cases_seed_facts <log> <directory> calendar`),
  then `cases/prep/scene.case` on the old runner: people 1 to 5 named, five positions with pay, the default shifts of the series `Velvet Nights`.
- `orphan` (`data/seed_orphan.dlog`): `scene`, then `cases/prep/crew.case` (four people placed on shifts), then the first Friday removed from the calendar
  (`cases_seed_facts <log> <directory> drop_friday`): shifts that belong to an event the calendar no longer has.
- `gone` (`data/seed_gone.dlog`): `scene`, then `cases/prep/gone.case` (a person placed on the first Friday, the clock past its start), then the Friday removed.

The case clock is 2026-12-01 12:00 local; the invented names are `Alex Example`, `Sam Sample` and so on, the emails `callerNN@example.org`.

## Groups and cases (`cases/<directory>/<name>.case`, id `<name with dashes><suffix>`)

- `empty`: `notes_unreachable`, `positions_none_yet`, `tools_and_initialize`
- `sweep_empty`: the ten sweeps (`list`, `mine`, `assign`, ... `set_position`) of the golden `tools/list`
- `sweep_typical`: the ten sweeps (`list`, `mine`, `assign`, ... `set_position`) of the golden `tools/list`
- `sweep_scene`: the ten sweeps (`list`, `mine`, `assign`, ... `set_position`) of the golden `tools/list`
- `scene_add`: `add_and_remove_one_event`, `add_by_hand`, `add_takes_default_times`, `remove_a_taken_shift`, `sixteen_shifts_to_an_event`
- `scene_assign`: `assign_again_unchanged`, `assign_first_open_shift`, `assign_held_slot_refused`, `assign_names_the_shift`, `assign_overlap_reported`, `assign_state_refusals`, `assign_times_pay_note`, `assign_twice_refused`, `assign_unknown_person`, `unassign_by_person_or_shift`
- `scene_repeat`: `repeat_another_position_full`, `repeat_another_position_open`, `repeat_first_open_again`, `repeat_held_slot_wins`, `repeat_no_open_shift_told`, `repeat_on_the_only_shift`, `repeat_unassign_add_remove`
- `scene_defaults`: `defaults_clear`, `defaults_leaving_person_kept`, `defaults_listed_by_series_event_date`, `defaults_same_set_unchanged`, `defaults_staged_then_committed`, `defaults_ten_lines`, `defaults_unknown_series`, `freeze_cancelled_header`, `freeze_keeps_started_event`, `freeze_new_pay_planned_only`, `freeze_who_worked_filled_in`
- `scene_views`: `budget_offset_past_the_end`, `list_plans_the_week`, `person_list_by_person`, `person_my_shifts_each_caller`, `person_no_person`, `person_past_shifts`
- `scene_setup`: `position_by_id`, `position_known_name`, `position_new_name_adds`, `position_thirty_third`, `positions_listed_by_id`, `time_autumn_change`, `time_evening_and_morning`, `time_more_than_a_day`, `time_spring_change`
- `scene_args`: `args_default_set_arguments`, `args_event_arguments`, `args_position_arguments`, `args_ranges_and_combinations`, `args_shape_and_names`, `args_shift_arguments`, `args_unassign_and_default_slots`
- `sweep_full_a`: the sweeps `list`, `mine` of the golden `tools/list` on the full seed
- `sweep_full_b`: the sweeps `assign`, `unassign` of the golden `tools/list` on the full seed
- `sweep_full_c`: the sweeps `add`, `remove` of the golden `tools/list` on the full seed
- `sweep_full_d`: the sweeps `list_defaults`, `set_defaults` of the golden `tools/list` on the full seed
- `sweep_full_e`: the sweeps `list_positions`, `set_position` of the golden `tools/list` on the full seed
- `orphan`: `assign_orphan_refusal`, `orphan_keeps_its_people`, `person_gone_events_come_last`, `gone_started_event_stays`

Every target stays under 5 s in the sanitizer build (the longest, the full-seed sweeps, take 2.5 s).

## Coverage of the old `shifttool` tests (BB1)

`data/shifttool_names.txt` lists the 75 old tests with how each is settled: `module` (the new test of the same name in `systems/venue/staff/{ask_shifts,view_shifts}` holds every
expected string), `case` (a block `# shifttool_<suite>/<name>` with `# expect` lines in a case, whose strings occur in the golden reply; `#` matches digits, `~` a run
of characters without a backslash) or `unreachable` (a note in the block). `shifts_coverage_test` checks the `case` and `unreachable` ones; `coverage.py` checks the
`module` ones and prints the counts: **75 old tests: 7 module, 64 case, 4 unreachable**. The three table tests are settled by `tools_and_initialize`, where the new `tools/list` holds the
old `shifts` entry byte for byte, and its strings are expected.


### module (7)

- `shifttool_args/an_unbound_context_has_no_staff_data`
- `shifttool_budget/a_month_of_nights_is_cut_at_a_whole_event_with_its_offset`
- `shifttool_budget/a_list_of_series_is_cut_and_continued`
- `shifttool_capacity/a_full_store_refuses_new_events_and_warns`
- `shifttool_capacity/a_full_note_store_refuses_a_new_note_before_any_change`
- `shifttool_capacity/a_sixty_fifth_series_with_defaults_is_refused`
- `shifttool_person/my_shifts_needs_a_person`

### case (64)

- `shifttool_add/an_event_without_series_is_built_by_hand` (case `add_by_hand.case`)
- `shifttool_add/an_added_and_a_removed_shift_on_one_event` (case `add_and_remove_one_event.case`)
- `shifttool_add/a_shift_with_a_person_is_not_removed` (case `remove_a_taken_shift.case`)
- `shifttool_add/an_event_holds_sixteen_shifts` (case `sixteen_shifts_to_an_event.case`)
- `shifttool_add/add_takes_the_times_of_the_position_in_the_defaults` (case `add_takes_default_times.case`)
- `shifttool_args/the_shape_and_names_of_the_arguments_are_checked` (case `args_shape_and_names.case`)
- `shifttool_args/event_arguments_name_what_is_wrong` (case `args_event_arguments.case`)
- `shifttool_args/ranges_and_combinations_are_checked` (case `args_ranges_and_combinations.case`)
- `shifttool_args/shift_arguments_name_what_is_wrong` (case `args_shift_arguments.case`)
- `shifttool_args/unassign_and_default_slots_say_what_to_give` (case `args_unassign_and_default_slots.case`)
- `shifttool_args/default_set_arguments_name_what_is_wrong` (case `args_default_set_arguments.case`)
- `shifttool_args/position_arguments_name_what_is_wrong` (case `args_position_arguments.case`)
- `shifttool_assign/a_person_is_put_on_the_shift_named` (case `assign_names_the_shift.case`)
- `shifttool_assign/an_overlap_with_another_event_is_allowed_and_reported` (case `assign_overlap_reported.case`)
- `shifttool_assign/without_slot_the_first_open_shift_is_taken` (case `assign_first_open_shift.case`)
- `shifttool_assign/the_same_person_twice_on_one_event_is_refused` (case `assign_twice_refused.case`)
- `shifttool_assign/a_shift_held_by_another_is_refused` (case `assign_held_slot_refused.case`)
- `shifttool_assign/an_inactive_or_unknown_person_is_refused` (case `assign_unknown_person.case`)
- `shifttool_assign/the_same_assignment_again_is_unchanged` (case `assign_again_unchanged.case`)
- `shifttool_assign/times_pay_and_note_change_this_shift_only` (case `assign_times_pay_note.case`)
- `shifttool_assign/refusals_of_the_state_module_read_plainly` (case `assign_state_refusals.case`)
- `shifttool_assign/unassign_by_person_or_by_shift` (case `unassign_by_person_or_shift.case`)
- `shifttool_assign/an_orphan_keeps_its_people_until_unassigned` (case `orphan_keeps_its_people.case`)
- `shifttool_budget/an_offset_past_the_end_shows_only_the_count` (case `budget_offset_past_the_end.case`)
- `shifttool_defaults/a_set_is_staged_then_committed_and_listed` (case `defaults_staged_then_committed.case`)
- `shifttool_defaults/ten_lines_take_two_stages_and_one_commit` (case `defaults_ten_lines.case`)
- `shifttool_defaults/the_same_set_again_is_unchanged_and_writes_nothing` (case `defaults_same_set_unchanged.case`)
- `shifttool_defaults/an_empty_list_clears_and_clearing_again_is_unchanged` (case `defaults_clear.case`)
- `shifttool_defaults/a_person_on_a_shift_that_leaves_the_set_is_kept_and_listed` (case `defaults_leaving_person_kept.case`)
- `shifttool_defaults/defaults_are_listed_by_series_event_or_date` (case `defaults_listed_by_series_event_date.case`)
- `shifttool_defaults/a_series_the_calendar_does_not_know_is_refused` (case `defaults_unknown_series.case`)
- `shifttool_freeze/a_started_event_keeps_its_shifts_after_the_defaults_change` (case `freeze_keeps_started_event.case`)
- `shifttool_freeze/a_new_default_pay_reaches_planned_events_only` (case `freeze_new_pay_planned_only.case`)
- `shifttool_freeze/a_started_event_gone_from_the_calendar_stays_listed` (case `gone_started_event_stays.case`)
- `shifttool_freeze/who_worked_is_still_filled_in_after_the_start` (case `freeze_who_worked_filled_in.case`)
- `shifttool_freeze/a_cancelled_event_says_so_in_its_header` (case `freeze_cancelled_header.case`)
- `shifttool_list/no_arguments_plan_tonight_and_the_next_six_nights` (case `list_plans_the_week.case`)
- `shifttool_list/a_range_plans_its_nights_with_open_slots` (case `list_plans_the_week.case`)
- `shifttool_list/a_date_lists_every_event_of_that_night` (case `list_plans_the_week.case`)
- `shifttool_list/an_event_id_lists_that_event_only` (case `list_plans_the_week.case`)
- `shifttool_list/a_night_without_events_is_an_empty_list` (case `list_plans_the_week.case`)
- `shifttool_person/my_shifts_answers_each_caller_with_their_own` (case `person_my_shifts_each_caller.case`)
- `shifttool_person/past_shifts_are_not_upcoming` (case `person_past_shifts.case`)
- `shifttool_person/list_shifts_by_person_alone_by_night_and_by_range` (case `person_list_by_person.case`)
- `shifttool_person/shifts_on_events_gone_from_the_calendar_come_last` (case `person_gone_events_come_last.case`)
- `shifttool_position/positions_are_listed_by_id` (case `positions_listed_by_id.case`)
- `shifttool_position/a_new_name_adds_a_position` (case `position_new_name_adds.case`)
- `shifttool_position/a_known_name_changes_its_pay_or_stays` (case `position_known_name.case`)
- `shifttool_position/an_id_renames_or_changes_pay` (case `position_by_id.case`)
- `shifttool_position/the_thirty_third_position_is_refused` (case `position_thirty_third.case`)
- `shifttool_repeat/the_same_call_on_the_only_shift_again_is_unchanged` (case `repeat_on_the_only_shift.case`)
- `shifttool_repeat/another_position_with_an_open_shift_is_refused_by_the_reactor` (case `repeat_another_position_open.case`)
- `shifttool_repeat/another_position_without_an_open_shift_is_refused_as_twice` (case `repeat_another_position_full.case`)
- `shifttool_repeat/another_person_without_an_open_shift_is_told_there_is_none` (case `repeat_no_open_shift_told.case`)
- `shifttool_repeat/the_held_slot_wins_over_another_open_slot_of_that_position` (case `repeat_held_slot_wins.case`)
- `shifttool_repeat/the_first_open_slot_taken_again_does_not_book_the_second` (case `repeat_first_open_again.case`)
- `shifttool_repeat/unassign_add_and_remove_repeated` (case `repeat_unassign_add_remove.case`)
- `shifttool_table/the_toolset_lists_ten_tools_with_their_flags` (case `tools_and_initialize.case`)
- `shifttool_table/every_schema_is_an_object_without_extra_properties` (case `tools_and_initialize.case`)
- `shifttool_table/descriptions_use_the_renamed_arguments_and_state_the_limits` (case `tools_and_initialize.case`)
- `shifttool_time/an_evening_time_is_on_the_night_and_a_morning_time_the_day_after` (case `time_evening_and_morning.case`)
- `shifttool_time/the_spring_change_keeps_wall_clock_times` (case `time_spring_change.case`)
- `shifttool_time/the_autumn_change_takes_the_first_of_a_repeated_hour` (case `time_autumn_change.case`)
- `shifttool_time/a_time_more_than_a_day_from_the_event_is_an_argument_error` (case `time_more_than_a_day.case`)

### unreachable (4)

- `shifttool_replay/the_new_code_writes_the_old_facts_less_the_refused_repeat` (case `notes_unreachable.case`)
- `shifttool_replay/the_old_log_folds_to_the_slice_the_new_code_holds` (case `notes_unreachable.case`)
- `shifttool_table/bind_copies_the_environment_and_refuses_null` (case `notes_unreachable.case`)
- `shifttool_table/a_call_without_a_text_buffer_fails` (case `notes_unreachable.case`)

The four `unreachable` tests: the two replay tests call the old hub on hand-made fact bytes (the state both sides fold is compared line for line after every case), `bind_copies_the_environment_and_refuses_null` and
`a_call_without_a_text_buffer_fails` call the old toolset functions directly with arguments a client cannot send.

## Layout

`shcase_cases.h`, `shcase_bundle.h`, `shcase_old.h`, `shcase_new.h`, `shcase_goldens.h`, `shcase_coverage.h`, `shcase_facts.h` and `src/`: the case table and text, the bundle and its delta, the two sides, the golden writer,
the coverage scan, the calendar facts of the seeds. `tests/`: the group tests and kits.
