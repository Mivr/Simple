#ifndef SYSTEMS_MONEY_POS_CATALOG_POS_CALLS_H
#define SYSTEMS_MONEY_POS_CATALOG_POS_CALLS_H

#include <stddef.h>
#include <stdint.h>
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/money/pos/catalog/pos_limits.h"

typedef struct {
    call_request call;
    int32_t price_cents;
    uint32_t group;
    uint32_t tax_group;
    uint32_t unit;
    char name[POS_NAME_BYTES];
} pos_request_add;

typedef struct {
    call_request call;
    uint32_t key;
    int32_t price_cents;
    uint32_t group;
    uint8_t mask;
    uint8_t forbid;
    uint8_t reserved[2];
    char name[POS_NAME_BYTES];
} pos_request_change;

typedef struct {
    call_request call;
    uint32_t order;
    uint8_t mask;
    uint8_t reserved[3];
    char name[POS_NAME_BYTES];
} pos_request_category_add;

typedef struct {
    call_request call;
    uint32_t group;
    uint16_t order;
    uint8_t mask;
    uint8_t reserved;
    char name[POS_NAME_BYTES];
} pos_request_category_change;

typedef struct {
    call_request call;
    uint32_t group;
    uint32_t reserved;
} pos_request_category_discard;

typedef struct {
    call_request call;
    uint32_t key;
    uint32_t other;
    uint32_t group;
    uint32_t tax_group;
    uint32_t unit;
    uint32_t offset;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t reason;
    uint8_t include_retired;
    uint8_t reserved[3];
} pos_answered_products;

typedef struct {
    call_request call;
    uint32_t group;
    uint32_t other;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t reason;
    uint8_t reserved[4];
} pos_answered_categories;

typedef struct {
    uint32_t person;
    uint16_t toolset;
    uint16_t tool;
} pos_imported_call;

_Static_assert(sizeof(pos_request_add) == 104, "pos_request_add is 104 bytes");
_Static_assert(offsetof(pos_request_add, unit) == 44, "pos_request_add.unit is at 44");
_Static_assert(offsetof(pos_request_add, name) == 48, "pos_request_add.name is at 48");
_Static_assert(sizeof(pos_request_change) == 104, "pos_request_change is 104 bytes");
_Static_assert(offsetof(pos_request_change, reserved) == 46, "pos_request_change.reserved is at 46");
_Static_assert(offsetof(pos_request_change, name) == 48, "pos_request_change.name is at 48");
_Static_assert(sizeof(pos_request_category_add) == 96, "pos_request_category_add is 96 bytes");
_Static_assert(offsetof(pos_request_category_add, reserved) == 37, "pos_request_category_add.reserved is at 37");
_Static_assert(offsetof(pos_request_category_add, name) == 40, "pos_request_category_add.name is at 40");
_Static_assert(sizeof(pos_request_category_change) == 96, "pos_request_category_change is 96 bytes");
_Static_assert(offsetof(pos_request_category_change, reserved) == 39, "pos_request_category_change.reserved is at 39");
_Static_assert(offsetof(pos_request_category_change, name) == 40, "pos_request_category_change.name is at 40");
_Static_assert(sizeof(pos_request_category_discard) == 40, "pos_request_category_discard is 40 bytes");
_Static_assert(sizeof(pos_answered_products) == 64, "pos_answered_products is 64 bytes");
_Static_assert(offsetof(pos_answered_products, include_retired) == 60, "pos_answered_products.include_retired is at 60");
_Static_assert(offsetof(pos_answered_products, reserved) == 61, "pos_answered_products.reserved is at 61");
_Static_assert(sizeof(pos_answered_categories) == 48, "pos_answered_categories is 48 bytes");
_Static_assert(offsetof(pos_answered_categories, reason) == 43, "pos_answered_categories.reason is at 43");
_Static_assert(offsetof(pos_answered_categories, reserved) == 44, "pos_answered_categories.reserved is at 44");
_Static_assert(sizeof(pos_imported_call) == 8, "pos_imported_call is 8 bytes");
_Static_assert(offsetof(pos_imported_call, toolset) == 4, "pos_imported_call.toolset is at 4");
_Static_assert(offsetof(pos_imported_call, tool) == 6, "pos_imported_call.tool is at 6");

#endif
