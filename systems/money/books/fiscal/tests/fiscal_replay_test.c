#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/fiscal/tests/fiscal_bench.h"

enum { LOG_CAP = 64, TILL = 1, JOURNAL = 2, CASH = 210450, CARD = 331020 };

static fiscal_book live;
static fiscal_book replayed;
static bench_record entries[LOG_CAP];
static uint32_t logged;

static void log_record(uint16_t kind, const void *payload, uint32_t bytes) {
    if (logged >= LOG_CAP || bytes > BENCH_RECORD_BYTES) return;
    entries[logged].kind = kind;
    entries[logged].length = bytes;
    memcpy(entries[logged].bytes, payload, bytes);
    logged++;
}

static void log_facts(void) {
    static bench_record record;
    for (uint32_t index = 0; index < fiscal_bench_outputs(); index++) {
        if (!fiscal_bench_output_at(index, &record) || record.kind == BOOKS_ANSWERED_DEVICES) continue;
        log_record(record.kind, record.bytes, record.length);
    }
}

static void put_device(const books_fiscal_device_set *device) {
    (void)bench_device_outcome(device);
    log_facts();
}

static void put_report(const books_fiscal_report_set *report) {
    (void)bench_report_outcome(report);
    log_facts();
}

static books_fiscal_device_set january_device(const char *label, const char *serial, uint8_t register_kind,
                                              uint8_t mirror) {
    bench_spec spec = {label, serial, register_kind, mirror, bench_month("2026-01")};
    return bench_device(&spec);
}

static void devices_of_a_year(void) {
    books_fiscal_device_set till = january_device("bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS);
    books_fiscal_device_set journal = january_device("door-1", "XD000201", BOOKS_REGISTER_DOOR, BOOKS_MIRROR_NONE);
    books_fiscal_device_set moved = till;
    put_device(&till);
    put_device(&journal);
    put_device(&journal);
    till.device = TILL;
    till.to_day = fiscal_bench_day("2026-09-30");
    put_device(&till);
    fiscal_bench_text(moved.label, sizeof moved.label, &moved.label_len, "door-2");
    moved.register_kind = BOOKS_REGISTER_DOOR;
    moved.from_day = bench_month("2026-10");
    put_device(&moved);
    put_device(&moved);
}

static void reports_of_a_month(const char *month) {
    int32_t month_day = bench_month(month);
    bench_where printed = bench_at_month(TILL, month_day, BOOKS_REPORT_PRINTED);
    books_fiscal_report_set payments = bench_payments(printed, CASH, CARD);
    books_fiscal_report_set vat = bench_vat(printed, 0, CASH + CARD);
    books_fiscal_report_set sums = bench_payments(bench_at_month(JOURNAL, month_day, BOOKS_REPORT_ZSUM), CASH, 0);
    bench_z(&sums, 1, 30, 30);
    payments.review = 3;
    put_report(&payments);
    payments.review = 0;
    payments.flags = BOOKS_REPORT_CHECKED;
    put_report(&payments);
    payments.flags = 0;
    put_report(&payments);
    put_report(&vat);
    put_report(&sums);
    put_report(&sums);
}

static bool a_year_of_requests(void) {
    books_monthend_closed closed;
    memset(&closed, 0, sizeof closed);
    closed.month_day = bench_month("2026-09");
    closed.person = BENCH_PERSON;
    logged = 0;
    if (!fiscal_bench_open()) return false;
    devices_of_a_year();
    reports_of_a_month("2026-08");
    reports_of_a_month("2026-09");
    reports_of_a_month("2026-10");
    if (!bench_close_month(closed.month_day)) return false;
    log_record(BOOKS_MONTHEND_CLOSED, &closed, sizeof closed);
    reports_of_a_month("2026-09");
    memcpy(&live, fiscal_bench_book(), sizeof live);
    return true;
}

static bool replay(void) {
    for (uint32_t position = 0; position < logged; position++) {
        if (!fiscal_bench_fold(entries[position].kind, entries[position].bytes, entries[position].length)) return false;
    }
    return true;
}

static void t_the_session_logs_facts_and_refusals(ctest_t *test) {
    fiscal_key key = bench_key(3, BOOKS_REPORT_PAYMENTS, bench_month("2026-10"), BOOKS_REPORT_PRINTED);
    CHECK(test, a_year_of_requests());
    CHECK(test, logged < LOG_CAP);
    CHECK_EQ_U64(test, live.n_devices, 3);
    CHECK_EQ_U64(test, live.n_reports, 7);
    CHECK(test, live.n_rejected >= 4);
    CHECK(test, fiscal_report(&live, &key) == NULL);
}

static void t_replaying_the_log_rebuilds_the_slice_byte_for_byte(ctest_t *test) {
    CHECK(test, a_year_of_requests());
    CHECK(test, fiscal_bench_open_direct() && replay());
    CHECK_EQ_MEM(test, fiscal_bench_book(), sizeof live, &live, sizeof live);
}

static void t_two_replays_agree(ctest_t *test) {
    CHECK(test, a_year_of_requests());
    CHECK(test, fiscal_bench_refold_same());
    CHECK(test, fiscal_bench_refold_same());
    CHECK_EQ_MEM(test, fiscal_bench_book(), sizeof live, &live, sizeof live);
}

static void t_replaying_the_log_twice_over_changes_only_the_refusal_count(ctest_t *test) {
    CHECK(test, a_year_of_requests());
    CHECK(test, fiscal_bench_open_direct() && replay() && replay());
    memcpy(&replayed, fiscal_bench_book(), sizeof replayed);
    CHECK_EQ_U64(test, replayed.n_rejected, 2u * live.n_rejected);
    replayed.n_rejected = live.n_rejected;
    CHECK_EQ_MEM(test, &replayed, sizeof replayed, &live, sizeof live);
}

CTEST_SUITE("fiscal_replay",
    {"the_session_logs_facts_and_refusals", t_the_session_logs_facts_and_refusals},
    {"replaying_the_log_rebuilds_the_slice_byte_for_byte", t_replaying_the_log_rebuilds_the_slice_byte_for_byte},
    {"two_replays_agree", t_two_replays_agree},
    {"replaying_the_log_twice_over_changes_only_the_refusal_count",
     t_replaying_the_log_twice_over_changes_only_the_refusal_count})
