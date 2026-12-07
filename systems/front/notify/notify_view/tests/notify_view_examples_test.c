#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/notify_view/tests/notify_view_bench.h"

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

static const char paid_note[] = "paid by transfer on 2026-12-04";
static char expected[1024];

static bool raise_old(uint32_t invoice) {
    view_bench_raise raise = view_bench_numbered(NOTIFY_KIND_INVOICE_UNPAID, invoice, view_bench_local("2026-10-02", 8, 0),
                                                 "Old invoice not paid");
    uint32_t notification = view_bench_raise_one(&raise);
    return notification != 0 && view_bench_close(notification, VB_BORIS, view_bench_local("2026-10-03", 8, 0), NULL);
}

static bool raise_adapter(void) {
    view_bench_raise raise = view_bench_numbered(NOTIFY_KIND_ADAPTER_FAILING, 4, view_bench_local("2026-11-20", 6, 0),
                                                 "Card payments not synced 24 h");
    return view_bench_raise_one(&raise) == 9 &&
           view_bench_close(9, VB_ANA, view_bench_local("2026-11-20", 10, 42), "key renewed in the portal");
}

static bool raise_invoice(void) {
    view_bench_raise raise = view_bench_numbered(NOTIFY_KIND_INVOICE_UNPAID, 31, view_bench_local("2026-12-03", 9, 15),
                                                 "Invoice 0000123 not paid");
    raise.amount_cents = 41280;
    return view_bench_raise_one(&raise) == 12;
}

static bool raise_late_done(void) {
    view_bench_raise raise = view_bench_numbered(NOTIFY_KIND_PAYMENT_OVERDUE, 2, view_bench_local("2026-12-04", 7, 0),
                                                 "Payment request 2 overdue");
    return view_bench_raise_one(&raise) == 13 && view_bench_close(13, VB_ANA, view_bench_local("2026-12-04", 8, 0), "paid");
}

static bool raise_gap(void) {
    int32_t night = view_bench_day("2026-12-04");
    view_bench_raise raise = view_bench_numbered(NOTIFY_KIND_CARD_GAP, (uint32_t)night, view_bench_local("2026-12-05", 12, 0),
                                                 "Card income above receipts");
    raise.night = night;
    raise.amount_cents = 2350;
    return view_bench_raise_one(&raise) == 14;
}

static bool open_story(void) {
    if (!view_bench_open()) return false;
    for (uint32_t invoice = 1; invoice <= 8; invoice++) {
        if (!raise_old(invoice)) return false;
    }
    if (!raise_adapter() || !raise_old(10) || !raise_old(11)) return false;
    return raise_invoice() && raise_late_done() && raise_gap();
}

static void t_the_open_list_example_is_exact(ctest_t *test) {
    notify_answered list = view_bench_open_list(0);
    CHECK(test, open_story());
    CHECK_EQ_STR(test, view_bench_ok(&list), first_example);
}

static void t_the_done_list_example_is_exact(ctest_t *test) {
    notify_answered list = view_bench_listing(NOTIFY_SHOW_DONE, view_bench_day("2026-11-01"), view_bench_day("2026-11-30"), 0);
    CHECK(test, open_story());
    CHECK_EQ_STR(test, view_bench_ok(&list), second_example);
}

static void t_the_mark_done_example_is_exact_and_records_the_note(ctest_t *test) {
    notify_answered marked = view_bench_marked(NOTIFY_OUTCOME_CHANGED, 12, 1);
    CHECK(test, open_story());
    CHECK(test, view_bench_close(12, VB_BORIS, view_bench_local("2026-12-05", 11, 2), paid_note));
    strcpy(expected, "Done: notification 12.\n");
    strcat(expected, marked_line);
    strcat(expected, "1 open notification left.\n");
    CHECK_EQ_STR(test, view_bench_ok(&marked), expected);
    CHECK_EQ_U64(test, alerts_get(notify_view_bench_list(), 12)->done_by, VB_BORIS);
    CHECK_EQ_U64(test, alerts_note(notify_view_bench_list(), 12).len, strlen(paid_note));
}

static void t_the_repeated_mark_done_example_is_exact_and_submits_nothing(ctest_t *test) {
    notify_answered again = view_bench_marked(NOTIFY_OUTCOME_UNCHANGED, 12, 1);
    static view_bench_run run;
    CHECK(test, open_story());
    CHECK(test, view_bench_close(12, VB_BORIS, view_bench_local("2026-12-05", 11, 2), paid_note));
    strcpy(expected, "Unchanged: notification 12 was already done by Boris Kolev 2026-12-05 11:02.\n");
    strcat(expected, marked_line);
    strcat(expected, "The note was not saved: a done notification keeps what it has.\n");
    strcat(expected, "1 open notification left.\n");
    CHECK_EQ_STR(test, view_bench_ok(&again), expected);
    run.reads = 2;
    CHECK(test, view_bench_run_is(&again, "", 0, &run));
    CHECK_EQ_U64(test, run.reserves, 1);
    CHECK_EQ_U64(test, run.commits, 1);
}

CTEST_SUITE("notify_view_examples", {"the_open_list_example_is_exact", t_the_open_list_example_is_exact},
            {"the_done_list_example_is_exact", t_the_done_list_example_is_exact},
            {"the_mark_done_example_is_exact_and_records_the_note",
             t_the_mark_done_example_is_exact_and_records_the_note},
            {"the_repeated_mark_done_example_is_exact_and_submits_nothing",
             t_the_repeated_mark_done_example_is_exact_and_submits_nothing})
