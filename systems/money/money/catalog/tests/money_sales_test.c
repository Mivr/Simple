#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/money/catalog/money_catalog.h"

enum { PAYLOAD_CAP = 64, CLUB_OFFSET_S = 7200 };

static unsigned char payload[PAYLOAD_CAP];

static evcat_validity judge(const ev_entry *entry, const void *fixed, uint32_t fixed_bytes, uint32_t length) {
    evcat_validity layout;
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static void check_names(ctest_t *test, const ev_entry *entry, const char *const *names, uint16_t count) {
    CHECK_EQ_U64(test, entry->field_count, count);
    for (uint16_t index = 0; index < count && index < entry->field_count; index++)
        CHECK_EQ_STR(test, entry->fields[index].name, names[index]);
}

static money_sales_receipt good_receipt(void) {
    return (money_sales_receipt){.receipt = 1, .night = MONEY_NIGHT_MIN, .complete_utc = 0, .reg = MONEY_REG_DOOR,
                                 .status = MONEY_RECEIPT_OPEN, .kind = MONEY_RECEIPT_SALE};
}

static void t_receipt_rows_are_the_old_receipt_in_its_order(ctest_t *test) {
    static const char *const names[] = {"receipt", "night", "complete_utc", "cash_cents", "card_cents", "other_cents",
                                        "tip_cents", "reg", "status", "kind", "reserved"};
    static const uint32_t offsets[] = {0, 4, 8, 16, 20, 24, 28, 32, 33, 34, 35};
    check_names(test, &money_sales_put_receipt_entry, names, 11);
    check_names(test, &money_sales_receipt_set_entry, names, 11);
    for (uint16_t index = 0; index < 11; index++) {
        CHECK_EQ_U64(test, money_sales_put_receipt_entry.fields[index].offset, offsets[index]);
        CHECK(test, !money_sales_put_receipt_entry.fields[index].bounded);
        CHECK_EQ_I64(test, money_sales_receipt_set_entry.fields[index].bounded, index < 10);
    }
    CHECK_EQ_I64(test, money_sales_receipt_set_entry.fields[10].role, EV_RESERVED);
    CHECK_EQ_U64(test, money_sales_receipt_set_entry.fixed_bytes, MONEY_RECEIPT_BYTES);
    CHECK_EQ_I64(test, money_sales_receipt_set_entry.tail, EV_TAIL_NONE);
}

static void t_receipt_set_edges_are_valid(ctest_t *test) {
    money_sales_receipt record = good_receipt();
    CHECK_EQ_I64(test, judge(&money_sales_receipt_set_entry, &record, sizeof record, sizeof record), EVCAT_VALID);
    record.receipt = UINT32_MAX;
    record.night = MONEY_NIGHT_MAX;
    record.complete_utc = INT64_MAX;
    record.cash_cents = MONEY_RECEIPT_MAX_CENTS;
    record.tip_cents = MONEY_RECEIPT_MAX_CENTS;
    record.reg = MONEY_REG_OTHER;
    record.status = MONEY_RECEIPT_VOID;
    record.kind = MONEY_RECEIPT_REFUND;
    CHECK_EQ_I64(test, judge(&money_sales_receipt_set_entry, &record, sizeof record, sizeof record), EVCAT_VALID);
}

static void check_receipt_out(ctest_t *test, money_sales_receipt record) {
    CHECK_EQ_I64(test, judge(&money_sales_receipt_set_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge(&money_sales_put_receipt_entry, &record, sizeof record, sizeof record), EVCAT_VALID);
}

static void t_receipt_set_ids_and_times_out_of_range_are_refused(ctest_t *test) {
    money_sales_receipt record = good_receipt();
    record.receipt = 0;
    check_receipt_out(test, record);
    record = good_receipt();
    record.night = MONEY_NIGHT_MIN - 1;
    check_receipt_out(test, record);
    record.night = MONEY_NIGHT_MAX + 1;
    check_receipt_out(test, record);
    record = good_receipt();
    record.complete_utc = -1;
    check_receipt_out(test, record);
}

static void t_receipt_set_amounts_and_codes_out_of_range_are_refused(ctest_t *test) {
    money_sales_receipt record = good_receipt();
    record.card_cents = MONEY_RECEIPT_MAX_CENTS + 1;
    check_receipt_out(test, record);
    record = good_receipt();
    record.other_cents = -1;
    check_receipt_out(test, record);
    record = good_receipt();
    record.reg = MONEY_REG_OTHER + 1;
    check_receipt_out(test, record);
    record = good_receipt();
    record.status = 0;
    check_receipt_out(test, record);
    record = good_receipt();
    record.kind = MONEY_RECEIPT_REFUND + 1;
    check_receipt_out(test, record);
}

static void t_receipts_have_one_length_and_zero_reserved_bytes(ctest_t *test) {
    money_sales_receipt record = good_receipt();
    CHECK_EQ_I64(test, judge(&money_sales_put_receipt_entry, &record, sizeof record, sizeof record - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge(&money_sales_receipt_set_entry, &record, sizeof record, sizeof record + 1), EVCAT_LONG);
    record.reserved[4] = 1;
    CHECK_EQ_I64(test, judge(&money_sales_put_receipt_entry, &record, sizeof record, sizeof record), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, judge(&money_sales_receipt_set_entry, &record, sizeof record, sizeof record), EVCAT_NOT_ZERO);
}

static void t_night_totals_bound_night_and_amounts_for_both_facts(ctest_t *test) {
    const ev_entry *const entries[] = {&money_sales_night_totals_set_entry, &money_sales_night_totals_dropped_entry};
    for (size_t index = 0; index < 2; index++) {
        money_sales_night_totals record = {.night = MONEY_NIGHT_MAX, .bar_cents = MONEY_NIGHT_MAX_CENTS};
        CHECK_EQ_I64(test, judge(entries[index], &record, sizeof record, sizeof record), EVCAT_VALID);
        record.door_cents = MONEY_NIGHT_MAX_CENTS + 1;
        CHECK_EQ_I64(test, judge(entries[index], &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
        record.door_cents = 0;
        record.bar_cents = -1;
        CHECK_EQ_I64(test, judge(entries[index], &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
        record.bar_cents = 0;
        record.night = MONEY_NIGHT_MIN - 1;
        CHECK_EQ_I64(test, judge(entries[index], &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
        record.night = MONEY_NIGHT_MIN;
        record.reserved = 1;
        CHECK_EQ_I64(test, judge(entries[index], &record, sizeof record, sizeof record), EVCAT_NOT_ZERO);
        CHECK_EQ_U64(test, entries[index]->fixed_bytes, MONEY_NIGHT_TOTALS_BYTES);
    }
}

static void t_taken_up_to_ends_before_the_night_after_the_last(ctest_t *test) {
    int64_t last_end = eutime_night_start_utc(MONEY_NIGHT_MAX + 1, CLUB_OFFSET_S);
    money_sales_mark mark = {.up_to_utc = last_end - 1};
    CHECK_EQ_I64(test, money_sales_taken_up_to_entry.fields[0].high, last_end - 1);
    CHECK_EQ_I64(test, judge(&money_sales_taken_up_to_entry, &mark, sizeof mark, sizeof mark), EVCAT_VALID);
    mark.up_to_utc = last_end;
    CHECK_EQ_I64(test, judge(&money_sales_taken_up_to_entry, &mark, sizeof mark, sizeof mark), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge(&money_sales_put_taken_up_to_entry, &mark, sizeof mark, sizeof mark), EVCAT_VALID);
    mark.up_to_utc = 0;
    CHECK_EQ_I64(test, judge(&money_sales_taken_up_to_entry, &mark, sizeof mark, sizeof mark), EVCAT_OUT_OF_RANGE);
    mark.up_to_utc = INT64_MIN;
    CHECK_EQ_I64(test, judge(&money_sales_put_taken_up_to_entry, &mark, sizeof mark, sizeof mark), EVCAT_VALID);
    mark.up_to_utc = 1;
    CHECK_EQ_I64(test, judge(&money_sales_taken_up_to_entry, &mark, sizeof mark, sizeof mark), EVCAT_VALID);
}

static void t_sales_rejected_keeps_the_old_reasons_and_commands(ctest_t *test) {
    money_sales_rejected record = {.receipt = 0, .night = INT32_MIN, .command = MONEY_SALES_COMMAND_RECEIPT,
                                   .reason = MONEY_SALES_REJECT_BAD_FIELD};
    CHECK_EQ_I64(test, judge(&money_sales_rejected_entry, &record, sizeof record, sizeof record), EVCAT_VALID);
    record.command = MONEY_SALES_COMMAND_TAKEN_UP_TO;
    record.reason = MONEY_SALES_REJECT_FULL;
    CHECK_EQ_I64(test, judge(&money_sales_rejected_entry, &record, sizeof record, sizeof record), EVCAT_VALID);
    record.reason = MONEY_SALES_REJECT_FULL + 1;
    CHECK_EQ_I64(test, judge(&money_sales_rejected_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.reason = 0;
    CHECK_EQ_I64(test, judge(&money_sales_rejected_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.reason = 1;
    record.command = 0;
    CHECK_EQ_I64(test, judge(&money_sales_rejected_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.command = MONEY_SALES_COMMAND_TAKEN_UP_TO + 1;
    CHECK_EQ_I64(test, judge(&money_sales_rejected_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.command = MONEY_SALES_COMMAND_NIGHT_TOTALS;
    record.reserved[0] = 1;
    CHECK_EQ_I64(test, judge(&money_sales_rejected_entry, &record, sizeof record, sizeof record), EVCAT_NOT_ZERO);
}

CTEST_SUITE("money_sales",
            {"receipt_rows_are_the_old_receipt_in_its_order", t_receipt_rows_are_the_old_receipt_in_its_order},
            {"receipt_set_edges_are_valid", t_receipt_set_edges_are_valid},
            {"receipt_set_ids_and_times_out_of_range_are_refused",
             t_receipt_set_ids_and_times_out_of_range_are_refused},
            {"receipt_set_amounts_and_codes_out_of_range_are_refused",
             t_receipt_set_amounts_and_codes_out_of_range_are_refused},
            {"receipts_have_one_length_and_zero_reserved_bytes", t_receipts_have_one_length_and_zero_reserved_bytes},
            {"night_totals_bound_night_and_amounts_for_both_facts",
             t_night_totals_bound_night_and_amounts_for_both_facts},
            {"taken_up_to_ends_before_the_night_after_the_last", t_taken_up_to_ends_before_the_night_after_the_last},
            {"sales_rejected_keeps_the_old_reasons_and_commands", t_sales_rejected_keeps_the_old_reasons_and_commands})
