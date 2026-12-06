#include <string.h>

#include "tools/parity/cases/reservations/rvcase_goldens.h"
#include "tools/parity/cases/reservations/golden_empty.h"
#include "tools/parity/cases/reservations/golden_sweep_empty.h"
#include "tools/parity/cases/reservations/golden_typical_a.h"
#include "tools/parity/cases/reservations/golden_typical_b.h"
#include "tools/parity/cases/reservations/golden_sweep_typical.h"
#include "tools/parity/cases/reservations/golden_full_flow.h"
#include "tools/parity/cases/reservations/golden_full_forms.h"
#include "tools/parity/cases/reservations/golden_full_args.h"
#include "tools/parity/cases/reservations/golden_full_every.h"
#include "tools/parity/cases/reservations/golden_full_restart.h"
#include "tools/parity/cases/reservations/golden_full_ended.h"
#include "tools/parity/cases/reservations/golden_full_edges.h"
#include "tools/parity/cases/reservations/golden_sweep_full_a.h"
#include "tools/parity/cases/reservations/golden_sweep_full_b.h"
#include "tools/parity/cases/reservations/golden_sweep_full_c.h"
#include "tools/parity/cases/reservations/golden_full_paging.h"
#include "tools/parity/cases/reservations/golden_full_changes.h"
#include "tools/parity/cases/reservations/golden_full_store.h"
#include "tools/parity/cases/reservations/golden_pool.h"
#include "tools/parity/cases/reservations/golden_top.h"

typedef struct golden_row {
    const char *group;
    const unsigned char *bytes;
    const size_t *length;
} golden_row;

static const golden_row rows[] = {
    {"empty", rvcase_golden_empty, &rvcase_golden_empty_len},
    {"sweep_empty", rvcase_golden_sweep_empty, &rvcase_golden_sweep_empty_len},
    {"typical_a", rvcase_golden_typical_a, &rvcase_golden_typical_a_len},
    {"typical_b", rvcase_golden_typical_b, &rvcase_golden_typical_b_len},
    {"sweep_typical", rvcase_golden_sweep_typical, &rvcase_golden_sweep_typical_len},
    {"full_flow", rvcase_golden_full_flow, &rvcase_golden_full_flow_len},
    {"full_forms", rvcase_golden_full_forms, &rvcase_golden_full_forms_len},
    {"full_args", rvcase_golden_full_args, &rvcase_golden_full_args_len},
    {"full_every", rvcase_golden_full_every, &rvcase_golden_full_every_len},
    {"full_restart", rvcase_golden_full_restart, &rvcase_golden_full_restart_len},
    {"full_ended", rvcase_golden_full_ended, &rvcase_golden_full_ended_len},
    {"full_edges", rvcase_golden_full_edges, &rvcase_golden_full_edges_len},
    {"sweep_full_a", rvcase_golden_sweep_full_a, &rvcase_golden_sweep_full_a_len},
    {"sweep_full_b", rvcase_golden_sweep_full_b, &rvcase_golden_sweep_full_b_len},
    {"sweep_full_c", rvcase_golden_sweep_full_c, &rvcase_golden_sweep_full_c_len},
    {"full_paging", rvcase_golden_full_paging, &rvcase_golden_full_paging_len},
    {"full_changes", rvcase_golden_full_changes, &rvcase_golden_full_changes_len},
    {"full_store", rvcase_golden_full_store, &rvcase_golden_full_store_len},
    {"pool", rvcase_golden_pool, &rvcase_golden_pool_len},
    {"top", rvcase_golden_top, &rvcase_golden_top_len},
};

bool rvcase_golden_of(const char *group, core_str_t *bundle) {
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        if (strcmp(rows[index].group, group) == 0) {
            *bundle = (core_str_t){(const char *)rows[index].bytes, *rows[index].length};
            return true;
        }
    }
    return false;
}
