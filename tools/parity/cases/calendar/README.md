# tools/parity/cases/calendar: the calendar parity cases (T618a)

The calendar cases of the parity proof of `plan/wave5/port.md` section 6 (rulings AI4, BA1, BB1, BB2), in the form of `tools/parity/cases/people` (T608a)
and `tools/parity/cases/reservations` (T608b): hand-made cases for the three `calendar` actions (`upcoming`, `find`, `series`, also called by their old names
`list_upcoming_events`, `find_events`, `list_series`), the sweeps of the golden `tools/list` entry, the state compared after every case, and the coverage of the
110 old `caltool` tests. Callers are the fixture credentials of `tools/parity/keys`; no case touches the network.

## How a case is judged (BB2)

`data/golden/<group>.old` holds, per case, `== <id> transcript` and the old transcript, then `== <id> dump` and the old Venue dump.
`calendar_old_<group>_test` regenerates every case of the group on the old runner and requires the committed text byte for byte; `calendar_new_<group>_test`
runs the same cases on the new runner and passes golden and result through `casecmp_run` (transcripts byte equal, dumps equal after every case; dump lines
beginning `initial ` are dropped on the new side). There is no accepted-differences file for the calendar: the set is empty, and every test reports 0 accepted.
To write the goldens again, build `calcase_golden_old` and run `calcase_golden_old <group>`.

## Seeds

The tools cannot write calendar facts in phase 3, so each seed is an old-log image built in memory (`tools/dump/new/fixture`, at most 630 records) from the
vendored `old_cal_*` structs, loaded on the old side by `golden_old_replace_log` and converted on the new side by `parity_new_seed`. Ids read
`e1000000-0000-0000-0000-00000000000n` (events) and `5e000000-...` (series). Seeds: `empty`; `typical` (the first 600 records of the phase 3 seed: one brand,
20 events); `nights` (night, range and argument cells, a daylight-saving cell, two series with one name); `upcoming` (windows of 7,000 s, fillers, ordering,
brands and co-organizers, kinds, flags, urls, text edges); `series` (six series, one removed); `pages` (101, 3 and 100 events for the paging lines); `bad_name`
and `bad_series` (invalid UTF-8 in a stored text); `conformance` (script section 13). A stored status above 4 cannot be seeded: the converter refuses it
(`CONVERT_RANGE`), so the old test `every_status_has_its_word` is checked for statuses 0 to 4 only (a "partly unreachable" note in `nights_find.case`). The `full` seed of the other packages is not used and there is no `run.sh`.

## Groups and cases

`lists`: `calendar_tools_list`. `empty`: `empty_calendar`. `typical`: `typical_calendar`. `conformance`: `calendar_conformance`. `nights`: `nights_find`,
`nights_args`. `upcoming`: `upcoming_lists`. `series`: `series_lists`. `pages`: `pages_find`. `bad`: `bad_name`, `bad_series`. `sweep_upcoming`, `sweep_find`,
`sweep_series`: each sweep over the empty, typical and nights seeds. Clock moves inside a case stay small (a large jump makes the old sign-in refuse, "cannot
check sign-ins right now"), so the `upcoming` seed puts its scenarios in consecutive windows.

## Coverage of the old `caltool` tests (BB1)

`data/caltool_names.txt` lists the 110 old cases with how each is settled: 82 `module` (a same-named test of the new venue tests holds every expected
string; `coverage.py <repository root>` checks it), 17 `case` (a block `# caltool_<suite>/<name>` with `# expect` lines whose strings occur in the golden reply; `#` matches digits and
`~` a run of characters without a backslash) and 11 `unreachable` (a note in `calendar_tools_list.case`: buffer sizes and module-internal bindings no call reaches).
`calendar_coverage_test` checks the case and unreachable ones; by string, 0 expectations are missed.

## The 110 old names, by how each is settled

### module (82)

- `caltool_args/limit_zero_is_rejected`
- `caltool_args/limit_fifty_one_is_rejected`
- `caltool_args/negative_limit_is_rejected`
- `caltool_args/limit_given_as_a_string_is_rejected`
- `caltool_args/limit_with_a_fraction_is_rejected`
- `caltool_args/limit_null_and_bool_are_rejected`
- `caltool_args/limits_one_and_fifty_are_accepted`
- `caltool_args/unknown_brand_is_a_tool_error`
- `caltool_args/brand_that_is_not_a_string_is_a_tool_error`
- `caltool_args/unknown_argument_is_a_tool_error`
- `caltool_args/null_or_empty_arguments_are_accepted`
- `caltool_args/both_arguments_together_are_accepted`
- `caltool_args/a_failing_call_leaves_nothing_but_the_message`
- `caltool_args/missing_calendar_is_a_tool_error`
- `caltool_find_args/an_unknown_argument_names_the_six_arguments`
- `caltool_find_args/date_with_a_range_argument_is_refused`
- `caltool_find_args/no_night_at_all_is_refused`
- `caltool_find_args/half_a_range_is_refused`
- `caltool_find_args/a_date_that_is_not_a_date_is_refused`
- `caltool_find_args/range_dates_are_checked_from_date_first`
- `caltool_find_args/a_range_that_ends_before_it_starts_is_refused`
- `caltool_find_args/a_bad_brand_is_refused`
- `caltool_find_args/a_bad_series_is_refused`
- `caltool_find_args/a_bad_offset_is_refused`
- `caltool_find_args/checks_run_nights_then_brand_then_series_then_offset`
- `caltool_find_page/more_than_a_hundred_events_show_a_hundred_and_a_closing_line`
- `caltool_find_page/the_offset_of_the_closing_line_shows_the_rest`
- `caltool_find_page/an_offset_past_the_end_shows_only_the_count`
- `caltool_find_page/an_offset_inside_the_list_starts_there`
- `caltool_find_page/long_lines_stop_at_the_text_budget_with_a_closing_line`
- `caltool_find_page/the_budget_closing_offset_continues_without_a_gap`
- `caltool_find/one_night_gives_its_event_in_local_time`
- `caltool_find/a_range_gives_every_event_in_order`
- `caltool_find/a_range_of_one_night_keeps_the_range_form`
- `caltool_find/no_event_is_an_empty_list_not_an_error`
- `caltool_find/an_event_after_midnight_belongs_to_the_night_before`
- `caltool_find/an_end_two_days_later_shows_its_date_and_spans_both_nights`
- `caltool_find/local_time_follows_both_changes_of_summer_time`
- `caltool_find/brand_matches_organizer_and_co_organizer`
- `caltool_find/series_matches_by_id_or_by_name_in_any_case`
- `caltool_find/a_series_without_a_name_or_not_in_the_table_shows_its_id`
- `caltool_find/every_status_has_its_word`
- `caltool_find/control_bytes_in_a_name_are_shown_as_spaces`
- `caltool_find/invalid_utf8_in_a_shown_name_or_series_is_an_error`
- `caltool_list/empty_calendar_gives_zero_events`
- `caltool_list/default_limit_is_twenty`
- `caltool_list/limit_one_returns_the_first_event`
- `caltool_list/limit_fifty_returns_fifty`
- `caltool_list/fewer_events_than_the_limit`
- `caltool_list/events_come_in_cal_upcoming_order`
- `caltool_list/past_event_is_excluded_and_one_ending_now_is_included`
- `caltool_list/only_published_events_are_listed`
- `caltool_list/brand_filter_ignores_letter_case`
- `caltool_list/brand_filter_matches_a_co_organizer`
- `caltool_list/brand_filter_and_limit_work_together`
- `caltool_list/every_field_of_an_event_is_reported`
- `caltool_list/kind_values_are_none_party_social_education`
- `caltool_list/sold_out_is_a_boolean_in_both_states`
- `caltool_list/url_is_omitted_without_slug_or_without_url_base`
- `caltool_list/event_of_an_unset_brand_has_an_empty_brand_and_no_url`
- `caltool_list/a_full_url_base_and_slug_fit`
- `caltool_series/series_are_listed_by_name_then_id_with_upcoming_counts`
- `caltool_series/an_event_that_ended_is_no_longer_upcoming`
- `caltool_series/no_series_is_an_empty_list`
- `caltool_series/one_series_and_an_empty_name`
- `caltool_text/non_ascii_names_pass_through_as_utf8`
- `caltool_text/a_short_name_stops_at_the_first_nul`
- `caltool_text/an_empty_name_is_an_empty_string`
- `caltool_text/a_brand_name_with_escapes_and_non_ascii_is_reported`
- `caltool_text/the_brand_filter_matches_non_ascii_names_byte_for_byte`
- `caltool_text/a_full_28_byte_brand_name_is_matched_whole`
- `caltool_time/unix_epoch`
- `caltool_time/leap_day_of_a_century_year`
- `caltool_time/last_second_of_a_leap_day_and_the_next_second`
- `caltool_time/last_second_of_a_year`
- `caltool_time/century_year_that_is_not_a_leap_year`
- `caltool_time/far_future_last_second_of_year_9999`
- `caltool_time/example_from_the_contract`
- `caltool_time/now_utc_uses_the_same_conversion`
- `caltool_time/times_before_1970_show_as_1970`
- `caltool_time/times_after_year_9999_show_as_the_last_second`
- `caltool_toolset/a_context_without_calendar_or_call_is_unavailable_for_every_tool`

### case (17)

- `caltool_args/arguments_that_are_not_an_object_are_a_tool_error`
- `caltool_args/the_table_has_one_tool_with_utc_in_its_description`
- `caltool_args/the_input_schema_is_a_json_object_with_the_two_properties`
- `caltool_find_args/arguments_that_are_not_an_object_are_refused`
- `caltool_find_args/sixty_two_nights_are_accepted_and_sixty_three_refused`
- `caltool_find_args/a_name_that_two_series_share_needs_the_id`
- `caltool_find/lines_follow_the_selector_order`
- `caltool_series/arguments_are_refused`
- `caltool_series/an_invalid_series_name_is_an_error`
- `caltool_text/quotes_backslashes_and_newlines_are_escaped`
- `caltool_text/a_full_name_without_a_terminator_is_read_whole`
- `caltool_text/a_full_name_followed_by_other_fields_does_not_leak_them`
- `caltool_text/invalid_utf8_in_the_slice_is_a_tool_error`
- `caltool_toolset/the_toolset_has_three_read_only_tools_in_order`
- `caltool_toolset/the_upcoming_row_describes_the_wave1_tool`
- `caltool_toolset/the_limits_in_the_descriptions_are_the_constants`
- `caltool_toolset/the_input_schemas_list_exactly_the_arguments`

### unreachable (11)

- `caltool_args/a_text_buffer_too_small_for_the_result_returns_false`
- `caltool_args/the_smallest_sufficient_buffer_works`
- `caltool_args/a_text_buffer_too_small_for_an_error_message_returns_false`
- `caltool_find_args/an_error_message_that_does_not_fit_returns_false`
- `caltool_find/a_text_too_small_for_the_result_returns_false`
- `caltool_series/a_text_too_small_returns_false`
- `caltool_toolset/bind_with_any_null_fails_and_leaves_the_context_alone`
- `caltool_toolset/bind_sets_the_calendar_slice_and_the_call`
- `caltool_toolset/the_toolset_upcoming_events_gives_the_wave1_text`
- `caltool_toolset/a_new_call_time_changes_upcoming_events_and_list_series`
- `caltool_toolset/a_null_text_or_error_flag_returns_false`

## Layout

`calcase_*.h` and `src/`: the case table and text, the bundle, the two sides, the seeds (`calcase_seed_*`), the golden writer, the coverage scan. `tests/`: the group
tests and kits. `coverage.py`: the by-name and by-string check of the module claims.
