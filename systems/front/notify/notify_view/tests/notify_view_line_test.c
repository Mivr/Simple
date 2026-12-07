#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/notify_view/tests/notify_view_bench.h"

static const char vera_name[] = "\xD0\x92\xD0\xB5\xD1\x80\xD0\xB0 \xD0\x98\xD0\xB2\xD0\xB0\xD0\xBD\xD0\xBE\xD0\xB2\xD0\xB0";
static const char paid_note[] = "\xD0\xBF\xD0\xBB\xD0\xB0\xD1\x82\xD0\xB5\xD0\xBD\xD0\xBE \xD0\xB2 \xD0\xB1\xD1\x80\xD0\xBE\xD0\xB9";
static char expected[512];

static bool open_empty(void) {
    return view_bench_open();
}

static const char *only_line(void) {
    notify_answered list = view_bench_listing(NOTIFY_SHOW_ALL, 0, NOTIFY_VIEW_NO_UPPER_DAY, 0);
    return view_bench_line(view_bench_ok(&list), 1);
}

static uint32_t raise_kind(uint16_t kind, uint32_t number) {
    view_bench_raise raise = view_bench_numbered(kind, number, view_bench_local("2026-12-05", 12, 0), "A title");
    return view_bench_raise_one(&raise);
}

static void put_since(view_bench_raise *raise, int32_t night) {
    raise->subject[4] = (uint8_t)night;
    raise->subject[5] = (uint8_t)(night >> 8);
    raise->subject[6] = (uint8_t)(night >> 16);
    raise->subject[7] = (uint8_t)(night >> 24);
}

static void t_each_kind_names_its_subject(ctest_t *test) {
    CHECK(test, open_empty());
    CHECK_EQ_U64(test, raise_kind(NOTIFY_KIND_PAYMENT_OVERDUE, 4), 1);
    CHECK_EQ_STR(test, only_line(),
                 "1 | open | payment overdue | for payment request 4 | night - | amount - | A title | raised "
                 "2026-12-05 12:00");
    CHECK(test, open_empty());
    CHECK_EQ_U64(test, raise_kind(NOTIFY_KIND_CARD_GAP, (uint32_t)view_bench_day("2026-12-04")), 1);
    CHECK(test, strstr(only_line(), " | card income gap | for night 2026-12-04 | ") != NULL);
    CHECK(test, open_empty());
    CHECK_EQ_U64(test, raise_kind(NOTIFY_KIND_ADAPTER_FAILING, 4), 1);
    CHECK(test, strstr(only_line(), " | adapter failing | for adapter 4 | ") != NULL);
    CHECK(test, open_empty());
    CHECK_EQ_U64(test, raise_kind(NOTIFY_KIND_INVOICE_UNPAID, 4000000000u), 1);
    CHECK(test, strstr(only_line(), " | invoice unpaid | for invoice 4000000000 | ") != NULL);
}

static void t_a_failing_adapter_names_the_night_its_streak_began(ctest_t *test) {
    view_bench_raise raise = view_bench_numbered(NOTIFY_KIND_ADAPTER_FAILING, 4, view_bench_local("2026-11-20", 6, 0), "Failing");
    put_since(&raise, view_bench_day("2026-11-19"));
    CHECK(test, open_empty());
    CHECK_EQ_U64(test, view_bench_raise_one(&raise), 1);
    CHECK_EQ_STR(test, only_line(),
                 "1 | open | adapter failing | for adapter 4, since night 2026-11-19 | night - | amount - | Failing | "
                 "raised 2026-11-20 06:00");
}

static void t_a_subject_that_is_not_a_number_is_shown_in_hex(ctest_t *test) {
    view_bench_raise wide = view_bench_numbered(NOTIFY_KIND_INVOICE_UNPAID, 31, view_bench_local("2026-12-05", 12, 0), "Wide");
    view_bench_raise zero = view_bench_numbered(NOTIFY_KIND_PAYMENT_OVERDUE, 0, view_bench_local("2026-12-05", 12, 0), "Zero");
    notify_answered list = view_bench_open_list(0);
    wide.subject[8] = 1;
    wide.subject[15] = 0xAB;
    put_since(&zero, 5);
    CHECK(test, open_empty());
    CHECK_EQ_U64(test, view_bench_raise_one(&wide), 1);
    CHECK_EQ_U64(test, view_bench_raise_one(&zero), 2);
    CHECK(test, strstr(view_bench_line(view_bench_ok(&list), 2), "1 | open | invoice unpaid | for subject 1f0000000000000001000000000000ab | ") != NULL);
    CHECK(test, strstr(view_bench_line(view_bench_ok(&list), 1), "2 | open | payment overdue | for subject 00000000050000000000000000000000 | ") != NULL);
}

static void t_night_and_amount_are_shown_when_they_matter(ctest_t *test) {
    view_bench_raise raise = view_bench_numbered(NOTIFY_KIND_CARD_GAP, 9, view_bench_local("2026-12-05", 12, 0), "Gap");
    raise.night = view_bench_day("2026-12-04");
    raise.amount_cents = -400;
    CHECK(test, open_empty());
    CHECK_EQ_U64(test, view_bench_raise_one(&raise), 1);
    CHECK(test, strstr(only_line(), " | night 2026-12-04 | amount -4.00 EUR | Gap | ") != NULL);
    raise = view_bench_numbered(NOTIFY_KIND_INVOICE_UNPAID, 9, view_bench_local("2026-12-05", 12, 0), "Small");
    raise.amount_cents = 5;
    CHECK_EQ_U64(test, view_bench_raise_one(&raise), 2);
    CHECK(test, strstr(only_line(), " | night - | amount 0.05 EUR | Small | ") != NULL);
    raise = view_bench_numbered(NOTIFY_KIND_PAYMENT_OVERDUE, 9, view_bench_local("2026-12-05", 12, 0), "Large");
    raise.amount_cents = -123456789;
    CHECK_EQ_U64(test, view_bench_raise_one(&raise), 3);
    CHECK(test, strstr(only_line(), " | amount -1234567.89 EUR | Large | ") != NULL);
}

static void t_times_are_local_in_summer_and_in_winter(ctest_t *test) {
    view_bench_raise summer = {NOTIFY_KIND_INVOICE_UNPAID, {1}, 0, 1783069200, 0, "Summer"};
    view_bench_raise winter = {NOTIFY_KIND_INVOICE_UNPAID, {2}, 0, 1798279200, 0, "Winter"};
    CHECK(test, open_empty());
    CHECK_EQ_U64(test, view_bench_raise_one(&summer), 1);
    CHECK(test, strstr(only_line(), " | Summer | raised 2026-07-03 12:00") != NULL);
    CHECK_EQ_U64(test, view_bench_raise_one(&winter), 2);
    CHECK(test, strstr(only_line(), " | Winter | raised 2026-12-26 12:00") != NULL);
}

static void t_a_done_line_names_who_when_and_the_note(ctest_t *test) {
    CHECK(test, open_empty());
    CHECK_EQ_U64(test, raise_kind(NOTIFY_KIND_INVOICE_UNPAID, 1), 1);
    CHECK(test, view_bench_close(1, VB_VERA, view_bench_local("2026-12-06", 9, 5), NULL));
    strcpy(expected, "1 | done | invoice unpaid | for invoice 1 | night - | amount - | A title | raised 2026-12-05 12:00 | done by ");
    strcat(expected, vera_name);
    strcat(expected, " 2026-12-06 09:05");
    CHECK_EQ_STR(test, only_line(), expected);
    CHECK_EQ_U64(test, raise_kind(NOTIFY_KIND_INVOICE_UNPAID, 2), 2);
    CHECK(test, view_bench_close(2, 77, view_bench_local("2026-12-06", 9, 6), paid_note));
    CHECK_EQ_U64(test, alerts_note(notify_view_bench_list(), 2).len, 26);
    strcpy(expected, "2 | done | invoice unpaid | for invoice 2 | night - | amount - | A title | raised 2026-12-05 12:00 | ");
    strcat(expected, "done by person 77 2026-12-06 09:06 | note: ");
    strcat(expected, paid_note);
    CHECK_EQ_STR(test, only_line(), expected);
    CHECK_EQ_U64(test, raise_kind(NOTIFY_KIND_INVOICE_UNPAID, 3), 3);
    CHECK(test, view_bench_close(3, 99, view_bench_local("2026-12-06", 9, 7), NULL));
    CHECK(test, strstr(only_line(), " | done by person 99 2026-12-06 09:07") != NULL);
}

static void t_a_note_that_did_not_fully_arrive_is_marked_incomplete(ctest_t *test) {
    CHECK(test, open_empty());
    CHECK_EQ_U64(test, raise_kind(NOTIFY_KIND_INVOICE_UNPAID, 1), 1);
    CHECK(test, view_bench_close_incomplete(1, VB_BORIS, view_bench_local("2026-12-01", 9, 0), 40));
    CHECK_EQ_STR(test, only_line(),
                 "1 | done | invoice unpaid | for invoice 1 | night - | amount - | A title | raised 2026-12-05 12:00 | "
                 "done by Boris Kolev 2026-12-01 09:00 | note incomplete");
}

CTEST_SUITE("notify_view_line", {"each_kind_names_its_subject", t_each_kind_names_its_subject},
            {"a_failing_adapter_names_the_night_its_streak_began",
             t_a_failing_adapter_names_the_night_its_streak_began},
            {"a_subject_that_is_not_a_number_is_shown_in_hex", t_a_subject_that_is_not_a_number_is_shown_in_hex},
            {"night_and_amount_are_shown_when_they_matter", t_night_and_amount_are_shown_when_they_matter},
            {"times_are_local_in_summer_and_in_winter", t_times_are_local_in_summer_and_in_winter},
            {"a_done_line_names_who_when_and_the_note", t_a_done_line_names_who_when_and_the_note},
            {"a_note_that_did_not_fully_arrive_is_marked_incomplete",
             t_a_note_that_did_not_fully_arrive_is_marked_incomplete})
