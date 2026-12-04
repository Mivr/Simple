#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/view_card/tests/view_card_bench.h"

enum { SALES_KEPT = 4096, VIVA_KEPT = 8192, MANY = 1025, PAGE_GUARD = 40, MANY_PAYEES = 128, BUDGET = 24000 };

static bool many_receipts(const char *date) {
    for (uint32_t position = 0; position <= SALES_KEPT; position++) {
        if (!card_receipt(1000u + position, card_local(date, 20, 0) + position, 100, 0)) return false;
    }
    return true;
}

static bool many_sales(const char *date) {
    for (uint32_t position = 0; position <= VIVA_KEPT; position++) {
        if (!card_sale(1000u + position, card_local(date, 20, 0) + position, 100)) return false;
    }
    return true;
}

static const char *matching_line(const char *date) {
    bank_answered_card answered = card_night(date);
    bool is_error = true;
    return card_line(card_text(&answered, &is_error), 4);
}

static void t_a_night_older_than_the_kept_window_shows_totals_only(ctest_t *test) {
    bank_answered_card second = card_night("2026-06-02");
    bool is_error = true;
    CHECK(test, card_open());
    CHECK(test, many_sales("2026-06-01") && many_receipts("2026-06-02"));
    CHECK(test, card_sale(1, card_local("2026-06-03", 21, 0), 700));
    CHECK_EQ_STR(test, matching_line("2026-06-01"),
                 "Payments cannot be matched one by one: the night is older than the kept Viva payments and receipts; "
                 "totals only.");
    CHECK_EQ_STR(test, matching_line("2026-06-02"),
                 "Payments cannot be matched one by one: the night is older than the kept receipts; totals only.");
    CHECK_EQ_STR(test, matching_line("2026-06-03"), "Matched one to one: 0 (0 within 10 minutes, 0 within an hour).");
    CHECK_EQ_U64(test, card_lines(card_text(&second, &is_error)), 5);
}

static void t_a_night_older_than_the_kept_payments_names_the_payments(ctest_t *test) {
    CHECK(test, card_open());
    CHECK(test, many_receipts("2026-06-01") && many_sales("2026-06-02"));
    CHECK_EQ_STR(test, matching_line("2026-06-02"),
                 "Payments cannot be matched one by one: the night is older than the kept Viva payments; totals only.");
}

static size_t count_prefixed(const char *text, const char *prefix) {
    size_t count = 0;
    size_t length = strlen(prefix);
    const char *position = text;
    while ((position = strstr(position, prefix)) != NULL) {
        count++;
        position += length;
    }
    return count;
}

static uint32_t next_offset(const char *text) {
    const char *found = strstr(text, " more not shown; call again with offset ");
    unsigned offset = 0;
    if (found == NULL || sscanf(found, " more not shown; call again with offset %u.", &offset) != 1) return 0;
    return offset;
}

static void t_a_long_night_pages_within_the_text_budget(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-20");
    uint32_t pages = 0;
    size_t payments = 0;
    size_t suggestions = 0;
    bool is_error = true;
    CHECK(test, card_open());
    for (uint32_t position = 0; position < MANY; position++) {
        CHECK(test, card_sale(10u + position, card_local("2026-11-20", 13, 0) + position * 60, 101 + (int32_t)position));
    }
    do {
        const char *text = card_text(&answered, &is_error);
        CHECK(test, card_text_length() <= BUDGET);
        CHECK(test, strstr(text, "Only the first 1024 payments of each side were matched.\n") != NULL);
        payments += count_prefixed(text, " terminal 7001 payment ");
        suggestions += count_prefixed(text, " for the payment at ");
        answered.offset = next_offset(text);
        pages++;
    } while (answered.offset != 0 && pages < PAGE_GUARD);
    CHECK(test, pages > 1 && pages < PAGE_GUARD);
    CHECK_EQ_U64(test, payments, 1024);
    CHECK_EQ_U64(test, suggestions, 1024);
}

static void t_receipts_that_do_not_fit_are_counted(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-20");
    bool is_error = true;
    const char *text;
    CHECK(test, card_open());
    for (uint32_t position = 0; position < 200; position++) {
        CHECK(test, card_sale(10u + position, card_local("2026-11-20", 13, 0) + position * 60, 101 + (int32_t)position));
    }
    for (uint32_t position = 0; position < 600; position++) {
        CHECK(test, card_receipt(10u + position, card_local("2026-11-20", 13, 0) + position * 60, 50000 + (int32_t)position, 0));
    }
    text = card_text(&answered, &is_error);
    CHECK(test, card_text_length() <= BUDGET);
    CHECK(test, strstr(text, "more receipts without a Viva payment not shown.\n") != NULL);
    CHECK(test, strstr(text, "Suggested lines to ring up on the bar till") != NULL);
    CHECK(test, next_offset(text) > 0);
}

static void t_the_budget_line_appears_at_the_old_place(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-20");
    bool is_error = true;
    const char *text;
    CHECK(test, card_open());
    for (uint32_t position = 0; position < 300; position++) {
        CHECK(test, card_sale(10u + position, card_local("2026-11-20", 13, 0) + position * 60, 101 + (int32_t)position));
    }
    text = card_text(&answered, &is_error);
    CHECK(test, strstr(text, "Viva payments without a receipt: 300, ") != NULL);
    CHECK(test, strstr(text, " more not shown; call again with offset ") != NULL);
    CHECK(test, strstr(text, "\nSuggested lines to ring up on the bar till") != NULL);
    CHECK_EQ_U64(test, next_offset(text), count_prefixed(text, " terminal 7001 payment "));
    answered.offset = 5000;
    text = card_text(&answered, &is_error);
    CHECK(test, strstr(text, " more not shown;") == NULL);
    CHECK_EQ_U64(test, count_prefixed(text, " terminal 7001 payment "), 0);
}

static bool many_payees(void) {
    char account[40];
    char friendly[64];
    char name[64];
    bool added = true;
    for (uint32_t position = 0; position < MANY_PAYEES; position++) {
        snprintf(account, sizeof account, "%08x-0000-4000-8000-000000000000", position + 1u);
        snprintf(friendly, sizeof friendly, "Friendly name %03u of a supplier with a long name..........", position);
        snprintf(name, sizeof name, "Beneficiary name %03u of a supplier, as long as allowed.....", position);
        friendly[BANK_NAME_MAX] = 0;
        name[BANK_NAME_MAX] = 0;
        added = added && card_payee(account, card_ice_iban, friendly, name, false);
    }
    return added;
}

static void t_many_beneficiaries_stop_at_the_text_budget(ctest_t *test) {
    bank_answered_card answered = card_wallet_query(false, NULL, NULL);
    bool is_error = true;
    const char *text;
    CHECK(test, card_open() && many_payees());
    text = card_text(&answered, &is_error);
    CHECK(test, card_text_length() <= BUDGET);
    CHECK_EQ_STR(test, card_line(text, 0), "Viva wallet: 0 wallets, 128 saved beneficiaries.");
    CHECK(test, strstr(text, " more saved beneficiaries not shown.\nWallet transactions: not available yet") != NULL);
}

static void t_transactions_keep_room_before_the_beneficiaries_are_cut(ctest_t *test) {
    bank_answered_card answered = card_wallet_query(false, NULL, NULL);
    bool is_error = true;
    const char *text;
    CHECK(test, card_open() && many_payees());
    for (uint32_t position = 0; position < 80; position++) {
        CHECK(test, card_txn(1u + position, card_local("2026-11-20", 9, 0) + position * 60, 1000, "Payout"));
    }
    text = card_text(&answered, &is_error);
    CHECK(test, card_text_length() <= BUDGET);
    CHECK_EQ_U64(test, count_prefixed(text, " | balance after "), 50);
    CHECK(test, strstr(text, " more saved beneficiaries not shown.\nWallet transactions 2026-11-20 to 2026-11-30: 50.\n") != NULL);
}

CTEST_SUITE("view_card_paging",
            {"a_night_older_than_the_kept_window_shows_totals_only", t_a_night_older_than_the_kept_window_shows_totals_only},
            {"a_night_older_than_the_kept_payments_names_the_payments", t_a_night_older_than_the_kept_payments_names_the_payments},
            {"a_long_night_pages_within_the_text_budget", t_a_long_night_pages_within_the_text_budget},
            {"receipts_that_do_not_fit_are_counted", t_receipts_that_do_not_fit_are_counted},
            {"the_budget_line_appears_at_the_old_place", t_the_budget_line_appears_at_the_old_place},
            {"many_beneficiaries_stop_at_the_text_budget", t_many_beneficiaries_stop_at_the_text_budget},
            {"transactions_keep_room_before_the_beneficiaries_are_cut", t_transactions_keep_room_before_the_beneficiaries_are_cut})
