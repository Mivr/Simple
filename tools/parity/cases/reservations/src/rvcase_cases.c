#include "tools/parity/cases/reservations/rvcase_cases.h"

#include <string.h>

#include "tools/parity/cases/reservations/case_argument_checks.h"
#include "tools/parity/cases/reservations/case_book_flow.h"
#include "tools/parity/cases/reservations/case_book_forms.h"
#include "tools/parity/cases/reservations/case_changes_full.h"
#include "tools/parity/cases/reservations/case_empty_mirror.h"
#include "tools/parity/cases/reservations/case_ended_event.h"
#include "tools/parity/cases/reservations/case_every_action_with_no_arguments.h"
#include "tools/parity/cases/reservations/case_last_change_at_the_top.h"
#include "tools/parity/cases/reservations/case_paging_and_seed_records.h"
#include "tools/parity/cases/reservations/case_restart_keeps_the_book.h"
#include "tools/parity/cases/reservations/case_resvtool_blocks.h"
#include "tools/parity/cases/reservations/case_store_full.h"
#include "tools/parity/cases/reservations/case_text_edges.h"
#include "tools/parity/cases/reservations/case_texts_do_not_fit.h"
#include "tools/parity/cases/reservations/case_tools_and_initialize.h"

const rvcase_def rvcase_cases[] = {
    {"empty", RVCASE_EMPTY, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_empty_mirror, &rvcase_case_empty_mirror_len, NULL, "-empty"},
    {"empty", RVCASE_EMPTY, RVCASE_FROM_FILE, RVCASE_COMPARE_TOOLS_LIST,
     rvcase_case_tools_and_initialize, &rvcase_case_tools_and_initialize_len, NULL, "-lists"},
    {"sweep_empty", RVCASE_EMPTY, RVCASE_FROM_SWEEP, RVCASE_COMPARE_STEPS,
     NULL, NULL, "reservations.list", "-empty"},
    {"sweep_empty", RVCASE_EMPTY, RVCASE_FROM_SWEEP, RVCASE_COMPARE_STEPS,
     NULL, NULL, "reservations.get", "-empty"},
    {"sweep_empty", RVCASE_EMPTY, RVCASE_FROM_SWEEP, RVCASE_COMPARE_STEPS,
     NULL, NULL, "reservations.update", "-empty"},
    {"sweep_empty", RVCASE_EMPTY, RVCASE_FROM_SWEEP, RVCASE_COMPARE_STEPS,
     NULL, NULL, "reservations.cancel", "-empty"},
    {"sweep_empty", RVCASE_EMPTY, RVCASE_FROM_SWEEP, RVCASE_COMPARE_STEPS,
     NULL, NULL, "reservations.reinstate", "-empty"},
    {"sweep_empty", RVCASE_EMPTY, RVCASE_FROM_SWEEP, RVCASE_COMPARE_STEPS,
     NULL, NULL, "reservations.book", "-empty"},
    {"typical_a", RVCASE_TYPICAL, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_book_flow, &rvcase_case_book_flow_len, NULL, "-typical"},
    {"typical_a", RVCASE_TYPICAL, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_book_forms, &rvcase_case_book_forms_len, NULL, "-typical"},
    {"typical_a", RVCASE_TYPICAL, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_argument_checks, &rvcase_case_argument_checks_len, NULL, "-typical"},
    {"typical_a", RVCASE_TYPICAL, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_resvtool_blocks, &rvcase_case_resvtool_blocks_len, NULL, "-typical"},
    {"typical_b", RVCASE_TYPICAL, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_every_action_with_no_arguments, &rvcase_case_every_action_with_no_arguments_len, NULL, "-typical"},
    {"typical_b", RVCASE_TYPICAL, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_restart_keeps_the_book, &rvcase_case_restart_keeps_the_book_len, NULL, "-typical"},
    {"typical_b", RVCASE_TYPICAL, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_ended_event, &rvcase_case_ended_event_len, NULL, "-typical"},
    {"typical_b", RVCASE_TYPICAL, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_text_edges, &rvcase_case_text_edges_len, NULL, "-typical"},
    {"sweep_typical", RVCASE_TYPICAL, RVCASE_FROM_SWEEP, RVCASE_COMPARE_STEPS,
     NULL, NULL, "reservations.list", "-typical"},
    {"sweep_typical", RVCASE_TYPICAL, RVCASE_FROM_SWEEP, RVCASE_COMPARE_STEPS,
     NULL, NULL, "reservations.get", "-typical"},
    {"sweep_typical", RVCASE_TYPICAL, RVCASE_FROM_SWEEP, RVCASE_COMPARE_STEPS,
     NULL, NULL, "reservations.update", "-typical"},
    {"sweep_typical", RVCASE_TYPICAL, RVCASE_FROM_SWEEP, RVCASE_COMPARE_STEPS,
     NULL, NULL, "reservations.cancel", "-typical"},
    {"sweep_typical", RVCASE_TYPICAL, RVCASE_FROM_SWEEP, RVCASE_COMPARE_STEPS,
     NULL, NULL, "reservations.reinstate", "-typical"},
    {"sweep_typical", RVCASE_TYPICAL, RVCASE_FROM_SWEEP, RVCASE_COMPARE_STEPS,
     NULL, NULL, "reservations.book", "-typical"},
    {"full_flow", RVCASE_FULL, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_book_flow, &rvcase_case_book_flow_len, NULL, "-full"},
    {"full_forms", RVCASE_FULL, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_book_forms, &rvcase_case_book_forms_len, NULL, "-full"},
    {"full_args", RVCASE_FULL, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_argument_checks, &rvcase_case_argument_checks_len, NULL, "-full"},
    {"full_every", RVCASE_FULL, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_every_action_with_no_arguments, &rvcase_case_every_action_with_no_arguments_len, NULL, "-full"},
    {"full_restart", RVCASE_FULL, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_restart_keeps_the_book, &rvcase_case_restart_keeps_the_book_len, NULL, "-full"},
    {"full_ended", RVCASE_FULL, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_ended_event, &rvcase_case_ended_event_len, NULL, "-full"},
    {"full_edges", RVCASE_FULL, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_text_edges, &rvcase_case_text_edges_len, NULL, "-full"},
    {"sweep_full_a", RVCASE_FULL, RVCASE_FROM_SWEEP, RVCASE_COMPARE_STEPS,
     NULL, NULL, "reservations.list", "-full"},
    {"sweep_full_a", RVCASE_FULL, RVCASE_FROM_SWEEP, RVCASE_COMPARE_STEPS,
     NULL, NULL, "reservations.get", "-full"},
    {"sweep_full_b", RVCASE_FULL, RVCASE_FROM_SWEEP, RVCASE_COMPARE_STEPS,
     NULL, NULL, "reservations.update", "-full"},
    {"sweep_full_b", RVCASE_FULL, RVCASE_FROM_SWEEP, RVCASE_COMPARE_STEPS,
     NULL, NULL, "reservations.cancel", "-full"},
    {"sweep_full_c", RVCASE_FULL, RVCASE_FROM_SWEEP, RVCASE_COMPARE_STEPS,
     NULL, NULL, "reservations.reinstate", "-full"},
    {"sweep_full_c", RVCASE_FULL, RVCASE_FROM_SWEEP, RVCASE_COMPARE_STEPS,
     NULL, NULL, "reservations.book", "-full"},
    {"full_paging", RVCASE_FULL, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_paging_and_seed_records, &rvcase_case_paging_and_seed_records_len, NULL, "-full"},
    {"full_changes", RVCASE_FULL, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_changes_full, &rvcase_case_changes_full_len, NULL, "-full"},
    {"full_store", RVCASE_FULL, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_store_full, &rvcase_case_store_full_len, NULL, "-full"},
    {"pool", RVCASE_POOL, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_texts_do_not_fit, &rvcase_case_texts_do_not_fit_len, NULL, "-pool"},
    {"top", RVCASE_TOP, RVCASE_FROM_FILE, RVCASE_COMPARE_STEPS,
     rvcase_case_last_change_at_the_top, &rvcase_case_last_change_at_the_top_len, NULL, "-top"},
};

const size_t rvcase_case_count = sizeof rvcase_cases / sizeof rvcase_cases[0];

static const char *const group_names[] = {
    "empty",
    "sweep_empty",
    "typical_a",
    "typical_b",
    "sweep_typical",
    "full_flow",
    "full_forms",
    "full_args",
    "full_every",
    "full_restart",
    "full_ended",
    "full_edges",
    "sweep_full_a",
    "sweep_full_b",
    "sweep_full_c",
    "full_paging",
    "full_changes",
    "full_store",
    "pool",
    "top",
};

bool rvcase_has_group(const char *group) {
    for (size_t index = 0; index < sizeof group_names / sizeof group_names[0]; index++) {
        if (strcmp(group_names[index], group) == 0) {
            return true;
        }
    }
    return false;
}
