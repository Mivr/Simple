#include "tools/parity/cases/people/people_cases.h"

#include "tools/parity/cases/people/case_identity_refusals.h"
#include "tools/parity/cases/people/case_identity_callers.h"
#include "tools/parity/cases/people/case_identity_tokens.h"
#include "tools/parity/cases/people/case_identity_reader.h"
#include "tools/parity/cases/people/case_identity_tools_list.h"
#include "tools/parity/cases/people/case_identity_full.h"
#include "tools/parity/cases/people/case_people_conformance.h"
#include "tools/parity/cases/people/case_peopletool_add.h"
#include "tools/parity/cases/people/case_peopletool_add_full.h"
#include "tools/parity/cases/people/case_peopletool_args.h"
#include "tools/parity/cases/people/case_peopletool_list.h"
#include "tools/parity/cases/people/case_peopletool_list_longest.h"
#include "tools/parity/cases/people/case_peopletool_list_full.h"
#include "tools/parity/cases/people/case_peopletool_remove.h"
#include "tools/parity/cases/people/case_peopletool_update.h"
#include "tools/parity/cases/people/case_peopletool_table.h"
#include "tools/parity/cases/people/case_peopletool_refusal.h"

const char *const people_groups[PEOPLE_GROUPS] = {
    "identity", "conformance", "tool_add", "tool_args", "tool_list", "tool_rest", "sweep_list", "sweep_add", "sweep_update", "sweep_remove"
};

const people_case_def people_cases[] = {
    {"identity", PEOPLE_SEED_EMPTY, PEOPLE_FROM_FILE, PEOPLE_COMPARE_STEPS,
     people_case_identity_refusals, &people_case_identity_refusals_len, NULL, NULL},
    {"identity", PEOPLE_SEED_EMPTY, PEOPLE_FROM_FILE, PEOPLE_COMPARE_STEPS,
     people_case_identity_callers, &people_case_identity_callers_len, NULL, NULL},
    {"identity", PEOPLE_SEED_EMPTY, PEOPLE_FROM_FILE, PEOPLE_COMPARE_STEPS,
     people_case_identity_tokens, &people_case_identity_tokens_len, NULL, NULL},
    {"identity", PEOPLE_SEED_EMPTY, PEOPLE_FROM_FILE, PEOPLE_COMPARE_STEPS,
     people_case_identity_reader, &people_case_identity_reader_len, NULL, NULL},
    {"identity", PEOPLE_SEED_EMPTY, PEOPLE_FROM_FILE, PEOPLE_COMPARE_TOOLS_LIST,
     people_case_identity_tools_list, &people_case_identity_tools_list_len, NULL, NULL},
    {"identity", PEOPLE_SEED_FULL, PEOPLE_FROM_FILE, PEOPLE_COMPARE_STEPS, people_case_identity_full, &people_case_identity_full_len, NULL, NULL},
    {"conformance", PEOPLE_SEED_EMPTY, PEOPLE_FROM_FILE, PEOPLE_COMPARE_STEPS,
     people_case_people_conformance, &people_case_people_conformance_len, NULL, NULL},
    {"tool_add", PEOPLE_SEED_EMPTY, PEOPLE_FROM_FILE, PEOPLE_COMPARE_STEPS, people_case_peopletool_add, &people_case_peopletool_add_len, NULL, NULL},
    {"tool_add", PEOPLE_SEED_EMPTY, PEOPLE_FROM_FILE, PEOPLE_COMPARE_STEPS,
     people_case_peopletool_add_full, &people_case_peopletool_add_full_len, NULL, NULL},
    {"tool_args", PEOPLE_SEED_EMPTY, PEOPLE_FROM_FILE, PEOPLE_COMPARE_STEPS,
     people_case_peopletool_args, &people_case_peopletool_args_len, NULL, NULL},
    {"tool_list", PEOPLE_SEED_EMPTY, PEOPLE_FROM_FILE, PEOPLE_COMPARE_STEPS,
     people_case_peopletool_list, &people_case_peopletool_list_len, NULL, NULL},
    {"tool_list", PEOPLE_SEED_EMPTY, PEOPLE_FROM_FILE, PEOPLE_COMPARE_STEPS,
     people_case_peopletool_list_longest, &people_case_peopletool_list_longest_len, NULL, NULL},
    {"tool_list", PEOPLE_SEED_FULL, PEOPLE_FROM_FILE, PEOPLE_COMPARE_STEPS,
     people_case_peopletool_list_full, &people_case_peopletool_list_full_len, NULL, NULL},
    {"tool_rest", PEOPLE_SEED_EMPTY, PEOPLE_FROM_FILE, PEOPLE_COMPARE_STEPS,
     people_case_peopletool_remove, &people_case_peopletool_remove_len, NULL, NULL},
    {"tool_rest", PEOPLE_SEED_EMPTY, PEOPLE_FROM_FILE, PEOPLE_COMPARE_STEPS,
     people_case_peopletool_update, &people_case_peopletool_update_len, NULL, NULL},
    {"tool_rest", PEOPLE_SEED_EMPTY, PEOPLE_FROM_FILE, PEOPLE_COMPARE_STEPS,
     people_case_peopletool_table, &people_case_peopletool_table_len, NULL, NULL},
    {"tool_rest", PEOPLE_SEED_EMPTY, PEOPLE_FROM_FILE, PEOPLE_COMPARE_STEPS,
     people_case_peopletool_refusal, &people_case_peopletool_refusal_len, NULL, NULL},
    {"sweep_list", PEOPLE_SEED_EMPTY, PEOPLE_FROM_SWEEP, PEOPLE_COMPARE_STEPS, NULL, NULL, "people.list", ""},
    {"sweep_list", PEOPLE_SEED_EMPTY, PEOPLE_FROM_SWEEP_TYPICAL, PEOPLE_COMPARE_STEPS, NULL, NULL, "people.list", "-typical"},
    {"sweep_list", PEOPLE_SEED_FULL, PEOPLE_FROM_SWEEP, PEOPLE_COMPARE_STEPS, NULL, NULL, "people.list", "-full"},
    {"sweep_add", PEOPLE_SEED_EMPTY, PEOPLE_FROM_SWEEP, PEOPLE_COMPARE_STEPS, NULL, NULL, "people.add", ""},
    {"sweep_add", PEOPLE_SEED_EMPTY, PEOPLE_FROM_SWEEP_TYPICAL, PEOPLE_COMPARE_STEPS, NULL, NULL, "people.add", "-typical"},
    {"sweep_add", PEOPLE_SEED_FULL, PEOPLE_FROM_SWEEP, PEOPLE_COMPARE_STEPS, NULL, NULL, "people.add", "-full"},
    {"sweep_update", PEOPLE_SEED_EMPTY, PEOPLE_FROM_SWEEP, PEOPLE_COMPARE_STEPS, NULL, NULL, "people.update", ""},
    {"sweep_update", PEOPLE_SEED_EMPTY, PEOPLE_FROM_SWEEP_TYPICAL, PEOPLE_COMPARE_STEPS, NULL, NULL, "people.update", "-typical"},
    {"sweep_update", PEOPLE_SEED_FULL, PEOPLE_FROM_SWEEP, PEOPLE_COMPARE_STEPS, NULL, NULL, "people.update", "-full"},
    {"sweep_remove", PEOPLE_SEED_EMPTY, PEOPLE_FROM_SWEEP, PEOPLE_COMPARE_STEPS, NULL, NULL, "people.remove", ""},
    {"sweep_remove", PEOPLE_SEED_EMPTY, PEOPLE_FROM_SWEEP_TYPICAL, PEOPLE_COMPARE_STEPS, NULL, NULL, "people.remove", "-typical"},
    {"sweep_remove", PEOPLE_SEED_FULL, PEOPLE_FROM_SWEEP, PEOPLE_COMPARE_STEPS, NULL, NULL, "people.remove", "-full"},
};

const size_t people_case_count = sizeof people_cases / sizeof people_cases[0];
