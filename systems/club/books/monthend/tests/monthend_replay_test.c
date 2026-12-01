#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/monthend/tests/mefx.h"

enum { LOG_CAP = 64 };

static monthend_slice_t g_live;
static monthend_slice_t g_replayed;
static monthend_slice_t g_again;
static ev_t g_log[LOG_CAP];
static size_t g_logged;

static void run(uint16_t type, const void *payload, size_t bytes) {
    ev_t out[MEFX_FACTS_CAP];
    if (mefx_run(&g_live, type, payload, bytes, out) == 1 && g_logged < LOG_CAP) g_log[g_logged++] = out[0];
}

static void waive(int32_t month, uint8_t item, uint8_t subject, uint8_t report, const char *note) {
    monthend_mark_t made = mefx_waiver(month, item, subject, report, note);
    run(MONTHEND_MARK, &made, sizeof made);
}

static void confirm(int32_t month, uint8_t item, const char *note) {
    monthend_mark_t made = mefx_mark(month, item, MONTHEND_CONFIRM, note);
    run(MONTHEND_MARK, &made, sizeof made);
}

static void withdraw(int32_t month, uint8_t item, uint8_t subject, uint8_t report) {
    monthend_mark_t made = mefx_mark(month, item, MONTHEND_WITHDRAW, NULL);
    made.subject = subject;
    made.report = report;
    run(MONTHEND_MARK, &made, sizeof made);
}

static void close_month(int32_t month, int64_t later_s) {
    monthend_close_t made = mefx_close(month);
    made.decided_utc += later_s;
    run(MONTHEND_CLOSE, &made, sizeof made);
}

static void reopen(int32_t month, const char *note) {
    monthend_reopen_t made = mefx_reopen(month, note);
    run(MONTHEND_REOPEN, &made, sizeof made);
}

static void put_class(const char *eik, uint8_t class_kind) {
    monthend_class_t made = mefx_class(eik, class_kind);
    run(MONTHEND_PUT_CLASS, &made, sizeof made);
}

static void marks_of(int32_t month) {
    waive(month, MONTHEND_ITEM_STATEMENTS, 4, 0, "Account closed on the 12th");
    waive(month, MONTHEND_ITEM_FISCAL, 2, MONTHEND_REPORT_PAYMENTS, "Device prints VAT groups only");
    waive(month, MONTHEND_ITEM_FISCAL, 2, MONTHEND_REPORT_PAYMENTS, "Device prints VAT groups only");
    withdraw(month, MONTHEND_ITEM_FISCAL, 2, MONTHEND_REPORT_PAYMENTS);
    withdraw(month, MONTHEND_ITEM_FISCAL, 2, MONTHEND_REPORT_PAYMENTS);
    confirm(month, MONTHEND_ITEM_PAPER_INVOICES_SCANNED, NULL);
    confirm(month, MONTHEND_ITEM_UNDOCUMENTED_REVIEWED, "Reviewed with the manager");
    confirm(month, MONTHEND_ITEM_PACKAGE_SENT, NULL);
}

static void scenario(void) {
    int32_t september = mefx_month("2026-09"), october = mefx_month("2026-10");
    memset(&g_live, 0, sizeof g_live);
    g_logged = 0;
    marks_of(october);
    marks_of(september);
    close_month(september, 0);
    close_month(september, 0);
    confirm(september, MONTHEND_ITEM_PACKAGE_SENT, NULL);
    reopen(september, "Bank fee booked late");
    close_month(september, MEFX_DAY_S + 3600);
    close_month(october, 0);
    put_class(mefx_eik_long, MONTHEND_CLASS_SECURITY);
    put_class(mefx_eik_short, MONTHEND_CLASS_STOCK);
    put_class(mefx_eik_short, MONTHEND_CLASS_STOCK);
    put_class(mefx_eik_long, MONTHEND_CLASS_NONE);
    put_class("123", MONTHEND_CLASS_FEES);
}

static void replay(monthend_slice_t *slice) {
    size_t position;
    memset(slice, 0, sizeof *slice);
    for (position = 0; position < g_logged; position++) monthend_fold(slice, &g_log[position]);
}

static void t_the_scenario_logs_one_fact_per_accepted_or_refused_command(ctest_t *test) {
    scenario();
    CHECK_EQ_U64(test, g_logged, 24);
    CHECK_EQ_U64(test, g_live.n_marks, 9);
    CHECK_EQ_U64(test, g_live.n_months, 2);
    CHECK_EQ_U64(test, g_live.n_classes, 2);
    CHECK_EQ_U64(test, g_live.n_rejected, 6);
    CHECK_EQ_U64(test, monthend_month(&g_live, mefx_month("2026-09"))->closes, 2);
    CHECK(test, monthend_month_closed(&g_live, mefx_month("2026-10")));
}

static void t_replaying_the_log_into_a_zero_slice_gives_the_same_bytes(ctest_t *test) {
    scenario();
    replay(&g_replayed);
    CHECK_EQ_MEM(test, &g_replayed, sizeof g_replayed, &g_live, sizeof g_live);
}

static void t_replaying_twice_gives_the_same_bytes_again(ctest_t *test) {
    scenario();
    replay(&g_replayed);
    replay(&g_again);
    CHECK(test, memcmp(&g_replayed, &g_again, sizeof g_again) == 0);
}

CTEST_SUITE("monthend_replay",
    {"the_scenario_logs_one_fact_per_accepted_or_refused_command",
     t_the_scenario_logs_one_fact_per_accepted_or_refused_command},
    {"replaying_the_log_into_a_zero_slice_gives_the_same_bytes",
     t_replaying_the_log_into_a_zero_slice_gives_the_same_bytes},
    {"replaying_twice_gives_the_same_bytes_again", t_replaying_twice_gives_the_same_bytes_again})
