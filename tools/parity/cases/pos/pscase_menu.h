#ifndef TOOLS_PARITY_CASES_POS_PSCASE_MENU_H
#define TOOLS_PARITY_CASES_POS_PSCASE_MENU_H

#include <stddef.h>
#include <stdint.h>

typedef struct pscase_group_row {
    uint32_t group;
    int32_t order;
    uint32_t stand;
    const char *name;
    const char *stand_name;
} pscase_group_row;

typedef struct pscase_item_row {
    uint32_t key;
    uint32_t pos_id;
    int32_t price_cents;
    uint32_t tax_group;
    uint32_t unit;
    uint32_t groups[4];
    uint8_t group_count;
    uint8_t status;
    uint8_t forbid;
    uint8_t flags;
    uint8_t name_flags;
    const char *inventory;
    const char *name;
} pscase_item_row;

typedef struct pscase_change_row {
    uint32_t change;
    uint32_t key;
    int32_t price_cents;
    uint32_t group;
    uint32_t tax_group;
    uint32_t unit;
    uint8_t kind;
    uint8_t mask;
    uint8_t forbid;
    const char *name;
    const char *failure;
} pscase_change_row;

typedef struct pscase_category_change_row {
    uint32_t change;
    uint32_t group;
    uint16_t order;
    uint8_t kind;
    uint8_t mask;
    const char *name;
    const char *failure;
} pscase_category_change_row;

extern const pscase_group_row pscase_group_rows[];
extern const size_t pscase_group_count;
extern const pscase_item_row pscase_item_rows[];
extern const size_t pscase_item_count;
extern const uint32_t pscase_gone_items[];
extern const size_t pscase_gone_item_count;
extern const uint32_t pscase_gone_groups[];
extern const size_t pscase_gone_group_count;
extern const pscase_change_row pscase_change_rows[];
extern const size_t pscase_change_count;
extern const pscase_category_change_row pscase_category_change_rows[];
extern const size_t pscase_category_change_count;

#endif
