#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "tools/convert/money/old/old_money.h"
#include "tools/convert/money/tests/money_kit.h"

enum { NIGHT = 20100, RECEIPT = 41, STAMP = 1736600000, NOW = 1736700000, PERSON = 5 };

typedef struct kind_pair {
    uint16_t type;
    uint16_t kind;
} kind_pair;

static const kit_record *one_record(ctest_t *test, kind_pair pair, const void *payload, uint32_t bytes) {
    int found = kit_one(pair.type, payload, bytes, pair.kind);
    CHECK(test, found >= 0);
    return found < 0 ? &convert_money_kit_records[0] : &convert_money_kit_records[found];
}

static old_sales_receipt_t receipt(void) {
    old_sales_receipt_t old;
    memset(&old, 0, sizeof old);
    old.receipt = RECEIPT;
    old.night = NIGHT;
    old.complete_utc = STAMP;
    old.cash_cents = 1250;
    old.card_cents = 3075;
    old.other_cents = 10;
    old.tip_cents = 200;
    old.reg = MONEY_REG_BAR;
    old.status = MONEY_RECEIPT_COMPLETE;
    old.kind = MONEY_RECEIPT_SALE;
    return old;
}

static void t_receipt_set_keeps_its_bytes(ctest_t *test) {
    old_sales_receipt_t old = receipt();
    const kit_record *record = one_record(test, (kind_pair){OLD_SALES_RECEIPT_SET, MONEY_SALES_RECEIPT_SET}, &old, sizeof old);
    CHECK_EQ_U64(test, record->bytes, sizeof(money_sales_receipt));
    CHECK_EQ_MEM(test, record->copy, sizeof old, &old, sizeof old);
    CHECK_EQ_U64(test, record->head.cause, 0);
}

static void t_night_totals_set_keeps_its_bytes(ctest_t *test) {
    old_sales_night_totals_t old = {NIGHT, 0, 450000, 120000};
    const kit_record *record = one_record(test, (kind_pair){OLD_SALES_NIGHT_TOTALS_SET, MONEY_SALES_NIGHT_TOTALS_SET}, &old, sizeof old);
    CHECK_EQ_U64(test, record->bytes, sizeof(money_sales_night_totals));
    CHECK_EQ_MEM(test, record->copy, sizeof old, &old, sizeof old);
}

static void t_night_totals_dropped_keeps_its_bytes(ctest_t *test) {
    old_sales_night_totals_t old = {NIGHT, 0, 0, 0};
    const kit_record *record = one_record(test, (kind_pair){OLD_SALES_NIGHT_TOTALS_DROPPED, MONEY_SALES_NIGHT_TOTALS_DROPPED}, &old, sizeof old);
    CHECK_EQ_U64(test, record->bytes, sizeof(money_sales_night_totals));
    CHECK_EQ_MEM(test, record->copy, sizeof old, &old, sizeof old);
}

static void t_taken_up_to_keeps_its_mark(ctest_t *test) {
    old_sales_taken_up_to_t old = {STAMP};
    const kit_record *record = one_record(test, (kind_pair){OLD_SALES_TAKEN_UP_TO, MONEY_SALES_TAKEN_UP_TO}, &old, sizeof old);
    CHECK_EQ_U64(test, record->bytes, sizeof(money_sales_mark));
    CHECK_EQ_MEM(test, record->copy, sizeof old, &old, sizeof old);
    CHECK_EQ_I64(test, convert_money_kit_count(MONEY_SALES_NIGHT_FIGURES), 0);
}

static void t_sales_rejected_maps_each_command(ctest_t *test) {
    for (uint16_t command = 0; command < 3; command++) {
        old_sales_rejected_t old = {RECEIPT, NIGHT, (uint16_t)(OLD_SALES_PUT_RECEIPT + command), MONEY_SALES_REJECT_FULL, {0}};
        money_sales_rejected event;
        const kit_record *record = one_record(test, (kind_pair){OLD_SALES_REJECTED, MONEY_SALES_REJECTED}, &old, sizeof old);
        memcpy(&event, record->copy, sizeof event);
        CHECK_EQ_U64(test, event.command, command + 1u);
        CHECK_EQ_U64(test, event.reason, MONEY_SALES_REJECT_FULL);
        CHECK_EQ_U64(test, event.receipt, RECEIPT);
        CHECK_EQ_I64(test, event.night, NIGHT);
    }
}

static void t_a_rejection_of_an_unknown_command_stops(ctest_t *test) {
    old_sales_rejected_t old = {RECEIPT, NIGHT, OLD_SALES_PUT_RECEIPT + 3u, MONEY_SALES_REJECT_FULL, {0}};
    convert_report report;
    CHECK(test, convert_money_kit_reset());
    convert_money_kit_log(OLD_SALES_REJECTED, 0, &old, sizeof old);
    CHECK_EQ_I64(test, convert_money_kit_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_U64(test, report.kind, MONEY_SALES_REJECTED);
    CHECK_EQ_STR(test, report.field, "command");
    CHECK_EQ_U64(test, report.value, OLD_SALES_PUT_RECEIPT + 3u);
}

static void t_forecast_set_moves_made_utc_to_the_head(ctest_t *test) {
    old_forecast_t old = {NIGHT, MONEY_FORECAST_HAS_ALL, MONEY_FORECAST_HAND, {0}, STAMP, 1000, 2000, 3000, 1500, 500};
    money_forecast_set event;
    const kit_record *record = one_record(test, (kind_pair){OLD_FORECAST_SET, MONEY_FORECAST_SET}, &old, sizeof old);
    memcpy(&event, record->copy, sizeof event);
    CHECK_EQ_U64(test, record->bytes, sizeof event);
    CHECK_EQ_I64(test, record->head.time_us, (int64_t)STAMP * 1000000);
    CHECK_EQ_I64(test, event.night, NIGHT);
    CHECK_EQ_U64(test, event.has, MONEY_FORECAST_HAS_ALL);
    CHECK_EQ_U64(test, event.source, MONEY_FORECAST_HAND);
    CHECK_EQ_I64(test, event.low_cents, 1000);
    CHECK_EQ_I64(test, event.expected_cents, 2000);
    CHECK_EQ_I64(test, event.high_cents, 3000);
    CHECK_EQ_I64(test, event.bar_cents, 1500);
    CHECK_EQ_I64(test, event.door_cents, 500);
}

static void t_forecast_cleared_keeps_its_night(ctest_t *test) {
    old_forecast_night_id_t old = {NIGHT, 0};
    const kit_record *record = one_record(test, (kind_pair){OLD_FORECAST_CLEARED, MONEY_FORECAST_CLEARED}, &old, sizeof old);
    CHECK_EQ_U64(test, record->bytes, sizeof(money_forecast_cleared));
    CHECK_EQ_MEM(test, record->copy, sizeof old, &old, sizeof old);
}

static void t_forecast_rejected_maps_each_command(ctest_t *test) {
    for (uint16_t command = 0; command < 2; command++) {
        old_forecast_rejected_t old = {NIGHT, (uint16_t)(OLD_FORECAST_PUT + command), MONEY_FORECAST_REJECT_OLDER, 0};
        money_forecast_rejected event;
        const kit_record *record = one_record(test, (kind_pair){OLD_FORECAST_REJECTED, MONEY_FORECAST_REJECTED}, &old, sizeof old);
        memcpy(&event, record->copy, sizeof event);
        CHECK_EQ_U64(test, event.command, command + 1u);
        CHECK_EQ_U64(test, event.reason, MONEY_FORECAST_REJECT_OLDER);
        CHECK_EQ_I64(test, event.night, NIGHT);
    }
}

static void t_a_called_receipt_takes_the_call_time(ctest_t *test) {
    old_sales_receipt_t old = receipt();
    convert_report report;
    uint32_t corr;
    int found;
    CHECK(test, convert_money_kit_reset());
    corr = convert_money_kit_log_called(PERSON, NOW);
    convert_money_kit_log(OLD_SALES_RECEIPT_SET, corr, &old, sizeof old);
    CHECK_EQ_I64(test, convert_money_kit_convert(&report), CONVERT_OK);
    CHECK(test, convert_money_kit_read() > 0);
    found = convert_money_kit_find(MONEY_SALES_RECEIPT_SET, 0);
    CHECK(test, found >= 0 && convert_money_kit_find(MONEY_IMPORTED_CALL, 0) >= 0);
    if (found < 0) return;
    CHECK_EQ_I64(test, convert_money_kit_records[found].head.time_us, (int64_t)NOW * 1000000);
    CHECK(test, convert_money_kit_records[found].head.cause != 0);
}

CTEST_SUITE("money_convert_sales", {"receipt_set_keeps_its_bytes", t_receipt_set_keeps_its_bytes},
            {"night_totals_set_keeps_its_bytes", t_night_totals_set_keeps_its_bytes},
            {"night_totals_dropped_keeps_its_bytes", t_night_totals_dropped_keeps_its_bytes},
            {"taken_up_to_keeps_its_mark", t_taken_up_to_keeps_its_mark},
            {"sales_rejected_maps_each_command", t_sales_rejected_maps_each_command},
            {"a_rejection_of_an_unknown_command_stops", t_a_rejection_of_an_unknown_command_stops},
            {"forecast_set_moves_made_utc_to_the_head", t_forecast_set_moves_made_utc_to_the_head},
            {"forecast_cleared_keeps_its_night", t_forecast_cleared_keeps_its_night},
            {"forecast_rejected_maps_each_command", t_forecast_rejected_maps_each_command},
            {"a_called_receipt_takes_the_call_time", t_a_called_receipt_takes_the_call_time})
