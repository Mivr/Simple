#ifndef SYSTEMS_MONEY_POS_VIEW_CATEGORIES_TESTS_VIEW_CATEGORIES_MODEL_H
#define SYSTEMS_MONEY_POS_VIEW_CATEGORIES_TESTS_VIEW_CATEGORIES_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/items/items.h"

enum { VCM_TEXT_CAP = 70000, VCM_BUDGET = 24000, VCM_RESERVE = 128, VCM_IDS = 512 };

typedef struct vcm_input {
    const pos_answered_categories *answered;
    const unsigned char *tail;
    uint32_t tail_bytes;
    const items_menu *menu;
    bool scratch;
} vcm_input;

typedef struct vcm_model {
    char text[VCM_TEXT_CAP];
    size_t used;
    bool is_error;
    vcm_input input;
    uint32_t ids[VCM_IDS];
} vcm_model;

void vcm_render(vcm_model *model, const vcm_input *input);
void vcm_put(vcm_model *model, const char *bytes, size_t length);
void vcm_words(vcm_model *model, const char *words);
void vcm_number(vcm_model *model, uint64_t value);
void vcm_amount(vcm_model *model, int32_t cents);
void vcm_user(vcm_model *model, core_str_t text);
void vcm_product_id(vcm_model *model, uint32_t pos_id, uint32_t key);
void vcm_category_id(vcm_model *model, uint32_t group);
void vcm_group(vcm_model *model, uint32_t group);
void vcm_reason(vcm_model *model, core_str_t reason);
void vcm_product_line(vcm_model *model, const items_view *shown);
void vcm_key_line(vcm_model *model, uint32_t key);
bool vcm_fits(const vcm_model *model, size_t left_after);
void vcm_signed(vcm_model *model, int32_t value);
void vcm_category_line(vcm_model *model, const items_category_info *info);
void vcm_group_line(vcm_model *model, uint32_t group);
void vcm_label(vcm_model *model, const items_category_info *info);
void vcm_list(vcm_model *model);
void vcm_refusal(vcm_model *model);
void vcm_not_removable(vcm_model *model);
void vcm_in_use(vcm_model *model);

#endif
