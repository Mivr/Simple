#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/fiscal/tests/fifx.h"

enum { LOG_CAP = 64, TILL = 1, JOURNAL = 2, CASH = 210450, CARD = 331020 };

static fifx_books_t g_books;
static fiscal_slice_t g_replayed;
static fiscal_slice_t g_again;
static ev_t g_log[LOG_CAP];
static size_t g_logged;

static void run(uint16_t type, const void *payload, size_t bytes) {
    ev_t out[FIFX_FACTS_CAP];
    if (fifx_run(&g_books, type, payload, bytes, out) == 1 && g_logged < LOG_CAP) g_log[g_logged++] = out[0];
}

static void put_device(const fiscal_device_t *device) {
    run(FISCAL_PUT_DEVICE, device, sizeof *device);
}

static void put_report(const fiscal_report_t *report) {
    run(FISCAL_PUT_REPORT, report, sizeof *report);
}

static void devices_of_a_year(void) {
    int32_t january = fifx_month("2026-01");
    fiscal_device_t till = fifx_device("bar-1", "XB000101", SALES_REG_BAR, FISCAL_MIRROR_POS, january);
    fiscal_device_t journal = fifx_device("door-1", "XD000201", SALES_REG_DOOR, FISCAL_MIRROR_NONE, january);
    fiscal_device_t moved = till;
    put_device(&till);
    put_device(&journal);
    put_device(&journal);
    till.device = TILL;
    till.to_day = fifx_day("2026-09-30");
    put_device(&till);
    fifx_text(moved.label, sizeof moved.label, &moved.label_len, "door-2");
    moved.register_kind = SALES_REG_DOOR;
    moved.from_day = fifx_month("2026-10");
    put_device(&moved);
    put_device(&moved);
}

static void reports_of_a_month(const char *month) {
    int32_t month_day = fifx_month(month);
    fiscal_report_t payments = fifx_payments(TILL, month_day, FISCAL_SOURCE_PRINTED, CASH, CARD);
    fiscal_report_t vat = fifx_vat(TILL, month_day, FISCAL_SOURCE_PRINTED, 0, CASH + CARD);
    fiscal_report_t sums = fifx_payments(JOURNAL, month_day, FISCAL_SOURCE_ZSUM, CASH, 0);
    fifx_z(&sums, 1, 30, 30);
    payments.review = 3;
    put_report(&payments);
    payments.review = 0;
    payments.flags = FISCAL_FLAG_CHECKED;
    put_report(&payments);
    payments.flags = 0;
    put_report(&payments);
    put_report(&vat);
    put_report(&sums);
    put_report(&sums);
}

static void a_year_of_commands(void) {
    memset(&g_books, 0, sizeof g_books);
    g_logged = 0;
    devices_of_a_year();
    reports_of_a_month("2026-08");
    reports_of_a_month("2026-09");
    reports_of_a_month("2026-10");
    (void)fifx_close_month(&g_books, fifx_month("2026-09"));
    reports_of_a_month("2026-09");
}

static void replay_into(fiscal_slice_t *slice) {
    size_t position;
    memset(slice, 0, sizeof *slice);
    for (position = 0; position < g_logged; position++) fiscal_fold(slice, &g_log[position]);
}

static void t_the_session_logs_facts_and_refusals(ctest_t *test) {
    a_year_of_commands();
    CHECK(test, g_logged < LOG_CAP);
    CHECK_EQ_U64(test, g_books.fiscal.n_devices, 3);
    CHECK_EQ_U64(test, g_books.fiscal.n_reports, 7);
    CHECK(test, g_books.fiscal.n_rejected >= 4);
    CHECK(test, fiscal_report(&g_books.fiscal, 3, FISCAL_REPORT_PAYMENTS, fifx_month("2026-10"), FIFX_EURO, 1) == NULL);
}

static void t_replaying_the_log_rebuilds_the_slice_byte_for_byte(ctest_t *test) {
    a_year_of_commands();
    replay_into(&g_replayed);
    CHECK_EQ_MEM(test, &g_replayed, sizeof g_replayed, &g_books.fiscal, sizeof g_books.fiscal);
}

static void t_two_replays_agree(ctest_t *test) {
    a_year_of_commands();
    replay_into(&g_replayed);
    replay_into(&g_again);
    CHECK_EQ_MEM(test, &g_again, sizeof g_again, &g_replayed, sizeof g_replayed);
}

static void t_replaying_the_log_twice_over_changes_only_the_refusal_count(ctest_t *test) {
    size_t position;
    a_year_of_commands();
    replay_into(&g_replayed);
    for (position = 0; position < g_logged; position++) fiscal_fold(&g_replayed, &g_log[position]);
    CHECK_EQ_U64(test, g_replayed.n_rejected, 2u * g_books.fiscal.n_rejected);
    g_replayed.n_rejected = g_books.fiscal.n_rejected;
    CHECK_EQ_MEM(test, &g_replayed, sizeof g_replayed, &g_books.fiscal, sizeof g_books.fiscal);
}

CTEST_SUITE("fiscal_replay",
    {"the_session_logs_facts_and_refusals", t_the_session_logs_facts_and_refusals},
    {"replaying_the_log_rebuilds_the_slice_byte_for_byte", t_replaying_the_log_rebuilds_the_slice_byte_for_byte},
    {"two_replays_agree", t_two_replays_agree},
    {"replaying_the_log_twice_over_changes_only_the_refusal_count",
     t_replaying_the_log_twice_over_changes_only_the_refusal_count})
