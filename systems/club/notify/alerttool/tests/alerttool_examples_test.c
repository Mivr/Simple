#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/notify/alerttool/tests/atfx.h"

static const char first_example[] =
    "2 open notifications, newest first.\n"
    "14 | open | card income gap | for night 2026-12-04 | night 2026-12-04 | amount 23.50 EUR | Card income above "
    "receipts | raised 2026-12-05 12:00\n"
    "12 | open | invoice unpaid | for invoice 31 | night - | amount 412.80 EUR | Invoice 0000123 not paid | raised "
    "2026-12-03 09:15\n";

static const char second_example[] =
    "1 done notification raised 2026-11-01 to 2026-11-30, newest first.\n"
    "9 | done | adapter failing | for adapter 4 | night - | amount - | Card payments not synced 24 h | raised "
    "2026-11-20 06:00 | done by Ana Petrova 2026-11-20 10:42 | note: key renewed in the portal\n";

static const char marked_line[] =
    "12 | done | invoice unpaid | for invoice 31 | night - | amount 412.80 EUR | Invoice 0000123 not paid | raised "
    "2026-12-03 09:15 | done by Boris Kolev 2026-12-05 11:02 | note: paid by transfer on 2026-12-04\n";

static char expected[1024];

static const char mark_args[] = "{\"notification_id\":12,\"note\":\"paid by transfer on 2026-12-04\"}";

static bool raise_old(uint32_t invoice) {
    atfx_raise_t raise = atfx_numbered(NOTIFY_KIND_INVOICE_UNPAID, invoice, atfx_local("2026-10-02", 8, 0),
                                       "Old invoice not paid");
    uint32_t id = atfx_raise(&raise);
    return id != 0 && atfx_close(id, ATFX_BORIS, atfx_local("2026-10-03", 8, 0), NULL);
}

static bool raise_adapter(void) {
    atfx_raise_t raise = atfx_numbered(NOTIFY_KIND_ADAPTER_FAILING, 4, atfx_local("2026-11-20", 6, 0),
                                       "Card payments not synced 24 h");
    return atfx_raise(&raise) == 9 &&
           atfx_close(9, ATFX_ANA, atfx_local("2026-11-20", 10, 42), "key renewed in the portal");
}

static bool raise_invoice(void) {
    atfx_raise_t raise = atfx_numbered(NOTIFY_KIND_INVOICE_UNPAID, 31, atfx_local("2026-12-03", 9, 15),
                                       "Invoice 0000123 not paid");
    raise.amount_cents = 41280;
    return atfx_raise(&raise) == 12;
}

static bool raise_late_done(void) {
    atfx_raise_t raise = atfx_numbered(NOTIFY_KIND_PAYMENT_OVERDUE, 2, atfx_local("2026-12-04", 7, 0),
                                       "Payment request 2 overdue");
    return atfx_raise(&raise) == 13 && atfx_close(13, ATFX_ANA, atfx_local("2026-12-04", 8, 0), "paid");
}

static bool raise_gap(void) {
    int32_t night = atfx_day("2026-12-04");
    atfx_raise_t raise = atfx_numbered(NOTIFY_KIND_CARD_GAP, (uint32_t)night, atfx_local("2026-12-05", 12, 0),
                                       "Card income above receipts");
    raise.night = night;
    raise.amount_cents = 2350;
    return atfx_raise(&raise) == 14;
}

static bool open_story(void) {
    uint32_t invoice;
    if (!atfx_open(atfx_local("2026-12-05", 11, 0))) return false;
    for (invoice = 1; invoice <= 8; invoice++) {
        if (!raise_old(invoice)) return false;
    }
    if (!raise_adapter() || !raise_old(10) || !raise_old(11)) return false;
    return raise_invoice() && raise_late_done() && raise_gap();
}

static void t_the_open_list_example_is_exact(ctest_t *t) {
    CHECK(t, open_story());
    CHECK_EQ_STR(t, atfx_ok("list_notifications", "{}"), first_example);
    CHECK_EQ_STR(t, atfx_ok("list_notifications", NULL), first_example);
    CHECK_EQ_U64(t, atfx_submits(), 0);
}

static void t_the_done_list_example_is_exact(ctest_t *t) {
    CHECK(t, open_story());
    CHECK_EQ_STR(t, atfx_ok("list_notifications", "{\"status\":\"done\",\"from_date\":\"2026-11-01\",\"to_date\":"
                                                  "\"2026-11-30\"}"),
                 second_example);
}

static void t_the_mark_done_example_is_exact_and_records_the_note(ctest_t *t) {
    CHECK(t, open_story());
    atfx_set_caller(ATFX_BORIS);
    atfx_set_now(atfx_local("2026-12-05", 11, 2));
    strcpy(expected, "Done: notification 12.\n");
    strcat(expected, marked_line);
    strcat(expected, "1 open notification left.\n");
    CHECK_EQ_STR(t, atfx_ok("mark_notification_done", mark_args), expected);
    CHECK_EQ_U64(t, atfx_log_size(), 2);
    CHECK_EQ_U64(t, atfx_log_type(0), NOTIFY_DONE);
    CHECK_EQ_U64(t, atfx_log_type(1), NOTIFY_NOTE_SET);
    CHECK_EQ_U64(t, notify_get(atfx_ctx()->alerts, 12)->done_by, ATFX_BORIS);
}

static void t_the_repeated_mark_done_example_is_exact_and_submits_nothing(ctest_t *t) {
    CHECK(t, open_story());
    atfx_set_caller(ATFX_BORIS);
    atfx_set_now(atfx_local("2026-12-05", 11, 2));
    CHECK(t, strncmp(atfx_ok("mark_notification_done", mark_args), "Done:", 5) == 0);
    atfx_set_caller(ATFX_ANA);
    atfx_set_now(atfx_local("2026-12-05", 15, 0));
    strcpy(expected, "Unchanged: notification 12 was already done by Boris Kolev 2026-12-05 11:02.\n");
    strcat(expected, marked_line);
    strcat(expected, "The note was not saved: a done notification keeps what it has.\n");
    strcat(expected, "1 open notification left.\n");
    CHECK_EQ_U64(t, atfx_submits(), 2);
    CHECK_EQ_STR(t, atfx_ok("mark_notification_done", mark_args), expected);
    CHECK_EQ_U64(t, atfx_submits(), 2);
    CHECK_EQ_U64(t, atfx_log_size(), 2);
}

CTEST_SUITE("alerttool_examples", {"the_open_list_example_is_exact", t_the_open_list_example_is_exact},
            {"the_done_list_example_is_exact", t_the_done_list_example_is_exact},
            {"the_mark_done_example_is_exact_and_records_the_note",
             t_the_mark_done_example_is_exact_and_records_the_note},
            {"the_repeated_mark_done_example_is_exact_and_submits_nothing",
             t_the_repeated_mark_done_example_is_exact_and_submits_nothing})
