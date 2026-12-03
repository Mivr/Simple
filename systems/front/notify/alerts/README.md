# notify.alerts

The domain module of the `notify` subsystem of the `front` system (`plan/wave5/port.md` sections 4.1, 4.5 and 11.3, task
T631a). It owns the notification list: it answers every `notify.raise` of the other systems in its own step with
`notify.opened` or `notify.rejected` (shape C, the receiving side: it keeps no conversation and forwards nothing), and
it decides the typed `notify.mark_done` of the `notify` tools. It replaces the reactor and the two slices of
`systems/club/notify/alerts`. The catalog is `systems/front/notify/catalog` (T630a); the tool and view modules are
T631b and T631c, which read the selector `notify.list` through the functions of `alerts.h`.

| Part | Content |
|---|---|
| module name | `notify.alerts`; descriptor `alerts_module` (`src/alerts_glue.c`) |
| handles | `notify.raise` (external, routed in), `notify.mark_done` (internal, from `notify_ask`) |
| emits | `notify.opened`, `notify.rejected` for a raise; `notify.done`, `notify.refused`, `notify.answered` for a mark-done |
| folds | `notify.opened`, `notify.done`, `notify.rejected`, `notify.refused` into the selector `notify.list` (rulings AE1, AD1: only its own records) |
| selector | `notify.list` (`alerts_list`, 335,896 bytes): 2,048 records of 96 bytes, an index of 4,096 slots, a note pool of 131,072 bytes, six counters |
| reads | `notify.list` |
| state | `alerts_state` (the list alone); no scratch, no slots, no tick |

The module is pure: no writable data, no I/O, no allocation, no recursion. Time is `head->time_us` in whole seconds (an
unknown time is 0), as `resv` stores it.

## Limits

| What | Constant | Value |
|---|---|---|
| notifications, ever | `NOTIFY_CAP` | 2,048 (nothing is evicted; done ones count) |
| index slots (FNV-1a over kind and subject, open addressing, wrap-around) | `ALERTS_INDEX_SLOTS` | 4,096 |
| title | `NOTIFY_TITLE_MAX` | 32 bytes of well-formed UTF-8, no byte below 0x20, no 0x7F |
| note | `NOTIFY_NOTE_MAX` | 160 bytes |
| note pool, all notes together | `ALERTS_NOTE_POOL` | 131,072 bytes |

## Raise (`notify.raise`, answered in its step, ruling BC1)

| Order | Condition | Answer |
|---|---|---|
| 1 | `kind` outside 0x0601 to 0x1005, or no `notify.list` view | nothing (no valid `notify.rejected` can name the kind; no raiser can have emitted it) |
| 2 | `kind` not one of the twelve (`NOTIFY_KIND_*`), `night` negative, subject all zero, title not 1 to 32 bytes of printable UTF-8, tail not equal to `title_bytes` | `notify.rejected` reason 1, `notification` 0 |
| 3 | the (kind, subject) pair is listed, open or done | `notify.opened` again, built from the listed record (ruling BC1, T630a note: "with the existing notification"); nothing is added |
| 4 | 2,048 listed (a stored count above counts as full) | `notify.rejected` reason 9 |
| 5 | else | `notify.opened` with the raise's fields and title |

The raiser's `notify.opened` and `notify.rejected` folds end its pending mark (D13); `rejected` leaves the pair unraised
so its next watch raises again.

## Mark done (`notify.mark_done`)

A request whose `call` is outside its catalog ranges is dropped without an answer (ruling AF2). Every other request ends
in exactly one `notify.answered`, emitted last. The first failing check wins.

| Check | Result |
|---|---|
| notification 0 or above 2,048, person (`call.ticket.person`) 0, note above 160 bytes, tail not equal to `note_bytes` | `notify.refused` and `answered` REFUSED, reason 1 |
| notification above the count, or a record that is neither open nor done | refused, reason 2 |
| the record is done | `answered` UNCHANGED (no fact; the note is not saved) |
| note longer than the room left in the pool | refused, reason 3 |
| else | `notify.done` (person, note as its tail), then `answered` CHANGED |

`notify.answered` carries `notification` (0 when above 2,048), the outcome and reason, `note_given` (a note was sent).
`show`, `from_day`, `to_day` and `offset` are the read requests' fields and stay 0.

## Folds (all idempotent, all checked as stored values, ruling T1)

- `opened`: ignored (`n_ignored`) unless fewer than 2,048 are listed, the tail equals `title_bytes`, the fields pass the
  same check as a raise (kind among the twelve, night not negative, subject not zero, printable title) and the pair is
  not listed. Otherwise it becomes record `n_records + 1`, indexed, open; the raised time is the head time in seconds.
- `done`: ignored unless the record exists and is open. It marks the record done by `person` at the head time, lowers
  `n_open` (never below 0) and copies the note into the pool when it fits (a note that does not fit is ignored and
  counted, the record stays done without it).
- `rejected` counts `n_rejected`, `refused` counts `n_refused`; every counter saturates.

## Selectors for the view (T631c)

`alerts_get`, `alerts_title`, `alerts_note`, `alerts_count`, `alerts_open_count`, `alerts_free`, `alerts_note_room`,
`alerts_raised`, `alerts_list_page` (newest first, filter by state and local day with `ALERTS_UTC_OFFSET_S` 7,200, the
old `CLUB_UTC_OFFSET_S`), `alerts_kind_known`, `alerts_kind_words`, `alerts_subject_words`. Each checks its index and
bounds before use.

## Decisions where the design was silent

- A raise whose kind is inside the catalog range but not one of the twelve is rejected (reason 1); a kind outside the range
  is dropped, because `notify.rejected.kind` is bounded to the range and an answer would be a refused step.
- The answer to an already raised pair is built from the listed record (its title, night, amount); if the record was
  stored with a bad title, night or kind (a preset, never a fold), the answer is built from the raise.
- The folds ignore what the handlers would refuse, so the handler and the fold share one check (D49). An old record
  (`notify.opened` of the old layout) converted by T635a passes it because the old reactor held the same rules.
- A mark-done of an unknown time still marks the record, with `done_utc` 0 (D11); the old check "time not positive" has
  no meaning once the time is the head's.
- `put_note` and `note_set` are gone with the catalog (the note is the tail of `mark_done` and `done`), so the old
  part-order cases have no counterpart.

## Ported cases (D24)

Every old test file of `systems/club/notify/alerts/tests` and where its cases went. A name kept means the case is a test
of the same name here.

| Old file | Here |
|---|---|
| `alerts_layout_test` | `the_record_has_the_contract_layout`, `the_list_and_the_filter_have_the_contract_sizes` (renamed, new layout), `the_module_wires_*` becomes `the_descriptor_names_what_it_handles_reads_and_folds`; the payload layouts and the type table are the catalog's tests (T630a) |
| `alerts_kinds_test` | `each_kind_has_its_words_and_subject_words`, `an_unknown_kind_has_no_words`, `the_title_rules_of_a_raise` (and `a_title_with_a_control_or_a_malformed_byte_is_rejected`), `a_negative_or_zero_amount_is_a_valid_raise` (was `a_valid_raise_passes_also_with_a_negative_or_zero_amount`), `a_raise_is_rejected_for_each_field_rule` (was `a_raise_is_refused_for_each_field_rule`). Gone: `each_reserved_byte_of_a_raise_must_be_zero` (no reserved bytes, the layout check owns them), `raise_make_*` (3 cases: `notify_raise_make` is the raiser's emit, a title cut is its concern; a title over 32 bytes never reaches the handler, `a_title_past_32_bytes_never_reaches_the_handler`) |
| `alerts_raise_test` | `the_first_raise_emits_opened_with_the_raise_fields`, `the_fold_opens_the_first_raise_as_id_one`, `the_same_subject_with_another_kind_opens_a_new_one`, `two_raises_in_two_steps_are_folded_as_ids_one_and_two`; changed: see below. Gone: `the_reactor_ignores_null_arguments_and_foreign_types` (no reactor function) |
| `alerts_done_test` | `an_id_above_the_count_is_refused_unknown`, `the_first_failure_wins`, `bad_fields_are_refused_bad_field`, `a_note_of_exactly_the_room_left_is_accepted_and_one_more_refused`, `a_done_record_is_unchanged_before_the_room_is_checked`; changed: see below. Gone: `each_reserved_byte_of_mark_done_must_be_zero`, `an_unreadable_command_is_refused_with_id_zero` (the layout check owns both) |
| `alerts_note_test` | `a_160_byte_cyrillic_note_arrives_whole`, `a_note_is_stored_whole_with_the_done` (was `parts_in_order_complete_the_note`). Gone with `put_note`: the part, order, length and "not done" cases (8) |
| `alerts_fold_test` | `opened_numbers_records_in_log_order`, `a_duplicated_opened_is_ignored_by_the_index`, `done_marks_the_record_and_lowers_the_open_count`, `done_for_no_record_is_ignored`, `done_with_a_note_reserves_pool_bytes_in_order`; renamed: `an_opened_with_a_bad_field_is_ignored`, `rejected_and_refused_are_counted_and_nothing_else_changes`, `a_note_that_cannot_be_kept_leaves_the_done_without_it`. Gone: the note part folds (3) |
| `alerts_index_test` | all four, same names |
| `alerts_capacity_test` | `the_last_free_record_opens_as_id_2048`, `an_opened_fact_beyond_the_cap_is_ignored`, `done_records_still_count_against_the_cap`; changed: `a_raise_on_a_full_list_is_rejected_and_changes_nothing` and `cap_2048` |
| `alerts_list_test` | all seven, same names (the page is `alerts_list_page`) |
| `alerts_replay_test` | `refold_gives_the_same_state` (replaying every fact), `replaying_the_log_twice_keeps_the_list` |
| `alerts_close_labour_kinds_test` | `each_kind_has_its_words_and_subject_words` (all twelve), `each_kind_value_is_its_subsystem_base_plus_a_number`, `each_kind_is_raised_with_its_fields_and_the_next_id`, `another_month_or_kind_is_a_new_notification`, `the_list_shows_each_kind_newest_first_with_its_words_and_title`, `each_longest_title_fits_and_is_kept_whole`; changed: `a_repeated_kind_and_subject_is_answered_again_open_or_done`. Gone: `a_raise_carries_the_subsystem_byte_of_its_kind` (no subsystem byte) |
| `alerts_old_log_test` | `a_stored_log_replays_into_the_list_the_live_run_builds`, `stored_records_keep_their_ids_words_and_titles`, `after_a_stored_log_new_kinds_get_next_ids_old_pairs_stay` (the old byte layout is T635a's) |
| `alerts_hub_test` | `the_module_opens_on_the_bench_alone`, `marking_id_two_done_marks_the_second_pair` as `the_fold_marks_the_record_done_by_the_person_at_the_head_time`, `two_raises_in_one_log_get_consecutive_ids`. The two raiser-on-a-tick cases belong to the cross-system cases (T636a) |

### Changed expectations (old, new, why)

| Old test | Old | New | Why |
|---|---|---|---|
| `a_second_raise_of_the_same_pair_emits_nothing_open_or_done` | nothing | `notify.opened` again, nothing added (`a_second_raise_of_the_same_pair_answers_opened_again`, `same_kind_and_subject_opens_once`) | ruling BC1: every raise is answered |
| `an_invalid_raise_emits_nothing` | nothing | `notify.rejected` reason 1 (`a_raise_is_rejected_for_each_field_rule`) | ruling BC1 |
| `a_raise_on_a_full_list_emits_nothing` | nothing | `notify.rejected` reason 9 (`cap_2048`) | ruling BC1 |
| `a_repeated_kind_and_subject_is_dropped_open_or_done` | nothing | `notify.opened` again | ruling BC1 |
| `marking_a_done_notification_again_emits_nothing` | nothing | `notify.answered` UNCHANGED | D8: every request ends with `answered` |
| `bad_fields_are_refused_bad_field` | also `done_utc` 0 or negative | those two are gone | the time is the head's (D11) |
| `a_valid_mark_done_emits_done_with_the_command_payload` | `done` equals the command | `done` carries the person of the ticket and the note | the command carries a call, not a person and time |

## Files

| File | Content |
|---|---|
| `alerts.h` | the list types, constants, the descriptor, the selector functions |
| `src/alerts_glue.h`, `src/alerts_glue.c` | the glue of runtime 5.2: thunks, emit rows, descriptor, emit helpers |
| `src/alerts_raise.c`, `src/alerts_mark.c` | the two handlers |
| `src/alerts_fold.c` | the four folds |
| `src/alerts_answer.c` | the records the handlers emit |
| `src/alerts_index.c`, `src/alerts_select.c`, `src/alerts_text.c` | the index, the selectors, the kind table and the field rules |
| `tests/alerts_bench.*` | the bench on the kit, with a refusing instance (`:bench`); `alerts_direct.*` runs a handler on a hand-made view, for tails the layout check never lets through |
| `tests/alerts_model.*`, `tests/alerts_fuzz.c` | the model in standard C and the fuzz target |
| `tests/alerts_*_test.c` | raise, reject, mark, fold, index, capacity, list, replay, kinds, module, stored and direct cases |
