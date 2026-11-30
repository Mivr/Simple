#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/banktool/tests/bkfx.h"

enum { DAY_S = 86400, SALES_KEPT = 4096, VIVA_KEPT = 8192, MANY = 1025, PAGE_GUARD = 40 };

static const char list_week[] =
    "Card income 2026-11-24 to 2026-11-30: 4 nights with card money, Viva 68.00 EUR, receipts 72.00 EUR, "
    "difference: the receipts have 4.00 EUR more card money than Viva.\n"
    "2026-11-29 Sun | not final | Viva 0.00 EUR (0) | receipts 7.00 EUR | tips 0.00 EUR | receipts +7.00 EUR\n"
    "2026-11-28 Sat | final | Viva 50.00 EUR (2) | receipts 45.00 EUR | tips 5.00 EUR | Viva +5.00 EUR\n"
    "2026-11-26 Thu | final | Viva 10.00 EUR (1) | receipts 12.00 EUR | tips 0.00 EUR | receipts +2.00 EUR\n"
    "2026-11-25 Wed | final | Viva 8.00 EUR (1) | receipts 8.00 EUR | tips 0.00 EUR | equal\n";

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

static char g_args[128];

static int64_t utc_of(const char *date, int32_t hour, int32_t minute) {
    return (int64_t)bkfx_day(date) * DAY_S + hour * 3600 + minute * 60;
}

static bool odd_sunday(void) {
    cardpay_sale_t tipped = bkfx_sale_of(31, bkfx_local("2026-11-29", 21, 0), 2200);
    cardpay_sale_t other = bkfx_sale_of(32, bkfx_local("2026-11-29", 21, 5), 900);
    cardpay_sale_t refunded = bkfx_sale_of(33, bkfx_local("2026-11-29", 21, 10), 500);
    tipped.tip_cents = 200;
    other.flags = 0;
    refunded.status = CARDPAY_STATUS_REFUNDED;
    return bkfx_put_sale(&tipped) && bkfx_put_sale(&other) && bkfx_put_sale(&refunded) &&
           bkfx_receipt(40, bkfx_local("2026-11-29", 22, 0), 700, 0);
}

static bool week(void) {
    if (!bkfx_open(bkfx_local("2026-11-30", 14, 30))) return false;
    if (!bkfx_sale(1, bkfx_local("2026-11-25", 23, 0), 800) || !bkfx_receipt(1, bkfx_local("2026-11-25", 23, 1), 800, 0))
        return false;
    if (!bkfx_sale(2, bkfx_local("2026-11-26", 23, 0), 1000) || !bkfx_receipt(2, bkfx_local("2026-11-26", 23, 2), 1200, 0))
        return false;
    if (!bkfx_sale(3, bkfx_local("2026-11-28", 23, 0), 3000) || !bkfx_sale(4, bkfx_local("2026-11-29", 1, 0), 2000))
        return false;
    if (!bkfx_receipt(3, bkfx_local("2026-11-28", 23, 1), 4500, 500)) return false;
    if (!bkfx_viva_up_to(bkfx_local("2026-11-29", 18, 0)) || !bkfx_receipts_up_to(bkfx_local("2026-11-29", 18, 0)))
        return false;
    return odd_sunday();
}

static void t_the_last_seven_nights_are_listed_newest_first(ctest_t *t) {
    CHECK(t, week());
    CHECK_EQ_STR(t, bkfx_line(bkfx_ok("get_card_income", "{}"), 0),
                 "Card income 2026-11-24 to 2026-11-30: 4 nights with card money, Viva 90.00 EUR, receipts 72.00 EUR, "
                 "difference: Viva has 18.00 EUR more than the receipts.");
    CHECK_EQ_STR(t, bkfx_line(bkfx_ok("get_card_income", "{}"), 1),
                 "2026-11-29 Sun | not final | Viva 22.00 EUR (1) | receipts 7.00 EUR | tips 0.00 EUR | Viva +15.00 EUR");
}

static void t_a_range_lists_each_night_with_a_record(ctest_t *t) {
    CHECK(t, bkfx_open(bkfx_local("2026-11-30", 14, 30)));
    CHECK(t, bkfx_sale(1, bkfx_local("2026-11-25", 23, 0), 800) && bkfx_receipt(1, bkfx_local("2026-11-25", 23, 1), 800, 0));
    CHECK(t, bkfx_sale(2, bkfx_local("2026-11-26", 23, 0), 1000) &&
                 bkfx_receipt(2, bkfx_local("2026-11-26", 23, 2), 1200, 0));
    CHECK(t, bkfx_sale(3, bkfx_local("2026-11-28", 23, 0), 3000) && bkfx_sale(4, bkfx_local("2026-11-29", 1, 0), 2000));
    CHECK(t, bkfx_receipt(3, bkfx_local("2026-11-28", 23, 1), 4500, 500));
    CHECK(t, bkfx_viva_up_to(bkfx_local("2026-11-29", 18, 0)) && bkfx_receipts_up_to(bkfx_local("2026-11-29", 18, 0)));
    CHECK(t, bkfx_receipt(40, bkfx_local("2026-11-29", 22, 0), 700, 0));
    CHECK_EQ_STR(t, bkfx_ok("get_card_income", "{}"), list_week);
    CHECK_EQ_STR(t, bkfx_ok("get_card_income", "{\"from_date\":\"2026-11-24\",\"to_date\":\"2026-11-30\"}"), list_week);
    CHECK(t, strncmp(bkfx_ok("get_card_income", "{\"from_date\":\"2026-11-26\"}"), "Card income 2026-11-26 to 2026-11-30:",
                     37) == 0);
    CHECK(t, strncmp(bkfx_ok("get_card_income", "{\"from_date\":\"2026-11-02\"}"), "No card income from 2026-11-02 to "
                     "2026-11-08.\n", 46) == 0);
    CHECK(t, strncmp(bkfx_ok("get_card_income", "{\"to_date\":\"2026-11-28\"}"), "Card income 2026-11-22 to 2026-11-28: "
                     "3 nights", 46) == 0);
    CHECK_EQ_U64(t, bkfx_submits(), 0);
}

static void t_one_night_shows_every_viva_figure_that_is_not_zero(ctest_t *t) {
    const char *text;
    CHECK(t, week());
    text = bkfx_ok("get_card_income", "{\"date\":\"2026-11-29\"}");
    CHECK(t, strncmp(text, sunday_head, strlen(sunday_head)) == 0);
    CHECK(t, strncmp(bkfx_line(text, 9), "- 2026-11-29 21:00 22.00 EUR terminal 7001 payment ", 51) == 0);
    CHECK_EQ_STR(t, bkfx_line(text, 10), "Receipts paid by card without a Viva payment: 1, 7.00 EUR.");
    CHECK_EQ_STR(t, bkfx_line(text, 11), "- 2026-11-29 22:00 7.00 EUR receipt 40");
    CHECK_EQ_STR(t, bkfx_line(text, 12),
                 "Suggested lines to ring up on the bar till (a receipt rung up now carries today's date; night "
                 "2026-11-29 keeps its own record) (the night is not final; this may change):");
    CHECK(t, strncmp(bkfx_line(text, 13), "- 22.00 EUR for the payment at 2026-11-29 21:00: if it was a tip,", 65) == 0);
    CHECK_EQ_U64(t, bkfx_lines(text), 14);
}

static void t_a_night_without_records_and_a_future_night(ctest_t *t) {
    CHECK(t, week());
    CHECK_EQ_STR(t, bkfx_ok("get_card_income", "{\"date\":\"2026-11-20\"}"),
                 "Night 2026-11-20 (Friday): no card payments on either side.\n");
    CHECK_EQ_STR(t, bkfx_ok("get_card_income", "{\"date\":\"2026-12-02\"}"), "Night 2026-12-02 (Wednesday): not started.\n");
}

static void t_a_side_never_read_says_so(ctest_t *t) {
    CHECK(t, bkfx_open(bkfx_local("2026-11-30", 14, 30)));
    CHECK(t, bkfx_receipt(1, bkfx_local("2026-11-29", 22, 0), 700, 0));
    CHECK_EQ_STR(t, bkfx_line(bkfx_ok("get_card_income", "{\"date\":\"2026-11-29\"}"), 0),
                 "Night 2026-11-29 (Sunday): not final: Viva read up to not read yet, receipts taken in up to not read "
                 "yet.");
}

static void t_summer_and_winter_times_are_local(ctest_t *t) {
    const char *text;
    CHECK(t, bkfx_open(bkfx_local("2026-11-30", 14, 30)));
    CHECK(t, bkfx_sale(1, utc_of("2026-07-10", 21, 30), 1000) && bkfx_sale(2, utc_of("2026-01-10", 21, 30), 1000));
    text = bkfx_ok("get_card_income", "{\"date\":\"2026-07-10\"}");
    CHECK(t, strncmp(bkfx_line(text, 6), "- 2026-07-11 00:30 10.00 EUR terminal 7001 payment ", 51) == 0);
    text = bkfx_ok("get_card_income", "{\"date\":\"2026-01-10\"}");
    CHECK(t, strncmp(bkfx_line(text, 6), "- 2026-01-10 23:30 10.00 EUR terminal 7001 payment ", 51) == 0);
}

static bool many_receipts(const char *date) {
    uint32_t position;
    for (position = 0; position <= SALES_KEPT; position++) {
        if (!bkfx_receipt(1000u + position, bkfx_local(date, 20, 0) + position, 100, 0)) return false;
    }
    return true;
}

static bool many_sales(const char *date) {
    uint32_t position;
    for (position = 0; position <= VIVA_KEPT; position++) {
        if (!bkfx_sale(1000u + position, bkfx_local(date, 20, 0) + position, 100)) return false;
    }
    return true;
}

static const char *matching_line(const char *date) {
    snprintf(g_args, sizeof g_args, "{\"date\":\"%s\"}", date);
    return bkfx_line(bkfx_ok("get_card_income", g_args), 4);
}

static void t_a_night_older_than_the_kept_window_shows_totals_only(ctest_t *t) {
    CHECK(t, bkfx_open(bkfx_local("2026-11-30", 14, 30)));
    CHECK(t, many_sales("2026-06-01") && many_receipts("2026-06-02"));
    CHECK(t, bkfx_sale(1, bkfx_local("2026-06-03", 21, 0), 700));
    CHECK_EQ_STR(t, matching_line("2026-06-01"),
                 "Payments cannot be matched one by one: the night is older than the kept Viva payments and receipts; "
                 "totals only.");
    CHECK_EQ_STR(t, matching_line("2026-06-02"),
                 "Payments cannot be matched one by one: the night is older than the kept receipts; totals only.");
    CHECK_EQ_STR(t, matching_line("2026-06-03"), "Matched one to one: 0 (0 within 10 minutes, 0 within an hour).");
    CHECK_EQ_U64(t, bkfx_lines(bkfx_ok("get_card_income", "{\"date\":\"2026-06-02\"}")), 5);
    CHECK(t, bkfx_open(bkfx_local("2026-11-30", 14, 30)));
    CHECK(t, many_receipts("2026-06-01") && many_sales("2026-06-02"));
    CHECK_EQ_STR(t, matching_line("2026-06-02"),
                 "Payments cannot be matched one by one: the night is older than the kept Viva payments; totals only.");
}

static size_t count_prefixed(const char *text, const char *prefix) {
    size_t count = 0, length = strlen(prefix);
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

static void t_a_long_night_pages_within_the_text_budget(ctest_t *t) {
    const char *text;
    uint32_t position, offset = 0, pages = 0;
    size_t payments = 0, suggestions = 0;
    CHECK(t, bkfx_open(bkfx_local("2026-11-30", 14, 30)));
    for (position = 0; position < MANY; position++) CHECK(t, bkfx_sale(10u + position, bkfx_local("2026-11-20", 13, 0) + position * 60, 101 + (int32_t)position));
    do {
        snprintf(g_args, sizeof g_args, "{\"date\":\"2026-11-20\",\"offset\":%u}", offset);
        text = bkfx_ok("get_card_income", g_args);
        CHECK(t, bkfx_text_len() <= BANKTOOL_TEXT_BUDGET);
        CHECK(t, strstr(text, "Only the first 1024 payments of each side were matched.\n") != NULL);
        payments += count_prefixed(text, " terminal 7001 payment ");
        suggestions += count_prefixed(text, " for the payment at ");
        offset = next_offset(text);
        pages++;
    } while (offset != 0 && pages < PAGE_GUARD);
    CHECK(t, pages > 1 && pages < PAGE_GUARD);
    CHECK_EQ_U64(t, payments, 1024);
    CHECK_EQ_U64(t, suggestions, 1024);
}

static void t_receipts_that_do_not_fit_are_counted(ctest_t *t) {
    const char *text;
    uint32_t position;
    CHECK(t, bkfx_open(bkfx_local("2026-11-30", 14, 30)));
    for (position = 0; position < 200; position++) CHECK(t, bkfx_sale(10u + position, bkfx_local("2026-11-20", 13, 0) + position * 60, 101 + (int32_t)position));
    for (position = 0; position < 600; position++) CHECK(t, bkfx_receipt(10u + position, bkfx_local("2026-11-20", 13, 0) + position * 60, 50000 + (int32_t)position, 0));
    text = bkfx_ok("get_card_income", "{\"date\":\"2026-11-20\"}");
    CHECK(t, bkfx_text_len() <= BANKTOOL_TEXT_BUDGET);
    CHECK(t, strstr(text, "more receipts without a Viva payment not shown.\n") != NULL);
    CHECK(t, strstr(text, "Suggested lines to ring up on the bar till") != NULL);
    CHECK(t, next_offset(text) > 0);
}

CTEST_SUITE("banktool_card", {"the_last_seven_nights_are_listed_newest_first", t_the_last_seven_nights_are_listed_newest_first},
            {"a_range_lists_each_night_with_a_record", t_a_range_lists_each_night_with_a_record},
            {"one_night_shows_every_viva_figure_that_is_not_zero", t_one_night_shows_every_viva_figure_that_is_not_zero},
            {"a_night_without_records_and_a_future_night", t_a_night_without_records_and_a_future_night},
            {"a_side_never_read_says_so", t_a_side_never_read_says_so},
            {"summer_and_winter_times_are_local", t_summer_and_winter_times_are_local},
            {"a_night_older_than_the_kept_window_shows_totals_only",
             t_a_night_older_than_the_kept_window_shows_totals_only},
            {"a_long_night_pages_within_the_text_budget", t_a_long_night_pages_within_the_text_budget},
            {"receipts_that_do_not_fit_are_counted", t_receipts_that_do_not_fit_are_counted})
