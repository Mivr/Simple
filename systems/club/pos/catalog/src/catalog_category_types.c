#include "systems/club/pos/catalog/src/catalog_internal.h"

enum { POS_CATEGORY_TYPE_VERSION = 1, POS_CATEGORY_TYPE_ROWS = 14 };

const ev_type_t pos_category_type_rows[] = {
    {POS_PUT_CATEGORY, POS_CATEGORY_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_put_category_t), "pos.put_category"},
    {POS_PUT_CATEGORY_NAME, POS_CATEGORY_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_group_t),
     "pos.put_category_name"},
    {POS_CATEGORIES_COMPLETE, POS_CATEGORY_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_categories_complete_t),
     "pos.categories_complete"},
    {POS_CATEGORY_DONE, POS_CATEGORY_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_category_done_t),
     "pos.category_done"},
    {POS_CATEGORY_REFUSED, POS_CATEGORY_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_failure_t),
     "pos.category_refused"},
    {POS_REQUEST_CATEGORY_ADD, POS_CATEGORY_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_request_category_add_t),
     "pos.request_category_add"},
    {POS_REQUEST_CATEGORY_CHANGE, POS_CATEGORY_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_request_category_change_t),
     "pos.request_category_change"},
    {POS_REQUEST_CATEGORY_DISCARD, POS_CATEGORY_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(pos_group_id_t),
     "pos.request_category_discard"},
    {POS_CATEGORY_SET, POS_CATEGORY_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_category_set_t), "pos.category_set"},
    {POS_CATEGORY_GONE, POS_CATEGORY_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_group_id_t), "pos.category_gone"},
    {POS_CATEGORY_CHANGE_SET, POS_CATEGORY_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_category_change_set_t),
     "pos.category_change_set"},
    {POS_CATEGORY_APPLIED, POS_CATEGORY_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_category_applied_t),
     "pos.category_applied"},
    {POS_CATEGORY_FAILED, POS_CATEGORY_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_failure_t), "pos.category_failed"},
    {POS_CATEGORY_DROPPED, POS_CATEGORY_TYPE_VERSION, EV_DURABLE, 0, sizeof(pos_group_id_t),
     "pos.category_dropped"},
};

const size_t pos_category_n_type_rows = sizeof(pos_category_type_rows) / sizeof(pos_category_type_rows[0]);

_Static_assert(sizeof(pos_category_type_rows) / sizeof(pos_category_type_rows[0]) == POS_CATEGORY_TYPE_ROWS,
               "eight category commands and six category facts");
