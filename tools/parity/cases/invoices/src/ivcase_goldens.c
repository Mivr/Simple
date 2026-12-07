#include <string.h>

#include "tools/parity/cases/invoices/ivcase_goldens.h"
#include "tools/parity/cases/invoices/golden_empty.h"
#include "tools/parity/cases/invoices/golden_sweep_empty.h"
#include "tools/parity/cases/invoices/golden_sweep_typical.h"
#include "tools/parity/cases/invoices/golden_sweep_full_a.h"
#include "tools/parity/cases/invoices/golden_sweep_full_b.h"
#include "tools/parity/cases/invoices/golden_sweep_full_c.h"
#include "tools/parity/cases/invoices/golden_sweep_full_d.h"
#include "tools/parity/cases/invoices/golden_sweep_full_e.h"
#include "tools/parity/cases/invoices/golden_sweep_full_f.h"
#include "tools/parity/cases/invoices/golden_sweep_full_g.h"
#include "tools/parity/cases/invoices/golden_sweep_full_h.h"
#include "tools/parity/cases/invoices/golden_sweep_full_i.h"
#include "tools/parity/cases/invoices/golden_args.h"
#include "tools/parity/cases/invoices/golden_files.h"
#include "tools/parity/cases/invoices/golden_readings.h"
#include "tools/parity/cases/invoices/golden_corrections.h"
#include "tools/parity/cases/invoices/golden_links.h"
#include "tools/parity/cases/invoices/golden_gets.h"
#include "tools/parity/cases/invoices/golden_lists.h"
#include "tools/parity/cases/invoices/golden_examples.h"
#include "tools/parity/cases/invoices/golden_budget.h"
#include "tools/parity/cases/invoices/golden_watch.h"
#include "tools/parity/cases/invoices/golden_held.h"
#include "tools/parity/cases/invoices/golden_held_text.h"

typedef struct golden_row {
    const char *group;
    const unsigned char *bytes;
    const size_t *length;
} golden_row;

static const golden_row rows[] = {
    {"empty", ivcase_golden_empty, &ivcase_golden_empty_len},
    {"sweep_empty", ivcase_golden_sweep_empty, &ivcase_golden_sweep_empty_len},
    {"sweep_typical", ivcase_golden_sweep_typical, &ivcase_golden_sweep_typical_len},
    {"sweep_full_a", ivcase_golden_sweep_full_a, &ivcase_golden_sweep_full_a_len},
    {"sweep_full_b", ivcase_golden_sweep_full_b, &ivcase_golden_sweep_full_b_len},
    {"sweep_full_c", ivcase_golden_sweep_full_c, &ivcase_golden_sweep_full_c_len},
    {"sweep_full_d", ivcase_golden_sweep_full_d, &ivcase_golden_sweep_full_d_len},
    {"sweep_full_e", ivcase_golden_sweep_full_e, &ivcase_golden_sweep_full_e_len},
    {"sweep_full_f", ivcase_golden_sweep_full_f, &ivcase_golden_sweep_full_f_len},
    {"sweep_full_g", ivcase_golden_sweep_full_g, &ivcase_golden_sweep_full_g_len},
    {"sweep_full_h", ivcase_golden_sweep_full_h, &ivcase_golden_sweep_full_h_len},
    {"sweep_full_i", ivcase_golden_sweep_full_i, &ivcase_golden_sweep_full_i_len},
    {"args", ivcase_golden_args, &ivcase_golden_args_len},
    {"files", ivcase_golden_files, &ivcase_golden_files_len},
    {"readings", ivcase_golden_readings, &ivcase_golden_readings_len},
    {"corrections", ivcase_golden_corrections, &ivcase_golden_corrections_len},
    {"links", ivcase_golden_links, &ivcase_golden_links_len},
    {"gets", ivcase_golden_gets, &ivcase_golden_gets_len},
    {"lists", ivcase_golden_lists, &ivcase_golden_lists_len},
    {"examples", ivcase_golden_examples, &ivcase_golden_examples_len},
    {"budget", ivcase_golden_budget, &ivcase_golden_budget_len},
    {"watch", ivcase_golden_watch, &ivcase_golden_watch_len},
    {"held", ivcase_golden_held, &ivcase_golden_held_len},
    {"held_text", ivcase_golden_held_text, &ivcase_golden_held_text_len},
};

bool ivcase_golden_of(const char *group, core_str_t *bundle) {
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        if (strcmp(rows[index].group, group) == 0) {
            *bundle = (core_str_t){(const char *)rows[index].bytes, *rows[index].length};
            return true;
        }
    }
    return false;
}
