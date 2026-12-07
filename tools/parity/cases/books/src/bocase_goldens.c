#include <string.h>

#include "tools/parity/cases/books/bocase_goldens.h"
#include "tools/parity/cases/books/golden_account.h"
#include "tools/parity/cases/books/golden_statement_a.h"
#include "tools/parity/cases/books/golden_statement_b.h"
#include "tools/parity/cases/books/golden_lines.h"
#include "tools/parity/cases/books/golden_coverage.h"
#include "tools/parity/cases/books/golden_examples.h"
#include "tools/parity/cases/books/golden_args_a.h"
#include "tools/parity/cases/books/golden_args_b.h"
#include "tools/parity/cases/books/golden_match_args.h"
#include "tools/parity/cases/books/golden_matching_a.h"
#include "tools/parity/cases/books/golden_matching_b.h"
#include "tools/parity/cases/books/golden_suggest_a.h"
#include "tools/parity/cases/books/golden_suggest_b.h"
#include "tools/parity/cases/books/golden_unmatch_a.h"
#include "tools/parity/cases/books/golden_unmatch_b.h"
#include "tools/parity/cases/books/golden_budget.h"
#include "tools/parity/cases/books/golden_empty.h"
#include "tools/parity/cases/books/golden_sweep_full_accounts.h"
#include "tools/parity/cases/books/golden_sweep_full_set_account.h"
#include "tools/parity/cases/books/golden_sweep_full_submit_statement.h"
#include "tools/parity/cases/books/golden_sweep_full_submit_lines.h"
#include "tools/parity/cases/books/golden_sweep_full_lines.h"
#include "tools/parity/cases/books/golden_sweep_full_suggest.h"
#include "tools/parity/cases/books/golden_sweep_full_apply_suggestions.h"
#include "tools/parity/cases/books/golden_sweep_full_match.h"
#include "tools/parity/cases/books/golden_sweep_full_unmatch.h"
#include "tools/parity/cases/books/golden_sweep_full_void.h"
#include "tools/parity/cases/books/golden_sweep_empty_a.h"
#include "tools/parity/cases/books/golden_sweep_empty_b.h"
#include "tools/parity/cases/books/golden_sweep_typical_a.h"
#include "tools/parity/cases/books/golden_sweep_typical_b.h"
#include "tools/parity/cases/books/golden_sweep_story_a.h"
#include "tools/parity/cases/books/golden_sweep_story_b.h"

typedef struct golden_row {
    const char *group;
    const unsigned char *bytes;
    const size_t *length;
} golden_row;

static const golden_row rows[] = {
    {"account", bocase_golden_account, &bocase_golden_account_len},
    {"statement_a", bocase_golden_statement_a, &bocase_golden_statement_a_len},
    {"statement_b", bocase_golden_statement_b, &bocase_golden_statement_b_len},
    {"lines", bocase_golden_lines, &bocase_golden_lines_len},
    {"coverage", bocase_golden_coverage, &bocase_golden_coverage_len},
    {"examples", bocase_golden_examples, &bocase_golden_examples_len},
    {"args_a", bocase_golden_args_a, &bocase_golden_args_a_len},
    {"args_b", bocase_golden_args_b, &bocase_golden_args_b_len},
    {"match_args", bocase_golden_match_args, &bocase_golden_match_args_len},
    {"matching_a", bocase_golden_matching_a, &bocase_golden_matching_a_len},
    {"matching_b", bocase_golden_matching_b, &bocase_golden_matching_b_len},
    {"suggest_a", bocase_golden_suggest_a, &bocase_golden_suggest_a_len},
    {"suggest_b", bocase_golden_suggest_b, &bocase_golden_suggest_b_len},
    {"unmatch_a", bocase_golden_unmatch_a, &bocase_golden_unmatch_a_len},
    {"unmatch_b", bocase_golden_unmatch_b, &bocase_golden_unmatch_b_len},
    {"budget", bocase_golden_budget, &bocase_golden_budget_len},
    {"empty", bocase_golden_empty, &bocase_golden_empty_len},
    {"sweep_full_accounts", bocase_golden_sweep_full_accounts, &bocase_golden_sweep_full_accounts_len},
    {"sweep_full_set_account", bocase_golden_sweep_full_set_account, &bocase_golden_sweep_full_set_account_len},
    {"sweep_full_submit_statement", bocase_golden_sweep_full_submit_statement, &bocase_golden_sweep_full_submit_statement_len},
    {"sweep_full_submit_lines", bocase_golden_sweep_full_submit_lines, &bocase_golden_sweep_full_submit_lines_len},
    {"sweep_full_lines", bocase_golden_sweep_full_lines, &bocase_golden_sweep_full_lines_len},
    {"sweep_full_suggest", bocase_golden_sweep_full_suggest, &bocase_golden_sweep_full_suggest_len},
    {"sweep_full_apply_suggestions", bocase_golden_sweep_full_apply_suggestions, &bocase_golden_sweep_full_apply_suggestions_len},
    {"sweep_full_match", bocase_golden_sweep_full_match, &bocase_golden_sweep_full_match_len},
    {"sweep_full_unmatch", bocase_golden_sweep_full_unmatch, &bocase_golden_sweep_full_unmatch_len},
    {"sweep_full_void", bocase_golden_sweep_full_void, &bocase_golden_sweep_full_void_len},
    {"sweep_empty_a", bocase_golden_sweep_empty_a, &bocase_golden_sweep_empty_a_len},
    {"sweep_empty_b", bocase_golden_sweep_empty_b, &bocase_golden_sweep_empty_b_len},
    {"sweep_typical_a", bocase_golden_sweep_typical_a, &bocase_golden_sweep_typical_a_len},
    {"sweep_typical_b", bocase_golden_sweep_typical_b, &bocase_golden_sweep_typical_b_len},
    {"sweep_story_a", bocase_golden_sweep_story_a, &bocase_golden_sweep_story_a_len},
    {"sweep_story_b", bocase_golden_sweep_story_b, &bocase_golden_sweep_story_b_len},
};

bool bocase_golden_of(const char *group, core_str_t *bundle) {
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        if (strcmp(rows[index].group, group) == 0) {
            *bundle = (core_str_t){(const char *)rows[index].bytes, *rows[index].length};
            return true;
        }
    }
    return false;
}
