#ifndef APPS_DEMO_EXIT_TESTS_EXIT_DAMAGE_CASES_H
#define APPS_DEMO_EXIT_TESTS_EXIT_DAMAGE_CASES_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/exit_damage.h"

typedef struct exit_case_list {
    exit_damage_case *cases;
    uint32_t cap;
    uint32_t count;
} exit_case_list;

void exit_cases_unsealed_records(exit_case_list *list);
void exit_cases_unsealed_commits(exit_case_list *list, bool last);
void exit_cases_header(exit_case_list *list, uint8_t seal);
void exit_cases_resealed_outputs(exit_case_list *list);
void exit_cases_resealed_inputs(exit_case_list *list);
void exit_cases_resealed_heads(exit_case_list *list);
void exit_cases_resealed_commits(exit_case_list *list);
void exit_cases_last_commit_value(exit_case_list *list);
void exit_case_duplicate_amount(exit_case_list *list);
void exit_case_reserved_payload(exit_case_list *list);

#endif
