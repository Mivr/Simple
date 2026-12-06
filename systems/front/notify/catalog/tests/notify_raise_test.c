#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/front/notify/catalog/notify_catalog.h"

typedef enum raising_system { FROM_VENUE = 1, FROM_MONEY = 2, FROM_OUTSIDE = 3 } raising_system;

typedef struct raise_row {
    raising_system system;
    uint16_t kind;
    const char *title;
    int32_t night;
    int64_t amount_cents;
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
} raise_row;

static const raise_row rows[] = {
    {FROM_VENUE, NOTIFY_KIND_LABOUR_FINDING, "Labour rule 3 2026-12-28", 0, 0, {7, 0, 0, 0, 0x4F, 0x51, 0, 0, 3}},
    {FROM_VENUE, NOTIFY_KIND_SCHEDULE_UNAPPROVED, "Schedule 2026-12 not approved", 0, 0, {0x34, 0x51}},
    {FROM_VENUE, NOTIFY_KIND_COVERAGE, "Staffing 2026-12-31", 20818, 0, {0x52, 0x51}},
    {FROM_MONEY, NOTIFY_KIND_PAYMENT_OVERDUE, "Payment request 12", 20785, 12500, {12}},
    {FROM_MONEY, NOTIFY_KIND_CARD_GAP, "Card income gap", 20785, -4000, {0x31, 0x51}},
    {FROM_MONEY, NOTIFY_KIND_INVOICE_UNPAID, "Invoice 41 unpaid", 20780, 99999, {41}},
    {FROM_MONEY, NOTIFY_KIND_STATEMENT_MISSING, "Statement 255 2026-12", 0, 0, {255, 0x34, 0x51}},
    {FROM_MONEY, NOTIFY_KIND_FISCAL_MISSING, "Fiscal 255 2026-12", 0, 0, {255, 0x34, 0x51}},
    {FROM_MONEY, NOTIFY_KIND_UNMATCHED, "Unmatched money 2026-12", 0, 1, {0x34, 0x51}},
    {FROM_MONEY, NOTIFY_KIND_MONTH_OPEN, "Month 2026-12 not closed", 0, 0, {0x34, 0x51}},
    {FROM_MONEY, NOTIFY_KIND_CLOSED_CHANGED, "Closed month 2026-12 changed", 0, 0, {0x34, 0x51, 0, 0, 2}},
    {FROM_OUTSIDE, NOTIFY_KIND_ADAPTER_FAILING, "Adapter 2 failing", 20785, 0, {2, 0, 0, 0, 0x31, 0x51}}};

enum { ROW_COUNT = sizeof rows / sizeof rows[0] };

static unsigned char payload[128];

static evcat_validity judge_row(const ev_entry *entry, const raise_row *row) {
    notify_raise raise = {.kind = row->kind, .title_bytes = (uint16_t)strlen(row->title), .night = row->night,
                          .amount_cents = row->amount_cents};
    evcat_validity layout;
    uint32_t length = sizeof raise + raise.title_bytes;
    memcpy(raise.subject, row->subject, sizeof raise.subject);
    memset(payload, 0, sizeof payload);
    memcpy(payload, &raise, sizeof raise);
    memcpy(payload + sizeof raise, row->title, raise.title_bytes);
    layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static size_t count_from(raising_system system) {
    size_t found = 0;
    for (size_t index = 0; index < ROW_COUNT; index++)
        if (rows[index].system == system) found++;
    return found;
}

static void t_a_raise_from_each_system_validates(ctest_t *test) {
    for (size_t index = 0; index < ROW_COUNT; index++)
        CHECK_EQ_I64(test, judge_row(&notify_raise_entry, &rows[index]), EVCAT_VALID);
}

static void t_the_answer_to_each_raise_validates_as_opened(ctest_t *test) {
    for (size_t index = 0; index < ROW_COUNT; index++)
        CHECK_EQ_I64(test, judge_row(&notify_opened_entry, &rows[index]), EVCAT_VALID);
}

static void t_the_twelve_kinds_of_three_systems_are_all_covered(ctest_t *test) {
    CHECK_EQ_U64(test, ROW_COUNT, 12);
    CHECK_EQ_U64(test, count_from(FROM_VENUE), 3);
    CHECK_EQ_U64(test, count_from(FROM_MONEY), 8);
    CHECK_EQ_U64(test, count_from(FROM_OUTSIDE), 1);
    for (size_t index = 0; index < ROW_COUNT; index++)
        for (size_t other = index + 1; other < ROW_COUNT; other++) CHECK(test, rows[index].kind != rows[other].kind);
}

static void t_every_kind_lies_inside_the_bounds_of_the_entries(ctest_t *test) {
    for (size_t index = 0; index < ROW_COUNT; index++) {
        CHECK(test, rows[index].kind >= NOTIFY_KIND_FIRST);
        CHECK(test, rows[index].kind <= NOTIFY_KIND_LAST);
        CHECK(test, strlen(rows[index].title) <= NOTIFY_TITLE_MAX);
    }
}

static void t_a_raise_of_another_kind_is_refused_whatever_system_sends_it(ctest_t *test) {
    raise_row row = rows[0];
    row.kind = 0x0600;
    CHECK_EQ_I64(test, judge_row(&notify_raise_entry, &row), EVCAT_OUT_OF_RANGE);
    row.kind = 0x1006;
    CHECK_EQ_I64(test, judge_row(&notify_raise_entry, &row), EVCAT_OUT_OF_RANGE);
    row = rows[ROW_COUNT - 1];
    row.kind = 0x0100;
    CHECK_EQ_I64(test, judge_row(&notify_raise_entry, &row), EVCAT_OUT_OF_RANGE);
}

static void t_a_raise_with_an_empty_title_is_refused(ctest_t *test) {
    raise_row row = rows[3];
    row.title = "";
    CHECK_EQ_I64(test, judge_row(&notify_raise_entry, &row), EVCAT_OUT_OF_RANGE);
}

CTEST_SUITE("notify_raise",
            {"a_raise_from_each_system_validates", t_a_raise_from_each_system_validates},
            {"the_answer_to_each_raise_validates_as_opened", t_the_answer_to_each_raise_validates_as_opened},
            {"the_twelve_kinds_of_three_systems_are_all_covered", t_the_twelve_kinds_of_three_systems_are_all_covered},
            {"every_kind_lies_inside_the_bounds_of_the_entries", t_every_kind_lies_inside_the_bounds_of_the_entries},
            {"a_raise_of_another_kind_is_refused_whatever_system_sends_it",
             t_a_raise_of_another_kind_is_refused_whatever_system_sends_it},
            {"a_raise_with_an_empty_title_is_refused", t_a_raise_with_an_empty_title_is_refused})
