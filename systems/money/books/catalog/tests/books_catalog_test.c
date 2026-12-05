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
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/catalog/books_lock.h"

static const char *const entry_names[BOOKS_ENTRIES] = {
    "books.bankbook_account_set", "books.bankbook_statement_set", "books.bankbook_line_set", "books.bankbook_text_set",
    "books.bankbook_rejected", "books.bankbook_voided", "books.recon_member_added", "books.recon_dissolved",
    "books.recon_text_set", "books.recon_rejected", "books.fiscal_device_set", "books.fiscal_report_set",
    "books.fiscal_rejected", "books.monthend_marked", "books.monthend_closed", "books.monthend_reopened",
    "books.monthend_class_set", "books.monthend_rejected", "books.set_account", "books.submit_statement",
    "books.submit_lines", "books.suggest", "books.apply_suggestions", "books.match", "books.unmatch", "books.void",
    "books.monthend_confirm", "books.monthend_set_device", "books.monthend_submit_fiscal_report",
    "books.monthend_set_supplier_class", "books.monthend_close", "books.monthend_reopen", "books.answered_lines",
    "books.answered_batch", "books.answered_match", "books.answered_status", "books.answered_pnl",
    "books.answered_devices", "books.answered_export", "books.raise_refused", "clock.tick", "call.asked",
    "call.reply", "declare.row", "clock.wake"};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= books_lock_len; position++) {
        bool starts_line = position == 0 || books_lock[position - 1] == '\n';
        if (starts_line && memcmp(books_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_catalog_is_money_books_in_scope_five_with_45_entries(ctest_t *test) {
    CHECK_EQ_STR(test, books_catalog.name, "money.books");
    CHECK_EQ_U64(test, books_catalog.scope, 5);
    CHECK_EQ_U64(test, books_catalog.entry_count, BOOKS_ENTRIES);
    CHECK_EQ_U64(test, BOOKS_ENTRIES, 45);
    CHECK_EQ_U64(test, BOOKS_OWN_ENTRIES, 40);
    CHECK_EQ_U64(test, books_catalog.library_count, BOOKS_LIBRARIES);
}

static void t_lists_clock_call_and_declare(ctest_t *test) {
    CHECK(test, books_catalog.libraries[0] == &clock_library);
    CHECK(test, books_catalog.libraries[1] == &call_library);
    CHECK(test, books_catalog.libraries[2] == &declare_library);
    CHECK(test, evcat_entry(&books_catalog, BOOKS_CLOCK_TICK) == &clock_tick_entry);
    CHECK(test, evcat_entry(&books_catalog, BOOKS_CALL_ASKED) == &call_asked_entry);
    CHECK(test, evcat_entry(&books_catalog, BOOKS_CALL_REPLY) == &call_reply_entry);
    CHECK(test, evcat_entry(&books_catalog, BOOKS_DECLARE_ROW) == &declare_row_entry);
    CHECK(test, evcat_entry(&books_catalog, BOOKS_CLOCK_WAKE) == &clock_wake_entry);
}

static void t_lists_no_caller_request_verdict_or_notify_entry(ctest_t *test) {
    for (uint16_t index = 0; index < books_catalog.entry_count; index++) {
        const char *name = books_catalog.entries[index]->name;
        CHECK(test, strncmp(name, "caller.", 7) != 0);
        CHECK(test, strncmp(name, "call.request", 12) != 0);
        CHECK(test, strncmp(name, "notify.", 7) != 0);
        CHECK(test, strcmp(name, "endpoints.verdict") != 0);
    }
}

static void t_kinds_are_numbered_from_the_scope_base_in_entry_order(ctest_t *test) {
    CHECK_EQ_U64(test, BOOKS_BANKBOOK_ACCOUNT_SET, 20480);
    CHECK_EQ_U64(test, BOOKS_MONTHEND_REJECTED, 20497);
    CHECK_EQ_U64(test, BOOKS_SET_ACCOUNT, 20498);
    CHECK_EQ_U64(test, BOOKS_MONTHEND_REOPEN, 20511);
    CHECK_EQ_U64(test, BOOKS_ANSWERED_LINES, 20512);
    CHECK_EQ_U64(test, BOOKS_RAISE_REFUSED, 20519);
    CHECK_EQ_U64(test, BOOKS_DECLARE_ROW, 20523);
    CHECK_EQ_U64(test, BOOKS_CLOCK_WAKE, 20524);
    for (uint16_t index = 0; index < BOOKS_ENTRIES; index++)
        CHECK_EQ_STR(test, evcat_entry(&books_catalog, BOOKS_BANKBOOK_ACCOUNT_SET + index)->name, entry_names[index]);
}

static void t_each_own_kind_resolves_to_its_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&books_catalog, BOOKS_BANKBOOK_LINE_SET) == &books_bankbook_line_set_entry);
    CHECK(test, evcat_entry(&books_catalog, BOOKS_RECON_MEMBER_ADDED) == &books_recon_member_added_entry);
    CHECK(test, evcat_entry(&books_catalog, BOOKS_FISCAL_DEVICE_SET) == &books_fiscal_device_set_entry);
    CHECK(test, evcat_entry(&books_catalog, BOOKS_MONTHEND_CLOSED) == &books_monthend_closed_entry);
    CHECK(test, evcat_entry(&books_catalog, BOOKS_SUBMIT_LINES) == &books_submit_lines_entry);
    CHECK(test, evcat_entry(&books_catalog, BOOKS_MATCH) == &books_match_entry);
    CHECK(test, evcat_entry(&books_catalog, BOOKS_VOID) == &books_void_entry);
    CHECK(test, evcat_entry(&books_catalog, BOOKS_ANSWERED_BATCH) == &books_answered_batch_entry);
    CHECK(test, evcat_entry(&books_catalog, BOOKS_RAISE_REFUSED) == &books_raise_refused_entry);
}

static void t_kinds_past_the_last_entry_and_of_other_scopes_have_no_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&books_catalog, BOOKS_CLOCK_WAKE + 1) == NULL);
    CHECK(test, evcat_entry(&books_catalog, 0) == NULL);
    CHECK(test, evcat_entry(&books_catalog, 4 * EV_SCOPE_KINDS) == NULL);
}

static void t_the_old_stored_facts_are_external_and_the_rest_internal(ctest_t *test) {
    for (uint16_t index = 0; index < BOOKS_OWN_ENTRIES; index++) {
        const ev_entry *entry = books_catalog.entries[index];
        CHECK_EQ_I64(test, entry->border, index < BOOKS_FACTS ? EV_EXTERNAL : EV_INTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
    }
}

static void t_every_own_entry_has_the_books_prefix_and_a_name_that_fits(ctest_t *test) {
    for (uint16_t index = 0; index < BOOKS_OWN_ENTRIES; index++) {
        const char *name = books_catalog.entries[index]->name;
        CHECK(test, strncmp(name, "books.", 6) == 0);
        CHECK(test, strlen(name) <= EV_MAX_NAME_BYTES);
    }
}

static void t_the_fiscal_device_fact_keeps_its_d34_name(ctest_t *test) {
    CHECK_EQ_STR(test, books_fiscal_device_set_entry.name, "books.fiscal_device_set");
    CHECK_EQ_I64(test, books_fiscal_device_set_entry.border, EV_EXTERNAL);
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    char line[64];
    CHECK_EQ_U64(test, count_lines("lock 1 money.books 5\n"), 1);
    for (unsigned index = 0; index < BOOKS_ENTRIES; index++) {
        snprintf(line, sizeof line, "%u %s ", index, entry_names[index]);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines("head 45 f0720c9801f4eacf25d4b20de6318f94f8175205138341a52cf1f53b6754da7b\n"), 1);
}

static void t_lock_holds_the_range_lines_of_every_bounded_field(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("range "), 420);
    CHECK_EQ_U64(test, count_lines("range record "), 16);
    CHECK_EQ_U64(test, count_lines("range field request 1 13\n"), 4);
    CHECK_EQ_U64(test, count_lines("range field outcome 1 6\n"), 7);
    CHECK_EQ_U64(test, count_lines("range field line_count 1 50\n"), 2);
    CHECK_EQ_U64(test, count_lines("range field member_count 0 32\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field kind 4097 4101\n"), 1);
}

static void t_lock_head_is_the_chain_of_its_45_hashes(ctest_t *test) {
    uint8_t head[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&books_catalog, BOOKS_ENTRIES, head));
    CHECK(test, evcat_head(&books_catalog, 1, head));
    CHECK(test, !evcat_head(&books_catalog, BOOKS_ENTRIES + 1, head));
}

CTEST_SUITE("books_catalog",
            {"catalog_is_money_books_in_scope_five_with_45_entries",
             t_catalog_is_money_books_in_scope_five_with_45_entries},
            {"lists_clock_call_and_declare", t_lists_clock_call_and_declare},
            {"lists_no_caller_request_verdict_or_notify_entry", t_lists_no_caller_request_verdict_or_notify_entry},
            {"kinds_are_numbered_from_the_scope_base_in_entry_order",
             t_kinds_are_numbered_from_the_scope_base_in_entry_order},
            {"each_own_kind_resolves_to_its_entry", t_each_own_kind_resolves_to_its_entry},
            {"kinds_past_the_last_entry_and_of_other_scopes_have_no_entry",
             t_kinds_past_the_last_entry_and_of_other_scopes_have_no_entry},
            {"the_old_stored_facts_are_external_and_the_rest_internal",
             t_the_old_stored_facts_are_external_and_the_rest_internal},
            {"every_own_entry_has_the_books_prefix_and_a_name_that_fits",
             t_every_own_entry_has_the_books_prefix_and_a_name_that_fits},
            {"the_fiscal_device_fact_keeps_its_d34_name", t_the_fiscal_device_fact_keeps_its_d34_name},
            {"lock_names_the_catalog_and_every_entry_once", t_lock_names_the_catalog_and_every_entry_once},
            {"lock_holds_the_range_lines_of_every_bounded_field", t_lock_holds_the_range_lines_of_every_bounded_field},
            {"lock_head_is_the_chain_of_its_45_hashes", t_lock_head_is_the_chain_of_its_45_hashes})
