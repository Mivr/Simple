#include "tools/parity/cases/labour/lbcase_cases.h"

#include <string.h>

#include "tools/parity/cases/labour/case_approve_after_the_month_started.h"
#include "tools/parity/cases/labour/case_approve_month_without_shifts.h"
#include "tools/parity/cases/labour/case_approve_refusal_example.h"
#include "tools/parity/cases/labour/case_approve_stages_rows.h"
#include "tools/parity/cases/labour/case_args_approve_export.h"
#include "tools/parity/cases/labour/case_args_coverage.h"
#include "tools/parity/cases/labour/case_args_report.h"
#include "tools/parity/cases/labour/case_args_set_contract_days.h"
#include "tools/parity/cases/labour/case_args_set_contract_order.h"
#include "tools/parity/cases/labour/case_args_set_contract_requires.h"
#include "tools/parity/cases/labour/case_args_set_role.h"
#include "tools/parity/cases/labour/case_args_shape_and_names.h"
#include "tools/parity/cases/labour/case_busy_next_page_starts_at_the_cut.h"
#include "tools/parity/cases/labour/case_busy_report_cut_at_the_budget.h"
#include "tools/parity/cases/labour/case_contract_change_keeps_given.h"
#include "tools/parity/cases/labour/case_contract_kind_without_hours.h"
#include "tools/parity/cases/labour/case_contract_overlap_first_shared_day.h"
#include "tools/parity/cases/labour/case_contract_person_cannot_change.h"
#include "tools/parity/cases/labour/case_contract_same_again_unchanged.h"
#include "tools/parity/cases/labour/case_coverage_default_range.h"
#include "tools/parity/cases/labour/case_coverage_night_without_receipts.h"
#include "tools/parity/cases/labour/case_example_approve.h"
#include "tools/parity/cases/labour/case_example_export_schedule.h"
#include "tools/parity/cases/labour/case_example_owner_record.h"
#include "tools/parity/cases/labour/case_example_set_contract.h"
#include "tools/parity/cases/labour/case_example_set_role_and_list.h"
#include "tools/parity/cases/labour/case_export_hours_declared_only.h"
#include "tools/parity/cases/labour/case_export_quotes_a_semicolon.h"
#include "tools/parity/cases/labour/case_export_without_approval.h"
#include "tools/parity/cases/labour/case_held_approval_after_the_month_started.h"
#include "tools/parity/cases/labour/case_held_approval_stages_rows.h"
#include "tools/parity/cases/labour/case_held_export_keeps_the_approved_rows.h"
#include "tools/parity/cases/labour/case_held_report_example.h"
#include "tools/parity/cases/labour/case_notes_unreachable.h"
#include "tools/parity/cases/labour/case_range_of_thirty_one_nights.h"
#include "tools/parity/cases/labour/case_report_default_month.h"
#include "tools/parity/cases/labour/case_report_period_not_ended.h"
#include "tools/parity/cases/labour/case_report_person_without_contract.h"
#include "tools/parity/cases/labour/case_report_range_with_to_month.h"
#include "tools/parity/cases/labour/case_report_unconfirmed_past_nights.h"
#include "tools/parity/cases/labour/case_report_whole_team.h"
#include "tools/parity/cases/labour/case_role_set_clear_stay.h"
#include "tools/parity/cases/labour/case_tools_and_initialize.h"

const lbcase_def lbcase_cases[] = {
    {"empty", LBCASE_EMPTY, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_notes_unreachable, &lbcase_case_notes_unreachable_len, NULL, "-empty"},
    {"empty", LBCASE_EMPTY, LBCASE_FROM_FILE, LBCASE_COMPARE_TOOLS_LIST,
     lbcase_case_tools_and_initialize, &lbcase_case_tools_and_initialize_len, NULL, "-lists"},
    {"sweep_empty", LBCASE_EMPTY, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.contracts", "-empty"},
    {"sweep_empty", LBCASE_EMPTY, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.set_contract", "-empty"},
    {"sweep_empty", LBCASE_EMPTY, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.set_role", "-empty"},
    {"sweep_empty", LBCASE_EMPTY, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.report", "-empty"},
    {"sweep_empty", LBCASE_EMPTY, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.coverage", "-empty"},
    {"sweep_empty", LBCASE_EMPTY, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.approve_schedule", "-empty"},
    {"sweep_empty", LBCASE_EMPTY, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.export", "-empty"},
    {"sweep_typical", LBCASE_TYPICAL, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.contracts", "-typical"},
    {"sweep_typical", LBCASE_TYPICAL, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.set_contract", "-typical"},
    {"sweep_typical", LBCASE_TYPICAL, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.set_role", "-typical"},
    {"sweep_typical", LBCASE_TYPICAL, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.report", "-typical"},
    {"sweep_typical", LBCASE_TYPICAL, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.coverage", "-typical"},
    {"sweep_typical", LBCASE_TYPICAL, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.approve_schedule", "-typical"},
    {"sweep_typical", LBCASE_TYPICAL, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.export", "-typical"},
    {"sweep_scene", LBCASE_SCENE, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.contracts", "-scene"},
    {"sweep_scene", LBCASE_SCENE, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.set_contract", "-scene"},
    {"sweep_scene", LBCASE_SCENE, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.set_role", "-scene"},
    {"sweep_scene", LBCASE_SCENE, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.report", "-scene"},
    {"sweep_scene", LBCASE_SCENE, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.coverage", "-scene"},
    {"sweep_scene", LBCASE_SCENE, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.approve_schedule", "-scene"},
    {"sweep_scene", LBCASE_SCENE, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.export", "-scene"},
    {"scene_args", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_args_shape_and_names, &lbcase_case_args_shape_and_names_len, NULL, "-scene"},
    {"scene_args", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_args_set_contract_order, &lbcase_case_args_set_contract_order_len, NULL, "-scene"},
    {"scene_args", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_args_set_contract_days, &lbcase_case_args_set_contract_days_len, NULL, "-scene"},
    {"scene_args", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_args_set_contract_requires, &lbcase_case_args_set_contract_requires_len, NULL, "-scene"},
    {"scene_args", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_args_set_role, &lbcase_case_args_set_role_len, NULL, "-scene"},
    {"scene_args", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_args_report, &lbcase_case_args_report_len, NULL, "-scene"},
    {"scene_args", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_args_coverage, &lbcase_case_args_coverage_len, NULL, "-scene"},
    {"scene_args", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_args_approve_export, &lbcase_case_args_approve_export_len, NULL, "-scene"},
    {"scene_args", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_range_of_thirty_one_nights, &lbcase_case_range_of_thirty_one_nights_len, NULL, "-scene"},
    {"scene_contract", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_contract_change_keeps_given, &lbcase_case_contract_change_keeps_given_len, NULL, "-scene"},
    {"scene_contract", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_contract_same_again_unchanged, &lbcase_case_contract_same_again_unchanged_len, NULL, "-scene"},
    {"scene_contract", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_contract_person_cannot_change, &lbcase_case_contract_person_cannot_change_len, NULL, "-scene"},
    {"scene_contract", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_contract_overlap_first_shared_day, &lbcase_case_contract_overlap_first_shared_day_len, NULL, "-scene"},
    {"scene_contract", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_contract_kind_without_hours, &lbcase_case_contract_kind_without_hours_len, NULL, "-scene"},
    {"scene_contract", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_role_set_clear_stay, &lbcase_case_role_set_clear_stay_len, NULL, "-scene"},
    {"scene_examples", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_example_owner_record, &lbcase_case_example_owner_record_len, NULL, "-scene"},
    {"scene_examples", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_example_set_contract, &lbcase_case_example_set_contract_len, NULL, "-scene"},
    {"scene_examples", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_example_set_role_and_list, &lbcase_case_example_set_role_and_list_len, NULL, "-scene"},
    {"scene_examples", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_example_approve, &lbcase_case_example_approve_len, NULL, "-scene"},
    {"scene_examples", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_approve_refusal_example, &lbcase_case_approve_refusal_example_len, NULL, "-scene"},
    {"scene_examples", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_example_export_schedule, &lbcase_case_example_export_schedule_len, NULL, "-scene"},
    {"scene_schedule", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_approve_stages_rows, &lbcase_case_approve_stages_rows_len, NULL, "-scene"},
    {"scene_schedule", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_approve_after_the_month_started, &lbcase_case_approve_after_the_month_started_len, NULL, "-scene"},
    {"scene_schedule", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_approve_month_without_shifts, &lbcase_case_approve_month_without_shifts_len, NULL, "-scene"},
    {"scene_schedule", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_export_without_approval, &lbcase_case_export_without_approval_len, NULL, "-scene"},
    {"scene_schedule", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_export_hours_declared_only, &lbcase_case_export_hours_declared_only_len, NULL, "-scene"},
    {"scene_schedule", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_export_quotes_a_semicolon, &lbcase_case_export_quotes_a_semicolon_len, NULL, "-scene"},
    {"scene_report", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_report_whole_team, &lbcase_case_report_whole_team_len, NULL, "-scene"},
    {"scene_report", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_report_person_without_contract, &lbcase_case_report_person_without_contract_len, NULL, "-scene"},
    {"scene_report", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_report_range_with_to_month, &lbcase_case_report_range_with_to_month_len, NULL, "-scene"},
    {"scene_report", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_report_default_month, &lbcase_case_report_default_month_len, NULL, "-scene"},
    {"scene_report", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_report_unconfirmed_past_nights, &lbcase_case_report_unconfirmed_past_nights_len, NULL, "-scene"},
    {"scene_report", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_report_period_not_ended, &lbcase_case_report_period_not_ended_len, NULL, "-scene"},
    {"scene_coverage", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_coverage_night_without_receipts, &lbcase_case_coverage_night_without_receipts_len, NULL, "-scene"},
    {"scene_coverage", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_coverage_default_range, &lbcase_case_coverage_default_range_len, NULL, "-scene"},
    {"busy", LBCASE_BUSY, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_busy_report_cut_at_the_budget, &lbcase_case_busy_report_cut_at_the_budget_len, NULL, "-busy"},
    {"busy", LBCASE_BUSY, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_busy_next_page_starts_at_the_cut, &lbcase_case_busy_next_page_starts_at_the_cut_len, NULL, "-busy"},
    {"held", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_held_approval_stages_rows, &lbcase_case_held_approval_stages_rows_len, NULL, "-scene"},
    {"held", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_held_approval_after_the_month_started, &lbcase_case_held_approval_after_the_month_started_len, NULL, "-scene"},
    {"held", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_held_export_keeps_the_approved_rows, &lbcase_case_held_export_keeps_the_approved_rows_len, NULL, "-scene"},
    {"held", LBCASE_SCENE, LBCASE_FROM_FILE, LBCASE_COMPARE_STEPS,
     lbcase_case_held_report_example, &lbcase_case_held_report_example_len, NULL, "-scene"},
    {"sweep_full_a", LBCASE_FULL, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.contracts", "-full"},
    {"sweep_full_a", LBCASE_FULL, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.set_contract", "-full"},
    {"sweep_full_b", LBCASE_FULL, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.set_role", "-full"},
    {"sweep_full_b", LBCASE_FULL, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.report", "-full"},
    {"sweep_full_c", LBCASE_FULL, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.coverage", "-full"},
    {"sweep_full_c", LBCASE_FULL, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.approve_schedule", "-full"},
    {"sweep_full_d", LBCASE_FULL, LBCASE_FROM_SWEEP, LBCASE_COMPARE_STEPS,
     NULL, NULL, "labour.export", "-full"},
};

const size_t lbcase_case_count = sizeof lbcase_cases / sizeof lbcase_cases[0];

static const char *const group_names[] = {
    "empty",
    "sweep_empty",
    "sweep_typical",
    "sweep_scene",
    "scene_args",
    "scene_contract",
    "scene_examples",
    "scene_schedule",
    "scene_report",
    "scene_coverage",
    "busy",
    "held",
    "sweep_full_a",
    "sweep_full_b",
    "sweep_full_c",
    "sweep_full_d",
};

bool lbcase_has_group(const char *group) {
    for (size_t index = 0; index < sizeof group_names / sizeof group_names[0]; index++) {
        if (strcmp(group_names[index], group) == 0) {
            return true;
        }
    }
    return false;
}
