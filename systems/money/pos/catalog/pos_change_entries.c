#include "systems/money/pos/catalog/pos_catalog.h"

static const ev_field pos_change_set_fields[] = {
    {.name = "change", .scalar = EV_U32, .offset = offsetof(pos_change_set, change), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "rev", .scalar = EV_U32, .offset = offsetof(pos_change_set, rev), .count = 1},
    {.name = "key", .scalar = EV_U32, .offset = offsetof(pos_change_set, key), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "price_cents", .scalar = EV_I32, .offset = offsetof(pos_change_set, price_cents), .count = 1},
    {.name = "group", .scalar = EV_U32, .offset = offsetof(pos_change_set, group), .count = 1},
    {.name = "tax_group", .scalar = EV_U32, .offset = offsetof(pos_change_set, tax_group), .count = 1},
    {.name = "unit", .scalar = EV_U32, .offset = offsetof(pos_change_set, unit), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(pos_change_set, kind), .count = 1,
     .bounded = true, .low = POS_CHANGE_ADD, .high = POS_CHANGE_UPDATE},
    {.name = "mask", .scalar = EV_U8, .offset = offsetof(pos_change_set, mask), .count = 1,
     .bounded = true, .low = 0, .high = POS_FIELDS_ALL},
    {.name = "forbid", .scalar = EV_U8, .offset = offsetof(pos_change_set, forbid), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(pos_change_set, reserved), .count = 1},
};

static const ev_field pos_change_named_fields[] = {
    {.name = "change", .scalar = EV_U32, .offset = offsetof(pos_change_named, change), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(pos_change_named, reserved), .count = 1},
    {.name = "name", .scalar = EV_CHAR, .offset = offsetof(pos_change_named, name), .count = 56},
};

static const ev_field pos_change_applied_fields[] = {
    {.name = "change", .scalar = EV_U32, .offset = offsetof(pos_change_applied, change), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "rev", .scalar = EV_U32, .offset = offsetof(pos_change_applied, rev), .count = 1},
    {.name = "key", .scalar = EV_U32, .offset = offsetof(pos_change_applied, key), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "pos_id", .scalar = EV_U32, .offset = offsetof(pos_change_applied, pos_id), .count = 1},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(pos_change_applied, outcome), .count = 1,
     .bounded = true, .low = POS_APPLIED_DONE, .high = POS_APPLIED_STILL_WAITING},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(pos_change_applied, reserved), .count = 7},
};

static const ev_field pos_failed_fields[] = {
    {.name = "change", .scalar = EV_U32, .offset = offsetof(pos_failure, change), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "rev", .scalar = EV_U32, .offset = offsetof(pos_failure, rev), .count = 1},
    {.name = "reason", .scalar = EV_CHAR, .offset = offsetof(pos_failure, reason), .count = 64},
};

const ev_entry pos_change_set_entry = {
    .name = "pos.change_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_change_set), .fields = pos_change_set_fields,
    .field_count = sizeof pos_change_set_fields / sizeof pos_change_set_fields[0]};

const ev_entry pos_change_named_entry = {
    .name = "pos.change_named", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_change_named), .fields = pos_change_named_fields,
    .field_count = sizeof pos_change_named_fields / sizeof pos_change_named_fields[0]};

const ev_entry pos_change_applied_entry = {
    .name = "pos.change_applied", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_change_applied), .fields = pos_change_applied_fields,
    .field_count = sizeof pos_change_applied_fields / sizeof pos_change_applied_fields[0]};

const ev_entry pos_change_failed_entry = {
    .name = "pos.change_failed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_failure), .fields = pos_failed_fields,
    .field_count = sizeof pos_failed_fields / sizeof pos_failed_fields[0]};
