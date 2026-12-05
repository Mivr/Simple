#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/catalog/pos_lock.h"

static const char *const entry_names[POS_ENTRIES] = {
    "pos.put_item", "pos.put_item_name", "pos.put_group", "pos.pull_complete", "pos.put_category",
    "pos.put_category_name", "pos.categories_complete", "pos.change_done", "pos.change_refused",
    "pos.category_done", "pos.category_refused", "pos.request_add", "pos.request_change",
    "pos.request_category_add", "pos.request_category_change", "pos.request_category_discard", "pos.item_set",
    "pos.item_named", "pos.item_gone", "pos.item_dropped", "pos.group_set", "pos.group_dropped", "pos.change_set",
    "pos.change_named", "pos.change_applied", "pos.change_failed", "pos.rejected", "pos.category_set",
    "pos.category_gone", "pos.category_change_set", "pos.category_applied", "pos.category_failed",
    "pos.category_dropped", "pos.answered_products", "pos.answered_categories", "pos.imported_call", "clock.tick",
    "call.asked", "call.reply", "declare.row", "clock.wake"};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= pos_lock_len; position++) {
        bool starts_line = position == 0 || pos_lock[position - 1] == '\n';
        if (starts_line && memcmp(pos_lock + position, line, length) == 0) found++;
    }
    return found;
}

static bool is_internal(uint16_t index) {
    return (index >= POS_INPUTS && index < POS_INPUTS + POS_REQUESTS) || index == POS_ANSWERED_PRODUCTS - POS_PUT_ITEM ||
           index == POS_ANSWERED_CATEGORIES - POS_PUT_ITEM || index == POS_IMPORTED_CALL - POS_PUT_ITEM;
}

static void t_catalog_is_money_pos_in_scope_two_with_41_entries(ctest_t *test) {
    CHECK_EQ_STR(test, pos_catalog.name, "money.pos");
    CHECK_EQ_U64(test, pos_catalog.scope, 2);
    CHECK_EQ_U64(test, pos_catalog.entry_count, POS_ENTRIES);
    CHECK_EQ_U64(test, pos_catalog.library_count, POS_LIBRARIES);
    CHECK_EQ_U64(test, POS_OWN_ENTRIES + 5, POS_ENTRIES);
    CHECK_EQ_U64(test, POS_INPUTS + POS_REQUESTS + POS_FACTS + 3, POS_OWN_ENTRIES);
}

static void t_lists_clock_call_and_declare(ctest_t *test) {
    CHECK(test, pos_catalog.libraries[0] == &clock_library);
    CHECK(test, pos_catalog.libraries[1] == &call_library);
    CHECK(test, pos_catalog.libraries[2] == &declare_library);
    CHECK(test, evcat_entry(&pos_catalog, POS_CLOCK_TICK) == &clock_tick_entry);
    CHECK(test, evcat_entry(&pos_catalog, POS_CALL_ASKED) == &call_asked_entry);
    CHECK(test, evcat_entry(&pos_catalog, POS_CALL_REPLY) == &call_reply_entry);
    CHECK(test, evcat_entry(&pos_catalog, POS_DECLARE_ROW) == &declare_row_entry);
    CHECK(test, evcat_entry(&pos_catalog, POS_CLOCK_WAKE) == &clock_wake_entry);
}

static void t_lists_no_caller_request_verdict_or_notify_entry(ctest_t *test) {
    for (uint16_t index = 0; index < pos_catalog.entry_count; index++) {
        const char *name = pos_catalog.entries[index]->name;
        CHECK(test, strncmp(name, "caller.", 7) != 0);
        CHECK(test, strncmp(name, "call.request", 12) != 0);
        CHECK(test, strncmp(name, "notify.", 7) != 0);
        CHECK(test, strcmp(name, "endpoints.verdict") != 0);
        CHECK(test, strncmp(name, "outcall.", 8) != 0);
    }
}

static void t_kinds_are_numbered_from_the_scope_base_in_entry_order(ctest_t *test) {
    CHECK_EQ_U64(test, POS_PUT_ITEM, 8192);
    CHECK_EQ_U64(test, POS_CATEGORY_REFUSED, 8202);
    CHECK_EQ_U64(test, POS_REQUEST_ADD, 8203);
    CHECK_EQ_U64(test, POS_ITEM_SET, 8208);
    CHECK_EQ_U64(test, POS_REJECTED, 8218);
    CHECK_EQ_U64(test, POS_CATEGORY_DROPPED, 8224);
    CHECK_EQ_U64(test, POS_ANSWERED_PRODUCTS, 8225);
    CHECK_EQ_U64(test, POS_IMPORTED_CALL, 8227);
    CHECK_EQ_U64(test, POS_DECLARE_ROW, 8231);
    CHECK_EQ_U64(test, POS_CLOCK_WAKE, 8232);
    for (uint16_t index = 0; index < POS_ENTRIES; index++)
        CHECK_EQ_STR(test, evcat_entry(&pos_catalog, POS_PUT_ITEM + index)->name, entry_names[index]);
}

static void t_each_own_kind_resolves_to_its_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&pos_catalog, POS_PUT_ITEM) == &pos_put_item_entry);
    CHECK(test, evcat_entry(&pos_catalog, POS_CHANGE_DONE) == &pos_change_done_entry);
    CHECK(test, evcat_entry(&pos_catalog, POS_REQUEST_CATEGORY_DISCARD) == &pos_request_category_discard_entry);
    CHECK(test, evcat_entry(&pos_catalog, POS_ITEM_SET) == &pos_item_set_entry);
    CHECK(test, evcat_entry(&pos_catalog, POS_REJECTED) == &pos_rejected_entry);
    CHECK(test, evcat_entry(&pos_catalog, POS_CATEGORY_APPLIED) == &pos_category_applied_entry);
    CHECK(test, evcat_entry(&pos_catalog, POS_ANSWERED_CATEGORIES) == &pos_answered_categories_entry);
    CHECK(test, evcat_entry(&pos_catalog, POS_IMPORTED_CALL) == &pos_imported_call_entry);
}

static void t_kinds_past_the_last_entry_and_of_other_scopes_have_no_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&pos_catalog, POS_CLOCK_WAKE + 1) == NULL);
    CHECK(test, evcat_entry(&pos_catalog, 0) == NULL);
    CHECK(test, evcat_entry(&pos_catalog, EV_SCOPE_KINDS) == NULL);
    CHECK(test, evcat_entry(&pos_catalog, 3 * EV_SCOPE_KINDS) == NULL);
}

static void t_inputs_and_facts_others_read_are_external(ctest_t *test) {
    for (uint16_t index = 0; index < POS_OWN_ENTRIES; index++) {
        const ev_entry *entry = pos_catalog.entries[index];
        CHECK_EQ_I64(test, entry->border, is_internal(index) ? EV_INTERNAL : EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, index == POS_IMPORTED_CALL - POS_PUT_ITEM ? EV_RECORDED_ONLY : EV_CONSUMED);
    }
    for (uint16_t index = POS_OWN_ENTRIES; index < POS_ENTRIES; index++)
        CHECK_EQ_I64(test, pos_catalog.entries[index]->border, EV_EXTERNAL);
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    char line[64];
    CHECK_EQ_U64(test, count_lines("lock 1 money.pos 2\n"), 1);
    for (unsigned index = 0; index < POS_ENTRIES; index++) {
        snprintf(line, sizeof line, "%u %s ", index, entry_names[index]);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines("head 41 40589cad3806190a82ab6e2bf6ac29bde0976b28daac84803e9bba24f0128d7a\n"), 1);
}

static void t_lock_holds_the_ranges_of_the_facts_and_answers(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("range "), 94);
    CHECK_EQ_U64(test, count_lines("range field call."), 35);
    CHECK_EQ_U64(test, count_lines("range field change 1 4294967295\n"), 7);
    CHECK_EQ_U64(test, count_lines("range field group 1 4294967295\n"), 7);
    CHECK_EQ_U64(test, count_lines("range field key 1 4294967295\n"), 6);
    CHECK_EQ_U64(test, count_lines("range field command 1792 1807\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field text_bytes 0 4096\n"), 2);
    CHECK_EQ_U64(test, count_lines("range field reason 1 23\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field offset 0 512\n"), 1);
}

static void t_lock_head_is_the_chain_of_its_41_hashes(ctest_t *test) {
    uint8_t head[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&pos_catalog, POS_ENTRIES, head));
    CHECK(test, evcat_head(&pos_catalog, 1, head));
    CHECK(test, !evcat_head(&pos_catalog, POS_ENTRIES + 1, head));
}

CTEST_SUITE("pos_catalog",
            {"catalog_is_money_pos_in_scope_two_with_41_entries", t_catalog_is_money_pos_in_scope_two_with_41_entries},
            {"lists_clock_call_and_declare", t_lists_clock_call_and_declare},
            {"lists_no_caller_request_verdict_or_notify_entry", t_lists_no_caller_request_verdict_or_notify_entry},
            {"kinds_are_numbered_from_the_scope_base_in_entry_order",
             t_kinds_are_numbered_from_the_scope_base_in_entry_order},
            {"each_own_kind_resolves_to_its_entry", t_each_own_kind_resolves_to_its_entry},
            {"kinds_past_the_last_entry_and_of_other_scopes_have_no_entry",
             t_kinds_past_the_last_entry_and_of_other_scopes_have_no_entry},
            {"inputs_and_facts_others_read_are_external", t_inputs_and_facts_others_read_are_external},
            {"lock_names_the_catalog_and_every_entry_once", t_lock_names_the_catalog_and_every_entry_once},
            {"lock_holds_the_ranges_of_the_facts_and_answers", t_lock_holds_the_ranges_of_the_facts_and_answers},
            {"lock_head_is_the_chain_of_its_41_hashes", t_lock_head_is_the_chain_of_its_41_hashes})
