#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledgertool/tests/ltfx.h"

static const ltfx_receipt_t cash_ten = {SALES_REG_BAR, SALES_KIND_SALE, 1000, 0};
static const ltfx_receipt_t card_twelve = {SALES_REG_DOOR, SALES_KIND_SALE, 0, 1200};
static const ltfx_receipt_t refund = {SALES_REG_BAR, SALES_KIND_REFUND, 1370, 0};
static const ltfx_receipt_t big_cash = {SALES_REG_BAR, SALES_KIND_SALE, 2000001, 0};

static bool open_ledger(void) {
    return ltfx_open(ltfx_local("2026-12-06", 18, 0));
}

static const char *book(const char *arguments, bool *is_error) {
    return ltfx_call("book_till_cash", arguments, is_error);
}

static void t_a_night_without_receipts_books_nothing(ctest_t *t) {
    size_t mark;
    bool is_error = true;
    CHECK(t, open_ledger());
    mark = ltfx_log_size();
    CHECK_EQ_STR(t, book("{\"date\":\"2026-12-03\"}", &is_error), "Nothing booked: night 2026-12-03 has no POS "
                                                                  "receipts.\n");
    CHECK(t, !is_error);
    CHECK_EQ_U64(t, ltfx_log_size(), mark);
}

static void t_a_night_of_imported_totals_is_refused(ctest_t *t) {
    bool is_error = false;
    CHECK(t, open_ledger());
    CHECK(t, ltfx_totals("2025-03-14", 70000, 28000));
    CHECK_EQ_STR(t, book("{\"date\":\"2025-03-14\"}", &is_error),
                 "Refused: night 2025-03-14 has only imported night totals (bar and door), no cash figure; add its "
                 "till cash with add_cash_entry. Nothing changed.\n");
    CHECK(t, is_error);
}

static void t_receipts_without_cash_book_nothing(ctest_t *t) {
    bool is_error = true;
    CHECK(t, open_ledger());
    CHECK(t, ltfx_receipts(10, 2, "2026-12-03", &card_twelve));
    CHECK_EQ_STR(t, book("{\"date\":\"2026-12-03\"}", &is_error),
                 "Nothing booked: the POS receipts of night 2026-12-03 have no cash to book (cash 0.00, card "
                 "24.00).\n");
    CHECK(t, !is_error);
    CHECK(t, ltfx_receipts(20, 1, "2026-12-02", &refund));
    CHECK_EQ_STR(t, book("{\"date\":\"2026-12-02\"}", &is_error),
                 "Nothing booked: the POS receipts of night 2026-12-02 have no cash to book (cash -13.70, card "
                 "0.00).\n");
    CHECK(t, !is_error);
}

static void t_one_receipt_is_named_in_the_singular(ctest_t *t) {
    CHECK(t, open_ledger());
    CHECK(t, ltfx_receipts(30, 1, "2026-12-03", &cash_ten) && ltfx_taken(ltfx_local("2026-12-05", 12, 0)));
    CHECK_EQ_STR(t, ltfx_ok("book_till_cash", "{\"date\":\"2026-12-03\"}"),
                 "Booked entry 1: in 10.00 from the POS cash of night 2026-12-03 (Thu).\n"
                 "2026-12-03 entry 1: in 10.00 | income/operations | till both registers (POS) | POS cash | balance "
                 "10.00 | by Ana Petrova 2026-12-06 18:00 | note: Cash of 1 POS receipt of night 2026-12-03, refunds "
                 "subtracted, tips recorded at the POS included.\n"
                 "Book balance now: 10.00 EUR.\n");
}

static void t_a_booked_night_is_refused_until_its_entry_is_voided(ctest_t *t) {
    size_t mark;
    bool is_error = false;
    CHECK(t, open_ledger());
    CHECK(t, ltfx_receipts(40, 3, "2026-12-03", &cash_ten) && ltfx_receipts(50, 1, "2026-12-03", &refund));
    CHECK(t, strncmp(ltfx_ok("book_till_cash", "{\"date\":\"2026-12-03\"}"), "Booked entry 1: in 16.30 ", 25) == 0);
    mark = ltfx_log_size();
    CHECK_EQ_STR(t, book("{\"date\":\"2026-12-03\"}", &is_error),
                 "Refused: the till cash of night 2026-12-03 is already booked as entry 1 (in 16.30); void that entry "
                 "first to book it again. Nothing changed.\n");
    CHECK(t, is_error);
    CHECK_EQ_U64(t, ltfx_log_size(), mark);
    CHECK(t, ltfx_void(1, "booked too early"));
    CHECK(t, strncmp(ltfx_ok("book_till_cash", "{\"date\":\"2026-12-03\"}"), "Booked entry 2: in 16.30 ", 25) == 0);
}

static void t_a_till_entry_made_by_hand_also_counts_as_booked(ctest_t *t) {
    bool is_error = false;
    CHECK(t, open_ledger());
    CHECK(t, ltfx_receipts(40, 3, "2026-12-03", &cash_ten));
    CHECK(t, strncmp(ltfx_ok("add_cash_entry", "{\"date\":\"2026-12-03\",\"direction\":\"in\",\"till\":\"bar\","
                                               "\"amount\":30,\"counterparty\":\"Bar till\",\"note\":\"bar cash\"}"),
                     "Added entry 1.", 14) == 0);
    CHECK_EQ_STR(t, book("{\"date\":\"2026-12-03\"}", &is_error),
                 "Refused: the till cash of night 2026-12-03 is already booked as entry 1 (in 30.00); void that entry "
                 "first to book it again. Nothing changed.\n");
}

static void t_cash_above_one_entry_is_refused(ctest_t *t) {
    bool is_error = false;
    CHECK(t, open_ledger());
    CHECK(t, ltfx_receipts(60, 1, "2026-12-03", &big_cash));
    CHECK_EQ_STR(t, book("{\"date\":\"2026-12-03\"}", &is_error),
                 "Refused: the POS cash of night 2026-12-03 (20000.01) is more than one entry may hold (20000.00); add "
                 "it with add_cash_entry in parts. Nothing changed.\n");
    CHECK(t, is_error);
}

static void t_a_running_night_is_booked_and_marked_not_final(ctest_t *t) {
    const char *text;
    size_t mark;
    CHECK(t, open_ledger());
    ltfx_set_now(ltfx_local("2026-12-06", 1, 15));
    CHECK(t, ltfx_receipts(70, 4, "2026-12-05", &cash_ten) && ltfx_taken(ltfx_local("2026-12-06", 1, 0)));
    mark = ltfx_log_size();
    text = ltfx_ok("book_till_cash", "{\"date\":\"2026-12-05\"}");
    CHECK_EQ_STR(t, ltfx_line(text, 1), "The night is not final yet: receipts taken in up to 2026-12-06 01:00; later "
                                        "receipts are not included.");
    CHECK(t, strstr(text, "receipts of night 2026-12-05, refunds subtracted, tips recorded at the POS included. Night "
                          "not final: receipts taken in up to 2026-12-06 01:00.\n") != NULL);
    CHECK_EQ_STR(t, ltfx_log_types(mark), "entry_added text_set text_set text_set text_set");
    CHECK(t, strstr(ltfx_ok("get_cash_summary", "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-05\"}"),
                    "\n2026-12-05 Sat | POS cash 40.00, not final | booked 40.00 | difference +0.00\n") != NULL);
}

static void t_the_summary_shows_unbooked_and_imported_nights(ctest_t *t) {
    CHECK(t, open_ledger());
    CHECK(t, ltfx_totals("2026-12-01", 70000, 28000) && ltfx_receipts(80, 2, "2026-12-02", &cash_ten));
    CHECK(t, ltfx_taken(ltfx_local("2026-12-04", 12, 0)));
    CHECK(t, strncmp(ltfx_ok("add_cash_entry", "{\"date\":\"2026-12-01\",\"direction\":\"in\",\"till\":\"door\","
                                               "\"amount\":280,\"counterparty\":\"Door till\",\"note\":\"door\"}"),
                     "Added entry 1.", 14) == 0);
    CHECK(t, strstr(ltfx_ok("get_cash_summary", "{\"from_date\":\"2026-12-01\",\"to_date\":\"2026-12-03\"}"),
                    "included):\n"
                    "2026-12-01 Tue | POS cash not known (imported night totals) | booked 280.00\n"
                    "2026-12-02 Wed | POS cash 20.00 | booked none | not booked\n"
                    "POS cash 20.00 on 1 night; booked 0.00; difference -20.00; 1 night not booked.\n") != NULL);
}

static void t_booking_before_a_count_works_as_for_an_entry(ctest_t *t) {
    bool is_error = false;
    CHECK(t, open_ledger());
    CHECK(t, ltfx_receipts(90, 2, "2026-12-03", &cash_ten) && ltfx_count("2026-12-04", 0, true, NULL) == 1);
    CHECK_EQ_STR(t, book("{\"date\":\"2026-12-03\"}", &is_error),
                 "Refused: an entry for night 2026-12-03 would come before count 1 of 2026-12-04 and change its "
                 "difference; give before_count true if that is intended. Nothing changed.\n");
    CHECK(t, strstr(ltfx_ok("book_till_cash", "{\"date\":\"2026-12-03\",\"before_count\":true}"),
                    "\nCount 1 of 2026-12-04: difference now -20.00 (10.00 to 50.00: recheck the payouts and storno "
                    "receipts); it was +0.00.\nBook balance now: 20.00 EUR.\n") != NULL);
}

CTEST_SUITE("ledgertool_till",
            {"a_night_without_receipts_books_nothing", t_a_night_without_receipts_books_nothing},
            {"a_night_of_imported_totals_is_refused", t_a_night_of_imported_totals_is_refused},
            {"receipts_without_cash_book_nothing", t_receipts_without_cash_book_nothing},
            {"one_receipt_is_named_in_the_singular", t_one_receipt_is_named_in_the_singular},
            {"a_booked_night_is_refused_until_its_entry_is_voided",
             t_a_booked_night_is_refused_until_its_entry_is_voided},
            {"a_till_entry_made_by_hand_also_counts_as_booked", t_a_till_entry_made_by_hand_also_counts_as_booked},
            {"cash_above_one_entry_is_refused", t_cash_above_one_entry_is_refused},
            {"a_running_night_is_booked_and_marked_not_final", t_a_running_night_is_booked_and_marked_not_final},
            {"the_summary_shows_unbooked_and_imported_nights", t_the_summary_shows_unbooked_and_imported_nights},
            {"booking_before_a_count_works_as_for_an_entry", t_booking_before_a_count_works_as_for_an_entry})
