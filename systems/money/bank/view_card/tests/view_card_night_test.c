#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/view_card/tests/view_card_bench.h"

enum { PAIRED = 70, PLAIN_CENTS = 1280, ODD_CENTS = 1420, TIPPED = 64, STEP_S = 300, DAY_S = 86400 };

static const char card_example[] =
    "Night 2026-11-28 (Saturday): final on both sides.\n"
    "Viva card: 912.40 EUR in 71 payments.\n"
    "Receipts paid by card: 897.40 EUR; tips on the receipts: 64.00 EUR.\n"
    "Difference: Viva has 15.00 EUR more than the receipts.\n"
    "Matched one to one: 70 (69 within 10 minutes, 1 within an hour).\n"
    "Viva payments without a receipt: 1, 15.00 EUR.\n"
    "- 2026-11-29 01:12 15.00 EUR terminal 7001 payment 0c5e7a10-1d2b-4c3d-9e4f-5a6b7c8d9e0f\n"
    "Receipts paid by card without a Viva payment: 0, 0.00 EUR.\n"
    "Suggested lines to ring up on the bar till (a receipt rung up now carries today's date; night 2026-11-28 keeps "
    "its own record):\n"
    "- 15.00 EUR for the payment at 2026-11-29 01:12: if it was a tip, one tip line of 15.00 EUR paid by card; if "
    "drinks were sold, the drinks at their menu prices, once the owner says what was sold.\n";

static const char sunday_head[] =
    "Night 2026-11-29 (Sunday): not final: Viva read up to 2026-11-29 18:00, receipts taken in up to 2026-11-29 "
    "18:00.\n"
    "Viva card: 22.00 EUR in 1 payment.\n"
    "Viva's own tip figure: 2.00 EUR.\n"
    "Other Viva sources (not the venue's terminals): 1 payment, 9.00 EUR, not compared.\n"
    "Not counted: 1 Viva row, 5.00 EUR (failed, pending, refunded, cancelled, disputed or not a card charge).\n"
    "Receipts paid by card: 7.00 EUR; tips on the receipts: 0.00 EUR.\n"
    "Difference: Viva has 15.00 EUR more than the receipts.\n"
    "Matched one to one: 0 (0 within 10 minutes, 0 within an hour).\n"
    "Viva payments without a receipt: 1, 22.00 EUR.\n";

static bool paired_night(void) {
    int64_t first = card_local("2026-11-28", 22, 0);
    for (uint32_t position = 0; position < PAIRED; position++) {
        int64_t receipt_utc = first + (int64_t)position * STEP_S;
        bool odd = position == PAIRED - 1u;
        int32_t cents = odd ? ODD_CENTS : PLAIN_CENTS;
        if (!card_receipt(100u + position, receipt_utc, cents, position < TIPPED ? 100 : 0)) return false;
        if (!card_sale(500u + position, receipt_utc + (odd ? 1200 : 60), cents)) return false;
    }
    return true;
}

static bool example_story(void) {
    bank_cardpay_sale lone;
    if (!card_open() || !paired_night()) return false;
    lone = card_sale_of(900, card_local("2026-11-29", 1, 12), 1500);
    if (!wallet_id_from_text(core_str_from_cstr("0c5e7a10-1d2b-4c3d-9e4f-5a6b7c8d9e0f"), lone.sale_id)) return false;
    if (!card_put_sale(&lone)) return false;
    return card_viva_up_to(card_local("2026-11-29", 18, 0)) && card_receipts_up_to(card_local("2026-11-29", 18, 0));
}

static void t_the_card_income_example_is_exact(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-28");
    CHECK(test, example_story());
    CHECK(test, card_says(&answered, card_example));
}

static void t_one_night_shows_every_viva_figure_that_is_not_zero(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-29");
    bool is_error = true;
    const char *text;
    CHECK(test, card_story_week());
    text = card_text(&answered, &is_error);
    CHECK(test, !is_error);
    CHECK(test, strncmp(text, sunday_head, strlen(sunday_head)) == 0);
    CHECK(test, strncmp(card_line(text, 9), "- 2026-11-29 21:00 22.00 EUR terminal 7001 payment ", 51) == 0);
    CHECK_EQ_STR(test, card_line(text, 10), "Receipts paid by card without a Viva payment: 1, 7.00 EUR.");
    CHECK_EQ_STR(test, card_line(text, 11), "- 2026-11-29 22:00 7.00 EUR receipt 40");
    CHECK_EQ_STR(test, card_line(text, 12),
                 "Suggested lines to ring up on the bar till (a receipt rung up now carries today's date; night "
                 "2026-11-29 keeps its own record) (the night is not final; this may change):");
    CHECK(test, strncmp(card_line(text, 13), "- 22.00 EUR for the payment at 2026-11-29 21:00: if it was a tip,", 65) == 0);
    CHECK_EQ_U64(test, card_lines(text), 14);
}

static void t_a_night_without_records_and_a_future_night(ctest_t *test) {
    bank_answered_card empty = card_night("2026-11-20");
    bank_answered_card future = card_night("2026-12-02");
    CHECK(test, card_story_week());
    CHECK(test, card_says(&empty, "Night 2026-11-20 (Friday): no card payments on either side.\n"));
    CHECK(test, card_says(&future, "Night 2026-12-02 (Wednesday): not started.\n"));
}

static void t_a_side_never_read_says_so(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-29");
    bool is_error = true;
    CHECK(test, card_open());
    CHECK(test, card_receipt(1, card_local("2026-11-29", 22, 0), 700, 0));
    CHECK_EQ_STR(test, card_line(card_text(&answered, &is_error), 0),
                 "Night 2026-11-29 (Sunday): not final: Viva not read yet, receipts not taken in yet.");
}

static void t_a_night_with_a_record_after_tonight_is_not_started(ctest_t *test) {
    bank_answered_card answered = card_night("2026-12-01");
    bool is_error = true;
    CHECK(test, card_story_week());
    CHECK(test, card_sale(77, card_local("2026-12-01", 20, 0), 900));
    CHECK_EQ_STR(test, card_line(card_text(&answered, &is_error), 0), "Night 2026-12-01 (Tuesday): not started.");
}

static void t_summer_and_winter_times_are_local(ctest_t *test) {
    bank_answered_card summer = card_night("2026-07-10");
    bank_answered_card winter = card_night("2026-01-10");
    bool is_error = true;
    CHECK(test, card_open());
    CHECK(test, card_sale(1, (int64_t)card_day("2026-07-10") * DAY_S + 21 * 3600 + 30 * 60, 1000));
    CHECK(test, card_sale(2, (int64_t)card_day("2026-01-10") * DAY_S + 21 * 3600 + 30 * 60, 1000));
    CHECK(test, strncmp(card_line(card_text(&summer, &is_error), 6), "- 2026-07-11 00:30 10.00 EUR terminal 7001 payment ", 51) == 0);
    CHECK(test, strncmp(card_line(card_text(&winter, &is_error), 6), "- 2026-01-10 23:30 10.00 EUR terminal 7001 payment ", 51) == 0);
}

CTEST_SUITE("view_card_night",
            {"the_card_income_example_is_exact", t_the_card_income_example_is_exact},
            {"one_night_shows_every_viva_figure_that_is_not_zero", t_one_night_shows_every_viva_figure_that_is_not_zero},
            {"a_night_without_records_and_a_future_night", t_a_night_without_records_and_a_future_night},
            {"a_side_never_read_says_so", t_a_side_never_read_says_so},
            {"a_night_with_a_record_after_tonight_is_not_started", t_a_night_with_a_record_after_tonight_is_not_started},
            {"summer_and_winter_times_are_local", t_summer_and_winter_times_are_local})
