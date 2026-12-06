#include "tools/parity/cases/shifts/shcase_cases.h"

#include <string.h>

#include "tools/parity/cases/shifts/case_add_and_remove_one_event.h"
#include "tools/parity/cases/shifts/case_add_by_hand.h"
#include "tools/parity/cases/shifts/case_add_takes_default_times.h"
#include "tools/parity/cases/shifts/case_args_default_set_arguments.h"
#include "tools/parity/cases/shifts/case_args_event_arguments.h"
#include "tools/parity/cases/shifts/case_args_position_arguments.h"
#include "tools/parity/cases/shifts/case_args_ranges_and_combinations.h"
#include "tools/parity/cases/shifts/case_args_shape_and_names.h"
#include "tools/parity/cases/shifts/case_args_shift_arguments.h"
#include "tools/parity/cases/shifts/case_args_unassign_and_default_slots.h"
#include "tools/parity/cases/shifts/case_assign_again_unchanged.h"
#include "tools/parity/cases/shifts/case_assign_first_open_shift.h"
#include "tools/parity/cases/shifts/case_assign_held_slot_refused.h"
#include "tools/parity/cases/shifts/case_assign_names_the_shift.h"
#include "tools/parity/cases/shifts/case_assign_orphan_refusal.h"
#include "tools/parity/cases/shifts/case_assign_overlap_reported.h"
#include "tools/parity/cases/shifts/case_assign_state_refusals.h"
#include "tools/parity/cases/shifts/case_assign_times_pay_note.h"
#include "tools/parity/cases/shifts/case_assign_twice_refused.h"
#include "tools/parity/cases/shifts/case_assign_unknown_person.h"
#include "tools/parity/cases/shifts/case_budget_offset_past_the_end.h"
#include "tools/parity/cases/shifts/case_defaults_clear.h"
#include "tools/parity/cases/shifts/case_defaults_leaving_person_kept.h"
#include "tools/parity/cases/shifts/case_defaults_listed_by_series_event_date.h"
#include "tools/parity/cases/shifts/case_defaults_same_set_unchanged.h"
#include "tools/parity/cases/shifts/case_defaults_staged_then_committed.h"
#include "tools/parity/cases/shifts/case_defaults_ten_lines.h"
#include "tools/parity/cases/shifts/case_defaults_unknown_series.h"
#include "tools/parity/cases/shifts/case_freeze_cancelled_header.h"
#include "tools/parity/cases/shifts/case_freeze_keeps_started_event.h"
#include "tools/parity/cases/shifts/case_freeze_new_pay_planned_only.h"
#include "tools/parity/cases/shifts/case_freeze_who_worked_filled_in.h"
#include "tools/parity/cases/shifts/case_gone_started_event_stays.h"
#include "tools/parity/cases/shifts/case_list_plans_the_week.h"
#include "tools/parity/cases/shifts/case_notes_unreachable.h"
#include "tools/parity/cases/shifts/case_orphan_keeps_its_people.h"
#include "tools/parity/cases/shifts/case_person_gone_events_come_last.h"
#include "tools/parity/cases/shifts/case_person_list_by_person.h"
#include "tools/parity/cases/shifts/case_person_my_shifts_each_caller.h"
#include "tools/parity/cases/shifts/case_person_no_person.h"
#include "tools/parity/cases/shifts/case_person_past_shifts.h"
#include "tools/parity/cases/shifts/case_position_by_id.h"
#include "tools/parity/cases/shifts/case_position_known_name.h"
#include "tools/parity/cases/shifts/case_position_new_name_adds.h"
#include "tools/parity/cases/shifts/case_position_thirty_third.h"
#include "tools/parity/cases/shifts/case_positions_listed_by_id.h"
#include "tools/parity/cases/shifts/case_positions_none_yet.h"
#include "tools/parity/cases/shifts/case_remove_a_taken_shift.h"
#include "tools/parity/cases/shifts/case_repeat_another_position_full.h"
#include "tools/parity/cases/shifts/case_repeat_another_position_open.h"
#include "tools/parity/cases/shifts/case_repeat_first_open_again.h"
#include "tools/parity/cases/shifts/case_repeat_held_slot_wins.h"
#include "tools/parity/cases/shifts/case_repeat_no_open_shift_told.h"
#include "tools/parity/cases/shifts/case_repeat_on_the_only_shift.h"
#include "tools/parity/cases/shifts/case_repeat_unassign_add_remove.h"
#include "tools/parity/cases/shifts/case_sixteen_shifts_to_an_event.h"
#include "tools/parity/cases/shifts/case_time_autumn_change.h"
#include "tools/parity/cases/shifts/case_time_evening_and_morning.h"
#include "tools/parity/cases/shifts/case_time_more_than_a_day.h"
#include "tools/parity/cases/shifts/case_time_spring_change.h"
#include "tools/parity/cases/shifts/case_tools_and_initialize.h"
#include "tools/parity/cases/shifts/case_unassign_by_person_or_shift.h"

const shcase_def shcase_cases[] = {
    {"empty", SHCASE_EMPTY, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_notes_unreachable, &shcase_case_notes_unreachable_len, NULL, "-empty"},
    {"empty", SHCASE_EMPTY, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_positions_none_yet, &shcase_case_positions_none_yet_len, NULL, "-empty"},
    {"empty", SHCASE_EMPTY, SHCASE_FROM_FILE, SHCASE_COMPARE_TOOLS_LIST,
     shcase_case_tools_and_initialize, &shcase_case_tools_and_initialize_len, NULL, "-lists"},
    {"sweep_empty", SHCASE_EMPTY, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.list", "-empty"},
    {"sweep_empty", SHCASE_EMPTY, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.mine", "-empty"},
    {"sweep_empty", SHCASE_EMPTY, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.assign", "-empty"},
    {"sweep_empty", SHCASE_EMPTY, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.unassign", "-empty"},
    {"sweep_empty", SHCASE_EMPTY, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.add", "-empty"},
    {"sweep_empty", SHCASE_EMPTY, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.remove", "-empty"},
    {"sweep_empty", SHCASE_EMPTY, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.list_defaults", "-empty"},
    {"sweep_empty", SHCASE_EMPTY, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.set_defaults", "-empty"},
    {"sweep_empty", SHCASE_EMPTY, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.list_positions", "-empty"},
    {"sweep_empty", SHCASE_EMPTY, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.set_position", "-empty"},
    {"sweep_typical", SHCASE_TYPICAL, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.list", "-typical"},
    {"sweep_typical", SHCASE_TYPICAL, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.mine", "-typical"},
    {"sweep_typical", SHCASE_TYPICAL, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.assign", "-typical"},
    {"sweep_typical", SHCASE_TYPICAL, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.unassign", "-typical"},
    {"sweep_typical", SHCASE_TYPICAL, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.add", "-typical"},
    {"sweep_typical", SHCASE_TYPICAL, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.remove", "-typical"},
    {"sweep_typical", SHCASE_TYPICAL, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.list_defaults", "-typical"},
    {"sweep_typical", SHCASE_TYPICAL, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.set_defaults", "-typical"},
    {"sweep_typical", SHCASE_TYPICAL, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.list_positions", "-typical"},
    {"sweep_typical", SHCASE_TYPICAL, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.set_position", "-typical"},
    {"sweep_scene", SHCASE_SCENE, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.list", "-scene"},
    {"sweep_scene", SHCASE_SCENE, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.mine", "-scene"},
    {"sweep_scene", SHCASE_SCENE, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.assign", "-scene"},
    {"sweep_scene", SHCASE_SCENE, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.unassign", "-scene"},
    {"sweep_scene", SHCASE_SCENE, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.add", "-scene"},
    {"sweep_scene", SHCASE_SCENE, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.remove", "-scene"},
    {"sweep_scene", SHCASE_SCENE, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.list_defaults", "-scene"},
    {"sweep_scene", SHCASE_SCENE, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.set_defaults", "-scene"},
    {"sweep_scene", SHCASE_SCENE, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.list_positions", "-scene"},
    {"sweep_scene", SHCASE_SCENE, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.set_position", "-scene"},
    {"scene_add", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_add_and_remove_one_event, &shcase_case_add_and_remove_one_event_len, NULL, "-scene"},
    {"scene_add", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_add_by_hand, &shcase_case_add_by_hand_len, NULL, "-scene"},
    {"scene_add", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_add_takes_default_times, &shcase_case_add_takes_default_times_len, NULL, "-scene"},
    {"scene_add", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_remove_a_taken_shift, &shcase_case_remove_a_taken_shift_len, NULL, "-scene"},
    {"scene_add", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_sixteen_shifts_to_an_event, &shcase_case_sixteen_shifts_to_an_event_len, NULL, "-scene"},
    {"scene_assign", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_assign_again_unchanged, &shcase_case_assign_again_unchanged_len, NULL, "-scene"},
    {"scene_assign", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_assign_first_open_shift, &shcase_case_assign_first_open_shift_len, NULL, "-scene"},
    {"scene_assign", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_assign_held_slot_refused, &shcase_case_assign_held_slot_refused_len, NULL, "-scene"},
    {"scene_assign", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_assign_names_the_shift, &shcase_case_assign_names_the_shift_len, NULL, "-scene"},
    {"scene_assign", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_assign_overlap_reported, &shcase_case_assign_overlap_reported_len, NULL, "-scene"},
    {"scene_assign", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_assign_state_refusals, &shcase_case_assign_state_refusals_len, NULL, "-scene"},
    {"scene_assign", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_assign_times_pay_note, &shcase_case_assign_times_pay_note_len, NULL, "-scene"},
    {"scene_assign", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_assign_twice_refused, &shcase_case_assign_twice_refused_len, NULL, "-scene"},
    {"scene_assign", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_assign_unknown_person, &shcase_case_assign_unknown_person_len, NULL, "-scene"},
    {"scene_assign", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_unassign_by_person_or_shift, &shcase_case_unassign_by_person_or_shift_len, NULL, "-scene"},
    {"scene_repeat", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_repeat_another_position_full, &shcase_case_repeat_another_position_full_len, NULL, "-scene"},
    {"scene_repeat", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_repeat_another_position_open, &shcase_case_repeat_another_position_open_len, NULL, "-scene"},
    {"scene_repeat", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_repeat_first_open_again, &shcase_case_repeat_first_open_again_len, NULL, "-scene"},
    {"scene_repeat", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_repeat_held_slot_wins, &shcase_case_repeat_held_slot_wins_len, NULL, "-scene"},
    {"scene_repeat", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_repeat_no_open_shift_told, &shcase_case_repeat_no_open_shift_told_len, NULL, "-scene"},
    {"scene_repeat", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_repeat_on_the_only_shift, &shcase_case_repeat_on_the_only_shift_len, NULL, "-scene"},
    {"scene_repeat", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_repeat_unassign_add_remove, &shcase_case_repeat_unassign_add_remove_len, NULL, "-scene"},
    {"scene_defaults", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_defaults_clear, &shcase_case_defaults_clear_len, NULL, "-scene"},
    {"scene_defaults", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_defaults_leaving_person_kept, &shcase_case_defaults_leaving_person_kept_len, NULL, "-scene"},
    {"scene_defaults", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_defaults_listed_by_series_event_date, &shcase_case_defaults_listed_by_series_event_date_len, NULL, "-scene"},
    {"scene_defaults", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_defaults_same_set_unchanged, &shcase_case_defaults_same_set_unchanged_len, NULL, "-scene"},
    {"scene_defaults", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_defaults_staged_then_committed, &shcase_case_defaults_staged_then_committed_len, NULL, "-scene"},
    {"scene_defaults", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_defaults_ten_lines, &shcase_case_defaults_ten_lines_len, NULL, "-scene"},
    {"scene_defaults", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_defaults_unknown_series, &shcase_case_defaults_unknown_series_len, NULL, "-scene"},
    {"scene_defaults", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_freeze_cancelled_header, &shcase_case_freeze_cancelled_header_len, NULL, "-scene"},
    {"scene_defaults", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_freeze_keeps_started_event, &shcase_case_freeze_keeps_started_event_len, NULL, "-scene"},
    {"scene_defaults", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_freeze_new_pay_planned_only, &shcase_case_freeze_new_pay_planned_only_len, NULL, "-scene"},
    {"scene_defaults", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_freeze_who_worked_filled_in, &shcase_case_freeze_who_worked_filled_in_len, NULL, "-scene"},
    {"scene_views", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_budget_offset_past_the_end, &shcase_case_budget_offset_past_the_end_len, NULL, "-scene"},
    {"scene_views", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_list_plans_the_week, &shcase_case_list_plans_the_week_len, NULL, "-scene"},
    {"scene_views", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_person_list_by_person, &shcase_case_person_list_by_person_len, NULL, "-scene"},
    {"scene_views", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_person_my_shifts_each_caller, &shcase_case_person_my_shifts_each_caller_len, NULL, "-scene"},
    {"scene_views", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_person_no_person, &shcase_case_person_no_person_len, NULL, "-scene"},
    {"scene_views", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_person_past_shifts, &shcase_case_person_past_shifts_len, NULL, "-scene"},
    {"scene_setup", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_position_by_id, &shcase_case_position_by_id_len, NULL, "-scene"},
    {"scene_setup", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_position_known_name, &shcase_case_position_known_name_len, NULL, "-scene"},
    {"scene_setup", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_position_new_name_adds, &shcase_case_position_new_name_adds_len, NULL, "-scene"},
    {"scene_setup", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_position_thirty_third, &shcase_case_position_thirty_third_len, NULL, "-scene"},
    {"scene_setup", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_positions_listed_by_id, &shcase_case_positions_listed_by_id_len, NULL, "-scene"},
    {"scene_setup", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_time_autumn_change, &shcase_case_time_autumn_change_len, NULL, "-scene"},
    {"scene_setup", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_time_evening_and_morning, &shcase_case_time_evening_and_morning_len, NULL, "-scene"},
    {"scene_setup", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_time_more_than_a_day, &shcase_case_time_more_than_a_day_len, NULL, "-scene"},
    {"scene_setup", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_time_spring_change, &shcase_case_time_spring_change_len, NULL, "-scene"},
    {"scene_args", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_args_default_set_arguments, &shcase_case_args_default_set_arguments_len, NULL, "-scene"},
    {"scene_args", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_args_event_arguments, &shcase_case_args_event_arguments_len, NULL, "-scene"},
    {"scene_args", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_args_position_arguments, &shcase_case_args_position_arguments_len, NULL, "-scene"},
    {"scene_args", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_args_ranges_and_combinations, &shcase_case_args_ranges_and_combinations_len, NULL, "-scene"},
    {"scene_args", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_args_shape_and_names, &shcase_case_args_shape_and_names_len, NULL, "-scene"},
    {"scene_args", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_args_shift_arguments, &shcase_case_args_shift_arguments_len, NULL, "-scene"},
    {"scene_args", SHCASE_SCENE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_args_unassign_and_default_slots, &shcase_case_args_unassign_and_default_slots_len, NULL, "-scene"},
    {"sweep_full_a", SHCASE_FULL, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.list", "-full"},
    {"sweep_full_a", SHCASE_FULL, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.mine", "-full"},
    {"sweep_full_b", SHCASE_FULL, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.assign", "-full"},
    {"sweep_full_b", SHCASE_FULL, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.unassign", "-full"},
    {"sweep_full_c", SHCASE_FULL, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.add", "-full"},
    {"sweep_full_c", SHCASE_FULL, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.remove", "-full"},
    {"sweep_full_d", SHCASE_FULL, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.list_defaults", "-full"},
    {"sweep_full_d", SHCASE_FULL, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.set_defaults", "-full"},
    {"sweep_full_e", SHCASE_FULL, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.list_positions", "-full"},
    {"sweep_full_e", SHCASE_FULL, SHCASE_FROM_SWEEP, SHCASE_COMPARE_STEPS,
     NULL, NULL, "shifts.set_position", "-full"},
    {"orphan", SHCASE_ORPHAN, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_assign_orphan_refusal, &shcase_case_assign_orphan_refusal_len, NULL, "-orphan"},
    {"orphan", SHCASE_ORPHAN, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_orphan_keeps_its_people, &shcase_case_orphan_keeps_its_people_len, NULL, "-orphan"},
    {"orphan", SHCASE_ORPHAN, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_person_gone_events_come_last, &shcase_case_person_gone_events_come_last_len, NULL, "-orphan"},
    {"orphan", SHCASE_GONE, SHCASE_FROM_FILE, SHCASE_COMPARE_STEPS,
     shcase_case_gone_started_event_stays, &shcase_case_gone_started_event_stays_len, NULL, "-gone"},
};

const size_t shcase_case_count = sizeof shcase_cases / sizeof shcase_cases[0];

static const char *const group_names[] = {
    "empty",
    "sweep_empty",
    "sweep_typical",
    "sweep_scene",
    "scene_add",
    "scene_assign",
    "scene_repeat",
    "scene_defaults",
    "scene_views",
    "scene_setup",
    "scene_args",
    "sweep_full_a",
    "sweep_full_b",
    "sweep_full_c",
    "sweep_full_d",
    "sweep_full_e",
    "orphan",
};

bool shcase_has_group(const char *group) {
    for (size_t index = 0; index < sizeof group_names / sizeof group_names[0]; index++) {
        if (strcmp(group_names[index], group) == 0) {
            return true;
        }
    }
    return false;
}
