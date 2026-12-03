#include "systems/money/pos/catalog/pos_catalog.h"

static const ev_field pos_category_set_fields[] = {
    {.name = "group", .scalar = EV_U32, .offset = offsetof(pos_category_set, group), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "order", .scalar = EV_I32, .offset = offsetof(pos_category_set, order), .count = 1},
    {.name = "stand", .scalar = EV_U32, .offset = offsetof(pos_category_set, stand), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(pos_category_set, flags), .count = 1,
     .bounded = true, .low = 0, .high = POS_CATEGORY_SET_FLAGS_ALL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(pos_category_set, reserved), .count = 3},
    {.name = "stand_name", .scalar = EV_CHAR, .offset = offsetof(pos_category_set, stand_name), .count = 52},
};

static const ev_field pos_category_group_id_fields[] = {
    {.name = "group", .scalar = EV_U32, .offset = offsetof(pos_group_id, group), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(pos_group_id, reserved), .count = 1},
};

static const ev_field pos_category_change_set_fields[] = {
    {.name = "change", .scalar = EV_U32, .offset = offsetof(pos_category_change_set, change), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "rev", .scalar = EV_U32, .offset = offsetof(pos_category_change_set, rev), .count = 1},
    {.name = "group", .scalar = EV_U32, .offset = offsetof(pos_category_change_set, group), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "order", .scalar = EV_U16, .offset = offsetof(pos_category_change_set, order), .count = 1,
     .bounded = true, .low = 0, .high = POS_CATEGORY_ORDER_MAX},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(pos_category_change_set, kind), .count = 1,
     .bounded = true, .low = POS_CHANGE_ADD, .high = POS_CHANGE_UPDATE},
    {.name = "mask", .scalar = EV_U8, .offset = offsetof(pos_category_change_set, mask), .count = 1,
     .bounded = true, .low = 0, .high = POS_CATEGORY_FIELDS_ALL},
    {.name = "name", .scalar = EV_CHAR, .offset = offsetof(pos_category_change_set, name), .count = 56},
};

static const ev_field pos_category_applied_fields[] = {
    {.name = "change", .scalar = EV_U32, .offset = offsetof(pos_category_applied, change), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "rev", .scalar = EV_U32, .offset = offsetof(pos_category_applied, rev), .count = 1},
    {.name = "group", .scalar = EV_U32, .offset = offsetof(pos_category_applied, group), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "pos_group", .scalar = EV_U32, .offset = offsetof(pos_category_applied, pos_group), .count = 1},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(pos_category_applied, outcome), .count = 1,
     .bounded = true, .low = POS_APPLIED_DONE, .high = POS_APPLIED_STILL_WAITING},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(pos_category_applied, reserved), .count = 7},
};

static const ev_field pos_category_failed_fields[] = {
    {.name = "change", .scalar = EV_U32, .offset = offsetof(pos_failure, change), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "rev", .scalar = EV_U32, .offset = offsetof(pos_failure, rev), .count = 1},
    {.name = "reason", .scalar = EV_CHAR, .offset = offsetof(pos_failure, reason), .count = 64},
};

const ev_entry pos_category_set_entry = {
    .name = "pos.category_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_category_set), .fields = pos_category_set_fields,
    .field_count = sizeof pos_category_set_fields / sizeof pos_category_set_fields[0]};

const ev_entry pos_category_gone_entry = {
    .name = "pos.category_gone", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_group_id), .fields = pos_category_group_id_fields,
    .field_count = sizeof pos_category_group_id_fields / sizeof pos_category_group_id_fields[0]};

const ev_entry pos_category_change_set_entry = {
    .name = "pos.category_change_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_category_change_set), .fields = pos_category_change_set_fields,
    .field_count = sizeof pos_category_change_set_fields / sizeof pos_category_change_set_fields[0]};

const ev_entry pos_category_applied_entry = {
    .name = "pos.category_applied", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_category_applied), .fields = pos_category_applied_fields,
    .field_count = sizeof pos_category_applied_fields / sizeof pos_category_applied_fields[0]};

const ev_entry pos_category_failed_entry = {
    .name = "pos.category_failed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_failure), .fields = pos_category_failed_fields,
    .field_count = sizeof pos_category_failed_fields / sizeof pos_category_failed_fields[0]};

const ev_entry pos_category_dropped_entry = {
    .name = "pos.category_dropped", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_group_id), .fields = pos_category_group_id_fields,
    .field_count = sizeof pos_category_group_id_fields / sizeof pos_category_group_id_fields[0]};
