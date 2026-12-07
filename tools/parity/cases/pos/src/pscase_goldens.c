#include <string.h>

#include "tools/parity/cases/pos/pscase_goldens.h"
#include "tools/parity/cases/pos/golden_empty.h"
#include "tools/parity/cases/pos/golden_notes.h"
#include "tools/parity/cases/pos/golden_tools.h"
#include "tools/parity/cases/pos/golden_reads.h"
#include "tools/parity/cases/pos/golden_products_add.h"
#include "tools/parity/cases/pos/golden_products_change.h"
#include "tools/parity/cases/pos/golden_categories.h"
#include "tools/parity/cases/pos/golden_args_products.h"
#include "tools/parity/cases/pos/golden_args_categories.h"
#include "tools/parity/cases/pos/golden_bulk.h"
#include "tools/parity/cases/pos/golden_sweep_typical.h"
#include "tools/parity/cases/pos/golden_sweep_menu.h"

typedef struct golden_row {
    const char *group;
    const unsigned char *bytes;
    const size_t *length;
} golden_row;

static const golden_row rows[] = {
    {"empty", pscase_golden_empty, &pscase_golden_empty_len},
    {"notes", pscase_golden_notes, &pscase_golden_notes_len},
    {"tools", pscase_golden_tools, &pscase_golden_tools_len},
    {"reads", pscase_golden_reads, &pscase_golden_reads_len},
    {"products_add", pscase_golden_products_add, &pscase_golden_products_add_len},
    {"products_change", pscase_golden_products_change, &pscase_golden_products_change_len},
    {"categories", pscase_golden_categories, &pscase_golden_categories_len},
    {"args_products", pscase_golden_args_products, &pscase_golden_args_products_len},
    {"args_categories", pscase_golden_args_categories, &pscase_golden_args_categories_len},
    {"bulk", pscase_golden_bulk, &pscase_golden_bulk_len},
    {"sweep_typical", pscase_golden_sweep_typical, &pscase_golden_sweep_typical_len},
    {"sweep_menu", pscase_golden_sweep_menu, &pscase_golden_sweep_menu_len},
};

bool pscase_golden_of(const char *group, core_str_t *bundle) {
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        if (strcmp(rows[index].group, group) == 0) {
            *bundle = (core_str_t){(const char *)rows[index].bytes, *rows[index].length};
            return true;
        }
    }
    return false;
}
