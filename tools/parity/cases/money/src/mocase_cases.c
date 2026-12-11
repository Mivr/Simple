#include "tools/parity/cases/money/mocase_cases.h"

#include <string.h>

#include "tools/parity/cases/money/case_args_all.h"
#include "tools/parity/cases/money/case_args_get.h"
#include "tools/parity/cases/money/case_args_list.h"
#include "tools/parity/cases/money/case_args_set.h"
#include "tools/parity/cases/money/case_conformance_money.h"
#include "tools/parity/cases/money/case_get_final.h"
#include "tools/parity/cases/money/case_get_past.h"
#include "tools/parity/cases/money/case_get_running.h"
#include "tools/parity/cases/money/case_get_started.h"
#include "tools/parity/cases/money/case_get_text.h"
#include "tools/parity/cases/money/case_get_unmarked_early.h"
#include "tools/parity/cases/money/case_get_unmarked_late.h"
#include "tools/parity/cases/money/case_list_budget.h"
#include "tools/parity/cases/money/case_list_lines.h"
#include "tools/parity/cases/money/case_list_week.h"
#include "tools/parity/cases/money/case_notes_unreachable.h"
#include "tools/parity/cases/money/case_nothing_recorded_yet.h"
#include "tools/parity/cases/money/case_set_amounts.h"
#include "tools/parity/cases/money/case_set_first_and_replace.h"
#include "tools/parity/cases/money/case_set_import_and_refusal.h"
#include "tools/parity/cases/money/case_tools_and_initialize.h"

const mocase_def mocase_cases[] = {
    {"empty", MOCASE_EMPTY, MOCASE_FROM_FILE, MOCASE_COMPARE_STEPS,
     mocase_case_notes_unreachable, &mocase_case_notes_unreachable_len, NULL, "-empty"},
    {"empty", MOCASE_EMPTY, MOCASE_FROM_FILE, MOCASE_COMPARE_STEPS,
     mocase_case_nothing_recorded_yet, &mocase_case_nothing_recorded_yet_len, NULL, "-empty"},
    {"empty", MOCASE_EMPTY, MOCASE_FROM_FILE, MOCASE_COMPARE_TOOLS_LIST,
     mocase_case_tools_and_initialize, &mocase_case_tools_and_initialize_len, NULL, "-lists"},
    {"sweep_empty", MOCASE_EMPTY, MOCASE_FROM_SWEEP, MOCASE_COMPARE_STEPS,
     NULL, NULL, "money.get", "-empty"},
    {"sweep_empty", MOCASE_EMPTY, MOCASE_FROM_SWEEP, MOCASE_COMPARE_STEPS,
     NULL, NULL, "money.list", "-empty"},
    {"sweep_empty", MOCASE_EMPTY, MOCASE_FROM_SWEEP, MOCASE_COMPARE_STEPS,
     NULL, NULL, "money.set_forecast", "-empty"},
    {"sweep_typical", MOCASE_TYPICAL, MOCASE_FROM_SWEEP, MOCASE_COMPARE_STEPS,
     NULL, NULL, "money.get", "-typical"},
    {"sweep_typical", MOCASE_TYPICAL, MOCASE_FROM_SWEEP, MOCASE_COMPARE_STEPS,
     NULL, NULL, "money.list", "-typical"},
    {"sweep_typical", MOCASE_TYPICAL, MOCASE_FROM_SWEEP, MOCASE_COMPARE_STEPS,
     NULL, NULL, "money.set_forecast", "-typical"},
    {"sweep_week", MOCASE_WEEK, MOCASE_FROM_SWEEP, MOCASE_COMPARE_STEPS,
     NULL, NULL, "money.get", "-week"},
    {"sweep_week", MOCASE_WEEK, MOCASE_FROM_SWEEP, MOCASE_COMPARE_STEPS,
     NULL, NULL, "money.list", "-week"},
    {"sweep_week", MOCASE_WEEK, MOCASE_FROM_SWEEP, MOCASE_COMPARE_STEPS,
     NULL, NULL, "money.set_forecast", "-week"},
    {"sweep_full_get", MOCASE_FULL, MOCASE_FROM_SWEEP, MOCASE_COMPARE_STEPS,
     NULL, NULL, "money.get", "-full-get"},
    {"sweep_full_list", MOCASE_FULL, MOCASE_FROM_SWEEP, MOCASE_COMPARE_STEPS,
     NULL, NULL, "money.list", "-full-list"},
    {"sweep_full_set", MOCASE_FULL, MOCASE_FROM_SWEEP, MOCASE_COMPARE_STEPS,
     NULL, NULL, "money.set_forecast", "-full-set"},
    {"week_get", MOCASE_WEEK, MOCASE_FROM_FILE, MOCASE_COMPARE_STEPS,
     mocase_case_get_final, &mocase_case_get_final_len, NULL, "-week"},
    {"week_get", MOCASE_WEEK, MOCASE_FROM_FILE, MOCASE_COMPARE_STEPS,
     mocase_case_get_started, &mocase_case_get_started_len, NULL, "-week"},
    {"week_get", MOCASE_WEEK, MOCASE_FROM_FILE, MOCASE_COMPARE_STEPS,
     mocase_case_get_past, &mocase_case_get_past_len, NULL, "-week"},
    {"week_get", MOCASE_WEEK, MOCASE_FROM_FILE, MOCASE_COMPARE_STEPS,
     mocase_case_get_text, &mocase_case_get_text_len, NULL, "-week"},
    {"week_list", MOCASE_WEEK, MOCASE_FROM_FILE, MOCASE_COMPARE_STEPS,
     mocase_case_list_week, &mocase_case_list_week_len, NULL, "-week"},
    {"week_list", MOCASE_WEEK, MOCASE_FROM_FILE, MOCASE_COMPARE_STEPS,
     mocase_case_list_lines, &mocase_case_list_lines_len, NULL, "-week"},
    {"week_set", MOCASE_WEEK, MOCASE_FROM_FILE, MOCASE_COMPARE_STEPS,
     mocase_case_set_first_and_replace, &mocase_case_set_first_and_replace_len, NULL, "-week"},
    {"week_set", MOCASE_WEEK, MOCASE_FROM_FILE, MOCASE_COMPARE_STEPS,
     mocase_case_set_import_and_refusal, &mocase_case_set_import_and_refusal_len, NULL, "-week"},
    {"week_set", MOCASE_WEEK, MOCASE_FROM_FILE, MOCASE_COMPARE_STEPS,
     mocase_case_set_amounts, &mocase_case_set_amounts_len, NULL, "-week"},
    {"week_args", MOCASE_WEEK, MOCASE_FROM_FILE, MOCASE_COMPARE_STEPS,
     mocase_case_args_get, &mocase_case_args_get_len, NULL, "-week"},
    {"week_args", MOCASE_WEEK, MOCASE_FROM_FILE, MOCASE_COMPARE_STEPS,
     mocase_case_args_list, &mocase_case_args_list_len, NULL, "-week"},
    {"week_args", MOCASE_WEEK, MOCASE_FROM_FILE, MOCASE_COMPARE_STEPS,
     mocase_case_args_set, &mocase_case_args_set_len, NULL, "-week"},
    {"week_args", MOCASE_WEEK, MOCASE_FROM_FILE, MOCASE_COMPARE_STEPS,
     mocase_case_args_all, &mocase_case_args_all_len, NULL, "-week"},
    {"running", MOCASE_RUNNING, MOCASE_FROM_FILE, MOCASE_COMPARE_STEPS,
     mocase_case_get_running, &mocase_case_get_running_len, NULL, "-running"},
    {"unmarked", MOCASE_UNMARKED, MOCASE_FROM_FILE, MOCASE_COMPARE_STEPS,
     mocase_case_get_unmarked_early, &mocase_case_get_unmarked_early_len, NULL, "-unmarked"},
    {"unmarked", MOCASE_UNMARKED, MOCASE_FROM_FILE, MOCASE_COMPARE_STEPS,
     mocase_case_get_unmarked_late, &mocase_case_get_unmarked_late_len, NULL, "-unmarked"},
    {"crowd", MOCASE_CROWD, MOCASE_FROM_FILE, MOCASE_COMPARE_STEPS,
     mocase_case_list_budget, &mocase_case_list_budget_len, NULL, "-crowd"},
    {"conformance", MOCASE_TYPICAL, MOCASE_FROM_FILE, MOCASE_COMPARE_STEPS,
     mocase_case_conformance_money, &mocase_case_conformance_money_len, NULL, "-typical"},
};

const size_t mocase_case_count = sizeof mocase_cases / sizeof mocase_cases[0];

static const char *const group_names[] = {
    "empty",
    "sweep_empty",
    "sweep_typical",
    "sweep_week",
    "sweep_full_get",
    "sweep_full_list",
    "sweep_full_set",
    "week_get",
    "week_list",
    "week_set",
    "week_args",
    "running",
    "unmarked",
    "crowd",
    "conformance",
};

bool mocase_has_group(const char *group) {
    for (size_t index = 0; index < sizeof group_names / sizeof group_names[0]; index++) {
        if (strcmp(group_names[index], group) == 0) {
            return true;
        }
    }
    return false;
}
