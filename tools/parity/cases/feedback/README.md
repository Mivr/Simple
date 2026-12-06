# tools/parity/cases/feedback: the feedback parity cases (T618d)

The feedback cases of the parity proof of `plan/wave5/port.md` section 6 (6.1 to 6.4, rulings AI4, BA1, BB1, BB2), in the form of
`tools/parity/cases/people` (T608a), `tools/parity/cases/reservations` (T608b) and `tools/parity/cases/shifts` (T618b): the tests of the old
`reqtool` ported to cases, the sweeps of the eight `feedback` actions, the state compared after every case, and the coverage of the old tests.
No case touches the network, a deployed server, its log or its credentials; callers are the fixture emails of `tools/parity/keys`
(`caller01` to `caller05`; `raw:garbage` and no credential for the listing checks). The package has no accepted difference: no entry is needed
in `tools/parity/accepted`. Every case was run on the old and the new side: the transcripts and the Venue dumps are equal after every case.

## How a case is judged (BB2)

The old and new sides cannot be one program, so the old side's answer is committed: `data/golden/<group>.old` holds, per case,
`== <id> transcript` and the old transcript, then `== <id> dump` and the old dump as a **delta against the old dump of the seed**
(`data/base_<seed>.dump`; lines `=n` keep n lines of the base, `-n` drop n, `+text` adds one). The dumps hold the Venue families
(`DUMP_OLD_VENUE` on the old side, `DUMP_NEW_VENUE` on the new one); lines only the new side has (`labour.raised`, `labour.counts`,
`money.venue_*`) and the `initial` lines are left out of both.

- `feedback_old_<group>_test` links the old runner and old dump (`tools/dump/new/golden:golden_old`), regenerates every case of the group and
  requires the committed transcript and dump byte for byte. `feedback_old_seeds_test` proves each `data/base_*.dump` against its seed.
- `feedback_new_<group>_test` links the new runner and dump, converts the same seed (BA1's list), runs the case and passes the old golden and the
  new result through `casecmp_run` with an empty list of accepted differences.
- To write the goldens again: build `fbcase_golden_old`; `fbcase_golden_old group <group>` prints a group's bundle, `fbcase_golden_old base <seed>` a base dump
  (write the bases first and build again, the program embeds them).
- `coverage.py <repository root>` reads the old and new test sources and checks the `module` claims below; `cases_dump_old` and `cases_dump_new`
  dump a runner's directory by hand (as in the reservations package).

## Seeds

`empty`, `typical` (the first 600 records of the phase 3 seed, with the sixteen callers `Caller 01` to `Caller 16` as people 1 to 16) and `full` (the whole seed:
128 people, 20 events, 2,000 reservations) are the phase 3 seeds. The feedback state starts empty in all three, so no seed of its own is needed: the
requests of a case are made by its own calls. The case clock is 2026-12-01 12:00 local; a case that goes back in time to age a request sets `at` to the
earlier time, and after a jump forward of more than six hours it runs one `ticks 1` so that the old sign-in refreshes its keys (without it the old server
answers `the server cannot check sign-ins right now`). Names: `Caller 01` and so on; two cases name a person `Дара Примерна` or a 64-byte name of `Ж`.
Where an old test needs a caller without a person, the old sign-in refuses the caller first (a removed person: the person list is full); those cases are
compared on that refusal and the old text is claimed `unreachable`.

## Groups and cases (`cases/<directory>/<name>.case`, id `<name with dashes><suffix>`)

- `empty` (seed `empty`): `notes_unreachable`, `tools_and_initialize`
- `sweep_empty`: the sweeps `request`, `report`, `list`, `get`, `comment`, `edit`, `withdraw`, `set_status` of the golden `tools/list` (seed `empty`)
- `sweep_typical`: the sweeps `request`, `report`, `list`, `get`, `comment`, `edit`, `withdraw`, `set_status` of the golden `tools/list` (seed `typical`)
- `args` (seed `typical`): `args_before_signed_in`, `args_edit_comment_withdraw`, `args_ids`, `args_list_filters`, `args_object_required`, `args_status`, `args_text_order`, `args_unknown_argument`
- `create` (seed `typical`): `create_body_limit`, `create_cyrillic_multi_part`, `create_feature_and_bug`, `create_no_person`, `create_title_limits`, `create_trimmed_text`
- `capacity` (seed `typical`): `create_full_list`
- `list` (seed `typical`): `list_duplicate_and_largest`, `list_empty_and_singular`, `list_one_more`, `list_order_and_comments`, `list_pages`, `list_seven_days`, `list_status_filters`, `list_unnamed_person`
- `get` (seed `typical`): `get_bug_story`, `get_comment_pages`, `get_duplicate`, `get_feature_story`, `get_history_twenty`, `get_incomplete_texts`, `get_largest_request`, `get_quiet_request`, `get_summer_time`
- `status` (seed `typical`): `status_duplicates`, `status_every_move`, `status_every_set_again`, `status_notes`, `status_withdraw`, `status_withdraw_each`
- `write` (seed `typical`): `write_comment_any_status`, `write_comment_failures`, `write_comments`, `write_cyrillic_comment`, `write_edit_keeps_order`, `write_edit_limits`, `write_edit_refused`, `write_edit_title_and_body`
- `sweep_full_a`: the sweeps `request`, `report` of the golden `tools/list` (seed `full`)
- `sweep_full_b`: the sweeps `list`, `get` of the golden `tools/list` (seed `full`)
- `sweep_full_c`: the sweeps `comment`, `edit` of the golden `tools/list` (seed `full`)
- `sweep_full_d`: the sweeps `withdraw`, `set_status` of the golden `tools/list` (seed `full`)

Every target stays under 5 s in the sanitizer build (the longest, the new side of the full-seed sweeps, take about 2.7 s).

## Coverage of the old `reqtool` tests (BB1)

`data/reqtool_names.txt` lists the 103 old tests with how each is settled: `module` (the new test of the same name in
`systems/venue/feedback/{feedback_ask,feedback_view,requests,catalog}` holds every expected string, and the case notes it), `case` (a block `# reqtool_<suite>/<name>` with
`# expect` lines in a case, whose strings occur in the golden reply; `#` matches digits, `~` a run of characters without a backslash) or `unreachable` (a note in
the block). `feedback_coverage_test` checks the `case` and `unreachable` ones; `coverage.py` checks the `module` ones and prints the counts:
**103 old tests: 17 module, 79 case, 7 unreachable**. The table tests are settled by `tools_and_initialize`, where the new `tools/list` holds the old `feedback`
entry byte for byte (`tools/list` is one family tool here, so the eight old tools compare as one entry).


### module (17)

- `reqtool_create/the_record_reaches_the_log_before_the_title_and_body_parts` (case `create_feature_and_bug.case`)
- `reqtool_create/a_caller_without_a_person_is_refused_and_nothing_is_submitted` (case `create_no_person.case`)
- `reqtool_create/a_failed_part_answers_not_fully_stored_with_an_incomplete_line` (case `notes_unreachable.case`)
- `reqtool_create/a_failed_record_submit_changes_nothing` (case `notes_unreachable.case`)
- `reqtool_get/a_request_whose_text_never_arrived_is_marked_incomplete` (case `get_incomplete_texts.case`)
- `reqtool_get/a_missing_title_alone_is_named_alone` (case `get_incomplete_texts.case`)
- `reqtool_get/an_incomplete_comment_is_shown_as_not_received` (case `get_incomplete_texts.case`)
- `reqtool_list/a_request_with_incomplete_text_is_marked_and_its_title_not_shown` (case `list_duplicate_and_largest.case`)
- `reqtool_list/an_unnamed_person_is_shown_by_number` (case `list_unnamed_person.case`)
- `reqtool_status/a_server_side_refusal_without_its_own_text_names_the_reason` (case `status_notes.case`)
- `reqtool_status/a_failed_status_submit_changes_nothing` (case `status_notes.case`)
- `reqtool_status/a_full_history_refuses_status_changes` (case `status_notes.case`)
- `reqtool_write/a_failed_comment_part_answers_not_fully_stored` (case `write_comment_failures.case`)
- `reqtool_write/a_failed_comment_record_changes_nothing` (case `write_comment_failures.case`)
- `reqtool_write/no_room_for_comments_is_refused_with_the_line` (case `write_comment_failures.case`)
- `reqtool_write/a_failed_edit_part_answers_not_fully_stored` (case `write_comment_failures.case`)
- `reqtool_write/a_full_history_refuses_edits_but_not_comments` (case `write_comment_failures.case`)

### case (79)

- `reqtool_args/arguments_must_be_an_object_when_a_tool_needs_one` (case `args_object_required.case`)
- `reqtool_args/an_unknown_argument_is_named_with_the_known_ones` (case `args_unknown_argument.case`)
- `reqtool_args/an_unknown_argument_is_shown_on_one_line_and_cut` (case `args_unknown_argument.case`)
- `reqtool_args/text_arguments_are_checked_in_order` (case `args_text_order.case`)
- `reqtool_args/ids_are_read_in_every_accepted_form` (case `args_ids.case`)
- `reqtool_args/a_bad_id_is_named` (case `args_ids.case`)
- `reqtool_args/list_filters_are_checked` (case `args_list_filters.case`)
- `reqtool_args/edit_needs_something_to_change` (case `args_edit_comment_withdraw.case`)
- `reqtool_args/comment_text_is_checked` (case `args_edit_comment_withdraw.case`)
- `reqtool_args/withdraw_note_is_one_line` (case `args_edit_comment_withdraw.case`)
- `reqtool_args/set_status_arguments_are_checked_in_order` (case `args_status.case`)
- `reqtool_args/duplicate_of_is_checked_against_the_status_and_the_id` (case `args_status.case`)
- `reqtool_create/a_feature_is_added_and_answered_with_its_line` (case `create_feature_and_bug.case`)
- `reqtool_create/a_bug_is_reported_in_the_words_of_a_bug` (case `create_feature_and_bug.case`)
- `reqtool_create/a_title_of_exactly_the_limit_is_accepted` (case `create_title_limits.case`)
- `reqtool_create/a_title_one_byte_over_the_limit_names_the_limit` (case `create_title_limits.case`)
- `reqtool_create/cyrillic_letters_count_two_bytes_each` (case `create_title_limits.case`)
- `reqtool_create/emoji_count_four_bytes_each` (case `create_title_limits.case`)
- `reqtool_create/a_body_of_exactly_the_limit_is_accepted_and_one_more_byte_is_not` (case `create_body_limit.case`)
- `reqtool_create/carriage_returns_are_dropped_and_the_ends_trimmed` (case `create_trimmed_text.case`)
- `reqtool_create/sizes_are_counted_after_dropping_carriage_returns` (case `create_title_limits.case`)
- `reqtool_create/a_multi_part_cyrillic_text_round_trips` (case `create_cyrillic_multi_part.case`)
- `reqtool_create/a_full_list_refuses_a_new_request` (case `create_full_list.case`)
- `reqtool_get/a_feature_from_idea_to_implemented_shows_its_whole_history` (case `get_feature_story.case`)
- `reqtool_get/a_bug_from_reported_to_fixed_speaks_the_words_of_a_bug` (case `get_bug_story.case`)
- `reqtool_get/a_duplicate_shows_the_status_of_its_original` (case `get_duplicate.case`)
- `reqtool_get/the_history_shows_the_creation_and_the_latest_twenty_changes` (case `get_history_twenty.case`)
- `reqtool_get/the_newest_twenty_comments_are_shown_and_the_rest_named` (case `get_comment_pages.case`)
- `reqtool_get/comments_from_counts_back_from_the_given_comment` (case `get_comment_pages.case`)
- `reqtool_get/comments_from_on_a_request_without_comments_accepts_only_one` (case `get_quiet_request.case`)
- `reqtool_get/sending_the_text_again_completes_the_request` (case `get_incomplete_texts.case`)
- `reqtool_get/times_follow_summer_time` (case `get_summer_time.case`)
- `reqtool_get/the_largest_request_fits_the_text_budget_and_names_the_rest` (case `get_largest_request.case`)
- `reqtool_list/an_empty_list_says_zero_requests_match` (case `list_empty_and_singular.case`)
- `reqtool_list/one_request_matches_in_the_singular` (case `list_empty_and_singular.case`)
- `reqtool_list/the_latest_status_change_comes_first_then_the_higher_id` (case `list_order_and_comments.case`)
- `reqtool_list/comments_do_not_reorder_and_are_counted_with_the_last_date` (case `list_order_and_comments.case`)
- `reqtool_list/new_and_moved_hold_for_exactly_seven_days` (case `list_seven_days.case`)
- `reqtool_list/dates_are_local_dates` (case `list_empty_and_singular.case`)
- `reqtool_list/a_status_word_of_either_kind_filters_both_kinds` (case `list_status_filters.case`)
- `reqtool_list/status_words_ignore_case_and_read_space_and_dash_as_underscore` (case `list_status_filters.case`)
- `reqtool_list/open_leaves_out_finished_requests` (case `list_status_filters.case`)
- `reqtool_list/mine_shows_only_the_callers_requests` (case `list_status_filters.case`)
- `reqtool_list/a_page_shows_twenty_and_says_how_many_more_and_which_offset` (case `list_pages.case`)
- `reqtool_list/the_last_page_has_no_more_line` (case `list_pages.case`)
- `reqtool_list/one_more_request_is_named_in_the_singular` (case `list_one_more.case`)
- `reqtool_list/an_offset_past_the_matches_names_the_range` (case `list_pages.case`)
- `reqtool_list/a_duplicate_names_its_original` (case `list_duplicate_and_largest.case`)
- `reqtool_list/the_largest_page_stays_within_the_text_budget` (case `list_duplicate_and_largest.case`)
- `reqtool_status/the_author_withdraws_an_open_request` (case `status_withdraw.case`)
- `reqtool_status/only_the_author_can_withdraw` (case `status_withdraw.case`)
- `reqtool_status/a_finished_request_cannot_be_withdrawn` (case `status_withdraw.case`)
- `reqtool_status/withdrawing_twice_is_already_withdrawn` (case `status_withdraw.case`)
- `reqtool_status/only_the_author_reopens_a_withdrawn_request` (case `status_withdraw.case`)
- `reqtool_status/the_same_status_again_is_refused` (case `status_duplicates.case`)
- `reqtool_status/a_duplicate_names_another_original_or_is_refused_as_the_same` (case `status_duplicates.case`)
- `reqtool_status/a_duplicate_of_a_duplicate_names_the_original` (case `status_duplicates.case`)
- `reqtool_status/every_status_may_follow_every_other_by_anyone` (case `status_every_move.case`)
- `reqtool_status/every_status_set_again_is_refused` (case `status_every_set_again.case`)
- `reqtool_status/withdrawing_from_each_open_status_works_and_each_closed_not` (case `status_withdraw_each.case`)
- `reqtool_status/a_note_of_exactly_the_limit_is_stored_and_one_more_byte_is_not` (case `status_notes.case`)
- `reqtool_table/the_toolset_has_eight_tools_in_their_fixed_order` (case `tools_and_initialize.case`)
- `reqtool_table/descriptions_and_schemas_are_whole_texts_and_schemas_parse` (case `tools_and_initialize.case`)
- `reqtool_table/descriptions_state_the_limits_of_the_constants` (case `tools_and_initialize.case`)
- `reqtool_table/schemas_state_the_limits_of_the_constants` (case `tools_and_initialize.case`)
- `reqtool_table/descriptions_say_times_are_local` (case `tools_and_initialize.case`)
- `reqtool_table/the_mcp_layer_lists_the_tools_with_their_annotations` (case `tools_and_initialize.case`)
- `reqtool_write/a_comment_is_added_and_answered_with_the_line` (case `write_comments.case`)
- `reqtool_write/a_comment_of_exactly_the_limit_is_accepted_and_one_more_is_not` (case `write_comments.case`)
- `reqtool_write/a_cyrillic_comment_with_lines_and_tabs_round_trips` (case `write_cyrillic_comment.case`)
- `reqtool_write/anyone_may_comment_on_a_finished_or_withdrawn_request` (case `write_comment_any_status.case`)
- `reqtool_write/the_author_edits_the_title_and_the_log_gets_record_then_parts` (case `write_edit_title_and_body.case`)
- `reqtool_write/editing_both_sends_the_title_parts_then_the_body_parts` (case `write_edit_title_and_body.case`)
- `reqtool_write/an_empty_body_removes_the_body` (case `write_edit_title_and_body.case`)
- `reqtool_write/an_edit_changes_neither_status_nor_order` (case `write_edit_keeps_order.case`)
- `reqtool_write/someone_else_cannot_edit_and_is_told_to_comment` (case `write_edit_refused.case`)
- `reqtool_write/a_finished_request_cannot_be_edited` (case `write_edit_refused.case`)
- `reqtool_write/a_withdrawn_request_cannot_be_edited` (case `write_edit_refused.case`)
- `reqtool_write/edited_text_at_the_limits` (case `write_edit_limits.case`)

### unreachable (7)

- `reqtool_args/argument_errors_come_before_the_signed_in_check` (case `args_before_signed_in.case`)
- `reqtool_create/a_failed_body_part_stops_the_sending` (case `notes_unreachable.case`)
- `reqtool_create/a_too_small_answer_buffer_fails_the_call` (case `notes_unreachable.case`)
- `reqtool_get/a_missing_body_alone_is_named_alone_and_never_shown_as_empty` (case `get_incomplete_texts.case`)
- `reqtool_table/bind_reads_the_four_request_slices_and_the_people_slice` (case `notes_unreachable.case`)
- `reqtool_table/bind_fails_for_each_missing_slice` (case `notes_unreachable.case`)
- `reqtool_table/bind_fails_without_a_context_an_environment_or_a_caller` (case `notes_unreachable.case`)

The seven `unreachable` tests: `argument_errors_come_before_the_signed_in_check` needs a call by a caller with no person, which the old sign-in refuses first;
`a_failed_body_part_stops_the_sending` and `a_missing_body_alone_is_named_alone_and_never_shown_as_empty` need a failed submit of one fact;
`a_too_small_answer_buffer_fails_the_call` calls the tool function with an 8-byte answer buffer; the three `bind` tests call the old toolset function `bind`
directly. The 17 `module` tests that a case also names (for example the failed-submit tests, the full-comments and full-history tests of 4,096 entries, which no
case can reach with at most 4,096 steps, and the unnamed person) are settled by the same-named new module test.

## Layout

`fbcase_cases.h`, `fbcase_bundle.h`, `fbcase_old.h`, `fbcase_new.h`, `fbcase_goldens.h`, `fbcase_coverage.h` and `src/`: the case table and text, the bundle and its delta,
the two sides, the golden writer, the coverage scan. `tests/`: the group tests and kits.
