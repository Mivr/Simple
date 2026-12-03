#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/sales/src/sales_night.h"

enum { SECONDS_PER_HOUR = 3600, LAST_HOUR = MONEY_SALES_SHARED_HOURS - 1 };

static uint8_t source_of(const money_sales_shared_night *record) {
    if (record == NULL || record->source > MONEY_SOURCE_TOTALS) return MONEY_SOURCE_NONE;
    return record->source;
}

static uint8_t final_of(uint8_t source, int32_t night, int64_t mark) {
    if (source == MONEY_SOURCE_TOTALS) return 1;
    return mark >= eutime_night_start_utc(night + 1, MONEY_SALES_SHARED_UTC_OFFSET_S) ? 1 : 0;
}

bool sales_change_open(sales_change *change, const money_sales_shared_sales *part, int32_t night, int64_t mark) {
    memset(change, 0, sizeof *change);
    if (part == NULL || night < MONEY_NIGHT_MIN || night > MONEY_NIGHT_MAX) return false;
    change->record = money_sales_shared_night_of(part, night);
    change->mark = mark;
    change->night = night;
    change->source = source_of(change->record);
    change->final = final_of(change->source, night, mark);
    change->source_before = change->source;
    change->final_before = change->final;
    return true;
}

static money_sales_hour base_hour(const sales_change *change, uint32_t lane, uint32_t hour) {
    money_sales_hour value;
    memset(&value, 0, sizeof value);
    if (change->record != NULL) value = change->record->hours[lane][hour];
    value.reserved = 0;
    return value;
}

static money_sales_hour *bucket_of(sales_change *change, uint32_t lane, uint32_t hour) {
    sales_bucket *bucket;
    for (uint32_t index = 0; index < change->buckets; index++) {
        if (change->bucket[index].lane == lane && change->bucket[index].hour == hour) return &change->bucket[index].value;
    }
    if (change->buckets >= SALES_CHANGED_HOURS) return NULL;
    bucket = &change->bucket[change->buckets++];
    bucket->lane = lane;
    bucket->hour = hour;
    bucket->value = base_hour(change, lane, hour);
    return &bucket->value;
}

static uint32_t hour_of(const money_sales_shared_kept *kept) {
    int64_t start = eutime_night_start_utc(kept->night, MONEY_SALES_SHARED_UTC_OFFSET_S);
    int64_t hour;
    if (kept->complete_utc <= start) return 0;
    hour = (kept->complete_utc - start) / SECONDS_PER_HOUR;
    return hour > LAST_HOUR ? LAST_HOUR : (uint32_t)hour;
}

static void tally_hour(money_sales_hour *hour, const money_sales_shared_kept *kept, int64_t direction) {
    bool refund = kept->kind == MONEY_RECEIPT_REFUND;
    int64_t income = (int64_t)kept->cash_cents + kept->card_cents + kept->other_cents - kept->tip_cents;
    int64_t delta = (refund ? -direction : direction) * income;
    if (!refund && direction > 0 && hour->receipts < UINT16_MAX) hour->receipts++;
    if (!refund && direction < 0 && hour->receipts > 0) hour->receipts--;
    hour->cents = (int32_t)((uint32_t)hour->cents + (uint32_t)delta);
}

static void tally(sales_change *change, const money_sales_shared_kept *kept, int64_t direction) {
    money_sales_hour *hour;
    bool door = kept->reg == MONEY_REG_DOOR;
    if (kept->status != MONEY_RECEIPT_COMPLETE || kept->complete_utc <= 0) return;
    if (!door && kept->reg != MONEY_REG_BAR) return;
    hour = bucket_of(change, door ? MONEY_SALES_SHARED_LANE_DOOR : MONEY_SALES_SHARED_LANE_BAR, hour_of(kept));
    if (hour != NULL) tally_hour(hour, kept, direction);
}

void sales_change_withdraw(sales_change *change, const money_sales_shared_kept *kept) {
    if (kept == NULL || change->record == NULL || kept->night != change->night) return;
    tally(change, kept, -1);
}

void sales_change_add(sales_change *change, const money_sales_receipt *receipt) {
    money_sales_shared_kept kept;
    if (receipt->night != change->night) return;
    kept = sales_kept_of(receipt);
    change->source = MONEY_SOURCE_RECEIPTS;
    change->final = final_of(change->source, change->night, change->mark);
    tally(change, &kept, 1);
}

void sales_change_mark(sales_change *change, int64_t mark) {
    change->mark = mark;
    change->final = final_of(change->source, change->night, mark);
}

bool sales_change_differs(const sales_change *change) {
    if (change->source != change->source_before || change->final != change->final_before) return true;
    for (uint32_t index = 0; index < change->buckets; index++) {
        const sales_bucket *bucket = &change->bucket[index];
        money_sales_hour before = base_hour(change, bucket->lane, bucket->hour);
        if (before.receipts != bucket->value.receipts || before.cents != bucket->value.cents) return true;
    }
    return false;
}

static money_sales_hour hour_after(const sales_change *change, uint32_t lane, uint32_t hour) {
    for (uint32_t index = 0; index < change->buckets; index++) {
        if (change->bucket[index].lane == lane && change->bucket[index].hour == hour) return change->bucket[index].value;
    }
    return base_hour(change, lane, hour);
}

void sales_change_fixed(const sales_change *change, money_sales_night_figures *fixed) {
    memset(fixed, 0, sizeof *fixed);
    fixed->night = change->night;
    fixed->source = change->source;
    fixed->final = change->final;
    fixed->hours = MONEY_FIGURE_HOURS;
}

void sales_change_hours(const sales_change *change, unsigned char *tail) {
    for (uint32_t index = 0; index < MONEY_FIGURE_HOURS; index++) {
        money_sales_hour value = hour_after(change, index / MONEY_SALES_SHARED_HOURS, index % MONEY_SALES_SHARED_HOURS);
        memcpy(tail + (size_t)index * sizeof value, &value, sizeof value);
    }
}
