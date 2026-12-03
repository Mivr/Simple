#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_cash/tests/ask_cash_bench.h"

enum { TILL = MONEY_TOOL_BOOK_TILL_CASH, NOTE_BYTES = 1024 };

static const cash_bench_receipt cash_ten = {MONEY_REG_BAR, MONEY_RECEIPT_SALE, 1000, 0};
static const cash_bench_receipt card_twelve = {MONEY_REG_DOOR, MONEY_RECEIPT_SALE, 0, 1200};
static const cash_bench_receipt refund = {MONEY_REG_BAR, MONEY_RECEIPT_REFUND, 1370, 0};
static const cash_bench_receipt big_cash = {MONEY_REG_BAR, MONEY_RECEIPT_SALE, 2000001, 0};
static char note[NOTE_BYTES];

static money_answered_cash_write refusal_of(const char *date, uint8_t reason, uint32_t subject) {
    money_answered_cash_write answered = {.night = cash_bench_day(date), .reason = reason, .subject = subject};
    return answered;
}

static cash_bench_added till_entry(const char *date, int32_t cash_cents, const char *text) {
    cash_bench_added added = cash_bench_entry_of(cash_bench_day(date), LEDGER_SHARED_IN, cash_cents);
    added.request.till = LEDGER_SHARED_TILL_BOTH;
    added.counterparty = "POS cash";
    added.note = text;
    return added;
}

static const char *note_of(const char *receipts, const char *date, const char *rest) {
    strcpy(note, "Cash of ");
    strcat(note, receipts);
    strcat(note, " of night ");
    strcat(note, date);
    strcat(note, ", refunds subtracted, tips recorded at the POS included.");
    strcat(note, rest);
    return note;
}

static uint32_t hand_made_bar_cash(void) {
    cash_bench_entry entry = {.date = "2026-12-03", .direction = LEDGER_SHARED_IN, .kind = LEDGER_SHARED_KIND_INCOME,
                              .category = LEDGER_SHARED_CATEGORY_OPERATIONS, .till = LEDGER_SHARED_TILL_BAR,
                              .amount_cents = 3000, .counterparty = "Bar till", .note = "bar cash"};
    return cash_bench_add(&entry);
}

static void t_a_night_without_receipts_books_nothing(ctest_t *test) {
    money_answered_cash_write answered = refusal_of("2026-12-03", MONEY_TILL_NO_RECEIPTS, 0);
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_not_booked("{\"date\":\"2026-12-03\"}", &answered,
                                      "Nothing booked: night 2026-12-03 has no POS receipts.\n"));
}

static void t_a_night_of_imported_totals_is_refused(ctest_t *test) {
    money_answered_cash_write answered = refusal_of("2025-03-14", MONEY_TILL_ONLY_TOTALS, 0);
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_totals("2025-03-14", 70000, 28000));
    CHECK(test, cash_bench_not_booked("{\"date\":\"2025-03-14\"}", &answered,
                                      "Refused: night 2025-03-14 has only imported night totals (bar and door), no "
                                      "cash figure; add its till cash with add_cash_entry. Nothing changed.\n"));
}

static void t_receipts_without_cash_book_nothing(ctest_t *test) {
    money_answered_cash_write first = refusal_of("2026-12-03", MONEY_TILL_NO_CASH, 0);
    money_answered_cash_write second = refusal_of("2026-12-02", MONEY_TILL_NO_CASH, 0);
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_receipts(10, 2, "2026-12-03", &card_twelve));
    CHECK(test, cash_bench_not_booked("{\"date\":\"2026-12-03\"}", &first,
                                      "Nothing booked: the POS receipts of night 2026-12-03 have no cash to book (cash "
                                      "0.00, card 24.00).\n"));
    CHECK(test, cash_bench_receipts(20, 1, "2026-12-02", &refund));
    CHECK(test, cash_bench_not_booked("{\"date\":\"2026-12-02\"}", &second,
                                      "Nothing booked: the POS receipts of night 2026-12-02 have no cash to book (cash "
                                      "-13.70, card 0.00).\n"));
}

static void t_one_receipt_is_named_in_the_singular(ctest_t *test) {
    cash_bench_added added = till_entry("2026-12-03", 1000, note_of("1 POS receipt", "2026-12-03", ""));
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_receipts(30, 1, "2026-12-03", &cash_ten));
    CHECK(test, cash_bench_taken(cash_bench_local("2026-12-05", 12, 0)));
    CHECK(test, cash_bench_adds(TILL, "{\"date\":\"2026-12-03\"}", &added));
}

static void t_a_booked_night_is_refused_until_its_entry_is_voided(ctest_t *test) {
    money_answered_cash_write answered = refusal_of("2026-12-03", MONEY_TILL_ALREADY_BOOKED, 1);
    cash_bench_added added = till_entry("2026-12-03", 1630, note_of("4 POS receipts", "2026-12-03", ""));
    cash_bench_entry booked = {.date = "2026-12-03", .direction = LEDGER_SHARED_IN, .kind = LEDGER_SHARED_KIND_INCOME,
                               .category = LEDGER_SHARED_CATEGORY_OPERATIONS, .till = LEDGER_SHARED_TILL_BOTH,
                               .amount_cents = 1630, .counterparty = "POS cash", .note = "till"};
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_receipts(40, 3, "2026-12-03", &cash_ten) && cash_bench_receipts(50, 1, "2026-12-03", &refund));
    CHECK(test, cash_bench_taken(cash_bench_local("2026-12-05", 12, 0)));
    CHECK(test, cash_bench_adds(TILL, "{\"date\":\"2026-12-03\"}", &added));
    CHECK(test, cash_bench_add(&booked) == 1u);
    CHECK(test, cash_bench_not_booked("{\"date\":\"2026-12-03\"}", &answered,
                                      "Refused: the till cash of night 2026-12-03 is already booked as entry 1 (in "
                                      "16.30); void that entry first to book it again. Nothing changed.\n"));
    CHECK(test, cash_bench_void(1, "booked too early"));
    CHECK(test, cash_bench_adds(TILL, "{\"date\":\"2026-12-03\"}", &added));
}

static void t_a_till_entry_made_by_hand_also_counts_as_booked(ctest_t *test) {
    money_answered_cash_write answered = refusal_of("2026-12-03", MONEY_TILL_ALREADY_BOOKED, 1);
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_receipts(40, 3, "2026-12-03", &cash_ten));
    CHECK(test, hand_made_bar_cash() == 1u);
    CHECK(test, cash_bench_not_booked("{\"date\":\"2026-12-03\"}", &answered,
                                      "Refused: the till cash of night 2026-12-03 is already booked as entry 1 (in "
                                      "30.00); void that entry first to book it again. Nothing changed.\n"));
}

static void t_cash_above_one_entry_is_refused(ctest_t *test) {
    money_answered_cash_write answered = refusal_of("2026-12-03", MONEY_TILL_TOO_MUCH, 0);
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_receipts(60, 1, "2026-12-03", &big_cash));
    CHECK(test, cash_bench_not_booked("{\"date\":\"2026-12-03\"}", &answered,
                                      "Refused: the POS cash of night 2026-12-03 (20000.01) is more than one entry may "
                                      "hold (20000.00); add it with add_cash_entry in parts. Nothing changed.\n"));
}

static void t_a_running_night_is_booked_and_marked_not_final(ctest_t *test) {
    cash_bench_added added = till_entry("2026-12-05", 4000,
                                        note_of("4 POS receipts", "2026-12-05",
                                                " Night not final: receipts taken in up to 2026-12-06 01:00.\n"));
    CHECK(test, cash_bench_start());
    cash_bench_now(cash_bench_local("2026-12-06", 1, 15));
    CHECK(test, cash_bench_receipts(70, 4, "2026-12-05", &cash_ten));
    CHECK(test, cash_bench_taken(cash_bench_local("2026-12-06", 1, 0)));
    CHECK(test, cash_bench_adds(TILL, "{\"date\":\"2026-12-05\"}", &added));
}

static void t_booking_before_a_count_works_as_for_an_entry(ctest_t *test) {
    cash_bench_added added = till_entry("2026-12-03", 2000, note_of("2 POS receipts", "2026-12-03", ""));
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_receipts(90, 2, "2026-12-03", &cash_ten) && cash_bench_count("2026-12-04", 0) == 1u);
    CHECK(test, cash_bench_taken(cash_bench_local("2026-12-05", 12, 0)));
    CHECK(test, cash_bench_adds(TILL, "{\"date\":\"2026-12-03\"}", &added));
    added.request.flags = LEDGER_SHARED_FLAG_BEFORE_COUNT;
    CHECK(test, cash_bench_adds(TILL, "{\"date\":\"2026-12-03\",\"before_count\":true}", &added));
}

static void t_a_hand_made_entry_of_another_night_does_not_count(ctest_t *test) {
    cash_bench_added added = till_entry("2026-12-04", 1000, note_of("1 POS receipt", "2026-12-04", ""));
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_receipts(30, 1, "2026-12-04", &cash_ten) && hand_made_bar_cash() == 1u);
    CHECK(test, cash_bench_taken(cash_bench_local("2026-12-05", 12, 0)));
    CHECK(test, cash_bench_adds(TILL, "{\"date\":\"2026-12-04\"}", &added));
}

static void t_the_largest_till_cash_is_booked_as_one_entry(ctest_t *test) {
    static const cash_bench_receipt most = {MONEY_REG_BAR, MONEY_RECEIPT_SALE, 2000000, 0};
    cash_bench_added added = till_entry("2026-12-03", 2000000, note_of("1 POS receipt", "2026-12-03", ""));
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_receipts(30, 1, "2026-12-03", &most));
    CHECK(test, cash_bench_taken(cash_bench_local("2026-12-05", 12, 0)));
    CHECK(test, cash_bench_adds(TILL, "{\"date\":\"2026-12-03\"}", &added));
}

CTEST_SUITE("ask_cash_till",
            {"a_night_without_receipts_books_nothing", t_a_night_without_receipts_books_nothing},
            {"a_night_of_imported_totals_is_refused", t_a_night_of_imported_totals_is_refused},
            {"receipts_without_cash_book_nothing", t_receipts_without_cash_book_nothing},
            {"one_receipt_is_named_in_the_singular", t_one_receipt_is_named_in_the_singular},
            {"a_booked_night_is_refused_until_its_entry_is_voided",
             t_a_booked_night_is_refused_until_its_entry_is_voided},
            {"a_till_entry_made_by_hand_also_counts_as_booked", t_a_till_entry_made_by_hand_also_counts_as_booked},
            {"cash_above_one_entry_is_refused", t_cash_above_one_entry_is_refused},
            {"a_running_night_is_booked_and_marked_not_final", t_a_running_night_is_booked_and_marked_not_final},
            {"booking_before_a_count_works_as_for_an_entry", t_booking_before_a_count_works_as_for_an_entry},
            {"a_hand_made_entry_of_another_night_does_not_count", t_a_hand_made_entry_of_another_night_does_not_count},
            {"the_largest_till_cash_is_booked_as_one_entry", t_the_largest_till_cash_is_booked_as_one_entry})
