#include "systems/money/pos/catalog/pos_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"

static const ev_entry *const pos_entries[] = {
    &pos_put_item_entry, &pos_put_item_name_entry, &pos_put_group_entry, &pos_pull_complete_entry,
    &pos_put_category_entry, &pos_put_category_name_entry, &pos_categories_complete_entry, &pos_change_done_entry,
    &pos_change_refused_entry, &pos_category_done_entry, &pos_category_refused_entry, &pos_request_add_entry,
    &pos_request_change_entry, &pos_request_category_add_entry, &pos_request_category_change_entry,
    &pos_request_category_discard_entry, &pos_item_set_entry, &pos_item_named_entry, &pos_item_gone_entry,
    &pos_item_dropped_entry, &pos_group_set_entry, &pos_group_dropped_entry, &pos_change_set_entry,
    &pos_change_named_entry, &pos_change_applied_entry, &pos_change_failed_entry, &pos_rejected_entry,
    &pos_category_set_entry, &pos_category_gone_entry, &pos_category_change_set_entry, &pos_category_applied_entry,
    &pos_category_failed_entry, &pos_category_dropped_entry, &pos_answered_products_entry,
    &pos_answered_categories_entry, &pos_imported_call_entry, &clock_tick_entry, &call_asked_entry, &call_reply_entry,
    &declare_row_entry, &clock_wake_entry};

static const ev_catalog *const pos_libraries[] = {&clock_library, &call_library, &declare_library};

const ev_catalog pos_catalog = {
    .name = "money.pos",
    .scope = POS_SCOPE,
    .entries = pos_entries,
    .entry_count = sizeof pos_entries / sizeof pos_entries[0],
    .libraries = pos_libraries,
    .library_count = sizeof pos_libraries / sizeof pos_libraries[0],
};
