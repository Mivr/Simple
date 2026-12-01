#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/monthcheck/src/monthcheck_internal.h"

static void tally_night(const monthcheck_inputs_t *inputs, int32_t night, monthcheck_tally_t *tally) {
    shifts_event_t events[MONTHCHECK_EVENTS_PER_NIGHT];
    int64_t from_utc = eutime_night_start_utc(night, CLUB_UTC_OFFSET_S);
    int64_t to_utc = eutime_night_start_utc(night + 1, CLUB_UTC_OFFSET_S);
    size_t found = shifts_events_between(inputs->shifts, inputs->calendar, from_utc, to_utc, events,
                                         MONTHCHECK_EVENTS_PER_NIGHT);
    size_t count = found < MONTHCHECK_EVENTS_PER_NIGHT ? found : MONTHCHECK_EVENTS_PER_NIGHT;
    size_t index;
    memset(tally, 0, sizeof *tally);
    for (index = 0; index < count; index++) monthcheck_tally_event(inputs->shifts, &events[index], tally);
}

static bool night_has_receipts(const sales_slice_t *sales, int32_t night) {
    const sales_night_t *record = sales_night(sales, night);
    return record != NULL && (record->receipts != 0 || record->bar_cents != 0 || record->door_cents != 0);
}

static void add_night(const monthcheck_scope_t *scope, int32_t night, monthcheck_staffing_t *out) {
    monthcheck_tally_t tally;
    tally_night(scope->inputs, night, &tally);
    out->pay_cents += tally.pay_cents;
    out->staffed += tally.staffed;
    if (tally.staffed == 0 && night_has_receipts(scope->inputs->sales, night)) {
        if (out->unstaffed_night == 0) out->unstaffed_day = night;
        out->unstaffed_night++;
    }
    if (tally.unfixed != 0) {
        if (out->unfixed == 0) out->unfixed_day = night;
        out->unfixed += tally.unfixed;
    }
}

bool monthcheck_staffing(const monthcheck_scope_t *scope, monthcheck_staffing_t *out) {
    const monthcheck_inputs_t *inputs = scope->inputs;
    int32_t night;
    memset(out, 0, sizeof *out);
    if (inputs->shifts == NULL || inputs->calendar == NULL || inputs->sales == NULL) return false;
    for (night = scope->month; night <= scope->last_day; night++) add_night(scope, night, out);
    return true;
}

bool monthcheck_unmirrored_device(const monthcheck_scope_t *scope, uint8_t *device) {
    const fiscal_device_t *record;
    uint8_t number;
    for (number = 1; (record = fiscal_device(scope->inputs->fiscal, number)) != NULL; number++) {
        if (record->mirror != FISCAL_MIRROR_NONE) continue;
        if (!fiscal_active(scope->inputs->fiscal, number, scope->month)) continue;
        *device = number;
        return true;
    }
    return false;
}

bool monthcheck_item_shifts(const monthcheck_scope_t *scope, monthcheck_item_t *item) {
    monthcheck_staffing_t staffing;
    uint8_t device = 0;
    if (scope->inputs->fiscal == NULL || scope->inputs->monthend == NULL) return false;
    if (!monthcheck_staffing(scope, &staffing)) return false;
    if (staffing.unstaffed_night != 0) {
        monthcheck_open(item, MONTHCHECK_CODE_NIGHT_UNSTAFFED, 0);
        item->day = staffing.unstaffed_day;
        item->count = staffing.unstaffed_night;
    } else if (staffing.unfixed != 0) {
        monthcheck_open(item, MONTHCHECK_CODE_TIMES_NOT_FIXED, 0);
        item->day = staffing.unfixed_day;
        item->count = staffing.unfixed;
    } else if (staffing.staffed == 0) {
        monthcheck_not_set_up(scope, MONTHCHECK_CODE_NO_SHIFT, item);
    } else if (monthcheck_unmirrored_device(scope, &device)) {
        monthcheck_open(item, MONTHCHECK_CODE_UNSEEN_NIGHTS, device);
    }
    monthcheck_settle(scope, MONTHEND_ITEM_SHIFTS, false, item);
    return true;
}
