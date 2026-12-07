#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

static monthcheck_list list;

static const monthcheck_item *item(uint8_t kind) {
    return &list.items[kind - 1u];
}

static bool check_on(const char *today) {
    return world_check("2026-11-01", today, &list);
}

static uint32_t unread(uint8_t state, const char *seen_day) {
    return monthcheck_world_invoice(&(world_invoice_spec){.state = state, .seen_day = seen_day});
}

static uint32_t read_invoice(int32_t gross, const char *tax_day, const char *seen_day) {
    return monthcheck_world_invoice(&(world_invoice_spec){.state = INVOICES_READ, .kind = INVOICES_KIND_INVOICE, .gross = gross,
                                               .currency = WORLD_EUR, .tax_day = tax_day, .seen_day = seen_day});
}

static void t_files_found_by_the_ninth_and_not_read_are_waiting(ctest_t *test) {
    uint32_t waiting;
    CHECK(test, world_clean_month());
    CHECK_EQ_U64(test, unread(INVOICES_NEW, "2026-12-10"), 1);
    CHECK(test, check_on("2026-12-12"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_INVOICES)->state, MONTHCHECK_DONE);
    waiting = unread(INVOICES_UNREADABLE, "2026-12-09");
    CHECK_EQ_U64(test, unread(INVOICES_NEW, "2026-11-20"), 3);
    CHECK(test, check_on("2026-12-04"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_INVOICES)->state, MONTHCHECK_NOT_YET);
    CHECK(test, check_on("2026-12-05"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_INVOICES)->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_INVOICES)->code, MONTHCHECK_CODE_FILES_WAITING);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_INVOICES)->count, 2);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_INVOICES)->subject, waiting);
}

static void t_a_read_invoice_of_the_month_with_fields_to_check(ctest_t *test) {
    uint32_t november;
    uint32_t october;
    CHECK(test, world_clean_month());
    october = read_invoice(4000, "2026-10-28", "2026-11-02");
    november = read_invoice(6000, "2026-11-12", "2026-11-13");
    CHECK_EQ_U64(test, october, 1);
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_INVOICES)->code, MONTHCHECK_CODE_FIELDS_TO_CHECK);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_INVOICES)->count, 1);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_INVOICES)->subject, november);
    CHECK(test, world_invoice_texts(november));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_INVOICES)->state, MONTHCHECK_DONE);
}

static void t_an_unmatched_bank_line_of_the_month(ctest_t *test) {
    uint32_t line;
    CHECK(test, world_clean_month());
    line = monthcheck_world_line(1, 1, "2026-11-25", -3000);
    CHECK_EQ_U64(test, line, 3);
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_BANK_MATCHED)->state, MONTHCHECK_NOT_YET);
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_BANK_MATCHED)->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_BANK_MATCHED)->code, MONTHCHECK_CODE_LINES_UNMATCHED);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_BANK_MATCHED)->count, 1);
    CHECK_EQ_I64(test, item(BOOKS_ITEM_BANK_MATCHED)->amount_cents, 3000);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_BANK_MATCHED)->subject, line);
}

static void t_an_unbalanced_match(ctest_t *test) {
    uint32_t match;
    CHECK(test, world_clean_month());
    match = world_match(BOOKS_MEMBER_CASH, 2, 10000, "2026-11-14");
    CHECK_EQ_U64(test, match, 4);
    CHECK(test, monthcheck_world_reason(match, BOOKS_REASON_OTHER, 0, -4000));
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_BANK_MATCHED)->code, MONTHCHECK_CODE_MATCH_UNBALANCED);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_BANK_MATCHED)->count, 1);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_BANK_MATCHED)->subject, match);
    CHECK(test, monthcheck_world_reason(match, BOOKS_REASON_OWNER, 0, -6000));
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_BANK_MATCHED)->state, MONTHCHECK_DONE);
}

static void t_money_matched_as_own_transfer_counts_as_matched(ctest_t *test) {
    uint32_t line;
    uint32_t match;
    CHECK(test, world_clean_month());
    line = monthcheck_world_line(1, 1, "2026-11-28", -20000);
    match = world_match(BOOKS_MEMBER_LINE, line, -20000, "2026-11-28");
    CHECK(test, monthcheck_world_reason(match, BOOKS_REASON_OWN_TRANSFER, 0, 20000));
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_BANK_MATCHED)->state, MONTHCHECK_DONE);
}

static void t_a_count_on_or_after_the_last_night_is_needed(ctest_t *test) {
    world_reset();
    CHECK(test, world_account("2026-10-01", NULL) == 1);
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_CASH)->code, MONTHCHECK_CODE_NO_COUNT);
    CHECK_EQ_I64(test, item(BOOKS_ITEM_CASH)->day, world_day("2026-11-30"));
    CHECK(test, world_count("2026-11-29"));
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_CASH)->code, MONTHCHECK_CODE_NO_COUNT);
    CHECK(test, world_count("2026-12-02"));
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_CASH)->state, MONTHCHECK_DONE);
}

static void t_cash_taken_out_and_not_explained(ctest_t *test) {
    uint32_t entry;
    uint32_t match;
    CHECK(test, world_clean_month());
    entry = monthcheck_world_cash("2026-11-20", LEDGER_SHARED_OUT, 1500);
    CHECK_EQ_U64(test, entry, 3);
    CHECK(test, monthcheck_world_cash("2026-12-01", LEDGER_SHARED_OUT, 900) == 4);
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_CASH)->code, MONTHCHECK_CODE_CASH_UNMATCHED);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_CASH)->count, 1);
    CHECK_EQ_I64(test, item(BOOKS_ITEM_CASH)->amount_cents, 1500);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_CASH)->subject, entry);
    match = world_match(BOOKS_MEMBER_CASH, entry, -1500, "2026-11-20");
    CHECK(test, monthcheck_world_reason(match, BOOKS_REASON_UNDOCUMENTED, BOOKS_UNDOCUMENTED_SHIFT_PAY, 1500));
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_CASH)->state, MONTHCHECK_DONE);
}

static void t_an_item_waiver_closes_the_money_items(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, monthcheck_world_cash("2026-11-20", LEDGER_SHARED_OUT, 1500) == 3);
    CHECK(test, world_mark(&(world_mark_spec){.month = "2026-11-01", .item = BOOKS_ITEM_CASH,
                                              .action = BOOKS_MARK_WAIVE,
                                              .decided_s = world_utc("2026-12-09", WORLD_NOON)}));
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_CASH)->state, MONTHCHECK_WAIVED);
    CHECK_EQ_U64(test, list.ready, 1);
}

CTEST_SUITE("monthcheck_money",
            {"files_found_by_the_ninth_and_not_read_are_waiting", t_files_found_by_the_ninth_and_not_read_are_waiting},
            {"a_read_invoice_of_the_month_with_fields_to_check", t_a_read_invoice_of_the_month_with_fields_to_check},
            {"an_unmatched_bank_line_of_the_month", t_an_unmatched_bank_line_of_the_month},
            {"an_unbalanced_match", t_an_unbalanced_match},
            {"money_matched_as_own_transfer_counts_as_matched", t_money_matched_as_own_transfer_counts_as_matched},
            {"a_count_on_or_after_the_last_night_is_needed", t_a_count_on_or_after_the_last_night_is_needed},
            {"cash_taken_out_and_not_explained", t_cash_taken_out_and_not_explained},
            {"an_item_waiver_closes_the_money_items", t_an_item_waiver_closes_the_money_items})
