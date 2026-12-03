#include "systems/money/pos/catalog/pos_catalog.h"

static const ev_field pos_put_item_fields[] = {
    {.name = "pos_id", .scalar = EV_U32, .offset = offsetof(pos_put_item, pos_id), .count = 1},
    {.name = "prev_pos_id", .scalar = EV_U32, .offset = offsetof(pos_put_item, prev_pos_id), .count = 1},
    {.name = "price_cents", .scalar = EV_I32, .offset = offsetof(pos_put_item, price_cents), .count = 1},
    {.name = "tax_group", .scalar = EV_U32, .offset = offsetof(pos_put_item, tax_group), .count = 1},
    {.name = "unit", .scalar = EV_U32, .offset = offsetof(pos_put_item, unit), .count = 1},
    {.name = "groups", .scalar = EV_U32, .offset = offsetof(pos_put_item, groups), .count = 4},
    {.name = "n_groups", .scalar = EV_U8, .offset = offsetof(pos_put_item, n_groups), .count = 1},
    {.name = "status", .scalar = EV_U8, .offset = offsetof(pos_put_item, status), .count = 1},
    {.name = "forbid", .scalar = EV_U8, .offset = offsetof(pos_put_item, forbid), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(pos_put_item, flags), .count = 1},
    {.name = "inv", .scalar = EV_CHAR, .offset = offsetof(pos_put_item, inv), .count = 20},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(pos_put_item, reserved), .count = 1},
};

static const ev_field pos_put_item_name_fields[] = {
    {.name = "pos_id", .scalar = EV_U32, .offset = offsetof(pos_put_name, pos_id), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(pos_put_name, flags), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(pos_put_name, reserved), .count = 3},
    {.name = "name", .scalar = EV_CHAR, .offset = offsetof(pos_put_name, name), .count = 56},
};

static const ev_field pos_put_group_fields[] = {
    {.name = "group", .scalar = EV_U32, .offset = offsetof(pos_group, group), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(pos_group, flags), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(pos_group, reserved), .count = 3},
    {.name = "name", .scalar = EV_CHAR, .offset = offsetof(pos_group, name), .count = 56},
};

static const ev_field pos_pull_complete_fields[] = {
    {.name = "last_pos_id", .scalar = EV_U32, .offset = offsetof(pos_pull_complete, last_pos_id), .count = 1},
    {.name = "count", .scalar = EV_U32, .offset = offsetof(pos_pull_complete, count), .count = 1},
};

static const ev_field pos_put_category_fields[] = {
    {.name = "group", .scalar = EV_U32, .offset = offsetof(pos_put_category, group), .count = 1},
    {.name = "prev_group", .scalar = EV_U32, .offset = offsetof(pos_put_category, prev_group), .count = 1},
    {.name = "order", .scalar = EV_I32, .offset = offsetof(pos_put_category, order), .count = 1},
    {.name = "stand", .scalar = EV_U32, .offset = offsetof(pos_put_category, stand), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(pos_put_category, flags), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(pos_put_category, reserved), .count = 3},
    {.name = "stand_name", .scalar = EV_CHAR, .offset = offsetof(pos_put_category, stand_name), .count = 52},
};

static const ev_field pos_categories_complete_fields[] = {
    {.name = "last_group", .scalar = EV_U32, .offset = offsetof(pos_categories_complete, last_group), .count = 1},
    {.name = "count", .scalar = EV_U32, .offset = offsetof(pos_categories_complete, count), .count = 1},
};

static const ev_field pos_change_done_fields[] = {
    {.name = "change", .scalar = EV_U32, .offset = offsetof(pos_change_done, change), .count = 1},
    {.name = "rev", .scalar = EV_U32, .offset = offsetof(pos_change_done, rev), .count = 1},
    {.name = "pos_id", .scalar = EV_U32, .offset = offsetof(pos_change_done, pos_id), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(pos_change_done, reserved), .count = 1},
};

static const ev_field pos_refused_fields[] = {
    {.name = "change", .scalar = EV_U32, .offset = offsetof(pos_failure, change), .count = 1},
    {.name = "rev", .scalar = EV_U32, .offset = offsetof(pos_failure, rev), .count = 1},
    {.name = "reason", .scalar = EV_CHAR, .offset = offsetof(pos_failure, reason), .count = 64},
};

static const ev_field pos_category_done_fields[] = {
    {.name = "change", .scalar = EV_U32, .offset = offsetof(pos_category_done, change), .count = 1},
    {.name = "rev", .scalar = EV_U32, .offset = offsetof(pos_category_done, rev), .count = 1},
    {.name = "group", .scalar = EV_U32, .offset = offsetof(pos_category_done, group), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(pos_category_done, reserved), .count = 1},
};

const ev_entry pos_put_item_entry = {
    .name = "pos.put_item", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_put_item), .fields = pos_put_item_fields,
    .field_count = sizeof pos_put_item_fields / sizeof pos_put_item_fields[0]};

const ev_entry pos_put_item_name_entry = {
    .name = "pos.put_item_name", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_put_name), .fields = pos_put_item_name_fields,
    .field_count = sizeof pos_put_item_name_fields / sizeof pos_put_item_name_fields[0]};

const ev_entry pos_put_group_entry = {
    .name = "pos.put_group", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_group), .fields = pos_put_group_fields,
    .field_count = sizeof pos_put_group_fields / sizeof pos_put_group_fields[0]};

const ev_entry pos_pull_complete_entry = {
    .name = "pos.pull_complete", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_pull_complete), .fields = pos_pull_complete_fields,
    .field_count = sizeof pos_pull_complete_fields / sizeof pos_pull_complete_fields[0]};

const ev_entry pos_put_category_entry = {
    .name = "pos.put_category", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_put_category), .fields = pos_put_category_fields,
    .field_count = sizeof pos_put_category_fields / sizeof pos_put_category_fields[0]};

const ev_entry pos_put_category_name_entry = {
    .name = "pos.put_category_name", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_group), .fields = pos_put_group_fields,
    .field_count = sizeof pos_put_group_fields / sizeof pos_put_group_fields[0]};

const ev_entry pos_categories_complete_entry = {
    .name = "pos.categories_complete", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_categories_complete), .fields = pos_categories_complete_fields,
    .field_count = sizeof pos_categories_complete_fields / sizeof pos_categories_complete_fields[0]};

const ev_entry pos_change_done_entry = {
    .name = "pos.change_done", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_change_done), .fields = pos_change_done_fields,
    .field_count = sizeof pos_change_done_fields / sizeof pos_change_done_fields[0]};

const ev_entry pos_change_refused_entry = {
    .name = "pos.change_refused", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_failure), .fields = pos_refused_fields,
    .field_count = sizeof pos_refused_fields / sizeof pos_refused_fields[0]};

const ev_entry pos_category_done_entry = {
    .name = "pos.category_done", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_category_done), .fields = pos_category_done_fields,
    .field_count = sizeof pos_category_done_fields / sizeof pos_category_done_fields[0]};

const ev_entry pos_category_refused_entry = {
    .name = "pos.category_refused", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_failure), .fields = pos_refused_fields,
    .field_count = sizeof pos_refused_fields / sizeof pos_refused_fields[0]};
