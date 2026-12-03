#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_cash_write/tests/view_cash_write_bench.h"

enum { TILL = MONEY_TOOL_BOOK_TILL_CASH };

static const cwb_receipt cash_ten = {MONEY_RECEIPT_SALE, 1000, 0};
static const cwb_receipt card_twelve = {MONEY_RECEIPT_SALE, 0, 1200};
static const cwb_receipt refund = {MONEY_RECEIPT_REFUND, 1370, 0};
static const cwb_receipt big_cash = {MONEY_RECEIPT_SALE, 2000001, 0};

static void t_a_night_without_receipts_books_nothing(ctest_t *test) {
    bool is_error = true;
    CHECK(test, cwb_open());
    CHECK_EQ_STR(test, cwb_call(TILL, "{\"date\":\"2026-12-03\"}", &is_error),
                 "Nothing booked: night 2026-12-03 has no POS receipts.\n");
    CHECK(test, !is_error);
    CHECK_EQ_U64(test, cwb_ledger()->n_entries, 0);
}

static void t_a_night_of_imported_totals_is_refused(ctest_t *test) {
    bool is_error = false;
    CHECK(test, cwb_open() && cwb_totals("2025-03-14", 70000, 28000));
    CHECK_EQ_STR(test, cwb_call(TILL, "{\"date\":\"2025-03-14\"}", &is_error),
                 "Refused: night 2025-03-14 has only imported night totals (bar and door), no cash figure; add its "
                 "till cash with add_cash_entry. Nothing changed.\n");
    CHECK(test, is_error);
}

static void t_receipts_without_cash_book_nothing(ctest_t *test) {
    bool is_error = true;
    CHECK(test, cwb_open() && cwb_receipts(10, 2, "2026-12-03", &card_twelve));
    CHECK_EQ_STR(test, cwb_call(TILL, "{\"date\":\"2026-12-03\"}", &is_error),
                 "Nothing booked: the POS receipts of night 2026-12-03 have no cash to book (cash 0.00, card "
                 "24.00).\n");
    CHECK(test, !is_error);
    CHECK(test, cwb_receipts(20, 1, "2026-12-02", &refund));
    CHECK_EQ_STR(test, cwb_call(TILL, "{\"date\":\"2026-12-02\"}", &is_error),
                 "Nothing booked: the POS receipts of night 2026-12-02 have no cash to book (cash -13.70, card "
                 "0.00).\n");
    CHECK(test, !is_error);
}

static void t_one_receipt_is_named_in_the_singular(ctest_t *test) {
    CHECK(test, cwb_open() && cwb_receipts(30, 1, "2026-12-03", &cash_ten) && cwb_taken(cwb_local("2026-12-05", 12, 0)));
    CHECK_EQ_STR(test, cwb_ok(TILL, "{\"date\":\"2026-12-03\"}"),
                 "Booked entry 1: in 10.00 from the POS cash of night 2026-12-03 (Thu).\n"
                 "2026-12-03 entry 1: in 10.00 | income/operations | till both registers (POS) | POS cash | balance "
                 "10.00 | by Ana Petrova 2026-12-06 18:00 | note: Cash of 1 POS receipt of night 2026-12-03, refunds "
                 "subtracted, tips recorded at the POS included.\n"
                 "Book balance now: 10.00 EUR.\n");
}

static void t_a_booked_night_is_refused_until_its_entry_is_voided(ctest_t *test) {
    bool is_error = false;
    CHECK(test, cwb_open() && cwb_receipts(40, 3, "2026-12-03", &cash_ten) && cwb_receipts(50, 1, "2026-12-03", &refund));
    CHECK(test, cwb_taken(cwb_local("2026-12-05", 12, 0)));
    CHECK(test, strncmp(cwb_ok(TILL, "{\"date\":\"2026-12-03\"}"), "Booked entry 1: in 16.30 ", 25) == 0);
    CHECK_EQ_STR(test, cwb_call(TILL, "{\"date\":\"2026-12-03\"}", &is_error),
                 "Refused: the till cash of night 2026-12-03 is already booked as entry 1 (in 16.30); void that entry "
                 "first to book it again. Nothing changed.\n");
    CHECK(test, is_error);
    CHECK(test, cwb_ok(MONEY_TOOL_VOID_CASH_ENTRY, "{\"entry_id\":1,\"reason\":\"booked too early\"}") != NULL);
    CHECK(test, strncmp(cwb_ok(TILL, "{\"date\":\"2026-12-03\"}"), "Booked entry 2: in 16.30 ", 25) == 0);
}

static void t_a_till_entry_made_by_hand_also_counts_as_booked(ctest_t *test) {
    bool is_error = false;
    CHECK(test, cwb_open() && cwb_receipts(40, 3, "2026-12-03", &cash_ten));
    CHECK(test, strncmp(cwb_ok(MONEY_TOOL_ADD_CASH_ENTRY, "{\"date\":\"2026-12-03\",\"direction\":\"in\",\"till\":\"bar\","
                                                          "\"amount\":30,\"counterparty\":\"Bar till\",\"note\":"
                                                          "\"bar cash\"}"), "Added entry 1.", 14) == 0);
    CHECK_EQ_STR(test, cwb_call(TILL, "{\"date\":\"2026-12-03\"}", &is_error),
                 "Refused: the till cash of night 2026-12-03 is already booked as entry 1 (in 30.00); void that entry "
                 "first to book it again. Nothing changed.\n");
}

static void t_cash_above_one_entry_is_refused(ctest_t *test) {
    bool is_error = false;
    CHECK(test, cwb_open() && cwb_receipts(60, 1, "2026-12-03", &big_cash));
    CHECK_EQ_STR(test, cwb_call(TILL, "{\"date\":\"2026-12-03\"}", &is_error),
                 "Refused: the POS cash of night 2026-12-03 (20000.01) is more than one entry may hold (20000.00); add "
                 "it with add_cash_entry in parts. Nothing changed.\n");
    CHECK(test, is_error);
}

static void t_a_running_night_is_booked_and_marked_not_final(ctest_t *test) {
    const char *text = NULL;
    CHECK(test, cwb_open());
    cwb_now(cwb_local("2026-12-06", 1, 15));
    CHECK(test, cwb_receipts(70, 4, "2026-12-05", &cash_ten) && cwb_taken(cwb_local("2026-12-06", 1, 0)));
    text = cwb_ok(TILL, "{\"date\":\"2026-12-05\"}");
    CHECK(test, text != NULL);
    CHECK_EQ_STR(test, cwb_line(text, 1), "The night is not final yet: receipts taken in up to 2026-12-06 01:00; later "
                                          "receipts are not included.");
    CHECK(test, strstr(text, "receipts of night 2026-12-05, refunds subtracted, tips recorded at the POS included. "
                             "Night not final: receipts taken in up to 2026-12-06 01:00.\n") != NULL);
}

static void t_booking_before_a_count_works_as_for_an_entry(ctest_t *test) {
    bool is_error = false;
    CHECK(test, cwb_open() && cwb_stage_count("2026-12-04", 0, true) == 1u && cwb_publish());
    CHECK(test, cwb_receipts(90, 2, "2026-12-03", &cash_ten) && cwb_taken(cwb_local("2026-12-05", 12, 0)));
    CHECK_EQ_STR(test, cwb_call(TILL, "{\"date\":\"2026-12-03\"}", &is_error),
                 "Refused: an entry for night 2026-12-03 would come before count 1 of 2026-12-04 and change its "
                 "difference; give before_count true if that is intended. Nothing changed.\n");
    CHECK(test, strstr(cwb_ok(TILL, "{\"date\":\"2026-12-03\",\"before_count\":true}"),
                       "\nCount 1 of 2026-12-04: difference now -20.00 (10.00 to 50.00: recheck the payouts and storno "
                       "receipts); it was +0.00.\nBook balance now: 20.00 EUR.\n") != NULL);
}

CTEST_SUITE("view_cash_write_till",
            {"a_night_without_receipts_books_nothing", t_a_night_without_receipts_books_nothing},
            {"a_night_of_imported_totals_is_refused", t_a_night_of_imported_totals_is_refused},
            {"receipts_without_cash_book_nothing", t_receipts_without_cash_book_nothing},
            {"one_receipt_is_named_in_the_singular", t_one_receipt_is_named_in_the_singular},
            {"a_booked_night_is_refused_until_its_entry_is_voided", t_a_booked_night_is_refused_until_its_entry_is_voided},
            {"a_till_entry_made_by_hand_also_counts_as_booked", t_a_till_entry_made_by_hand_also_counts_as_booked},
            {"cash_above_one_entry_is_refused", t_cash_above_one_entry_is_refused},
            {"a_running_night_is_booked_and_marked_not_final", t_a_running_night_is_booked_and_marked_not_final},
            {"booking_before_a_count_works_as_for_an_entry", t_booking_before_a_count_works_as_for_an_entry})
