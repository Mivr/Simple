#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/notify/alerttool/tests/atfx.h"

static bool open_empty(void) {
    return atfx_open(atfx_local("2026-12-10", 12, 0));
}

static const char *only_line(void) {
    return atfx_line(atfx_ok("list_notifications", "{\"status\":\"all\"}"), 1);
}

static uint32_t raise_kind(uint16_t kind, uint32_t number) {
    atfx_raise_t raise = atfx_numbered(kind, number, atfx_local("2026-12-05", 12, 0), "A title");
    return atfx_raise(&raise);
}

static void put_since(atfx_raise_t *raise, int32_t night) {
    raise->subject[4] = (uint8_t)night;
    raise->subject[5] = (uint8_t)(night >> 8);
    raise->subject[6] = (uint8_t)(night >> 16);
    raise->subject[7] = (uint8_t)(night >> 24);
}

static void t_each_kind_names_its_subject(ctest_t *t) {
    CHECK(t, open_empty());
    CHECK_EQ_U64(t, raise_kind(NOTIFY_KIND_PAYMENT_OVERDUE, 4), 1);
    CHECK_EQ_STR(t, only_line(),
                 "1 | open | payment overdue | for payment request 4 | night - | amount - | A title | raised "
                 "2026-12-05 12:00");
    CHECK(t, open_empty());
    CHECK_EQ_U64(t, raise_kind(NOTIFY_KIND_CARD_GAP, (uint32_t)atfx_day("2026-12-04")), 1);
    CHECK(t, strstr(only_line(), " | card income gap | for night 2026-12-04 | ") != NULL);
    CHECK(t, open_empty());
    CHECK_EQ_U64(t, raise_kind(NOTIFY_KIND_ADAPTER_FAILING, 4), 1);
    CHECK(t, strstr(only_line(), " | adapter failing | for adapter 4 | ") != NULL);
    CHECK(t, open_empty());
    CHECK_EQ_U64(t, raise_kind(NOTIFY_KIND_INVOICE_UNPAID, 4000000000u), 1);
    CHECK(t, strstr(only_line(), " | invoice unpaid | for invoice 4000000000 | ") != NULL);
}

static void t_a_failing_adapter_names_the_night_its_streak_began(ctest_t *t) {
    atfx_raise_t raise = atfx_numbered(NOTIFY_KIND_ADAPTER_FAILING, 4, atfx_local("2026-11-20", 6, 0), "Failing");
    put_since(&raise, atfx_day("2026-11-19"));
    CHECK(t, open_empty());
    CHECK_EQ_U64(t, atfx_raise(&raise), 1);
    CHECK_EQ_STR(t, only_line(),
                 "1 | open | adapter failing | for adapter 4, since night 2026-11-19 | night - | amount - | Failing | "
                 "raised 2026-11-20 06:00");
}

static void t_a_subject_that_is_not_a_number_is_shown_in_hex(ctest_t *t) {
    atfx_raise_t wide = atfx_numbered(NOTIFY_KIND_INVOICE_UNPAID, 31, atfx_local("2026-12-05", 12, 0), "Wide");
    atfx_raise_t zero = atfx_numbered(NOTIFY_KIND_PAYMENT_OVERDUE, 0, atfx_local("2026-12-05", 12, 0), "Zero");
    wide.subject[8] = 1;
    wide.subject[15] = 0xAB;
    put_since(&zero, 5);
    CHECK(t, open_empty());
    CHECK_EQ_U64(t, atfx_raise(&wide), 1);
    CHECK_EQ_U64(t, atfx_raise(&zero), 2);
    CHECK(t, strstr(atfx_line(atfx_ok("list_notifications", "{}"), 2),
                    "1 | open | invoice unpaid | for subject 1f0000000000000001000000000000ab | ") != NULL);
    CHECK(t, strstr(atfx_line(atfx_ok("list_notifications", "{}"), 1),
                    "2 | open | payment overdue | for subject 00000000050000000000000000000000 | ") != NULL);
}

static void t_night_and_amount_are_shown_when_they_matter(ctest_t *t) {
    atfx_raise_t raise = atfx_numbered(NOTIFY_KIND_CARD_GAP, 9, atfx_local("2026-12-05", 12, 0), "Gap");
    raise.night = atfx_day("2026-12-04");
    raise.amount_cents = -400;
    CHECK(t, open_empty());
    CHECK_EQ_U64(t, atfx_raise(&raise), 1);
    CHECK(t, strstr(only_line(), " | night 2026-12-04 | amount -4.00 EUR | Gap | ") != NULL);
    raise = atfx_numbered(NOTIFY_KIND_INVOICE_UNPAID, 9, atfx_local("2026-12-05", 12, 0), "Small");
    raise.amount_cents = 5;
    CHECK_EQ_U64(t, atfx_raise(&raise), 2);
    CHECK(t, strstr(only_line(), " | night - | amount 0.05 EUR | Small | ") != NULL);
    raise = atfx_numbered(NOTIFY_KIND_PAYMENT_OVERDUE, 9, atfx_local("2026-12-05", 12, 0), "Large");
    raise.amount_cents = -123456789;
    CHECK_EQ_U64(t, atfx_raise(&raise), 3);
    CHECK(t, strstr(only_line(), " | amount -1234567.89 EUR | Large | ") != NULL);
}

static void t_times_are_local_in_summer_and_in_winter(ctest_t *t) {
    CHECK(t, open_empty());
    CHECK_EQ_U64(t, atfx_raise(&(atfx_raise_t){NOTIFY_KIND_INVOICE_UNPAID, {1}, 0, 1783069200, 0, "Summer"}), 1);
    CHECK(t, strstr(only_line(), " | Summer | raised 2026-07-03 12:00") != NULL);
    CHECK_EQ_U64(t, atfx_raise(&(atfx_raise_t){NOTIFY_KIND_INVOICE_UNPAID, {2}, 0, 1798279200, 0, "Winter"}), 2);
    CHECK(t, strstr(only_line(), " | Winter | raised 2026-12-26 12:00") != NULL);
}

static void t_a_done_line_names_who_when_and_the_note(ctest_t *t) {
    CHECK(t, open_empty());
    CHECK_EQ_U64(t, raise_kind(NOTIFY_KIND_INVOICE_UNPAID, 1), 1);
    CHECK(t, atfx_close(1, ATFX_VERA, atfx_local("2026-12-06", 9, 5), NULL));
    CHECK_EQ_STR(t, only_line(),
                 "1 | done | invoice unpaid | for invoice 1 | night - | amount - | A title | raised 2026-12-05 12:00 | "
                 "done by Вера Иванова 2026-12-06 09:05");
    CHECK_EQ_U64(t, raise_kind(NOTIFY_KIND_INVOICE_UNPAID, 2), 2);
    CHECK(t, atfx_close(2, 77, atfx_local("2026-12-06", 9, 6), "платено в брой"));
    CHECK(t, notify_note_complete(atfx_ctx()->notes, 2));
    CHECK_EQ_U64(t, notify_note(atfx_ctx()->notes, 2).len, 26);
    CHECK_EQ_STR(t, only_line(),
                 "2 | done | invoice unpaid | for invoice 2 | night - | amount - | A title | raised 2026-12-05 12:00 | "
                 "done by person 77 2026-12-06 09:06 | note: платено в брой");
    CHECK_EQ_U64(t, raise_kind(NOTIFY_KIND_INVOICE_UNPAID, 3), 3);
    CHECK(t, atfx_close(3, 99, atfx_local("2026-12-06", 9, 7), NULL));
    CHECK(t, strstr(only_line(), " | done by person 99 2026-12-06 09:07") != NULL);
}

static void t_a_note_that_did_not_fully_arrive_is_marked_incomplete(ctest_t *t) {
    CHECK(t, open_empty());
    CHECK_EQ_U64(t, raise_kind(NOTIFY_KIND_INVOICE_UNPAID, 1), 1);
    CHECK(t, atfx_close_reserving(1, 40));
    CHECK_EQ_STR(t, only_line(),
                 "1 | done | invoice unpaid | for invoice 1 | night - | amount - | A title | raised 2026-12-05 12:00 | "
                 "done by Boris Kolev 2026-12-01 09:00 | note incomplete");
}

CTEST_SUITE("alerttool_line", {"each_kind_names_its_subject", t_each_kind_names_its_subject},
            {"a_failing_adapter_names_the_night_its_streak_began",
             t_a_failing_adapter_names_the_night_its_streak_began},
            {"a_subject_that_is_not_a_number_is_shown_in_hex", t_a_subject_that_is_not_a_number_is_shown_in_hex},
            {"night_and_amount_are_shown_when_they_matter", t_night_and_amount_are_shown_when_they_matter},
            {"times_are_local_in_summer_and_in_winter", t_times_are_local_in_summer_and_in_winter},
            {"a_done_line_names_who_when_and_the_note", t_a_done_line_names_who_when_and_the_note},
            {"a_note_that_did_not_fully_arrive_is_marked_incomplete",
             t_a_note_that_did_not_fully_arrive_is_marked_incomplete})
