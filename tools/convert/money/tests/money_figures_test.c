#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "tools/convert/money/old/old_money.h"
#include "tools/convert/money/tests/money_kit.h"
#include "tools/convert/money/tests/money_night_fixture.h"

enum { PERSON = 6, BASE = 1736800000, STEP = 60 };

static void log_fixture(void) {
    unsigned char payload[FIXTURE_PAYLOAD_BYTES];
    for (uint32_t index = 0; index < FIXTURE_RECORDS; index++) {
        uint16_t type = 0;
        uint32_t bytes = fixture_record(index, &type, payload);
        uint32_t corr = convert_money_kit_log_called(PERSON, BASE + (int64_t)index * STEP);
        convert_money_kit_log(type, corr, payload, bytes);
    }
}

static void check_hours(ctest_t *test, const fixture_night *expected, const unsigned char *tail) {
    for (uint32_t index = 0; index < MONEY_FIGURE_HOURS; index++) {
        money_sales_hour hour;
        uint16_t receipts = 0;
        int32_t cents = fixture_cell_cents(expected, index / FIXTURE_LANE_HOURS, index % FIXTURE_LANE_HOURS, &receipts);
        memcpy(&hour, tail + (size_t)index * sizeof hour, sizeof hour);
        CHECK_EQ_U64(test, hour.receipts, receipts);
        CHECK_EQ_I64(test, hour.cents, cents);
        CHECK_EQ_U64(test, hour.reserved, 0);
    }
}

static void check_night(ctest_t *test, const fixture_night *expected, const kit_record *record) {
    money_sales_night_figures fixed;
    memcpy(&fixed, record->copy, sizeof fixed);
    CHECK_EQ_U64(test, record->bytes, MONEY_FIGURES_BYTES + MONEY_FIGURE_HOURS * MONEY_HOUR_BYTES);
    CHECK_EQ_I64(test, fixed.night, expected->night);
    CHECK_EQ_U64(test, fixed.source, expected->source);
    CHECK_EQ_U64(test, fixed.final, expected->final);
    CHECK_EQ_U64(test, fixed.hours, MONEY_FIGURE_HOURS);
    CHECK_EQ_I64(test, record->head.time_us, (BASE + (int64_t)expected->record * STEP) * 1000000);
    check_hours(test, expected, record->copy + sizeof fixed);
}

static void t_night_figures_after_the_last_fact(ctest_t *test) {
    convert_report report;
    int found = -1;
    CHECK(test, convert_money_kit_reset());
    log_fixture();
    CHECK_EQ_I64(test, convert_money_kit_convert(&report), CONVERT_OK);
    CHECK(test, convert_money_kit_read() > 0);
    CHECK_EQ_I64(test, convert_money_kit_count(MONEY_SALES_NIGHT_FIGURES), FIXTURE_NIGHTS);
    for (uint32_t index = 0; index < FIXTURE_NIGHTS; index++) {
        found = convert_money_kit_find(MONEY_SALES_NIGHT_FIGURES, found + 1);
        CHECK(test, found > convert_money_kit_find(MONEY_SALES_TAKEN_UP_TO, 0));
        if (found < 0) return;
        check_night(test, fixture_expected(index), &convert_money_kit_records[found]);
    }
}

static void t_figures_form_their_own_last_group(ctest_t *test) {
    convert_report report;
    int first;
    int last;
    CHECK(test, convert_money_kit_reset());
    log_fixture();
    CHECK_EQ_I64(test, convert_money_kit_convert(&report), CONVERT_OK);
    CHECK(test, convert_money_kit_read() > 0);
    first = convert_money_kit_find(MONEY_SALES_NIGHT_FIGURES, 0);
    last = convert_money_kit_find(MONEY_SALES_TAKEN_UP_TO, 0);
    CHECK(test, first >= 0 && last >= 0);
    if (first < 0 || last < 0) return;
    CHECK(test, convert_money_kit_records[first].group > convert_money_kit_records[last].group);
    CHECK_EQ_U64(test, convert_money_kit_records[first].head.cause, 0);
}

static void t_a_log_without_sales_writes_no_figures(ctest_t *test) {
    old_forecast_night_id_t old = {FIXTURE_NIGHT, 0};
    CHECK(test, kit_one(OLD_FORECAST_CLEARED, &old, sizeof old, MONEY_FORECAST_CLEARED) >= 0);
    CHECK_EQ_I64(test, convert_money_kit_count(MONEY_SALES_NIGHT_FIGURES), 0);
}

CTEST_SUITE("money_convert_figures", {"night_figures_after_the_last_fact", t_night_figures_after_the_last_fact},
            {"figures_form_their_own_last_group", t_figures_form_their_own_last_group},
            {"a_log_without_sales_writes_no_figures", t_a_log_without_sales_writes_no_figures})
