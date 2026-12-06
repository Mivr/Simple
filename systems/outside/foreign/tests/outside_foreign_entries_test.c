#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/foreign/outside_foreign_lock.h"

typedef struct listed_entry {
    const ev_entry *entry;
    const char *name;
} listed_entry;

enum {
    LISTED_COUNT = 73,
    FIRST_FACT = 2,
    FIRST_INPUT = 33,
    FIRST_NOTIFY = 67,
    FIRST_ITEM = 70
};

static const listed_entry listed[LISTED_COUNT] = {
    {&call_request_3_entry, "call.request_3"},
    {&endpoints_verdict_entry, "endpoints.verdict"},
    {&calendar_event_set_entry, "calendar.event_set"},
    {&calendar_event_named_entry, "calendar.event_named"},
    {&calendar_event_slugged_entry, "calendar.event_slugged"},
    {&calendar_event_removed_entry, "calendar.event_removed"},
    {&calendar_event_series_set_entry, "calendar.event_series_set"},
    {&calendar_series_set_entry, "calendar.series_set"},
    {&calendar_series_removed_entry, "calendar.series_removed"},
    {&reservations_requested_entry, "reservations.requested"},
    {&reservations_applied_entry, "reservations.applied"},
    {&reservations_failed_entry, "reservations.failed"},
    {&reservations_change_forgotten_entry, "reservations.change_forgotten"},
    {&reservations_set_entry, "reservations.set"},
    {&reservations_removed_entry, "reservations.removed"},
    {&pos_group_set_entry, "pos.group_set"},
    {&pos_group_dropped_entry, "pos.group_dropped"},
    {&pos_change_set_entry, "pos.change_set"},
    {&pos_change_named_entry, "pos.change_named"},
    {&pos_change_applied_entry, "pos.change_applied"},
    {&pos_change_failed_entry, "pos.change_failed"},
    {&pos_category_set_entry, "pos.category_set"},
    {&pos_category_gone_entry, "pos.category_gone"},
    {&pos_category_change_set_entry, "pos.category_change_set"},
    {&pos_category_applied_entry, "pos.category_applied"},
    {&pos_category_failed_entry, "pos.category_failed"},
    {&pos_category_dropped_entry, "pos.category_dropped"},
    {&money_sales_receipt_set_entry, "money.sales_receipt_set"},
    {&money_sales_taken_up_to_entry, "money.sales_taken_up_to"},
    {&bank_cardpay_sale_set_entry, "bank.cardpay_sale_set"},
    {&bank_cardpay_taken_up_to_entry, "bank.cardpay_taken_up_to"},
    {&bank_wallet_balance_set_entry, "bank.wallet_balance_set"},
    {&bank_wallet_txn_set_entry, "bank.wallet_txn_set"},
    {&calendar_put_event_entry, "calendar.put_event"},
    {&calendar_put_name_entry, "calendar.put_name"},
    {&calendar_put_slug_entry, "calendar.put_slug"},
    {&calendar_put_brand_entry, "calendar.put_brand"},
    {&calendar_drop_event_entry, "calendar.drop_event"},
    {&calendar_put_event_series_entry, "calendar.put_event_series"},
    {&calendar_put_series_entry, "calendar.put_series"},
    {&calendar_drop_series_entry, "calendar.drop_series"},
    {&calendar_drop_event_gap_entry, "calendar.drop_event_gap"},
    {&calendar_drop_series_gap_entry, "calendar.drop_series_gap"},
    {&reservations_put_entry, "reservations.put"},
    {&reservations_put_cancelled_entry, "reservations.put_cancelled"},
    {&reservations_drop_entry, "reservations.drop"},
    {&reservations_apply_entry, "reservations.apply"},
    {&reservations_fail_entry, "reservations.fail"},
    {&pos_put_item_entry, "pos.put_item"},
    {&pos_put_item_name_entry, "pos.put_item_name"},
    {&pos_put_group_entry, "pos.put_group"},
    {&pos_pull_complete_entry, "pos.pull_complete"},
    {&pos_put_category_entry, "pos.put_category"},
    {&pos_put_category_name_entry, "pos.put_category_name"},
    {&pos_categories_complete_entry, "pos.categories_complete"},
    {&pos_change_done_entry, "pos.change_done"},
    {&pos_change_refused_entry, "pos.change_refused"},
    {&pos_category_done_entry, "pos.category_done"},
    {&pos_category_refused_entry, "pos.category_refused"},
    {&money_sales_put_receipt_entry, "money.sales_put_receipt"},
    {&money_sales_put_taken_up_to_entry, "money.sales_put_taken_up_to"},
    {&bank_cardpay_put_sale_entry, "bank.cardpay_put_sale"},
    {&bank_cardpay_put_taken_up_to_entry, "bank.cardpay_put_taken_up_to"},
    {&bank_wallet_put_balance_entry, "bank.wallet_put_balance"},
    {&bank_wallet_put_beneficiary_entry, "bank.wallet_put_beneficiary"},
    {&bank_wallet_put_beneficiary_name_entry, "bank.wallet_put_beneficiary_name"},
    {&bank_wallet_put_txn_entry, "bank.wallet_put_txn"},
    {&notify_raise_entry, "notify.raise"},
    {&notify_opened_entry, "notify.opened"},
    {&notify_rejected_entry, "notify.rejected"},
    {&pos_item_set_entry, "pos.item_set"},
    {&pos_item_gone_entry, "pos.item_gone"},
    {&pos_item_dropped_entry, "pos.item_dropped"},
};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= outside_foreign_lock_len; position++) {
        bool starts_line = position == 0 || outside_foreign_lock[position - 1] == '\n';
        if (starts_line && memcmp(outside_foreign_lock + position, line, length) == 0) found++;
    }
    return found;
}

static bool hash_line_holds(size_t index, const ev_entry *entry) {
    uint8_t hash[EVCAT_HASH_BYTES];
    char line[EVCAT_LOCK_LINE_BYTES];
    int used = snprintf(line, sizeof line, "%zu %s ", index, entry->name);
    if (!evcat_entry_hash(entry, hash)) return false;
    for (size_t byte = 0; byte < EVCAT_HASH_BYTES; byte++) {
        used += snprintf(line + used, sizeof line - (size_t)used, "%02x", hash[byte]);
    }
    snprintf(line + used, sizeof line - (size_t)used, "\n");
    return count_lines(line) == 1;
}

static bool name_line_holds(size_t index, const char *name) {
    char line[EVCAT_LOCK_LINE_BYTES];
    snprintf(line, sizeof line, "%zu %s ", index, name);
    return count_lines(line) == 1;
}

static void t_catalog_is_outside_foreign_in_scope_15_with_73_entries(ctest_t *test) {
    CHECK_EQ_STR(test, outside_foreign.name, "outside.foreign");
    CHECK_EQ_U64(test, outside_foreign.scope, 15);
    CHECK_EQ_U64(test, outside_foreign.entry_count, LISTED_COUNT);
    CHECK_EQ_U64(test, outside_foreign.library_count, 0);
}

static void t_lists_call_request_3_and_endpoints_verdict(ctest_t *test) {
    CHECK(test, outside_foreign.entries[0] == &call_request_3_entry);
    CHECK(test, outside_foreign.entries[1] == &endpoints_verdict_entry);
    CHECK_EQ_U64(test, OUTSIDE_FOREIGN_CALL_REQUEST_3, 15 * EV_SCOPE_KINDS + 0);
    CHECK_EQ_U64(test, OUTSIDE_FOREIGN_ENDPOINTS_VERDICT, 15 * EV_SCOPE_KINDS + 1);
}

static void t_lists_no_envelope_of_another_system(ctest_t *test) {
    size_t envelopes = 0;
    for (size_t index = 0; index < outside_foreign.entry_count; index++) {
        if (strncmp(outside_foreign.entries[index]->name, "call.request_", 13) == 0) envelopes++;
    }
    CHECK_EQ_U64(test, envelopes, 1);
}

static void t_every_entry_is_listed_by_pointer_in_order(ctest_t *test) {
    for (size_t index = 0; index < LISTED_COUNT; index++) {
        CHECK(test, outside_foreign.entries[index] == listed[index].entry);
        CHECK_EQ_STR(test, outside_foreign.entries[index]->name, listed[index].name);
    }
}

static void t_kinds_are_numbered_from_the_foreign_scope_base(ctest_t *test) {
    CHECK_EQ_U64(test, OUTSIDE_FOREIGN_SCOPE, 15);
    CHECK_EQ_U64(test, OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, 15 * EV_SCOPE_KINDS + FIRST_FACT);
    CHECK_EQ_U64(test, OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT, 15 * EV_SCOPE_KINDS + FIRST_INPUT);
    CHECK_EQ_U64(test, OUTSIDE_FOREIGN_NOTIFY_RAISE, 15 * EV_SCOPE_KINDS + FIRST_NOTIFY);
    CHECK_EQ_U64(test, OUTSIDE_FOREIGN_NOTIFY_REJECTED, 15 * EV_SCOPE_KINDS + FIRST_ITEM - 1);
    CHECK_EQ_U64(test, OUTSIDE_FOREIGN_POS_ITEM_SET, 15 * EV_SCOPE_KINDS + FIRST_ITEM);
    CHECK_EQ_U64(test, OUTSIDE_FOREIGN_POS_ITEM_DROPPED, 15 * EV_SCOPE_KINDS + LISTED_COUNT - 1);
}

static void t_each_kind_resolves_to_the_owner_entry(ctest_t *test) {
    for (size_t index = 0; index < LISTED_COUNT; index++) {
        CHECK(test, evcat_entry(&outside_foreign, (uint16_t)(15 * EV_SCOPE_KINDS + index)) == listed[index].entry);
    }
    CHECK(test, evcat_entry(&outside_foreign, 15 * EV_SCOPE_KINDS + LISTED_COUNT) == NULL);
}

static void t_no_entry_is_listed_twice(ctest_t *test) {
    for (size_t first = 0; first < LISTED_COUNT; first++) {
        for (size_t second = first + 1; second < LISTED_COUNT; second++) {
            CHECK(test, listed[first].entry != listed[second].entry);
        }
    }
}

static void t_every_entry_crosses_the_border(ctest_t *test) {
    for (size_t index = 0; index < LISTED_COUNT; index++) {
        CHECK_EQ_I64(test, listed[index].entry->border, EV_EXTERNAL);
    }
}

static void t_the_copied_facts_are_the_owners_facts(ctest_t *test) {
    CHECK(test, outside_foreign.entries[FIRST_FACT] == &calendar_event_set_entry);
    CHECK(test, outside_foreign.entries[9] == &reservations_requested_entry);
    CHECK(test, outside_foreign.entries[15] == &pos_group_set_entry);
    CHECK(test, outside_foreign.entries[27] == &money_sales_receipt_set_entry);
    CHECK(test, outside_foreign.entries[29] == &bank_cardpay_sale_set_entry);
    CHECK(test, outside_foreign.entries[FIRST_INPUT - 1] == &bank_wallet_txn_set_entry);
}

static void t_the_mirror_inputs_are_the_owners_inputs(ctest_t *test) {
    CHECK(test, outside_foreign.entries[FIRST_INPUT] == &calendar_put_event_entry);
    CHECK(test, outside_foreign.entries[43] == &reservations_put_entry);
    CHECK(test, outside_foreign.entries[48] == &pos_put_item_entry);
    CHECK(test, outside_foreign.entries[59] == &money_sales_put_receipt_entry);
    CHECK(test, outside_foreign.entries[61] == &bank_cardpay_put_sale_entry);
    CHECK(test, outside_foreign.entries[FIRST_NOTIFY - 1] == &bank_wallet_put_txn_entry);
}

static void t_the_notify_entries_follow_the_mirror_inputs(ctest_t *test) {
    CHECK(test, outside_foreign.entries[FIRST_NOTIFY] == &notify_raise_entry);
    CHECK(test, outside_foreign.entries[FIRST_NOTIFY + 1] == &notify_opened_entry);
    CHECK(test, outside_foreign.entries[FIRST_NOTIFY + 2] == &notify_rejected_entry);
}

static void t_the_item_facts_end_the_list(ctest_t *test) {
    CHECK(test, outside_foreign.entries[FIRST_ITEM] == &pos_item_set_entry);
    CHECK(test, outside_foreign.entries[FIRST_ITEM + 1] == &pos_item_gone_entry);
    CHECK(test, outside_foreign.entries[FIRST_ITEM + 2] == &pos_item_dropped_entry);
    CHECK_EQ_U64(test, FIRST_ITEM + 3, LISTED_COUNT);
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("lock 1 outside.foreign 15\n"), 1);
    for (size_t index = 0; index < LISTED_COUNT; index++) {
        CHECK(test, name_line_holds(index, listed[index].name));
    }
    CHECK_EQ_U64(test, count_lines("head 73 "), 1);
}

static void t_lock_hash_lines_equal_the_owner_entry_hashes(ctest_t *test) {
    for (size_t index = 0; index < LISTED_COUNT; index++) {
        CHECK(test, hash_line_holds(index, listed[index].entry));
    }
}

static void t_lock_carries_the_owner_ranges(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("range field ticket.tool 0 159\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field args_bytes 0 65472\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field verdict 1 6\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field title_bytes 1 32\n"), 2);
    CHECK_EQ_U64(test, count_lines("range field reason 1 9\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field status 0 1\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field flags 0 134\n"), 1);
}

CTEST_SUITE("outside_foreign_entries",
            {"catalog_is_outside_foreign_in_scope_15_with_73_entries", t_catalog_is_outside_foreign_in_scope_15_with_73_entries},
            {"lists_call_request_3_and_endpoints_verdict", t_lists_call_request_3_and_endpoints_verdict},
            {"lists_no_envelope_of_another_system", t_lists_no_envelope_of_another_system},
            {"every_entry_is_listed_by_pointer_in_order", t_every_entry_is_listed_by_pointer_in_order},
            {"kinds_are_numbered_from_the_foreign_scope_base", t_kinds_are_numbered_from_the_foreign_scope_base},
            {"each_kind_resolves_to_the_owner_entry", t_each_kind_resolves_to_the_owner_entry},
            {"no_entry_is_listed_twice", t_no_entry_is_listed_twice},
            {"every_entry_crosses_the_border", t_every_entry_crosses_the_border},
            {"the_copied_facts_are_the_owners_facts", t_the_copied_facts_are_the_owners_facts},
            {"the_mirror_inputs_are_the_owners_inputs", t_the_mirror_inputs_are_the_owners_inputs},
            {"the_notify_entries_follow_the_mirror_inputs", t_the_notify_entries_follow_the_mirror_inputs},
            {"the_item_facts_end_the_list", t_the_item_facts_end_the_list},
            {"lock_names_the_catalog_and_every_entry_once", t_lock_names_the_catalog_and_every_entry_once},
            {"lock_hash_lines_equal_the_owner_entry_hashes", t_lock_hash_lines_equal_the_owner_entry_hashes},
            {"lock_carries_the_owner_ranges", t_lock_carries_the_owner_ranges})
