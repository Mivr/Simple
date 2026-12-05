#ifndef SYSTEMS_MONEY_POS_CATALOG_POS_CATALOG_H
#define SYSTEMS_MONEY_POS_CATALOG_POS_CATALOG_H

#include <stddef.h>
#include <stdint.h>
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"
#include "systems/money/pos/catalog/pos_facts.h"
#include "systems/money/pos/catalog/pos_calls.h"

enum { POS_SCOPE = 2 };

enum {
    POS_PUT_ITEM = POS_SCOPE * EV_SCOPE_KINDS + 0,
    POS_PUT_ITEM_NAME = POS_SCOPE * EV_SCOPE_KINDS + 1,
    POS_PUT_GROUP = POS_SCOPE * EV_SCOPE_KINDS + 2,
    POS_PULL_COMPLETE = POS_SCOPE * EV_SCOPE_KINDS + 3,
    POS_PUT_CATEGORY = POS_SCOPE * EV_SCOPE_KINDS + 4,
    POS_PUT_CATEGORY_NAME = POS_SCOPE * EV_SCOPE_KINDS + 5,
    POS_CATEGORIES_COMPLETE = POS_SCOPE * EV_SCOPE_KINDS + 6,
    POS_CHANGE_DONE = POS_SCOPE * EV_SCOPE_KINDS + 7,
    POS_CHANGE_REFUSED = POS_SCOPE * EV_SCOPE_KINDS + 8,
    POS_CATEGORY_DONE = POS_SCOPE * EV_SCOPE_KINDS + 9,
    POS_CATEGORY_REFUSED = POS_SCOPE * EV_SCOPE_KINDS + 10,
    POS_REQUEST_ADD = POS_SCOPE * EV_SCOPE_KINDS + 11,
    POS_REQUEST_CHANGE = POS_SCOPE * EV_SCOPE_KINDS + 12,
    POS_REQUEST_CATEGORY_ADD = POS_SCOPE * EV_SCOPE_KINDS + 13,
    POS_REQUEST_CATEGORY_CHANGE = POS_SCOPE * EV_SCOPE_KINDS + 14,
    POS_REQUEST_CATEGORY_DISCARD = POS_SCOPE * EV_SCOPE_KINDS + 15,
    POS_ITEM_SET = POS_SCOPE * EV_SCOPE_KINDS + 16,
    POS_ITEM_NAMED = POS_SCOPE * EV_SCOPE_KINDS + 17,
    POS_ITEM_GONE = POS_SCOPE * EV_SCOPE_KINDS + 18,
    POS_ITEM_DROPPED = POS_SCOPE * EV_SCOPE_KINDS + 19,
    POS_GROUP_SET = POS_SCOPE * EV_SCOPE_KINDS + 20,
    POS_GROUP_DROPPED = POS_SCOPE * EV_SCOPE_KINDS + 21,
    POS_CHANGE_SET = POS_SCOPE * EV_SCOPE_KINDS + 22,
    POS_CHANGE_NAMED = POS_SCOPE * EV_SCOPE_KINDS + 23,
    POS_CHANGE_APPLIED = POS_SCOPE * EV_SCOPE_KINDS + 24,
    POS_CHANGE_FAILED = POS_SCOPE * EV_SCOPE_KINDS + 25,
    POS_REJECTED = POS_SCOPE * EV_SCOPE_KINDS + 26,
    POS_CATEGORY_SET = POS_SCOPE * EV_SCOPE_KINDS + 27,
    POS_CATEGORY_GONE = POS_SCOPE * EV_SCOPE_KINDS + 28,
    POS_CATEGORY_CHANGE_SET = POS_SCOPE * EV_SCOPE_KINDS + 29,
    POS_CATEGORY_APPLIED = POS_SCOPE * EV_SCOPE_KINDS + 30,
    POS_CATEGORY_FAILED = POS_SCOPE * EV_SCOPE_KINDS + 31,
    POS_CATEGORY_DROPPED = POS_SCOPE * EV_SCOPE_KINDS + 32,
    POS_ANSWERED_PRODUCTS = POS_SCOPE * EV_SCOPE_KINDS + 33,
    POS_ANSWERED_CATEGORIES = POS_SCOPE * EV_SCOPE_KINDS + 34,
    POS_IMPORTED_CALL = POS_SCOPE * EV_SCOPE_KINDS + 35,
    POS_CLOCK_TICK = POS_SCOPE * EV_SCOPE_KINDS + 36,
    POS_CALL_ASKED = POS_SCOPE * EV_SCOPE_KINDS + 37,
    POS_CALL_REPLY = POS_SCOPE * EV_SCOPE_KINDS + 38,
    POS_DECLARE_ROW = POS_SCOPE * EV_SCOPE_KINDS + 39,
    POS_CLOCK_WAKE = POS_SCOPE * EV_SCOPE_KINDS + 40
};

enum { POS_OWN_ENTRIES = 36, POS_LIBRARIES = 3, POS_ENTRIES = 41, POS_INPUTS = 11, POS_REQUESTS = 5, POS_FACTS = 17 };

enum {
    POS_TOOL_LIST_PRODUCTS = 0,
    POS_TOOL_LIST_CATEGORIES = 1,
    POS_TOOL_ADD_PRODUCT = 2,
    POS_TOOL_UPDATE_PRODUCT = 3,
    POS_TOOL_REMOVE_PRODUCT = 4,
    POS_TOOL_RESTORE_PRODUCT = 5,
    POS_TOOL_GET_PRODUCT_CHANGE = 6,
    POS_TOOL_ADD_CATEGORY = 7,
    POS_TOOL_UPDATE_CATEGORY = 8,
    POS_TOOL_REMOVE_CATEGORY = 9,
    POS_TOOLS = 10
};

extern const ev_entry pos_put_item_entry;
extern const ev_entry pos_put_item_name_entry;
extern const ev_entry pos_put_group_entry;
extern const ev_entry pos_pull_complete_entry;
extern const ev_entry pos_put_category_entry;
extern const ev_entry pos_put_category_name_entry;
extern const ev_entry pos_categories_complete_entry;
extern const ev_entry pos_change_done_entry;
extern const ev_entry pos_change_refused_entry;
extern const ev_entry pos_category_done_entry;
extern const ev_entry pos_category_refused_entry;
extern const ev_entry pos_request_add_entry;
extern const ev_entry pos_request_change_entry;
extern const ev_entry pos_request_category_add_entry;
extern const ev_entry pos_request_category_change_entry;
extern const ev_entry pos_request_category_discard_entry;
extern const ev_entry pos_item_set_entry;
extern const ev_entry pos_item_named_entry;
extern const ev_entry pos_item_gone_entry;
extern const ev_entry pos_item_dropped_entry;
extern const ev_entry pos_group_set_entry;
extern const ev_entry pos_group_dropped_entry;
extern const ev_entry pos_change_set_entry;
extern const ev_entry pos_change_named_entry;
extern const ev_entry pos_change_applied_entry;
extern const ev_entry pos_change_failed_entry;
extern const ev_entry pos_rejected_entry;
extern const ev_entry pos_category_set_entry;
extern const ev_entry pos_category_gone_entry;
extern const ev_entry pos_category_change_set_entry;
extern const ev_entry pos_category_applied_entry;
extern const ev_entry pos_category_failed_entry;
extern const ev_entry pos_category_dropped_entry;
extern const ev_entry pos_answered_products_entry;
extern const ev_entry pos_answered_categories_entry;
extern const ev_entry pos_imported_call_entry;
extern const ev_catalog pos_catalog;
extern const declare_tool pos_rows[];
extern const declare_table pos_table;

#endif
