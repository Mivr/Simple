#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

static void tally_night(const money_venue_venue *venue, int32_t night, monthcheck_tally *tally) {
    money_venue_shifts_event events[MONTHCHECK_EVENTS_PER_NIGHT];
    money_venue_span span = {.from_utc = eutime_night_start_utc(night, MONTHCHECK_UTC_OFFSET_S),
                             .to_utc = eutime_night_start_utc(night + 1, MONTHCHECK_UTC_OFFSET_S)};
    size_t found = money_venue_shifts_events_between(venue, &span, events, MONTHCHECK_EVENTS_PER_NIGHT);
    size_t count = found < MONTHCHECK_EVENTS_PER_NIGHT ? found : MONTHCHECK_EVENTS_PER_NIGHT;
    memset(tally, 0, sizeof *tally);
    for (size_t index = 0; index < count; index++) monthcheck_tally_event(venue, &events[index], tally);
}

static bool night_has_receipts(const money_sales_shared_sales *sales, int32_t night) {
    const money_sales_shared_night *record = money_sales_shared_night_of(sales, night);
    return record != NULL && (record->receipts != 0 || record->bar_cents != 0 || record->door_cents != 0);
}

static void add_night(const monthcheck_scope *scope, int32_t night, monthcheck_staffing *result) {
    monthcheck_tally tally;
    tally_night(scope->inputs->venue, night, &tally);
    result->pay_cents += tally.pay_cents;
    result->staffed += tally.staffed;
    if (tally.staffed == 0 && night_has_receipts(scope->inputs->sales, night)) {
        if (result->unstaffed_night == 0) result->unstaffed_day = night;
        result->unstaffed_night++;
    }
    if (tally.unfixed != 0) {
        if (result->unfixed == 0) result->unfixed_day = night;
        result->unfixed += tally.unfixed;
    }
}

bool monthcheck_staffing_of(const monthcheck_scope *scope, monthcheck_staffing *result) {
    memset(result, 0, sizeof *result);
    if (scope->inputs->venue == NULL || scope->inputs->sales == NULL) return false;
    for (int32_t night = scope->month; night <= scope->last_day; night++) add_night(scope, night, result);
    return true;
}

static bool unmirrored_device(const monthcheck_scope *scope, uint8_t *device) {
    const books_fiscal_device_set *record;
    for (uint8_t number = 1; (record = fiscal_device(scope->inputs->fiscal, number)) != NULL; number++) {
        if (record->mirror != BOOKS_MIRROR_NONE || !fiscal_active(scope->inputs->fiscal, number, scope->month)) continue;
        *device = number;
        return true;
    }
    return false;
}

static void staffing_gap(const monthcheck_scope *scope, const monthcheck_staffing *staffing, monthcheck_item *item) {
    uint8_t device = 0;
    if (staffing->unstaffed_night != 0) {
        monthcheck_open(item, MONTHCHECK_CODE_NIGHT_UNSTAFFED, 0);
        item->day = staffing->unstaffed_day;
        item->count = staffing->unstaffed_night;
    } else if (staffing->unfixed != 0) {
        monthcheck_open(item, MONTHCHECK_CODE_TIMES_NOT_FIXED, 0);
        item->day = staffing->unfixed_day;
        item->count = staffing->unfixed;
    } else if (staffing->staffed == 0) {
        monthcheck_not_set_up(scope, MONTHCHECK_CODE_NO_SHIFT, item);
    } else if (unmirrored_device(scope, &device)) {
        monthcheck_open(item, MONTHCHECK_CODE_UNSEEN_NIGHTS, device);
    }
}

bool monthcheck_item_shifts(const monthcheck_scope *scope, monthcheck_item *item) {
    monthcheck_staffing staffing;
    if (scope->inputs->fiscal == NULL || scope->inputs->months == NULL || !monthcheck_staffing_of(scope, &staffing)) {
        return false;
    }
    staffing_gap(scope, &staffing, item);
    monthcheck_settle(scope, BOOKS_ITEM_SHIFTS, false, item);
    return true;
}
