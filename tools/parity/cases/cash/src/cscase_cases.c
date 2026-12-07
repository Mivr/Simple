#include "tools/parity/cases/cash/cscase_cases.h"

#include <string.h>

#include "tools/parity/cases/cash/case_args_reads.h"
#include "tools/parity/cases/cash/case_args_writes.h"
#include "tools/parity/cases/cash/case_balances_and_summaries.h"
#include "tools/parity/cases/cash/case_before_count_and_voids.h"
#include "tools/parity/cases/cash/case_counts_and_corrections.h"
#include "tools/parity/cases/cash/case_empty_ledger.h"
#include "tools/parity/cases/cash/case_entry_rules.h"
#include "tools/parity/cases/cash/case_lists_and_filters.h"
#include "tools/parity/cases/cash/case_long_notes.h"
#include "tools/parity/cases/cash/case_paging.h"
#include "tools/parity/cases/cash/case_till_booking.h"
#include "tools/parity/cases/cash/case_tools_and_initialize.h"

const cscase_def cscase_cases[] = {
    {"empty", CSCASE_EMPTY, CSCASE_FROM_FILE, CSCASE_COMPARE_STEPS,
     cscase_case_empty_ledger, &cscase_case_empty_ledger_len, NULL, "-empty"},
    {"empty", CSCASE_EMPTY, CSCASE_FROM_FILE, CSCASE_COMPARE_TOOLS_LIST,
     cscase_case_tools_and_initialize, &cscase_case_tools_and_initialize_len, NULL, "-empty"},
    {"sweep_empty", CSCASE_EMPTY, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.list", "-empty"},
    {"sweep_empty", CSCASE_EMPTY, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.balance", "-empty"},
    {"sweep_empty", CSCASE_EMPTY, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.summary", "-empty"},
    {"sweep_empty", CSCASE_EMPTY, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.counts", "-empty"},
    {"sweep_empty", CSCASE_EMPTY, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.add", "-empty"},
    {"sweep_empty", CSCASE_EMPTY, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.void", "-empty"},
    {"sweep_empty", CSCASE_EMPTY, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.count", "-empty"},
    {"sweep_empty", CSCASE_EMPTY, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.book_till", "-empty"},
    {"sweep_typical", CSCASE_TYPICAL, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.list", "-typical"},
    {"sweep_typical", CSCASE_TYPICAL, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.balance", "-typical"},
    {"sweep_typical", CSCASE_TYPICAL, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.summary", "-typical"},
    {"sweep_typical", CSCASE_TYPICAL, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.counts", "-typical"},
    {"sweep_typical", CSCASE_TYPICAL, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.add", "-typical"},
    {"sweep_typical", CSCASE_TYPICAL, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.void", "-typical"},
    {"sweep_typical", CSCASE_TYPICAL, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.count", "-typical"},
    {"sweep_typical", CSCASE_TYPICAL, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.book_till", "-typical"},
    {"sweep_full_lists", CSCASE_FULL, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.list", "-full"},
    {"sweep_full_lists", CSCASE_FULL, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.balance", "-full"},
    {"sweep_full_sums", CSCASE_FULL, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.summary", "-full"},
    {"sweep_full_sums", CSCASE_FULL, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.counts", "-full"},
    {"sweep_full_entries", CSCASE_FULL, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.add", "-full"},
    {"sweep_full_entries", CSCASE_FULL, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.void", "-full"},
    {"sweep_full_counts", CSCASE_FULL, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.count", "-full"},
    {"sweep_full_counts", CSCASE_FULL, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.book_till", "-full"},
    {"sweep_ledger", CSCASE_LEDGER, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.list", "-ledger"},
    {"sweep_ledger", CSCASE_LEDGER, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.balance", "-ledger"},
    {"sweep_ledger", CSCASE_LEDGER, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.summary", "-ledger"},
    {"sweep_ledger", CSCASE_LEDGER, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.counts", "-ledger"},
    {"sweep_ledger", CSCASE_LEDGER, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.add", "-ledger"},
    {"sweep_ledger", CSCASE_LEDGER, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.void", "-ledger"},
    {"sweep_ledger", CSCASE_LEDGER, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.count", "-ledger"},
    {"sweep_ledger", CSCASE_LEDGER, CSCASE_FROM_SWEEP, CSCASE_COMPARE_STEPS,
     NULL, NULL, "cash.book_till", "-ledger"},
    {"writes", CSCASE_TYPICAL, CSCASE_FROM_FILE, CSCASE_COMPARE_STEPS,
     cscase_case_entry_rules, &cscase_case_entry_rules_len, NULL, "-typical"},
    {"writes", CSCASE_TYPICAL, CSCASE_FROM_FILE, CSCASE_COMPARE_STEPS,
     cscase_case_counts_and_corrections, &cscase_case_counts_and_corrections_len, NULL, "-typical"},
    {"writes", CSCASE_TYPICAL, CSCASE_FROM_FILE, CSCASE_COMPARE_STEPS,
     cscase_case_before_count_and_voids, &cscase_case_before_count_and_voids_len, NULL, "-typical"},
    {"writes", CSCASE_TYPICAL, CSCASE_FROM_FILE, CSCASE_COMPARE_STEPS,
     cscase_case_long_notes, &cscase_case_long_notes_len, NULL, "-typical"},
    {"page", CSCASE_TYPICAL, CSCASE_FROM_FILE, CSCASE_COMPARE_STEPS,
     cscase_case_paging, &cscase_case_paging_len, NULL, "-typical"},
    {"reads", CSCASE_LEDGER, CSCASE_FROM_FILE, CSCASE_COMPARE_STEPS,
     cscase_case_lists_and_filters, &cscase_case_lists_and_filters_len, NULL, "-ledger"},
    {"reads", CSCASE_LEDGER, CSCASE_FROM_FILE, CSCASE_COMPARE_STEPS,
     cscase_case_balances_and_summaries, &cscase_case_balances_and_summaries_len, NULL, "-ledger"},
    {"till", CSCASE_LEDGER, CSCASE_FROM_FILE, CSCASE_COMPARE_STEPS,
     cscase_case_till_booking, &cscase_case_till_booking_len, NULL, "-ledger"},
    {"args", CSCASE_LEDGER, CSCASE_FROM_FILE, CSCASE_COMPARE_STEPS,
     cscase_case_args_reads, &cscase_case_args_reads_len, NULL, "-ledger"},
    {"args", CSCASE_LEDGER, CSCASE_FROM_FILE, CSCASE_COMPARE_STEPS,
     cscase_case_args_writes, &cscase_case_args_writes_len, NULL, "-ledger"},
};

const size_t cscase_case_count = sizeof cscase_cases / sizeof cscase_cases[0];

static const char *const group_names[] = {
    "empty",
    "sweep_empty",
    "sweep_typical",
    "sweep_full_lists",
    "sweep_full_sums",
    "sweep_full_entries",
    "sweep_full_counts",
    "sweep_ledger",
    "writes",
    "page",
    "reads",
    "till",
    "args",
};

bool cscase_has_group(const char *group) {
    for (size_t index = 0; index < sizeof group_names / sizeof group_names[0]; index++) {
        if (strcmp(group_names[index], group) == 0) {
            return true;
        }
    }
    return false;
}
