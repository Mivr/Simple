#include <string.h>

#include "tools/parity/cases/feedback/fbcase_goldens.h"
#include "tools/parity/cases/feedback/golden_empty.h"
#include "tools/parity/cases/feedback/golden_sweep_empty.h"
#include "tools/parity/cases/feedback/golden_sweep_typical.h"
#include "tools/parity/cases/feedback/golden_args.h"
#include "tools/parity/cases/feedback/golden_create.h"
#include "tools/parity/cases/feedback/golden_capacity.h"
#include "tools/parity/cases/feedback/golden_list.h"
#include "tools/parity/cases/feedback/golden_get.h"
#include "tools/parity/cases/feedback/golden_status.h"
#include "tools/parity/cases/feedback/golden_write.h"
#include "tools/parity/cases/feedback/golden_sweep_full_a.h"
#include "tools/parity/cases/feedback/golden_sweep_full_b.h"
#include "tools/parity/cases/feedback/golden_sweep_full_c.h"
#include "tools/parity/cases/feedback/golden_sweep_full_d.h"

typedef struct golden_row {
    const char *group;
    const unsigned char *bytes;
    const size_t *length;
} golden_row;

static const golden_row rows[] = {
    {"empty", fbcase_golden_empty, &fbcase_golden_empty_len},
    {"sweep_empty", fbcase_golden_sweep_empty, &fbcase_golden_sweep_empty_len},
    {"sweep_typical", fbcase_golden_sweep_typical, &fbcase_golden_sweep_typical_len},
    {"args", fbcase_golden_args, &fbcase_golden_args_len},
    {"create", fbcase_golden_create, &fbcase_golden_create_len},
    {"capacity", fbcase_golden_capacity, &fbcase_golden_capacity_len},
    {"list", fbcase_golden_list, &fbcase_golden_list_len},
    {"get", fbcase_golden_get, &fbcase_golden_get_len},
    {"status", fbcase_golden_status, &fbcase_golden_status_len},
    {"write", fbcase_golden_write, &fbcase_golden_write_len},
    {"sweep_full_a", fbcase_golden_sweep_full_a, &fbcase_golden_sweep_full_a_len},
    {"sweep_full_b", fbcase_golden_sweep_full_b, &fbcase_golden_sweep_full_b_len},
    {"sweep_full_c", fbcase_golden_sweep_full_c, &fbcase_golden_sweep_full_c_len},
    {"sweep_full_d", fbcase_golden_sweep_full_d, &fbcase_golden_sweep_full_d_len},
};

bool fbcase_golden_of(const char *group, core_str_t *bundle) {
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        if (strcmp(rows[index].group, group) == 0) {
            *bundle = (core_str_t){(const char *)rows[index].bytes, *rows[index].length};
            return true;
        }
    }
    return false;
}
