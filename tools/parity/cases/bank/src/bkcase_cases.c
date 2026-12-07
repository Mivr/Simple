#include "tools/parity/cases/bank/bkcase_cases.h"

#include <string.h>

#include "tools/parity/cases/bank/case_args_amount.h"
#include "tools/parity/cases/bank/case_args_close.h"
#include "tools/parity/cases/bank/case_args_common.h"
#include "tools/parity/cases/bank/case_args_invoices.h"
#include "tools/parity/cases/bank/case_args_payee.h"
#include "tools/parity/cases/bank/case_args_read.h"
#include "tools/parity/cases/bank/case_side_never_read.h"
#include "tools/parity/cases/bank/case_nights.h"
#include "tools/parity/cases/bank/case_paging.h"
#include "tools/parity/cases/bank/case_week_list.h"
#include "tools/parity/cases/bank/case_notes_unreachable.h"
#include "tools/parity/cases/bank/case_nothing_read.h"
#include "tools/parity/cases/bank/case_tools_and_initialize.h"
#include "tools/parity/cases/bank/case_many_payees.h"
#include "tools/parity/cases/bank/case_close_budget.h"
#include "tools/parity/cases/bank/case_close_cancel.h"
#include "tools/parity/cases/bank/case_close_filters.h"
#include "tools/parity/cases/bank/case_close_long.h"
#include "tools/parity/cases/bank/case_close_mark.h"
#include "tools/parity/cases/bank/case_close_one.h"
#include "tools/parity/cases/bank/case_close_overdue.h"
#include "tools/parity/cases/bank/case_close_refused.h"
#include "tools/parity/cases/bank/case_example.h"
#include "tools/parity/cases/bank/case_gone.h"
#include "tools/parity/cases/bank/case_links.h"
#include "tools/parity/cases/bank/case_reason_parts.h"
#include "tools/parity/cases/bank/case_unpayable.h"
#include "tools/parity/cases/bank/case_blocks.h"
#include "tools/parity/cases/bank/case_flags.h"
#include "tools/parity/cases/bank/case_transactions.h"

const bkcase_def bkcase_cases[] = {
    {"empty", BKCASE_EMPTY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_nothing_read, &bkcase_case_nothing_read_len, NULL, "-empty"},
    {"empty", BKCASE_EMPTY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_notes_unreachable, &bkcase_case_notes_unreachable_len, NULL, "-empty"},
    {"empty", BKCASE_EMPTY, BKCASE_FROM_FILE, BKCASE_COMPARE_TOOLS_LIST,
     bkcase_case_tools_and_initialize, &bkcase_case_tools_and_initialize_len, NULL, "-empty"},
    {"bare", BKCASE_BARE, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_side_never_read, &bkcase_case_side_never_read_len, NULL, "-bare"},
    {"sweep_empty_a", BKCASE_EMPTY, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.card_income", "-empty"},
    {"sweep_empty_a", BKCASE_EMPTY, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.wallet", "-empty"},
    {"sweep_empty_a", BKCASE_EMPTY, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.request_payment", "-empty"},
    {"sweep_empty_b", BKCASE_EMPTY, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.list_requests", "-empty"},
    {"sweep_empty_b", BKCASE_EMPTY, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.mark_paid", "-empty"},
    {"sweep_empty_b", BKCASE_EMPTY, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.cancel_request", "-empty"},
    {"sweep_typical_a", BKCASE_TYPICAL, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.card_income", "-typical"},
    {"sweep_typical_a", BKCASE_TYPICAL, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.wallet", "-typical"},
    {"sweep_typical_a", BKCASE_TYPICAL, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.request_payment", "-typical"},
    {"sweep_typical_b", BKCASE_TYPICAL, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.list_requests", "-typical"},
    {"sweep_typical_b", BKCASE_TYPICAL, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.mark_paid", "-typical"},
    {"sweep_typical_b", BKCASE_TYPICAL, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.cancel_request", "-typical"},
    {"sweep_story_a", BKCASE_STORY, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.card_income", "-story"},
    {"sweep_story_a", BKCASE_STORY, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.wallet", "-story"},
    {"sweep_story_a", BKCASE_STORY, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.request_payment", "-story"},
    {"sweep_story_b", BKCASE_STORY, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.list_requests", "-story"},
    {"sweep_story_b", BKCASE_STORY, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.mark_paid", "-story"},
    {"sweep_story_b", BKCASE_STORY, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.cancel_request", "-story"},
    {"sweep_full_a", BKCASE_FULL, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.card_income", "-full"},
    {"sweep_full_a", BKCASE_FULL, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.wallet", "-full"},
    {"sweep_full_b", BKCASE_FULL, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.request_payment", "-full"},
    {"sweep_full_b", BKCASE_FULL, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.list_requests", "-full"},
    {"sweep_full_c", BKCASE_FULL, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.mark_paid", "-full"},
    {"sweep_full_c", BKCASE_FULL, BKCASE_FROM_SWEEP, BKCASE_COMPARE_STEPS,
     NULL, NULL, "bank.cancel_request", "-full"},
    {"card", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_week_list, &bkcase_case_week_list_len, NULL, "-story"},
    {"card", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_nights, &bkcase_case_nights_len, NULL, "-story"},
    {"card_paging", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_paging, &bkcase_case_paging_len, NULL, "-story"},
    {"wallet", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_flags, &bkcase_case_flags_len, NULL, "-story"},
    {"wallet", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_transactions, &bkcase_case_transactions_len, NULL, "-story"},
    {"wallet", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_blocks, &bkcase_case_blocks_len, NULL, "-story"},
    {"many", BKCASE_MANY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_many_payees, &bkcase_case_many_payees_len, NULL, "-many"},
    {"requests_close_a", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_example, &bkcase_case_example_len, NULL, "-story"},
    {"requests_close_a", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_close_mark, &bkcase_case_close_mark_len, NULL, "-story"},
    {"requests_close_a", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_close_refused, &bkcase_case_close_refused_len, NULL, "-story"},
    {"requests_close_b", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_close_cancel, &bkcase_case_close_cancel_len, NULL, "-story"},
    {"requests_close_b", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_close_one, &bkcase_case_close_one_len, NULL, "-story"},
    {"requests_close_b", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_close_overdue, &bkcase_case_close_overdue_len, NULL, "-story"},
    {"requests_close_b", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_close_filters, &bkcase_case_close_filters_len, NULL, "-story"},
    {"requests_long_a", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_close_long, &bkcase_case_close_long_len, NULL, "-story"},
    {"requests_long_b", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_close_budget, &bkcase_case_close_budget_len, NULL, "-story"},
    {"requests_invoices", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_unpayable, &bkcase_case_unpayable_len, NULL, "-story"},
    {"requests_invoices", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_links, &bkcase_case_links_len, NULL, "-story"},
    {"requests_invoices", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_gone, &bkcase_case_gone_len, NULL, "-story"},
    {"requests_invoices", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_reason_parts, &bkcase_case_reason_parts_len, NULL, "-story"},
    {"args_a", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_args_common, &bkcase_case_args_common_len, NULL, "-story"},
    {"args_a", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_args_read, &bkcase_case_args_read_len, NULL, "-story"},
    {"args_b", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_args_payee, &bkcase_case_args_payee_len, NULL, "-story"},
    {"args_b", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_args_amount, &bkcase_case_args_amount_len, NULL, "-story"},
    {"args_c", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_args_invoices, &bkcase_case_args_invoices_len, NULL, "-story"},
    {"args_c", BKCASE_STORY, BKCASE_FROM_FILE, BKCASE_COMPARE_STEPS,
     bkcase_case_args_close, &bkcase_case_args_close_len, NULL, "-story"},
};

const size_t bkcase_case_count = sizeof bkcase_cases / sizeof bkcase_cases[0];

static const char *const group_names[] = {
    "empty",
    "bare",
    "sweep_empty_a",
    "sweep_empty_b",
    "sweep_typical_a",
    "sweep_typical_b",
    "sweep_story_a",
    "sweep_story_b",
    "sweep_full_a",
    "sweep_full_b",
    "sweep_full_c",
    "card",
    "card_paging",
    "wallet",
    "many",
    "requests_close_a",
    "requests_close_b",
    "requests_long_a",
    "requests_long_b",
    "requests_invoices",
    "args_a",
    "args_b",
    "args_c",
};

bool bkcase_has_group(const char *group) {
    for (size_t index = 0; index < sizeof group_names / sizeof group_names[0]; index++) {
        if (strcmp(group_names[index], group) == 0) {
            return true;
        }
    }
    return false;
}
