#ifndef SYSTEMS_MONEY_POS_VIEW_PRODUCTS_TESTS_VIEW_PRODUCTS_MODEL_H
#define SYSTEMS_MONEY_POS_VIEW_PRODUCTS_TESTS_VIEW_PRODUCTS_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/items/items.h"

enum { VM_TEXT_CAP = 70000, VM_BUDGET = 24000, VM_RESERVE = 128, VM_IDS = 512 };

typedef struct vm_input {
    const pos_answered_products *answered;
    const unsigned char *tail;
    uint32_t tail_bytes;
    const items_menu *menu;
    bool scratch;
} vm_input;

typedef struct vm_model {
    char text[VM_TEXT_CAP];
    size_t used;
    bool is_error;
    vm_input input;
    uint32_t ids[VM_IDS];
} vm_model;

void view_products_vm_render(vm_model *model, const vm_input *input);
void view_products_vm_put(vm_model *model, const char *bytes, size_t length);
void vm_words(vm_model *model, const char *words);
void view_products_vm_number(vm_model *model, uint64_t value);
void vm_amount(vm_model *model, int32_t cents);
void vm_user(vm_model *model, core_str_t text);
void vm_product_id(vm_model *model, uint32_t pos_id, uint32_t key);
void vm_category_id(vm_model *model, uint32_t group);
void vm_group(vm_model *model, uint32_t group);
void vm_reason(vm_model *model, core_str_t reason);
void vm_product_line(vm_model *model, const items_view *shown);
void vm_key_line(vm_model *model, uint32_t key);
void vm_requested(vm_model *model, const items_change_info *change);
void vm_refusal(vm_model *model);
void vm_list(vm_model *model);
void vm_change(vm_model *model);
bool view_products_vm_fits(const vm_model *model, size_t left_after);

#endif
