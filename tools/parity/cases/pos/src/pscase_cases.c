#include "tools/parity/cases/pos/pscase_cases.h"

#include <string.h>

#include "tools/parity/cases/pos/case_empty_menu.h"
#include "tools/parity/cases/pos/case_notes_unreachable.h"
#include "tools/parity/cases/pos/case_tools_and_initialize.h"
#include "tools/parity/cases/pos/case_menu_reads.h"
#include "tools/parity/cases/pos/case_add_products.h"
#include "tools/parity/cases/pos/case_change_products.h"
#include "tools/parity/cases/pos/case_category_writes.h"
#include "tools/parity/cases/pos/case_product_args.h"
#include "tools/parity/cases/pos/case_category_args.h"
#include "tools/parity/cases/pos/case_paging.h"

const pscase_def pscase_cases[] = {
    {"empty", PSCASE_TYPICAL, PSCASE_FROM_FILE, PSCASE_COMPARE_STEPS,
     pscase_case_empty_menu, &pscase_case_empty_menu_len, NULL, "-typical"},
    {"notes", PSCASE_EMPTY, PSCASE_FROM_FILE, PSCASE_COMPARE_STEPS,
     pscase_case_notes_unreachable, &pscase_case_notes_unreachable_len, NULL, "-empty"},
    {"tools", PSCASE_EMPTY, PSCASE_FROM_FILE, PSCASE_COMPARE_TOOLS_LIST,
     pscase_case_tools_and_initialize, &pscase_case_tools_and_initialize_len, NULL, "-empty"},
    {"reads", PSCASE_MENU, PSCASE_FROM_FILE, PSCASE_COMPARE_STEPS,
     pscase_case_menu_reads, &pscase_case_menu_reads_len, NULL, "-menu"},
    {"products_add", PSCASE_MENU, PSCASE_FROM_FILE, PSCASE_COMPARE_STEPS,
     pscase_case_add_products, &pscase_case_add_products_len, NULL, "-menu"},
    {"products_change", PSCASE_MENU, PSCASE_FROM_FILE, PSCASE_COMPARE_STEPS,
     pscase_case_change_products, &pscase_case_change_products_len, NULL, "-menu"},
    {"categories", PSCASE_MENU, PSCASE_FROM_FILE, PSCASE_COMPARE_STEPS,
     pscase_case_category_writes, &pscase_case_category_writes_len, NULL, "-menu"},
    {"args_products", PSCASE_MENU, PSCASE_FROM_FILE, PSCASE_COMPARE_STEPS,
     pscase_case_product_args, &pscase_case_product_args_len, NULL, "-menu"},
    {"args_categories", PSCASE_MENU, PSCASE_FROM_FILE, PSCASE_COMPARE_STEPS,
     pscase_case_category_args, &pscase_case_category_args_len, NULL, "-menu"},
    {"bulk", PSCASE_BULK, PSCASE_FROM_FILE, PSCASE_COMPARE_STEPS,
     pscase_case_paging, &pscase_case_paging_len, NULL, "-bulk"},
    {"sweep_typical", PSCASE_TYPICAL, PSCASE_FROM_SWEEP, PSCASE_COMPARE_STEPS,
     NULL, NULL, "pos.list_products", "-typical"},
    {"sweep_typical", PSCASE_TYPICAL, PSCASE_FROM_SWEEP, PSCASE_COMPARE_STEPS,
     NULL, NULL, "pos.list_categories", "-typical"},
    {"sweep_typical", PSCASE_TYPICAL, PSCASE_FROM_SWEEP, PSCASE_COMPARE_STEPS,
     NULL, NULL, "pos.add_product", "-typical"},
    {"sweep_typical", PSCASE_TYPICAL, PSCASE_FROM_SWEEP, PSCASE_COMPARE_STEPS,
     NULL, NULL, "pos.update_product", "-typical"},
    {"sweep_typical", PSCASE_TYPICAL, PSCASE_FROM_SWEEP, PSCASE_COMPARE_STEPS,
     NULL, NULL, "pos.remove_product", "-typical"},
    {"sweep_typical", PSCASE_TYPICAL, PSCASE_FROM_SWEEP, PSCASE_COMPARE_STEPS,
     NULL, NULL, "pos.restore_product", "-typical"},
    {"sweep_typical", PSCASE_TYPICAL, PSCASE_FROM_SWEEP, PSCASE_COMPARE_STEPS,
     NULL, NULL, "pos.check_changes", "-typical"},
    {"sweep_typical", PSCASE_TYPICAL, PSCASE_FROM_SWEEP, PSCASE_COMPARE_STEPS,
     NULL, NULL, "pos.add_category", "-typical"},
    {"sweep_typical", PSCASE_TYPICAL, PSCASE_FROM_SWEEP, PSCASE_COMPARE_STEPS,
     NULL, NULL, "pos.update_category", "-typical"},
    {"sweep_typical", PSCASE_TYPICAL, PSCASE_FROM_SWEEP, PSCASE_COMPARE_STEPS,
     NULL, NULL, "pos.remove_category", "-typical"},
    {"sweep_menu", PSCASE_MENU, PSCASE_FROM_SWEEP, PSCASE_COMPARE_STEPS,
     NULL, NULL, "pos.list_products", "-menu"},
    {"sweep_menu", PSCASE_MENU, PSCASE_FROM_SWEEP, PSCASE_COMPARE_STEPS,
     NULL, NULL, "pos.list_categories", "-menu"},
    {"sweep_menu", PSCASE_MENU, PSCASE_FROM_SWEEP, PSCASE_COMPARE_STEPS,
     NULL, NULL, "pos.add_product", "-menu"},
    {"sweep_menu", PSCASE_MENU, PSCASE_FROM_SWEEP, PSCASE_COMPARE_STEPS,
     NULL, NULL, "pos.update_product", "-menu"},
    {"sweep_menu", PSCASE_MENU, PSCASE_FROM_SWEEP, PSCASE_COMPARE_STEPS,
     NULL, NULL, "pos.remove_product", "-menu"},
    {"sweep_menu", PSCASE_MENU, PSCASE_FROM_SWEEP, PSCASE_COMPARE_STEPS,
     NULL, NULL, "pos.restore_product", "-menu"},
    {"sweep_menu", PSCASE_MENU, PSCASE_FROM_SWEEP, PSCASE_COMPARE_STEPS,
     NULL, NULL, "pos.check_changes", "-menu"},
    {"sweep_menu", PSCASE_MENU, PSCASE_FROM_SWEEP, PSCASE_COMPARE_STEPS,
     NULL, NULL, "pos.add_category", "-menu"},
    {"sweep_menu", PSCASE_MENU, PSCASE_FROM_SWEEP, PSCASE_COMPARE_STEPS,
     NULL, NULL, "pos.update_category", "-menu"},
    {"sweep_menu", PSCASE_MENU, PSCASE_FROM_SWEEP, PSCASE_COMPARE_STEPS,
     NULL, NULL, "pos.remove_category", "-menu"},
};

const size_t pscase_case_count = sizeof pscase_cases / sizeof pscase_cases[0];

static const char *const group_names[] = {
    "empty",
    "notes",
    "tools",
    "reads",
    "products_add",
    "products_change",
    "categories",
    "args_products",
    "args_categories",
    "bulk",
    "sweep_typical",
    "sweep_menu",
};

bool pscase_has_group(const char *group) {
    for (size_t index = 0; index < sizeof group_names / sizeof group_names[0]; index++) {
        if (strcmp(group_names[index], group) == 0) {
            return true;
        }
    }
    return false;
}
