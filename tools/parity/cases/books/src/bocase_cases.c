#include "tools/parity/cases/books/bocase_cases.h"

#include <string.h>

#include "tools/parity/cases/books/case_add_account.h"
#include "tools/parity/cases/books/case_change_account.h"
#include "tools/parity/cases/books/case_closed_before_open.h"
#include "tools/parity/cases/books/case_days_outside.h"
#include "tools/parity/cases/books/case_other_currencies.h"
#include "tools/parity/cases/books/case_same_values.h"
#include "tools/parity/cases/books/case_sixteen_accounts.h"
#include "tools/parity/cases/books/case_args_account.h"
#include "tools/parity/cases/books/case_args_common.h"
#include "tools/parity/cases/books/case_args_fifty_one.h"
#include "tools/parity/cases/books/case_args_line_combos.h"
#include "tools/parity/cases/books/case_args_line_fields.h"
#include "tools/parity/cases/books/case_args_lines.h"
#include "tools/parity/cases/books/case_args_statement.h"
#include "tools/parity/cases/books/case_ma_change.h"
#include "tools/parity/cases/books/case_ma_lines.h"
#include "tools/parity/cases/books/case_ma_match.h"
#include "tools/parity/cases/books/case_lines_budget.h"
#include "tools/parity/cases/books/case_balance_chain.h"
#include "tools/parity/cases/books/case_before_opened.h"
#include "tools/parity/cases/books/case_closed_with_money.h"
#include "tools/parity/cases/books/case_gap_from_first_day.h"
#include "tools/parity/cases/books/case_gap_in_the_middle.h"
#include "tools/parity/cases/books/case_incomplete_statement.h"
#include "tools/parity/cases/books/case_nearly_full.h"
#include "tools/parity/cases/books/case_no_file.h"
#include "tools/parity/cases/books/case_close_refused.h"
#include "tools/parity/cases/books/case_notes_unreachable.h"
#include "tools/parity/cases/books/case_contract_examples.h"
#include "tools/parity/cases/books/case_same_lines_again.h"
#include "tools/parity/cases/books/case_hashed_refs.h"
#include "tools/parity/cases/books/case_long_texts.h"
#include "tools/parity/cases/books/case_nightly_sum.h"
#include "tools/parity/cases/books/case_nothing_recorded.h"
#include "tools/parity/cases/books/case_record_hold_refuse.h"
#include "tools/parity/cases/books/case_tools_and_initialize.h"
#include "tools/parity/cases/books/case_cash_invoices.h"
#include "tools/parity/cases/books/case_each_match.h"
#include "tools/parity/cases/books/case_match_refusals.h"
#include "tools/parity/cases/books/case_partial_payment.h"
#include "tools/parity/cases/books/case_request_invoices.h"
#include "tools/parity/cases/books/case_request_paid.h"
#include "tools/parity/cases/books/case_unbalanced.h"
#include "tools/parity/cases/books/case_attach_closed_month.h"
#include "tools/parity/cases/books/case_closed_month_in_range.h"
#include "tools/parity/cases/books/case_four_hundred_days.h"
#include "tools/parity/cases/books/case_not_active.h"
#include "tools/parity/cases/books/case_source_and_currency.h"
#include "tools/parity/cases/books/case_statement_retry.h"
#include "tools/parity/cases/books/case_typed_and_parsed.h"
#include "tools/parity/cases/books/case_apply_closed.h"
#include "tools/parity/cases/books/case_apply_once.h"
#include "tools/parity/cases/books/case_every_rule.h"
#include "tools/parity/cases/books/case_dissolved_voided.h"
#include "tools/parity/cases/books/case_lines_filters.h"
#include "tools/parity/cases/books/case_lines_totals.h"
#include "tools/parity/cases/books/case_match_story.h"
#include "tools/parity/cases/books/case_void_refused.h"
#include "tools/parity/cases/books/case_void_statement.h"

const bocase_def bocase_cases[] = {
    {"account", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_add_account, &bocase_case_add_account_len, NULL, "-empty"},
    {"account", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_change_account, &bocase_case_change_account_len, NULL, "-empty"},
    {"account", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_same_values, &bocase_case_same_values_len, NULL, "-empty"},
    {"account", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_days_outside, &bocase_case_days_outside_len, NULL, "-empty"},
    {"account", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_closed_before_open, &bocase_case_closed_before_open_len, NULL, "-empty"},
    {"account", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_sixteen_accounts, &bocase_case_sixteen_accounts_len, NULL, "-empty"},
    {"account", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_other_currencies, &bocase_case_other_currencies_len, NULL, "-empty"},
    {"statement_a", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_typed_and_parsed, &bocase_case_typed_and_parsed_len, NULL, "-empty"},
    {"statement_a", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_source_and_currency, &bocase_case_source_and_currency_len, NULL, "-empty"},
    {"statement_a", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_statement_retry, &bocase_case_statement_retry_len, NULL, "-empty"},
    {"statement_a", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_attach_closed_month, &bocase_case_attach_closed_month_len, NULL, "-empty"},
    {"statement_b", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_not_active, &bocase_case_not_active_len, NULL, "-empty"},
    {"statement_b", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_closed_month_in_range, &bocase_case_closed_month_in_range_len, NULL, "-empty"},
    {"statement_b", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_four_hundred_days, &bocase_case_four_hundred_days_len, NULL, "-empty"},
    {"lines", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_record_hold_refuse, &bocase_case_record_hold_refuse_len, NULL, "-empty"},
    {"lines", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_nothing_recorded, &bocase_case_nothing_recorded_len, NULL, "-empty"},
    {"lines", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_long_texts, &bocase_case_long_texts_len, NULL, "-empty"},
    {"lines", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_nightly_sum, &bocase_case_nightly_sum_len, NULL, "-empty"},
    {"lines", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_hashed_refs, &bocase_case_hashed_refs_len, NULL, "-empty"},
    {"coverage", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_gap_from_first_day, &bocase_case_gap_from_first_day_len, NULL, "-empty"},
    {"coverage", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_before_opened, &bocase_case_before_opened_len, NULL, "-empty"},
    {"coverage", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_gap_in_the_middle, &bocase_case_gap_in_the_middle_len, NULL, "-empty"},
    {"coverage", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_balance_chain, &bocase_case_balance_chain_len, NULL, "-empty"},
    {"coverage", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_incomplete_statement, &bocase_case_incomplete_statement_len, NULL, "-empty"},
    {"coverage", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_no_file, &bocase_case_no_file_len, NULL, "-empty"},
    {"coverage", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_closed_with_money, &bocase_case_closed_with_money_len, NULL, "-empty"},
    {"coverage", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_nearly_full, &bocase_case_nearly_full_len, NULL, "-empty"},
    {"examples", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_contract_examples, &bocase_case_contract_examples_len, NULL, "-empty"},
    {"examples", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_same_lines_again, &bocase_case_same_lines_again_len, NULL, "-empty"},
    {"args_a", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_args_common, &bocase_case_args_common_len, NULL, "-empty"},
    {"args_a", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_args_account, &bocase_case_args_account_len, NULL, "-empty"},
    {"args_a", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_args_statement, &bocase_case_args_statement_len, NULL, "-empty"},
    {"args_b", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_args_lines, &bocase_case_args_lines_len, NULL, "-empty"},
    {"args_b", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_args_line_fields, &bocase_case_args_line_fields_len, NULL, "-empty"},
    {"args_b", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_args_line_combos, &bocase_case_args_line_combos_len, NULL, "-empty"},
    {"args_b", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_args_fifty_one, &bocase_case_args_fifty_one_len, NULL, "-empty"},
    {"match_args", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_ma_lines, &bocase_case_ma_lines_len, NULL, "-empty"},
    {"match_args", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_ma_match, &bocase_case_ma_match_len, NULL, "-empty"},
    {"match_args", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_ma_change, &bocase_case_ma_change_len, NULL, "-empty"},
    {"matching_a", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_unbalanced, &bocase_case_unbalanced_len, NULL, "-empty"},
    {"matching_a", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_partial_payment, &bocase_case_partial_payment_len, NULL, "-empty"},
    {"matching_a", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_cash_invoices, &bocase_case_cash_invoices_len, NULL, "-empty"},
    {"matching_a", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_request_paid, &bocase_case_request_paid_len, NULL, "-empty"},
    {"matching_b", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_request_invoices, &bocase_case_request_invoices_len, NULL, "-empty"},
    {"matching_b", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_each_match, &bocase_case_each_match_len, NULL, "-empty"},
    {"matching_b", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_match_refusals, &bocase_case_match_refusals_len, NULL, "-empty"},
    {"suggest_a", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_every_rule, &bocase_case_every_rule_len, NULL, "-empty"},
    {"suggest_b", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_apply_once, &bocase_case_apply_once_len, NULL, "-empty"},
    {"suggest_b", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_apply_closed, &bocase_case_apply_closed_len, NULL, "-empty"},
    {"unmatch_a", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_lines_filters, &bocase_case_lines_filters_len, NULL, "-empty"},
    {"unmatch_a", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_void_refused, &bocase_case_void_refused_len, NULL, "-empty"},
    {"unmatch_a", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_dissolved_voided, &bocase_case_dissolved_voided_len, NULL, "-empty"},
    {"unmatch_a", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_void_statement, &bocase_case_void_statement_len, NULL, "-empty"},
    {"unmatch_b", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_match_story, &bocase_case_match_story_len, NULL, "-empty"},
    {"unmatch_b", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_lines_totals, &bocase_case_lines_totals_len, NULL, "-empty"},
    {"budget", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_lines_budget, &bocase_case_lines_budget_len, NULL, "-empty"},
    {"empty", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_notes_unreachable, &bocase_case_notes_unreachable_len, NULL, "-empty"},
    {"empty", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_close_refused, &bocase_case_close_refused_len, NULL, "-empty"},
    {"empty", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_TOOLS_LIST,
     bocase_case_tools_and_initialize, &bocase_case_tools_and_initialize_len, NULL, "-empty"},
    {"sweep_full_accounts", BOCASE_FULL, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.accounts", "-full"},
    {"sweep_full_set_account", BOCASE_FULL, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.set_account", "-full"},
    {"sweep_full_submit_statement", BOCASE_FULL, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.submit_statement", "-full"},
    {"sweep_full_submit_lines", BOCASE_FULL, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.submit_lines", "-full"},
    {"sweep_full_lines", BOCASE_FULL, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.lines", "-full"},
    {"sweep_full_suggest", BOCASE_FULL, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.suggest", "-full"},
    {"sweep_full_apply_suggestions", BOCASE_FULL, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.apply_suggestions", "-full"},
    {"sweep_full_match", BOCASE_FULL, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.match", "-full"},
    {"sweep_full_unmatch", BOCASE_FULL, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.unmatch", "-full"},
    {"sweep_full_void", BOCASE_FULL, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.void", "-full"},
    {"sweep_empty_a", BOCASE_EMPTY, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.accounts", "-empty"},
    {"sweep_empty_a", BOCASE_EMPTY, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.set_account", "-empty"},
    {"sweep_empty_a", BOCASE_EMPTY, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.submit_statement", "-empty"},
    {"sweep_empty_a", BOCASE_EMPTY, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.submit_lines", "-empty"},
    {"sweep_empty_a", BOCASE_EMPTY, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.lines", "-empty"},
    {"sweep_empty_b", BOCASE_EMPTY, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.suggest", "-empty"},
    {"sweep_empty_b", BOCASE_EMPTY, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.apply_suggestions", "-empty"},
    {"sweep_empty_b", BOCASE_EMPTY, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.match", "-empty"},
    {"sweep_empty_b", BOCASE_EMPTY, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.unmatch", "-empty"},
    {"sweep_empty_b", BOCASE_EMPTY, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.void", "-empty"},
    {"sweep_typical_a", BOCASE_TYPICAL, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.accounts", "-typical"},
    {"sweep_typical_a", BOCASE_TYPICAL, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.set_account", "-typical"},
    {"sweep_typical_a", BOCASE_TYPICAL, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.submit_statement", "-typical"},
    {"sweep_typical_a", BOCASE_TYPICAL, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.submit_lines", "-typical"},
    {"sweep_typical_a", BOCASE_TYPICAL, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.lines", "-typical"},
    {"sweep_typical_b", BOCASE_TYPICAL, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.suggest", "-typical"},
    {"sweep_typical_b", BOCASE_TYPICAL, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.apply_suggestions", "-typical"},
    {"sweep_typical_b", BOCASE_TYPICAL, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.match", "-typical"},
    {"sweep_typical_b", BOCASE_TYPICAL, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.unmatch", "-typical"},
    {"sweep_typical_b", BOCASE_TYPICAL, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.void", "-typical"},
    {"sweep_story_a", BOCASE_STORY, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.accounts", "-story"},
    {"sweep_story_a", BOCASE_STORY, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.set_account", "-story"},
    {"sweep_story_a", BOCASE_STORY, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.submit_statement", "-story"},
    {"sweep_story_a", BOCASE_STORY, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.submit_lines", "-story"},
    {"sweep_story_a", BOCASE_STORY, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.lines", "-story"},
    {"sweep_story_b", BOCASE_STORY, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.suggest", "-story"},
    {"sweep_story_b", BOCASE_STORY, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.apply_suggestions", "-story"},
    {"sweep_story_b", BOCASE_STORY, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.match", "-story"},
    {"sweep_story_b", BOCASE_STORY, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.unmatch", "-story"},
    {"sweep_story_b", BOCASE_STORY, BOCASE_FROM_SWEEP, BOCASE_COMPARE_STEPS,
     NULL, NULL, "books.void", "-story"},
};

const size_t bocase_case_count = sizeof bocase_cases / sizeof bocase_cases[0];

static const char *const group_names[] = {
    "account",
    "statement_a",
    "statement_b",
    "lines",
    "coverage",
    "examples",
    "args_a",
    "args_b",
    "match_args",
    "matching_a",
    "matching_b",
    "suggest_a",
    "suggest_b",
    "unmatch_a",
    "unmatch_b",
    "budget",
    "empty",
    "sweep_full_accounts",
    "sweep_full_set_account",
    "sweep_full_submit_statement",
    "sweep_full_submit_lines",
    "sweep_full_lines",
    "sweep_full_suggest",
    "sweep_full_apply_suggestions",
    "sweep_full_match",
    "sweep_full_unmatch",
    "sweep_full_void",
    "sweep_empty_a",
    "sweep_empty_b",
    "sweep_typical_a",
    "sweep_typical_b",
    "sweep_story_a",
    "sweep_story_b",
};

bool bocase_has_group(const char *group) {
    for (size_t index = 0; index < sizeof group_names / sizeof group_names[0]; index++) {
        if (strcmp(group_names[index], group) == 0) {
            return true;
        }
    }
    return false;
}
