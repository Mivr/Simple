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
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/invoices/catalog/invoices_lock.h"

static const char *const entry_names[INVOICES_ENTRIES] = {
    "invoices.file_added", "invoices.reading_set", "invoices.corrected", "invoices.text_set", "invoices.marked",
    "invoices.payment_set", "invoices.rejected", "invoices.submit_file", "invoices.submit_reading",
    "invoices.correct", "invoices.link_payment", "invoices.unlink_payment", "invoices.mark_not_invoice",
    "invoices.set_payment", "invoices.answered_files", "invoices.answered_list", "invoices.raise_refused",
    "clock.tick", "call.asked", "call.reply", "declare.row", "clock.wake"};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= invoices_lock_len; position++) {
        bool starts_line = position == 0 || invoices_lock[position - 1] == '\n';
        if (starts_line && memcmp(invoices_lock + position, line, length) == 0) found++;
    }
    return found;
}

static bool is_external(uint16_t index) {
    return index <= 6 || index == INVOICES_SET_PAYMENT - INVOICES_FILE_ADDED;
}

static void t_catalog_is_money_invoices_in_scope_four_with_22_entries(ctest_t *test) {
    CHECK_EQ_STR(test, invoices_catalog.name, "money.invoices");
    CHECK_EQ_U64(test, invoices_catalog.scope, 4);
    CHECK_EQ_U64(test, invoices_catalog.entry_count, INVOICES_ENTRIES);
    CHECK_EQ_U64(test, INVOICES_ENTRIES, 22);
    CHECK_EQ_U64(test, INVOICES_OWN_ENTRIES, 17);
    CHECK_EQ_U64(test, invoices_catalog.library_count, INVOICES_LIBRARIES);
}

static void t_lists_clock_call_and_declare(ctest_t *test) {
    CHECK(test, invoices_catalog.libraries[0] == &clock_library);
    CHECK(test, invoices_catalog.libraries[1] == &call_library);
    CHECK(test, invoices_catalog.libraries[2] == &declare_library);
    CHECK(test, evcat_entry(&invoices_catalog, INVOICES_CLOCK_TICK) == &clock_tick_entry);
    CHECK(test, evcat_entry(&invoices_catalog, INVOICES_CALL_ASKED) == &call_asked_entry);
    CHECK(test, evcat_entry(&invoices_catalog, INVOICES_CALL_REPLY) == &call_reply_entry);
    CHECK(test, evcat_entry(&invoices_catalog, INVOICES_DECLARE_ROW) == &declare_row_entry);
    CHECK(test, evcat_entry(&invoices_catalog, INVOICES_CLOCK_WAKE) == &clock_wake_entry);
}

static void t_lists_no_caller_request_verdict_or_notify_entry(ctest_t *test) {
    for (uint16_t index = 0; index < invoices_catalog.entry_count; index++) {
        const char *name = invoices_catalog.entries[index]->name;
        CHECK(test, strncmp(name, "caller.", 7) != 0);
        CHECK(test, strncmp(name, "call.request", 12) != 0);
        CHECK(test, strncmp(name, "notify.", 7) != 0);
        CHECK(test, strcmp(name, "endpoints.verdict") != 0);
    }
}

static void t_kinds_are_numbered_from_the_scope_base_in_entry_order(ctest_t *test) {
    CHECK_EQ_U64(test, INVOICES_FILE_ADDED, 16384);
    CHECK_EQ_U64(test, INVOICES_REJECTED, 16390);
    CHECK_EQ_U64(test, INVOICES_SUBMIT_FILE, 16391);
    CHECK_EQ_U64(test, INVOICES_SET_PAYMENT, 16397);
    CHECK_EQ_U64(test, INVOICES_ANSWERED_FILES, 16398);
    CHECK_EQ_U64(test, INVOICES_RAISE_REFUSED, 16400);
    CHECK_EQ_U64(test, INVOICES_DECLARE_ROW, 16404);
    CHECK_EQ_U64(test, INVOICES_CLOCK_WAKE, 16405);
    for (uint16_t index = 0; index < INVOICES_ENTRIES; index++)
        CHECK_EQ_STR(test, evcat_entry(&invoices_catalog, INVOICES_FILE_ADDED + index)->name, entry_names[index]);
}

static void t_each_own_kind_resolves_to_its_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&invoices_catalog, INVOICES_FILE_ADDED) == &invoices_file_added_entry);
    CHECK(test, evcat_entry(&invoices_catalog, INVOICES_READING_SET) == &invoices_reading_set_entry);
    CHECK(test, evcat_entry(&invoices_catalog, INVOICES_CORRECTED) == &invoices_corrected_entry);
    CHECK(test, evcat_entry(&invoices_catalog, INVOICES_SUBMIT_READING) == &invoices_submit_reading_entry);
    CHECK(test, evcat_entry(&invoices_catalog, INVOICES_SET_PAYMENT) == &invoices_set_payment_entry);
    CHECK(test, evcat_entry(&invoices_catalog, INVOICES_ANSWERED_LIST) == &invoices_answered_list_entry);
    CHECK(test, evcat_entry(&invoices_catalog, INVOICES_RAISE_REFUSED) == &invoices_raise_refused_entry);
}

static void t_kinds_past_the_last_entry_and_of_other_scopes_have_no_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&invoices_catalog, INVOICES_CLOCK_WAKE + 1) == NULL);
    CHECK(test, evcat_entry(&invoices_catalog, 0) == NULL);
    CHECK(test, evcat_entry(&invoices_catalog, 3 * EV_SCOPE_KINDS) == NULL);
    CHECK(test, evcat_entry(&invoices_catalog, 5 * EV_SCOPE_KINDS) == NULL);
}

static void t_the_facts_and_the_cross_subsystem_request_are_external(ctest_t *test) {
    size_t external = 0;
    for (uint16_t index = 0; index < INVOICES_OWN_ENTRIES; index++) {
        const ev_entry *entry = invoices_catalog.entries[index];
        CHECK_EQ_I64(test, entry->border, is_external(index) ? EV_EXTERNAL : EV_INTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
        if (is_external(index)) external++;
    }
    CHECK_EQ_U64(test, external, INVOICES_FACTS + 1);
    CHECK_EQ_U64(test, external, 8);
}

static void t_every_own_entry_has_the_invoices_prefix_and_a_name_that_fits(ctest_t *test) {
    for (uint16_t index = 0; index < INVOICES_OWN_ENTRIES; index++) {
        const char *name = invoices_catalog.entries[index]->name;
        CHECK(test, strncmp(name, "invoices.", 9) == 0);
        CHECK(test, strlen(name) <= EV_MAX_NAME_BYTES);
    }
}

static void t_the_old_names_stay_by_d34_for_the_invoices_family(ctest_t *test) {
    CHECK_EQ_STR(test, invoices_file_added_entry.name, "invoices.file_added");
    CHECK_EQ_STR(test, invoices_payment_set_entry.name, "invoices.payment_set");
    CHECK_EQ_STR(test, invoices_set_payment_entry.name, "invoices.set_payment");
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    char line[64];
    CHECK_EQ_U64(test, count_lines("lock 1 money.invoices 4\n"), 1);
    for (unsigned index = 0; index < INVOICES_ENTRIES; index++) {
        snprintf(line, sizeof line, "%u %s ", index, entry_names[index]);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines("head 22 536ab1ab574530fec199ec89bcf27c9bec176bdd3d6f173e0fee4385f8d4a3ec\n"), 1);
}

static void t_lock_holds_the_range_lines_of_every_bounded_field(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("range "), 184);
    CHECK_EQ_U64(test, count_lines("range field invoice 1 8192\n"), 12);
    CHECK_EQ_U64(test, count_lines("range field outcome 2 5\n"), 2);
    CHECK_EQ_U64(test, count_lines("range field kind 3585 3585\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field modified_utc 0 4102444799\n"), 2);
    CHECK_EQ_U64(test, count_lines("range field note_len 1 160\n"), 1);
}

static void t_lock_head_is_the_chain_of_its_22_hashes(ctest_t *test) {
    uint8_t head[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&invoices_catalog, INVOICES_ENTRIES, head));
    CHECK(test, evcat_head(&invoices_catalog, 1, head));
    CHECK(test, !evcat_head(&invoices_catalog, INVOICES_ENTRIES + 1, head));
}

CTEST_SUITE("invoices_catalog",
            {"catalog_is_money_invoices_in_scope_four_with_22_entries",
             t_catalog_is_money_invoices_in_scope_four_with_22_entries},
            {"lists_clock_call_and_declare", t_lists_clock_call_and_declare},
            {"lists_no_caller_request_verdict_or_notify_entry", t_lists_no_caller_request_verdict_or_notify_entry},
            {"kinds_are_numbered_from_the_scope_base_in_entry_order",
             t_kinds_are_numbered_from_the_scope_base_in_entry_order},
            {"each_own_kind_resolves_to_its_entry", t_each_own_kind_resolves_to_its_entry},
            {"kinds_past_the_last_entry_and_of_other_scopes_have_no_entry",
             t_kinds_past_the_last_entry_and_of_other_scopes_have_no_entry},
            {"the_facts_and_the_cross_subsystem_request_are_external",
             t_the_facts_and_the_cross_subsystem_request_are_external},
            {"every_own_entry_has_the_invoices_prefix_and_a_name_that_fits",
             t_every_own_entry_has_the_invoices_prefix_and_a_name_that_fits},
            {"the_old_names_stay_by_d34_for_the_invoices_family", t_the_old_names_stay_by_d34_for_the_invoices_family},
            {"lock_names_the_catalog_and_every_entry_once", t_lock_names_the_catalog_and_every_entry_once},
            {"lock_holds_the_range_lines_of_every_bounded_field", t_lock_holds_the_range_lines_of_every_bounded_field},
            {"lock_head_is_the_chain_of_its_22_hashes", t_lock_head_is_the_chain_of_its_22_hashes})
