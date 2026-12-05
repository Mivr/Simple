#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/view_card/tests/view_card_bench.h"

static const char list_week[] =
    "Card income 2026-11-24 to 2026-11-30: 4 nights with card money, Viva 68.00 EUR, receipts 72.00 EUR, "
    "difference: the receipts have 4.00 EUR more card money than Viva.\n"
    "2026-11-29 Sun | not final | Viva 0.00 EUR (0) | receipts 7.00 EUR | tips 0.00 EUR | receipts +7.00 EUR\n"
    "2026-11-28 Sat | final | Viva 50.00 EUR (2) | receipts 45.00 EUR | tips 5.00 EUR | Viva +5.00 EUR\n"
    "2026-11-26 Thu | final | Viva 10.00 EUR (1) | receipts 12.00 EUR | tips 0.00 EUR | receipts +2.00 EUR\n"
    "2026-11-25 Wed | final | Viva 8.00 EUR (1) | receipts 8.00 EUR | tips 0.00 EUR | equal\n";

static bool starts_with(const char *text, const char *prefix) {
    return strncmp(text, prefix, strlen(prefix)) == 0;
}

static void t_the_last_seven_nights_are_listed_newest_first(ctest_t *test) {
    bank_answered_card answered = card_range("2026-11-24", "2026-11-30");
    bool is_error = true;
    const char *text;
    CHECK(test, card_story_week());
    text = card_text(&answered, &is_error);
    CHECK(test, !is_error);
    CHECK_EQ_STR(test, card_line(text, 0),
                 "Card income 2026-11-24 to 2026-11-30: 4 nights with card money, Viva 90.00 EUR, receipts 72.00 EUR, "
                 "difference: Viva has 18.00 EUR more than the receipts.");
    CHECK_EQ_STR(test, card_line(text, 1),
                 "2026-11-29 Sun | not final | Viva 22.00 EUR (1) | receipts 7.00 EUR | tips 0.00 EUR | Viva +15.00 EUR");
}

static void t_a_range_lists_each_night_with_a_record(ctest_t *test) {
    bank_answered_card week = card_range("2026-11-24", "2026-11-30");
    bank_answered_card from_third = card_range("2026-11-26", "2026-11-30");
    bank_answered_card empty = card_range("2026-11-02", "2026-11-08");
    bank_answered_card until_28 = card_range("2026-11-22", "2026-11-28");
    bool is_error = true;
    CHECK(test, card_story_list());
    CHECK_EQ_STR(test, card_text(&week, &is_error), list_week);
    CHECK(test, starts_with(card_text(&from_third, &is_error), "Card income 2026-11-26 to 2026-11-30:"));
    CHECK_EQ_STR(test, card_text(&empty, &is_error), "No card income from 2026-11-02 to 2026-11-08.\n");
    CHECK(test, starts_with(card_text(&until_28, &is_error), "Card income 2026-11-22 to 2026-11-28: 3 nights"));
}

static void t_one_night_in_a_list_is_counted_in_the_singular(ctest_t *test) {
    bank_answered_card answered = card_range("2026-11-25", "2026-11-25");
    CHECK(test, card_story_list());
    CHECK(test, card_says(&answered,
                          "Card income 2026-11-25 to 2026-11-25: 1 night with card money, Viva 8.00 EUR, receipts 8.00 EUR, "
                          "difference: none.\n"
                          "2026-11-25 Wed | final | Viva 8.00 EUR (1) | receipts 8.00 EUR | tips 0.00 EUR | equal\n"));
}

static void t_a_night_with_receipts_only_has_no_viva_figures(ctest_t *test) {
    bank_answered_card answered = card_range("2026-11-29", "2026-11-29");
    CHECK(test, card_story_list());
    CHECK(test, card_says(&answered,
                          "Card income 2026-11-29 to 2026-11-29: 1 night with card money, Viva 0.00 EUR, receipts 7.00 EUR, "
                          "difference: the receipts have 7.00 EUR more card money than Viva.\n"
                          "2026-11-29 Sun | not final | Viva 0.00 EUR (0) | receipts 7.00 EUR | tips 0.00 EUR | receipts +7.00 EUR\n"));
}

static void t_a_night_of_viva_only_is_listed_with_its_payments(ctest_t *test) {
    bank_answered_card answered = card_range("2026-11-20", "2026-11-21");
    CHECK(test, card_open());
    CHECK(test, card_sale(1, card_local("2026-11-20", 22, 0), 1234));
    CHECK(test, card_sale(2, card_local("2026-11-20", 22, 5), 66));
    CHECK(test, card_says(&answered,
                          "Card income 2026-11-20 to 2026-11-21: 1 night with card money, Viva 13.00 EUR, receipts 0.00 EUR, "
                          "difference: Viva has 13.00 EUR more than the receipts.\n"
                          "2026-11-20 Fri | not final | Viva 13.00 EUR (2) | receipts 0.00 EUR | tips 0.00 EUR | Viva +13.00 EUR\n"));
}

static void t_a_range_of_62_nights_is_listed_and_63_is_not_available(ctest_t *test) {
    bank_answered_card longest = card_range("2026-09-30", "2026-11-30");
    bank_answered_card too_long = card_range("2026-09-29", "2026-11-30");
    bool is_error = true;
    CHECK(test, card_story_list());
    CHECK(test, starts_with(card_text(&longest, &is_error), "Card income 2026-09-30 to 2026-11-30: 4 nights"));
    CHECK(test, !is_error);
    CHECK(test, card_broken_reply(&too_long, "", false));
}

static void t_a_night_at_the_end_of_the_calendar_is_listed(ctest_t *test) {
    bank_answered_card answered = card_range("2099-12-30", "2099-12-31");
    CHECK(test, card_open());
    CHECK(test, card_says(&answered, "No card income from 2099-12-30 to 2099-12-31.\n"));
}

CTEST_SUITE("view_card_list",
            {"the_last_seven_nights_are_listed_newest_first", t_the_last_seven_nights_are_listed_newest_first},
            {"a_range_lists_each_night_with_a_record", t_a_range_lists_each_night_with_a_record},
            {"one_night_in_a_list_is_counted_in_the_singular", t_one_night_in_a_list_is_counted_in_the_singular},
            {"a_night_with_receipts_only_has_no_viva_figures", t_a_night_with_receipts_only_has_no_viva_figures},
            {"a_night_of_viva_only_is_listed_with_its_payments", t_a_night_of_viva_only_is_listed_with_its_payments},
            {"a_range_of_62_nights_is_listed_and_63_is_not_available", t_a_range_of_62_nights_is_listed_and_63_is_not_available},
            {"a_night_at_the_end_of_the_calendar_is_listed", t_a_night_at_the_end_of_the_calendar_is_listed})
