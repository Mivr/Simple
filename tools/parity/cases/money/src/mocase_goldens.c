#include <string.h>

#include "tools/parity/cases/money/mocase_goldens.h"
#include "tools/parity/cases/money/golden_empty.h"
#include "tools/parity/cases/money/golden_sweep_empty.h"
#include "tools/parity/cases/money/golden_sweep_typical.h"
#include "tools/parity/cases/money/golden_sweep_week.h"
#include "tools/parity/cases/money/golden_sweep_full_get.h"
#include "tools/parity/cases/money/golden_sweep_full_list.h"
#include "tools/parity/cases/money/golden_sweep_full_set.h"
#include "tools/parity/cases/money/golden_week_get.h"
#include "tools/parity/cases/money/golden_week_list.h"
#include "tools/parity/cases/money/golden_week_set.h"
#include "tools/parity/cases/money/golden_week_args.h"
#include "tools/parity/cases/money/golden_running.h"
#include "tools/parity/cases/money/golden_unmarked.h"
#include "tools/parity/cases/money/golden_crowd.h"
#include "tools/parity/cases/money/golden_conformance.h"

typedef struct golden_row {
    const char *group;
    const unsigned char *bytes;
    const size_t *length;
} golden_row;

static const golden_row rows[] = {
    {"empty", mocase_golden_empty, &mocase_golden_empty_len},
    {"sweep_empty", mocase_golden_sweep_empty, &mocase_golden_sweep_empty_len},
    {"sweep_typical", mocase_golden_sweep_typical, &mocase_golden_sweep_typical_len},
    {"sweep_week", mocase_golden_sweep_week, &mocase_golden_sweep_week_len},
    {"sweep_full_get", mocase_golden_sweep_full_get, &mocase_golden_sweep_full_get_len},
    {"sweep_full_list", mocase_golden_sweep_full_list, &mocase_golden_sweep_full_list_len},
    {"sweep_full_set", mocase_golden_sweep_full_set, &mocase_golden_sweep_full_set_len},
    {"week_get", mocase_golden_week_get, &mocase_golden_week_get_len},
    {"week_list", mocase_golden_week_list, &mocase_golden_week_list_len},
    {"week_set", mocase_golden_week_set, &mocase_golden_week_set_len},
    {"week_args", mocase_golden_week_args, &mocase_golden_week_args_len},
    {"running", mocase_golden_running, &mocase_golden_running_len},
    {"unmarked", mocase_golden_unmarked, &mocase_golden_unmarked_len},
    {"crowd", mocase_golden_crowd, &mocase_golden_crowd_len},
    {"conformance", mocase_golden_conformance, &mocase_golden_conformance_len},
};

bool mocase_golden_of(const char *group, core_str_t *bundle) {
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        if (strcmp(rows[index].group, group) == 0) {
            *bundle = (core_str_t){(const char *)rows[index].bytes, *rows[index].length};
            return true;
        }
    }
    return false;
}
