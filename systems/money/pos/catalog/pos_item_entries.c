#include "systems/money/pos/catalog/pos_catalog.h"

static const ev_field pos_item_set_fields[] = {
    {.name = "key", .scalar = EV_U32, .offset = offsetof(pos_item_set, key), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "pos_id", .scalar = EV_U32, .offset = offsetof(pos_item_set, pos_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "price_cents", .scalar = EV_I32, .offset = offsetof(pos_item_set, price_cents), .count = 1},
    {.name = "tax_group", .scalar = EV_U32, .offset = offsetof(pos_item_set, tax_group), .count = 1},
    {.name = "unit", .scalar = EV_U32, .offset = offsetof(pos_item_set, unit), .count = 1},
    {.name = "groups", .scalar = EV_U32, .offset = offsetof(pos_item_set, groups), .count = 4},
    {.name = "n_groups", .scalar = EV_U8, .offset = offsetof(pos_item_set, n_groups), .count = 1,
     .bounded = true, .low = 0, .high = POS_ITEM_GROUPS},
    {.name = "status", .scalar = EV_U8, .offset = offsetof(pos_item_set, status), .count = 1,
     .bounded = true, .low = 0, .high = POS_STATUS_DELETED},
    {.name = "forbid", .scalar = EV_U8, .offset = offsetof(pos_item_set, forbid), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(pos_item_set, flags), .count = 1,
     .bounded = true, .low = 0, .high = POS_ITEM_SET_FLAGS_ALL},
    {.name = "inv", .scalar = EV_CHAR, .offset = offsetof(pos_item_set, inv), .count = 20},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(pos_item_set, reserved), .count = 1},
};

static const ev_field pos_item_named_fields[] = {
    {.name = "key", .scalar = EV_U32, .offset = offsetof(pos_item_named, key), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(pos_item_named, flags), .count = 1,
     .bounded = true, .low = 0, .high = POS_ITEM_NAMED_FLAGS_ALL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(pos_item_named, reserved), .count = 3},
    {.name = "name", .scalar = EV_CHAR, .offset = offsetof(pos_item_named, name), .count = 56},
};

static const ev_field pos_key_fields[] = {
    {.name = "key", .scalar = EV_U32, .offset = offsetof(pos_key, key), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(pos_key, reserved), .count = 1},
};

static const ev_field pos_group_set_fields[] = {
    {.name = "group", .scalar = EV_U32, .offset = offsetof(pos_group, group), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(pos_group, flags), .count = 1,
     .bounded = true, .low = 0, .high = POS_FLAG_NAME_CUT},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(pos_group, reserved), .count = 3},
    {.name = "name", .scalar = EV_CHAR, .offset = offsetof(pos_group, name), .count = 56},
};

static const ev_field pos_group_id_fields[] = {
    {.name = "group", .scalar = EV_U32, .offset = offsetof(pos_group_id, group), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(pos_group_id, reserved), .count = 1},
};

static const ev_field pos_rejected_fields[] = {
    {.name = "command", .scalar = EV_U16, .offset = offsetof(pos_rejected, command), .count = 1,
     .bounded = true, .low = POS_COMMAND_FIRST, .high = POS_COMMAND_LAST},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(pos_rejected, reason), .count = 1,
     .bounded = true, .low = 1, .high = POS_REJECT_NOT_DISCARDABLE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(pos_rejected, reserved), .count = 1},
    {.name = "key", .scalar = EV_U32, .offset = offsetof(pos_rejected, key), .count = 1},
    {.name = "other", .scalar = EV_U32, .offset = offsetof(pos_rejected, other), .count = 1},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(pos_rejected, change), .count = 1},
    {.name = "pos_id", .scalar = EV_U32, .offset = offsetof(pos_rejected, pos_id), .count = 1},
    {.name = "reserved2", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(pos_rejected, reserved2), .count = 1},
};

const ev_entry pos_item_set_entry = {
    .name = "pos.item_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_item_set), .fields = pos_item_set_fields,
    .field_count = sizeof pos_item_set_fields / sizeof pos_item_set_fields[0]};

const ev_entry pos_item_named_entry = {
    .name = "pos.item_named", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_item_named), .fields = pos_item_named_fields,
    .field_count = sizeof pos_item_named_fields / sizeof pos_item_named_fields[0]};

const ev_entry pos_item_gone_entry = {
    .name = "pos.item_gone", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_key), .fields = pos_key_fields,
    .field_count = sizeof pos_key_fields / sizeof pos_key_fields[0]};

const ev_entry pos_item_dropped_entry = {
    .name = "pos.item_dropped", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_key), .fields = pos_key_fields,
    .field_count = sizeof pos_key_fields / sizeof pos_key_fields[0]};

const ev_entry pos_group_set_entry = {
    .name = "pos.group_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_group), .fields = pos_group_set_fields,
    .field_count = sizeof pos_group_set_fields / sizeof pos_group_set_fields[0]};

const ev_entry pos_group_dropped_entry = {
    .name = "pos.group_dropped", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_group_id), .fields = pos_group_id_fields,
    .field_count = sizeof pos_group_id_fields / sizeof pos_group_id_fields[0]};

const ev_entry pos_rejected_entry = {
    .name = "pos.rejected", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_rejected), .fields = pos_rejected_fields,
    .field_count = sizeof pos_rejected_fields / sizeof pos_rejected_fields[0]};
