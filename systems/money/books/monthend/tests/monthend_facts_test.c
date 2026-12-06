#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthend/monthend.h"

enum { NOVEMBER = 20393, DECEMBER = 20423, DEVICE = 3, OTHER_DEVICE = 4 };

static monthend_months table;

static void mark(uint32_t position, uint8_t subject, uint8_t report, uint8_t action) {
    monthend_mark_row *row = &table.marks[position];
    memset(row, 0, sizeof *row);
    row->month_day = NOVEMBER;
    row->item = BOOKS_ITEM_FISCAL;
    row->subject = subject;
    row->report = report;
    row->action = action;
    if (table.n_marks <= position) table.n_marks = position + 1u;
}

static books_monthend_marked key_of(uint8_t item, uint8_t subject, uint8_t report) {
    books_monthend_marked key;
    memset(&key, 0, sizeof key);
    key.month_day = NOVEMBER;
    key.item = item;
    key.subject = subject;
    key.report = report;
    return key;
}

static void t_waived_is_a_waive_mark_of_that_key(ctest_t *test) {
    books_monthend_marked key = key_of(BOOKS_ITEM_FISCAL, DEVICE, BOOKS_REPORT_VAT);
    memset(&table, 0, sizeof table);
    CHECK(test, !monthend_waived(&table, &key));
    mark(0, DEVICE, BOOKS_REPORT_VAT, BOOKS_MARK_WAIVE);
    CHECK(test, monthend_waived(&table, &key));
    mark(0, DEVICE, BOOKS_REPORT_VAT, BOOKS_MARK_CONFIRM);
    CHECK(test, !monthend_waived(&table, &key));
    mark(0, DEVICE, BOOKS_REPORT_VAT, BOOKS_MARK_WITHDRAW);
    CHECK(test, !monthend_waived(&table, &key));
    key = key_of(BOOKS_ITEM_STATEMENTS, DEVICE, BOOKS_REPORT_VAT);
    mark(0, DEVICE, BOOKS_REPORT_VAT, BOOKS_MARK_WAIVE);
    CHECK(test, !monthend_waived(&table, &key));
    CHECK(test, !monthend_waived(NULL, &key));
    CHECK(test, !monthend_waived(&table, NULL));
}

static void t_a_fiscal_waiver_covers_all_the_device_or_the_kind(ctest_t *test) {
    memset(&table, 0, sizeof table);
    CHECK(test, !monthend_fiscal_waived(&table, NOVEMBER, DEVICE, BOOKS_REPORT_VAT));
    mark(0, DEVICE, BOOKS_REPORT_VAT, BOOKS_MARK_WAIVE);
    CHECK(test, monthend_fiscal_waived(&table, NOVEMBER, DEVICE, BOOKS_REPORT_VAT));
    CHECK(test, !monthend_fiscal_waived(&table, NOVEMBER, DEVICE, BOOKS_REPORT_PAYMENTS));
    CHECK(test, !monthend_fiscal_waived(&table, DECEMBER, DEVICE, BOOKS_REPORT_VAT));
    mark(0, DEVICE, BOOKS_REPORT_BOTH, BOOKS_MARK_WAIVE);
    CHECK(test, monthend_fiscal_waived(&table, NOVEMBER, DEVICE, BOOKS_REPORT_PAYMENTS));
    CHECK(test, !monthend_fiscal_waived(&table, NOVEMBER, OTHER_DEVICE, BOOKS_REPORT_PAYMENTS));
    mark(0, 0, BOOKS_REPORT_BOTH, BOOKS_MARK_WAIVE);
    CHECK(test, monthend_fiscal_waived(&table, NOVEMBER, OTHER_DEVICE, BOOKS_REPORT_PAYMENTS));
    mark(0, 0, BOOKS_REPORT_VAT, BOOKS_MARK_WAIVE);
    CHECK(test, !monthend_fiscal_waived(&table, NOVEMBER, OTHER_DEVICE, BOOKS_REPORT_VAT));
}

static void t_the_class_held_is_none_past_the_last_class(ctest_t *test) {
    memset(&table, 0, sizeof table);
    memcpy(table.classes[0].eik, "123456789", 9);
    table.n_classes = 1;
    table.classes[0].supplier_class = BOOKS_CLASS_MAX;
    CHECK_EQ_U64(test, monthend_class_held(&table, core_str_from_cstr("123456789")), BOOKS_CLASS_MAX);
    table.classes[0].supplier_class = BOOKS_CLASS_MAX + 1;
    CHECK_EQ_U64(test, monthend_class_held(&table, core_str_from_cstr("123456789")), BOOKS_CLASS_NONE);
    CHECK_EQ_U64(test, monthend_class_of(&table, core_str_from_cstr("123456789")), BOOKS_CLASS_MAX + 1);
    table.classes[0].supplier_class = BOOKS_CLASS_FEES;
    CHECK_EQ_U64(test, monthend_class_held(&table, core_str_from_cstr("123456789")), BOOKS_CLASS_FEES);
    CHECK_EQ_U64(test, monthend_class_held(&table, core_str_from_cstr("987654321")), BOOKS_CLASS_NONE);
    CHECK_EQ_U64(test, monthend_class_held(&table, core_str_from_cstr("")), BOOKS_CLASS_NONE);
}

CTEST_SUITE("monthend_facts",
    {"waived_is_a_waive_mark_of_that_key", t_waived_is_a_waive_mark_of_that_key},
    {"a_fiscal_waiver_covers_all_the_device_or_the_kind", t_a_fiscal_waiver_covers_all_the_device_or_the_kind},
    {"the_class_held_is_none_past_the_last_class", t_the_class_held_is_none_past_the_last_class})
