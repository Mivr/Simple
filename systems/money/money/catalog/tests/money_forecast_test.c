#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/money/catalog/money_catalog.h"

enum { PAYLOAD_CAP = 128 };

static unsigned char payload[PAYLOAD_CAP];

static evcat_validity judge(const ev_entry *entry, const void *fixed, uint32_t fixed_bytes, uint32_t length) {
    evcat_validity layout;
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static call_request call_low(void) {
    return (call_request){.ticket = {.conn = 1, .person = 2, .tool = MONEY_TOOL_SET_NIGHT_FORECAST, .caller = 1},
                          .starts = 3, .address = {.system = 2, .slot = 1}, .args_bytes = 40};
}

static money_forecast_set good_set(void) {
    return (money_forecast_set){.night = MONEY_NIGHT_MIN, .has = 0, .source = MONEY_FORECAST_IMPORT};
}

static void t_forecast_put_rows_follow_the_call_prefix(ctest_t *test) {
    static const char *const names[] = {"night", "has", "reserved", "low_cents", "expected_cents", "high_cents",
                                        "bar_cents", "door_cents"};
    static const uint32_t offsets[] = {32, 36, 37, 40, 48, 56, 64, 72};
    const ev_entry *entry = &money_forecast_put_entry;
    CHECK_EQ_U64(test, entry->field_count, 17);
    CHECK_EQ_STR(test, entry->fields[0].name, "call.ticket.conn");
    CHECK_EQ_STR(test, entry->fields[8].name, "call.args_bytes");
    for (uint16_t index = 0; index < 8 && index + 9 < entry->field_count; index++) {
        CHECK_EQ_STR(test, entry->fields[index + 9].name, names[index]);
        CHECK_EQ_U64(test, entry->fields[index + 9].offset, offsets[index]);
        CHECK(test, !entry->fields[index + 9].bounded);
    }
    CHECK_EQ_U64(test, entry->fixed_bytes, MONEY_FORECAST_PUT_BYTES);
    CHECK_EQ_I64(test, entry->tail, EV_TAIL_NONE);
}

static void t_forecast_put_carries_any_amount_for_the_handler(ctest_t *test) {
    money_forecast_put record = {.call = call_low(), .night = 0, .has = 0xFF, .low_cents = INT64_MIN,
                                 .expected_cents = -1, .high_cents = INT64_MAX};
    CHECK_EQ_I64(test, judge(&money_forecast_put_entry, &record, sizeof record, sizeof record), EVCAT_VALID);
    record.call.ticket.caller = 0;
    CHECK_EQ_I64(test, judge(&money_forecast_put_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.call.ticket.caller = 1;
    record.reserved[2] = 1;
    CHECK_EQ_I64(test, judge(&money_forecast_put_entry, &record, sizeof record, sizeof record), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, judge(&money_forecast_put_entry, &record, sizeof record, sizeof record - 8), EVCAT_SHORT);
}

static void t_forecast_set_has_no_made_time_and_bounds_amounts(ctest_t *test) {
    money_forecast_set record = good_set();
    for (uint16_t index = 0; index < money_forecast_set_entry.field_count; index++)
        CHECK(test, strcmp(money_forecast_set_entry.fields[index].name, "made_utc") != 0);
    CHECK_EQ_I64(test, judge(&money_forecast_set_entry, &record, sizeof record, sizeof record), EVCAT_VALID);
    record.night = MONEY_NIGHT_MAX;
    record.has = MONEY_FORECAST_HAS_ALL;
    record.source = MONEY_FORECAST_HAND;
    record.expected_cents = MONEY_FORECAST_MAX_CENTS;
    record.door_cents = MONEY_FORECAST_MAX_CENTS;
    CHECK_EQ_I64(test, judge(&money_forecast_set_entry, &record, sizeof record, sizeof record), EVCAT_VALID);
    record.door_cents = MONEY_FORECAST_MAX_CENTS + 1;
    CHECK_EQ_I64(test, judge(&money_forecast_set_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.door_cents = 0;
    record.low_cents = -1;
    CHECK_EQ_I64(test, judge(&money_forecast_set_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
}

static void t_forecast_set_bounds_night_has_and_source(ctest_t *test) {
    money_forecast_set record = good_set();
    record.has = MONEY_FORECAST_HAS_ALL + 1;
    CHECK_EQ_I64(test, judge(&money_forecast_set_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = good_set();
    record.source = 0;
    CHECK_EQ_I64(test, judge(&money_forecast_set_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.source = MONEY_FORECAST_HAND + 1;
    CHECK_EQ_I64(test, judge(&money_forecast_set_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = good_set();
    record.night = MONEY_NIGHT_MIN - 1;
    CHECK_EQ_I64(test, judge(&money_forecast_set_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = good_set();
    record.reserved[1] = 1;
    CHECK_EQ_I64(test, judge(&money_forecast_set_entry, &record, sizeof record, sizeof record), EVCAT_NOT_ZERO);
}

static void t_forecast_cleared_and_rejected_keep_the_old_codes(ctest_t *test) {
    money_forecast_cleared cleared = {.night = MONEY_NIGHT_MAX};
    money_forecast_rejected rejected = {.night = INT32_MAX, .command = MONEY_FORECAST_COMMAND_DROP,
                                        .reason = MONEY_FORECAST_REJECT_FULL};
    CHECK_EQ_I64(test, judge(&money_forecast_cleared_entry, &cleared, sizeof cleared, sizeof cleared), EVCAT_VALID);
    cleared.night = MONEY_NIGHT_MAX + 1;
    CHECK_EQ_I64(test, judge(&money_forecast_cleared_entry, &cleared, sizeof cleared, sizeof cleared), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge(&money_forecast_rejected_entry, &rejected, sizeof rejected, sizeof rejected), EVCAT_VALID);
    rejected.reason = MONEY_FORECAST_REJECT_FULL + 1;
    CHECK_EQ_I64(test, judge(&money_forecast_rejected_entry, &rejected, sizeof rejected, sizeof rejected),
                 EVCAT_OUT_OF_RANGE);
    rejected.reason = MONEY_FORECAST_REJECT_OLDER;
    rejected.command = MONEY_FORECAST_COMMAND_DROP + 1;
    CHECK_EQ_I64(test, judge(&money_forecast_rejected_entry, &rejected, sizeof rejected, sizeof rejected),
                 EVCAT_OUT_OF_RANGE);
    CHECK_EQ_U64(test, MONEY_FORECAST_REJECT_OLDER, 4);
    CHECK_EQ_U64(test, money_forecast_cleared_entry.fixed_bytes, MONEY_FORECAST_NIGHT_BYTES);
    CHECK_EQ_U64(test, money_forecast_rejected_entry.fixed_bytes, MONEY_FORECAST_REJECTED_BYTES);
}

CTEST_SUITE("money_forecast",
            {"forecast_put_rows_follow_the_call_prefix", t_forecast_put_rows_follow_the_call_prefix},
            {"forecast_put_carries_any_amount_for_the_handler", t_forecast_put_carries_any_amount_for_the_handler},
            {"forecast_set_has_no_made_time_and_bounds_amounts", t_forecast_set_has_no_made_time_and_bounds_amounts},
            {"forecast_set_bounds_night_has_and_source", t_forecast_set_bounds_night_has_and_source},
            {"forecast_cleared_and_rejected_keep_the_old_codes", t_forecast_cleared_and_rejected_keep_the_old_codes})
