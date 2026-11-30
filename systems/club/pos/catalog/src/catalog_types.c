#include "systems/club/pos/catalog/catalog.h"

enum { POS_TYPE_VERSION = 1 };

const ev_type_t pos_types[] = {
    {POS_PUT_ITEM, POS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_put_item_t), "pos.put_item"},
    {POS_PUT_ITEM_NAME, POS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_put_name_t), "pos.put_item_name"},
    {POS_PUT_GROUP, POS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_group_t), "pos.put_group"},
    {POS_PULL_COMPLETE, POS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_pull_complete_t), "pos.pull_complete"},
    {POS_CHANGE_DONE, POS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_change_done_t), "pos.change_done"},
    {POS_CHANGE_REFUSED, POS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_failure_t), "pos.change_refused"},
    {POS_REQUEST_ADD, POS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_request_add_t), "pos.request_add"},
    {POS_REQUEST_CHANGE, POS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_request_change_t), "pos.request_change"},
    {POS_ITEM_SET, POS_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_item_set_t), "pos.item_set"},
    {POS_ITEM_NAMED, POS_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_item_named_t), "pos.item_named"},
    {POS_ITEM_GONE, POS_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_key_t), "pos.item_gone"},
    {POS_ITEM_DROPPED, POS_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_key_t), "pos.item_dropped"},
    {POS_GROUP_SET, POS_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_group_t), "pos.group_set"},
    {POS_GROUP_DROPPED, POS_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_group_id_t), "pos.group_dropped"},
    {POS_CHANGE_SET, POS_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_change_set_t), "pos.change_set"},
    {POS_CHANGE_NAMED, POS_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_change_named_t), "pos.change_named"},
    {POS_CHANGE_APPLIED, POS_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_change_applied_t), "pos.change_applied"},
    {POS_CHANGE_FAILED, POS_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_failure_t), "pos.change_failed"},
    {POS_REJECTED, POS_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_rejected_t), "pos.rejected"},
    {POS_PUT_CATEGORY, POS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_put_category_t), "pos.put_category"},
    {POS_PUT_CATEGORY_NAME, POS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_group_t), "pos.put_category_name"},
    {POS_CATEGORIES_COMPLETE, POS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_categories_complete_t),
     "pos.categories_complete"},
    {POS_CATEGORY_DONE, POS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_category_done_t), "pos.category_done"},
    {POS_CATEGORY_REFUSED, POS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_failure_t), "pos.category_refused"},
    {POS_REQUEST_CATEGORY_ADD, POS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_request_category_add_t),
     "pos.request_category_add"},
    {POS_REQUEST_CATEGORY_CHANGE, POS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_request_category_change_t),
     "pos.request_category_change"},
    {POS_REQUEST_CATEGORY_DISCARD, POS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_group_id_t),
     "pos.request_category_discard"},
    {POS_CATEGORY_SET, POS_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_category_set_t), "pos.category_set"},
    {POS_CATEGORY_GONE, POS_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_group_id_t), "pos.category_gone"},
    {POS_CATEGORY_CHANGE_SET, POS_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_category_change_set_t),
     "pos.category_change_set"},
    {POS_CATEGORY_APPLIED, POS_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_category_applied_t), "pos.category_applied"},
    {POS_CATEGORY_FAILED, POS_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_failure_t), "pos.category_failed"},
    {POS_CATEGORY_DROPPED, POS_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_group_id_t), "pos.category_dropped"},
};

const size_t pos_n_types = sizeof(pos_types) / sizeof(pos_types[0]);

_Static_assert(sizeof(pos_types) / sizeof(pos_types[0]) == 33, "sixteen commands and seventeen facts");

static const uint16_t pos_command_ids[] = {
    POS_PUT_ITEM,       POS_PUT_ITEM_NAME, POS_PUT_GROUP,   POS_PULL_COMPLETE,
    POS_CHANGE_DONE,    POS_CHANGE_REFUSED, POS_REQUEST_ADD, POS_REQUEST_CHANGE,
    POS_PUT_CATEGORY,   POS_PUT_CATEGORY_NAME, POS_CATEGORIES_COMPLETE, POS_CATEGORY_DONE,
    POS_CATEGORY_REFUSED, POS_REQUEST_CATEGORY_ADD, POS_REQUEST_CATEGORY_CHANGE, POS_REQUEST_CATEGORY_DISCARD,
};

static const uint16_t pos_fact_ids[] = {
    POS_ITEM_SET,   POS_ITEM_NAMED,   POS_ITEM_GONE,      POS_ITEM_DROPPED,  POS_GROUP_SET, POS_GROUP_DROPPED,
    POS_CHANGE_SET, POS_CHANGE_NAMED, POS_CHANGE_APPLIED, POS_CHANGE_FAILED, POS_REJECTED,
    POS_CATEGORY_SET, POS_CATEGORY_GONE, POS_CATEGORY_CHANGE_SET, POS_CATEGORY_APPLIED, POS_CATEGORY_FAILED,
    POS_CATEGORY_DROPPED,
};

static const uint8_t pos_reads[] = {CLUB_SLICE_POS};

static const club_fold_t pos_folds[] = {
    {
        .slice = CLUB_SLICE_POS,
        .bytes = sizeof(pos_slice_t),
        .fn = pos_fold,
        .in = pos_fact_ids,
        .n_in = (uint8_t)(sizeof(pos_fact_ids) / sizeof(pos_fact_ids[0])),
        .name = "pos.catalog_fold",
    },
};

static const club_reactor_t pos_reactors[] = {
    {
        .fn = pos_react,
        .in = pos_command_ids,
        .n_in = (uint8_t)(sizeof(pos_command_ids) / sizeof(pos_command_ids[0])),
        .reads = pos_reads,
        .n_reads = (uint8_t)(sizeof(pos_reads) / sizeof(pos_reads[0])),
        .emits = pos_fact_ids,
        .n_emits = (uint8_t)(sizeof(pos_fact_ids) / sizeof(pos_fact_ids[0])),
        .max_emit = POS_MAX_EMIT,
        .rank = CLUB_RANK_DOMAIN,
        .name = "pos.catalog_react",
    },
};

const club_module_t catalog_module = {
    .name = "catalog",
    .types = pos_types,
    .n_types = (uint16_t)(sizeof(pos_types) / sizeof(pos_types[0])),
    .folds = pos_folds,
    .n_folds = (uint8_t)(sizeof(pos_folds) / sizeof(pos_folds[0])),
    .reactors = pos_reactors,
    .n_reactors = (uint8_t)(sizeof(pos_reactors) / sizeof(pos_reactors[0])),
};

const ev_type_t *pos_type(uint16_t id) {
    size_t index;
    for (index = 0; index < sizeof(pos_types) / sizeof(pos_types[0]); index++) {
        if (pos_types[index].id == id) return &pos_types[index];
    }
    return NULL;
}
