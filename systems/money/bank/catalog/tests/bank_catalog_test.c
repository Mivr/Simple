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
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/bank/catalog/bank_lock.h"

static const char *const entry_names[BANK_ENTRIES] = {
    "bank.cardpay_put_sale", "bank.cardpay_put_taken_up_to", "bank.cardpay_sale_set",
    "bank.cardpay_taken_up_to", "bank.cardpay_rejected", "bank.wallet_put_balance",
    "bank.wallet_put_beneficiary", "bank.wallet_put_beneficiary_name", "bank.wallet_put_txn",
    "bank.wallet_balance_set", "bank.wallet_beneficiary_set", "bank.wallet_beneficiary_named",
    "bank.wallet_txn_set", "bank.wallet_rejected", "bank.payreq_request", "bank.payreq_mark_paid",
    "bank.payreq_cancel", "bank.payreq_added", "bank.payreq_reason_set", "bank.payreq_payment_marked",
    "bank.payreq_cancel_recorded", "bank.payreq_rejected", "bank.answered_card", "bank.answered_requests",
    "bank.raise_refused", "clock.tick", "call.asked", "call.reply", "declare.row", "clock.wake"};

static const uint16_t external_entries[] = {
    BANK_CARDPAY_PUT_SALE, BANK_CARDPAY_PUT_TAKEN_UP_TO, BANK_CARDPAY_SALE_SET, BANK_CARDPAY_TAKEN_UP_TO,
    BANK_CARDPAY_REJECTED, BANK_WALLET_PUT_BALANCE, BANK_WALLET_PUT_BENEFICIARY, BANK_WALLET_PUT_BENEFICIARY_NAME,
    BANK_WALLET_PUT_TXN, BANK_WALLET_BALANCE_SET, BANK_WALLET_TXN_SET, BANK_PAYREQ_ADDED,
    BANK_PAYREQ_PAYMENT_MARKED, BANK_PAYREQ_CANCEL_RECORDED, BANK_PAYREQ_REJECTED};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= bank_lock_len; position++) {
        bool starts_line = position == 0 || bank_lock[position - 1] == '\n';
        if (starts_line && memcmp(bank_lock + position, line, length) == 0) found++;
    }
    return found;
}

static bool is_external(uint16_t kind) {
    for (size_t index = 0; index < sizeof external_entries / sizeof external_entries[0]; index++) {
        if (external_entries[index] == kind) return true;
    }
    return false;
}

static void t_catalog_is_money_bank_in_scope_three_with_30_entries(ctest_t *test) {
    CHECK_EQ_STR(test, bank_catalog.name, "money.bank");
    CHECK_EQ_U64(test, bank_catalog.scope, 3);
    CHECK_EQ_U64(test, bank_catalog.entry_count, BANK_ENTRIES);
    CHECK_EQ_U64(test, BANK_ENTRIES, 30);
    CHECK_EQ_U64(test, BANK_OWN_ENTRIES, 25);
    CHECK_EQ_U64(test, bank_catalog.library_count, BANK_LIBRARIES);
}

static void t_lists_clock_call_and_declare(ctest_t *test) {
    CHECK(test, bank_catalog.libraries[0] == &clock_library);
    CHECK(test, bank_catalog.libraries[1] == &call_library);
    CHECK(test, bank_catalog.libraries[2] == &declare_library);
    CHECK(test, evcat_entry(&bank_catalog, BANK_CLOCK_TICK) == &clock_tick_entry);
    CHECK(test, evcat_entry(&bank_catalog, BANK_CALL_ASKED) == &call_asked_entry);
    CHECK(test, evcat_entry(&bank_catalog, BANK_CALL_REPLY) == &call_reply_entry);
    CHECK(test, evcat_entry(&bank_catalog, BANK_DECLARE_ROW) == &declare_row_entry);
    CHECK(test, evcat_entry(&bank_catalog, BANK_CLOCK_WAKE) == &clock_wake_entry);
}

static void t_lists_no_caller_request_verdict_or_notify_entry(ctest_t *test) {
    for (uint16_t index = 0; index < bank_catalog.entry_count; index++) {
        const char *name = bank_catalog.entries[index]->name;
        CHECK(test, strncmp(name, "caller.", 7) != 0);
        CHECK(test, strncmp(name, "call.request", 12) != 0);
        CHECK(test, strncmp(name, "notify.", 7) != 0);
        CHECK(test, strcmp(name, "endpoints.verdict") != 0);
    }
}

static void t_kinds_are_numbered_from_the_scope_base_in_entry_order(ctest_t *test) {
    CHECK_EQ_U64(test, BANK_CARDPAY_PUT_SALE, 12288);
    CHECK_EQ_U64(test, BANK_CARDPAY_REJECTED, 12292);
    CHECK_EQ_U64(test, BANK_WALLET_PUT_BALANCE, 12293);
    CHECK_EQ_U64(test, BANK_PAYREQ_REQUEST, 12302);
    CHECK_EQ_U64(test, BANK_ANSWERED_CARD, 12310);
    CHECK_EQ_U64(test, BANK_RAISE_REFUSED, 12312);
    CHECK_EQ_U64(test, BANK_DECLARE_ROW, 12316);
    CHECK_EQ_U64(test, BANK_CLOCK_WAKE, 12317);
    for (uint16_t index = 0; index < BANK_ENTRIES; index++)
        CHECK_EQ_STR(test, evcat_entry(&bank_catalog, BANK_CARDPAY_PUT_SALE + index)->name, entry_names[index]);
}

static void t_each_own_kind_resolves_to_its_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&bank_catalog, BANK_CARDPAY_SALE_SET) == &bank_cardpay_sale_set_entry);
    CHECK(test, evcat_entry(&bank_catalog, BANK_WALLET_PUT_TXN) == &bank_wallet_put_txn_entry);
    CHECK(test, evcat_entry(&bank_catalog, BANK_WALLET_BENEFICIARY_NAMED) == &bank_wallet_beneficiary_named_entry);
    CHECK(test, evcat_entry(&bank_catalog, BANK_PAYREQ_REQUEST) == &bank_payreq_request_entry);
    CHECK(test, evcat_entry(&bank_catalog, BANK_PAYREQ_PAYMENT_MARKED) == &bank_payreq_payment_marked_entry);
    CHECK(test, evcat_entry(&bank_catalog, BANK_ANSWERED_REQUESTS) == &bank_answered_requests_entry);
    CHECK(test, evcat_entry(&bank_catalog, BANK_RAISE_REFUSED) == &bank_raise_refused_entry);
}

static void t_kinds_past_the_last_entry_and_of_other_scopes_have_no_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&bank_catalog, BANK_CLOCK_WAKE + 1) == NULL);
    CHECK(test, evcat_entry(&bank_catalog, 0) == NULL);
    CHECK(test, evcat_entry(&bank_catalog, 2 * EV_SCOPE_KINDS) == NULL);
    CHECK(test, evcat_entry(&bank_catalog, 4 * EV_SCOPE_KINDS) == NULL);
}

static void t_the_mirror_inputs_and_the_copied_facts_are_external(ctest_t *test) {
    size_t external = 0;
    for (uint16_t index = 0; index < BANK_OWN_ENTRIES; index++) {
        const ev_entry *entry = bank_catalog.entries[index];
        bool listed = is_external((uint16_t)(BANK_CARDPAY_PUT_SALE + index));
        CHECK_EQ_I64(test, entry->border, listed ? EV_EXTERNAL : EV_INTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
        if (listed) external++;
    }
    CHECK_EQ_U64(test, external, sizeof external_entries / sizeof external_entries[0]);
    CHECK_EQ_U64(test, external, 15);
}

static void t_every_own_entry_has_the_bank_prefix_and_a_name_that_fits(ctest_t *test) {
    for (uint16_t index = 0; index < BANK_OWN_ENTRIES; index++) {
        const char *name = bank_catalog.entries[index]->name;
        CHECK(test, strncmp(name, "bank.", 5) == 0);
        CHECK(test, strlen(name) <= EV_MAX_NAME_BYTES);
    }
}

static void t_the_old_families_become_the_first_word_by_d34(ctest_t *test) {
    CHECK_EQ_STR(test, bank_cardpay_sale_set_entry.name, "bank.cardpay_sale_set");
    CHECK_EQ_STR(test, bank_wallet_txn_set_entry.name, "bank.wallet_txn_set");
    CHECK_EQ_STR(test, bank_payreq_added_entry.name, "bank.payreq_added");
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    char line[64];
    CHECK_EQ_U64(test, count_lines("lock 1 money.bank 3\n"), 1);
    for (unsigned index = 0; index < BANK_ENTRIES; index++) {
        snprintf(line, sizeof line, "%u %s ", index, entry_names[index]);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines("head 30 168da05038fa82f79801e7598e6880c2bb392602b10b413df21ea24c90e86a1d\n"), 1);
}

static void t_lock_holds_the_range_lines_of_every_bounded_field(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("range "), 112);
    CHECK_EQ_U64(test, count_lines("range field request 1 2048\n"), 6);
    CHECK_EQ_U64(test, count_lines("range field outcome 1 5\n"), 2);
    CHECK_EQ_U64(test, count_lines("range field kind 3073 3074\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field up_to_utc 1 4102480799\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field reason_len 1 140\n"), 1);
}

static void t_lock_head_is_the_chain_of_its_30_hashes(ctest_t *test) {
    uint8_t head[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&bank_catalog, BANK_ENTRIES, head));
    CHECK(test, evcat_head(&bank_catalog, 1, head));
    CHECK(test, !evcat_head(&bank_catalog, BANK_ENTRIES + 1, head));
}

CTEST_SUITE("bank_catalog",
            {"catalog_is_money_bank_in_scope_three_with_30_entries",
             t_catalog_is_money_bank_in_scope_three_with_30_entries},
            {"lists_clock_call_and_declare", t_lists_clock_call_and_declare},
            {"lists_no_caller_request_verdict_or_notify_entry", t_lists_no_caller_request_verdict_or_notify_entry},
            {"kinds_are_numbered_from_the_scope_base_in_entry_order",
             t_kinds_are_numbered_from_the_scope_base_in_entry_order},
            {"each_own_kind_resolves_to_its_entry", t_each_own_kind_resolves_to_its_entry},
            {"kinds_past_the_last_entry_and_of_other_scopes_have_no_entry",
             t_kinds_past_the_last_entry_and_of_other_scopes_have_no_entry},
            {"the_mirror_inputs_and_the_copied_facts_are_external", t_the_mirror_inputs_and_the_copied_facts_are_external},
            {"every_own_entry_has_the_bank_prefix_and_a_name_that_fits",
             t_every_own_entry_has_the_bank_prefix_and_a_name_that_fits},
            {"the_old_families_become_the_first_word_by_d34", t_the_old_families_become_the_first_word_by_d34},
            {"lock_names_the_catalog_and_every_entry_once", t_lock_names_the_catalog_and_every_entry_once},
            {"lock_holds_the_range_lines_of_every_bounded_field", t_lock_holds_the_range_lines_of_every_bounded_field},
            {"lock_head_is_the_chain_of_its_30_hashes", t_lock_head_is_the_chain_of_its_30_hashes})
