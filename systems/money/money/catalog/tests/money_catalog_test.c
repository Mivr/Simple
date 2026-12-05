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
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/money/catalog/money_lock.h"

static const char *const entry_names[MONEY_ENTRIES] = {
    "money.sales_put_receipt", "money.sales_put_taken_up_to", "money.sales_receipt_set",
    "money.sales_night_totals_set", "money.sales_night_totals_dropped", "money.sales_taken_up_to",
    "money.sales_rejected", "money.sales_night_figures", "money.forecast_put", "money.forecast_set",
    "money.forecast_cleared", "money.forecast_rejected", "money.ledger_add", "money.ledger_void",
    "money.ledger_count", "money.ledger_entry_added", "money.ledger_entry_voided", "money.ledger_count_recorded",
    "money.ledger_rejected", "money.answered_money", "money.answered_cash_books", "money.answered_cash_write",
    "money.imported_call", "clock.tick", "call.asked", "call.reply", "declare.row", "clock.wake"};

static const bool internal_entry[MONEY_OWN_ENTRIES] = {
    false, false, false, false, false, false, false, false, true, true, true, true,
    true,  true,  true,  false, false, false, false, true, true, true, true};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= money_lock_len; position++) {
        bool starts_line = position == 0 || money_lock[position - 1] == '\n';
        if (starts_line && memcmp(money_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_catalog_is_money_money_in_scope_one_with_28_entries(ctest_t *test) {
    CHECK_EQ_STR(test, money_catalog.name, "money.money");
    CHECK_EQ_U64(test, money_catalog.scope, 1);
    CHECK_EQ_U64(test, money_catalog.entry_count, MONEY_ENTRIES);
    CHECK_EQ_U64(test, money_catalog.library_count, MONEY_LIBRARIES);
    CHECK_EQ_U64(test, MONEY_OWN_ENTRIES + 5, MONEY_ENTRIES);
}

static void t_lists_clock_call_and_declare(ctest_t *test) {
    CHECK(test, money_catalog.libraries[0] == &clock_library);
    CHECK(test, money_catalog.libraries[1] == &call_library);
    CHECK(test, money_catalog.libraries[2] == &declare_library);
    CHECK(test, evcat_entry(&money_catalog, MONEY_CLOCK_TICK) == &clock_tick_entry);
    CHECK(test, evcat_entry(&money_catalog, MONEY_CALL_ASKED) == &call_asked_entry);
    CHECK(test, evcat_entry(&money_catalog, MONEY_CALL_REPLY) == &call_reply_entry);
    CHECK(test, evcat_entry(&money_catalog, MONEY_DECLARE_ROW) == &declare_row_entry);
    CHECK(test, evcat_entry(&money_catalog, MONEY_CLOCK_WAKE) == &clock_wake_entry);
}

static void t_lists_no_caller_request_verdict_or_notify_entry(ctest_t *test) {
    for (uint16_t index = 0; index < money_catalog.entry_count; index++) {
        const char *name = money_catalog.entries[index]->name;
        CHECK(test, strncmp(name, "caller.", 7) != 0);
        CHECK(test, strncmp(name, "call.request", 12) != 0);
        CHECK(test, strncmp(name, "notify.", 7) != 0);
        CHECK(test, strcmp(name, "endpoints.verdict") != 0);
    }
}

static void t_kinds_are_numbered_from_the_scope_base_in_entry_order(ctest_t *test) {
    CHECK_EQ_U64(test, MONEY_SALES_PUT_RECEIPT, 4096);
    CHECK_EQ_U64(test, MONEY_SALES_NIGHT_FIGURES, 4103);
    CHECK_EQ_U64(test, MONEY_FORECAST_PUT, 4104);
    CHECK_EQ_U64(test, MONEY_LEDGER_ADD, 4108);
    CHECK_EQ_U64(test, MONEY_ANSWERED_MONEY, 4115);
    CHECK_EQ_U64(test, MONEY_IMPORTED_CALL, 4118);
    CHECK_EQ_U64(test, MONEY_DECLARE_ROW, 4122);
    CHECK_EQ_U64(test, MONEY_CLOCK_WAKE, 4123);
    for (uint16_t index = 0; index < MONEY_ENTRIES; index++)
        CHECK_EQ_STR(test, evcat_entry(&money_catalog, MONEY_SALES_PUT_RECEIPT + index)->name, entry_names[index]);
}

static void t_each_own_kind_resolves_to_its_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&money_catalog, MONEY_SALES_PUT_RECEIPT) == &money_sales_put_receipt_entry);
    CHECK(test, evcat_entry(&money_catalog, MONEY_SALES_NIGHT_FIGURES) == &money_sales_night_figures_entry);
    CHECK(test, evcat_entry(&money_catalog, MONEY_FORECAST_REJECTED) == &money_forecast_rejected_entry);
    CHECK(test, evcat_entry(&money_catalog, MONEY_LEDGER_COUNT) == &money_ledger_count_entry);
    CHECK(test, evcat_entry(&money_catalog, MONEY_LEDGER_REJECTED) == &money_ledger_rejected_entry);
    CHECK(test, evcat_entry(&money_catalog, MONEY_ANSWERED_CASH_WRITE) == &money_answered_cash_write_entry);
    CHECK(test, evcat_entry(&money_catalog, MONEY_IMPORTED_CALL) == &money_imported_call_entry);
}

static void t_kinds_past_the_last_entry_and_of_other_scopes_have_no_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&money_catalog, MONEY_CLOCK_WAKE + 1) == NULL);
    CHECK(test, evcat_entry(&money_catalog, 0) == NULL);
    CHECK(test, evcat_entry(&money_catalog, 2 * EV_SCOPE_KINDS) == NULL);
}

static void t_inputs_and_facts_others_read_are_external(ctest_t *test) {
    for (uint16_t index = 0; index < MONEY_OWN_ENTRIES; index++) {
        const ev_entry *entry = money_catalog.entries[index];
        CHECK_EQ_I64(test, entry->border, internal_entry[index] ? EV_INTERNAL : EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, index == 22 ? EV_RECORDED_ONLY : EV_CONSUMED);
    }
    for (uint16_t index = MONEY_OWN_ENTRIES; index < MONEY_ENTRIES; index++)
        CHECK_EQ_I64(test, money_catalog.entries[index]->border, EV_EXTERNAL);
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    char line[64];
    CHECK_EQ_U64(test, count_lines("lock 1 money.money 1\n"), 1);
    for (unsigned index = 0; index < MONEY_ENTRIES; index++) {
        snprintf(line, sizeof line, "%u %s ", index, entry_names[index]);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines("head 28 827ba4a8af6f268aa1eaa8f7d75b17f729caf9ff1654d05d90e83983be5b72e4\n"), 1);
}

static void t_lock_holds_the_ranges_of_the_facts_and_answers(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("range "), 132);
    CHECK_EQ_U64(test, count_lines("range field call."), 35);
    CHECK_EQ_U64(test, count_lines("range field night 10957 47481\n"), 8);
    CHECK_EQ_U64(test, count_lines("range field up_to_utc 1 4102480799\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field hours 48 48\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field note_bytes 0 768\n"), 4);
    CHECK_EQ_U64(test, count_lines("range field text_bytes 0 4096\n"), 3);
    CHECK_EQ_U64(test, count_lines("range field reason 1 15\n"), 1);
}

static void t_lock_head_is_the_chain_of_its_28_hashes(ctest_t *test) {
    uint8_t head[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&money_catalog, MONEY_ENTRIES, head));
    CHECK(test, evcat_head(&money_catalog, 1, head));
    CHECK(test, !evcat_head(&money_catalog, MONEY_ENTRIES + 1, head));
}

CTEST_SUITE("money_catalog",
            {"catalog_is_money_money_in_scope_one_with_28_entries",
             t_catalog_is_money_money_in_scope_one_with_28_entries},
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
            {"lock_head_is_the_chain_of_its_28_hashes", t_lock_head_is_the_chain_of_its_28_hashes})
