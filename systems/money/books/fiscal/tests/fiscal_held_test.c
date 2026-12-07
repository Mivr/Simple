#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/fiscal/tests/fiscal_bench.h"

enum { BAR = 1, DOOR = 2, MISSING = 7, CASH = 210450, CARD = 310020, LEV = 975, HELD_CAP = 4 };

static int32_t november(void) {
    return bench_month("2026-11");
}

static bool open_books(void) {
    bench_spec bar_spec = {"bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, bench_month("2026-06")};
    bench_spec door_spec = {"door-1", "XD000201", BOOKS_REGISTER_DOOR, BOOKS_MIRROR_NONE, bench_month("2026-02")};
    books_fiscal_device_set bar = bench_device(&bar_spec);
    books_fiscal_device_set door = bench_device(&door_spec);
    if (!fiscal_bench_open_direct()) return false;
    return bench_add_device(&bar) && bench_add_device(&door);
}

static bool put(uint8_t source, uint16_t currency) {
    books_fiscal_report_set report = bench_payments(bench_at_month(DOOR, november(), source), CASH, CARD);
    report.currency = currency;
    if (source == BOOKS_REPORT_ZSUM) bench_z(&report, 191, 220, 30);
    return bench_put_report(&report);
}

static size_t held_of(uint8_t device, uint8_t kind, const books_fiscal_report_set **held, size_t cap) {
    fiscal_key key = {.month_day = november(), .device = device, .kind = kind};
    return fiscal_reports_held(fiscal_bench_book(), &key, held, cap);
}

static void t_a_device_label_is_its_label_bytes(ctest_t *test) {
    core_str_t label;
    CHECK(test, open_books());
    label = fiscal_device_label(fiscal_bench_book(), BAR);
    CHECK_EQ_MEM(test, label.ptr, label.len, "bar-1", 5);
    CHECK_EQ_U64(test, fiscal_device_label(fiscal_bench_book(), DOOR).len, 6);
    CHECK(test, fiscal_device_label(fiscal_bench_book(), MISSING).ptr == NULL);
    CHECK(test, fiscal_device_label(NULL, BAR).ptr == NULL);
}

static void t_a_stored_label_length_past_its_room_is_the_room(ctest_t *test) {
    static fiscal_book book;
    memset(&book, 0, sizeof book);
    book.n_devices = 1;
    book.devices[0].device = 1;
    book.devices[0].label_len = 255;
    CHECK_EQ_U64(test, fiscal_device_label(&book, 1).len, BOOKS_DEVICE_LABEL_MAX);
    book.devices[0].label_len = BOOKS_DEVICE_LABEL_MAX - 1;
    CHECK_EQ_U64(test, fiscal_device_label(&book, 1).len, BOOKS_DEVICE_LABEL_MAX - 1);
    book.devices[0].label_len = 0;
    CHECK(test, fiscal_device_label(&book, 1).ptr == NULL);
}

static bool held_is(const books_fiscal_report_set *report, uint8_t source, uint16_t currency) {
    return report->source == source && report->currency == currency;
}

static void t_reports_held_come_printed_first_then_euro_first(ctest_t *test) {
    const books_fiscal_report_set *held[HELD_CAP];
    CHECK(test, open_books());
    CHECK(test, put(BOOKS_REPORT_ZSUM, LEV));
    CHECK(test, put(BOOKS_REPORT_ZSUM, 978));
    CHECK(test, put(BOOKS_REPORT_PRINTED, LEV));
    if (held_of(DOOR, BOOKS_REPORT_PAYMENTS, held, HELD_CAP) != 3u) {
        CHECK(test, false);
        return;
    }
    CHECK(test, held_is(held[0], BOOKS_REPORT_PRINTED, LEV));
    CHECK(test, held_is(held[1], BOOKS_REPORT_ZSUM, 978));
    CHECK(test, held_is(held[2], BOOKS_REPORT_ZSUM, LEV));
}

static void t_reports_held_keep_to_the_kind_device_and_cap(ctest_t *test) {
    const books_fiscal_report_set *held[HELD_CAP];
    CHECK(test, open_books());
    CHECK(test, put(BOOKS_REPORT_PRINTED, 978) && put(BOOKS_REPORT_ZSUM, 978));
    CHECK_EQ_U64(test, held_of(DOOR, BOOKS_REPORT_VAT, held, HELD_CAP), 0);
    CHECK_EQ_U64(test, held_of(BAR, BOOKS_REPORT_PAYMENTS, held, HELD_CAP), 0);
    CHECK_EQ_U64(test, held_of(DOOR, BOOKS_REPORT_PAYMENTS, held, HELD_CAP), 2);
    CHECK_EQ_U64(test, held_of(DOOR, BOOKS_REPORT_PAYMENTS, held, 1), 1);
    CHECK(test, held[0] != NULL && held[0]->source == BOOKS_REPORT_PRINTED);
    CHECK_EQ_U64(test, held_of(DOOR, BOOKS_REPORT_PAYMENTS, held, 0), 0);
    CHECK_EQ_U64(test, fiscal_reports_held(fiscal_bench_book(), NULL, held, HELD_CAP), 0);
    CHECK_EQ_U64(test, fiscal_reports_held(NULL, &(fiscal_key){.device = BAR}, held, HELD_CAP), 0);
}

CTEST_SUITE("fiscal_held",
    {"a_device_label_is_its_label_bytes", t_a_device_label_is_its_label_bytes},
    {"a_stored_label_length_past_its_room_is_the_room", t_a_stored_label_length_past_its_room_is_the_room},
    {"reports_held_come_printed_first_then_euro_first", t_reports_held_come_printed_first_then_euro_first},
    {"reports_held_keep_to_the_kind_device_and_cap", t_reports_held_keep_to_the_kind_device_and_cap})
