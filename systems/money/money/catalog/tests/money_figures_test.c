#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/money/catalog/money_catalog.h"

enum {
    FIGURES_FULL = MONEY_FIGURES_BYTES + MONEY_FIGURE_HOURS * MONEY_HOUR_BYTES,
    PAYLOAD_CAP = FIGURES_FULL + 16
};

static unsigned char payload[PAYLOAD_CAP];

static void fill(const money_sales_night_figures *fixed, const money_sales_hour *hour) {
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, sizeof *fixed);
    for (uint32_t index = 0; index < MONEY_FIGURE_HOURS; index++)
        memcpy(payload + MONEY_FIGURES_BYTES + index * MONEY_HOUR_BYTES, hour, sizeof *hour);
}

static evcat_validity judge(uint32_t length) {
    evcat_validity layout = evcat_layout(&money_sales_night_figures_entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(&money_sales_night_figures_entry, payload, length);
}

static money_sales_night_figures good_figures(void) {
    return (money_sales_night_figures){.night = MONEY_NIGHT_MIN, .source = MONEY_SOURCE_RECEIPTS, .final = 1,
                                       .hours = MONEY_FIGURE_HOURS};
}

static void t_night_figures_layout(ctest_t *test) {
    const ev_entry *entry = &money_sales_night_figures_entry;
    static const char *const names[] = {"night", "source", "final", "hours"};
    static const uint32_t offsets[] = {0, 4, 5, 6};
    static const char *const records[] = {"receipts", "reserved", "cents"};
    CHECK_EQ_U64(test, entry->fixed_bytes, MONEY_FIGURES_BYTES);
    CHECK_EQ_I64(test, entry->tail, EV_TAIL_RECORDS);
    CHECK_EQ_U64(test, entry->tail_record_bytes, MONEY_HOUR_BYTES);
    CHECK_EQ_U64(test, entry->tail_max_bytes, MONEY_FIGURE_HOURS * MONEY_HOUR_BYTES);
    CHECK_EQ_U64(test, evcat_payload_max(entry), FIGURES_FULL);
    CHECK_EQ_U64(test, entry->field_count, 4);
    for (uint16_t index = 0; index < 4 && index < entry->field_count; index++) {
        CHECK_EQ_STR(test, entry->fields[index].name, names[index]);
        CHECK_EQ_U64(test, entry->fields[index].offset, offsets[index]);
    }
    CHECK_EQ_I64(test, entry->fields[3].role, EV_TAIL_COUNT);
    CHECK_EQ_U64(test, entry->tail_field_count, 3);
    for (uint16_t index = 0; index < 3 && index < entry->tail_field_count; index++)
        CHECK_EQ_STR(test, entry->tail_fields[index].name, records[index]);
    CHECK_EQ_I64(test, entry->tail_fields[1].role, EV_RESERVED);
    CHECK_EQ_U64(test, entry->tail_fields[2].offset, 4);
    CHECK_EQ_I64(test, entry->tail_fields[2].scalar, EV_I32);
}

static void t_figures_of_a_night_hold_exactly_48_hours(ctest_t *test) {
    money_sales_night_figures figures = good_figures();
    money_sales_hour hour = {.receipts = UINT16_MAX, .cents = INT32_MIN};
    fill(&figures, &hour);
    CHECK_EQ_I64(test, judge(FIGURES_FULL), EVCAT_VALID);
    CHECK_EQ_I64(test, judge(FIGURES_FULL - MONEY_HOUR_BYTES), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge(FIGURES_FULL + MONEY_HOUR_BYTES), EVCAT_LONG);
    CHECK_EQ_I64(test, judge(FIGURES_FULL - 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge(MONEY_FIGURES_BYTES - 1), EVCAT_SHORT);
    figures.hours = MONEY_FIGURE_HOURS - 1;
    fill(&figures, &hour);
    CHECK_EQ_I64(test, judge(FIGURES_FULL - MONEY_HOUR_BYTES), EVCAT_OUT_OF_RANGE);
    figures.hours = 0;
    fill(&figures, &hour);
    CHECK_EQ_I64(test, judge(MONEY_FIGURES_BYTES), EVCAT_OUT_OF_RANGE);
}

static void t_figures_bound_night_source_and_final(ctest_t *test) {
    money_sales_night_figures figures = good_figures();
    money_sales_hour hour = {.receipts = 0, .cents = INT32_MAX};
    figures.night = MONEY_NIGHT_MAX;
    figures.source = MONEY_SOURCE_TOTALS;
    fill(&figures, &hour);
    CHECK_EQ_I64(test, judge(FIGURES_FULL), EVCAT_VALID);
    figures.source = MONEY_SOURCE_TOTALS + 1;
    fill(&figures, &hour);
    CHECK_EQ_I64(test, judge(FIGURES_FULL), EVCAT_OUT_OF_RANGE);
    figures = good_figures();
    figures.final = 2;
    fill(&figures, &hour);
    CHECK_EQ_I64(test, judge(FIGURES_FULL), EVCAT_OUT_OF_RANGE);
    figures = good_figures();
    figures.night = MONEY_NIGHT_MAX + 1;
    fill(&figures, &hour);
    CHECK_EQ_I64(test, judge(FIGURES_FULL), EVCAT_OUT_OF_RANGE);
}

static void t_an_hour_with_reserved_bytes_set_is_not_valid(ctest_t *test) {
    money_sales_night_figures figures = good_figures();
    money_sales_hour hour = {.receipts = 3, .cents = 1500};
    fill(&figures, &hour);
    payload[MONEY_FIGURES_BYTES + (MONEY_FIGURE_HOURS - 1) * MONEY_HOUR_BYTES + 2] = 1;
    CHECK_EQ_I64(test, judge(FIGURES_FULL), EVCAT_NOT_ZERO);
}

static void t_door_hours_come_before_bar_hours_in_the_tail(ctest_t *test) {
    money_sales_night_figures figures = good_figures();
    money_sales_hour door = {.receipts = 7, .cents = 700};
    money_sales_hour bar = {.receipts = 9, .cents = 900};
    money_sales_hour read;
    fill(&figures, &door);
    memcpy(payload + MONEY_FIGURES_BYTES + MONEY_NIGHT_HOURS * MONEY_HOUR_BYTES, &bar, sizeof bar);
    CHECK_EQ_I64(test, judge(FIGURES_FULL), EVCAT_VALID);
    memcpy(&read, payload + MONEY_FIGURES_BYTES + MONEY_NIGHT_HOURS * MONEY_HOUR_BYTES, sizeof read);
    CHECK_EQ_U64(test, read.receipts, 9);
    CHECK_EQ_I64(test, read.cents, 900);
    CHECK_EQ_U64(test, MONEY_FIGURE_HOURS, 2 * MONEY_NIGHT_HOURS);
}

CTEST_SUITE("money_figures",
            {"night_figures_layout", t_night_figures_layout},
            {"figures_of_a_night_hold_exactly_48_hours", t_figures_of_a_night_hold_exactly_48_hours},
            {"figures_bound_night_source_and_final", t_figures_bound_night_source_and_final},
            {"an_hour_with_reserved_bytes_set_is_not_valid", t_an_hour_with_reserved_bytes_set_is_not_valid},
            {"door_hours_come_before_bar_hours_in_the_tail", t_door_hours_come_before_bar_hours_in_the_tail})
