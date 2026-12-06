#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_report/src/view_report_glue.h"

typedef struct week_walk {
    const view_report_subject *subject;
    view_report_week *totals;
    int32_t monday;
    int64_t to_utc;
    int64_t cursor_utc;
} week_walk;

typedef struct period_walk {
    const view_report_subject *subject;
    const staff_contract *contract;
    const contracts_range *period;
    int32_t converted;
} period_walk;

static int32_t saturated_sum(int32_t total, int32_t value) {
    if (value > 0 && total > INT32_MAX - value) return INT32_MAX;
    if (value < 0 && total < INT32_MIN - value) return INT32_MIN;
    return total + value;
}

static void take_gap(week_walk *walk, int64_t until_utc) {
    int64_t end = until_utc < walk->to_utc ? until_utc : walk->to_utc;
    int64_t gap = view_report_gap_s(end, walk->cursor_utc);
    if (gap > walk->totals->longest_rest_s) walk->totals->longest_rest_s = gap;
}

static void take_week_shift(void *context, const view_report_item *shift) {
    week_walk *walk = context;
    contracts_minutes minutes;
    if (shift->start_utc > walk->cursor_utc) take_gap(walk, shift->start_utc);
    if (shift->end_utc > walk->cursor_utc) walk->cursor_utc = shift->end_utc;
    if (eutime_week_monday(shift->night) != walk->monday) return;
    if (!contracts_declared(walk->subject->book, shift->person, shift->night)) return;
    if (!view_report_shift_minutes(walk->subject, shift, &minutes)) return;
    walk->totals->worked = saturated_sum(walk->totals->worked, minutes.worked);
    walk->totals->converted = saturated_sum(walk->totals->converted, minutes.converted);
}

void view_report_week_totals(const view_report_subject *subject, uint32_t person, int32_t monday, view_report_week *week) {
    int64_t from_utc = eutime_local_to_utc(monday, 0, VENUE_CALENDAR_UTC_OFFSET_S);
    week_walk walk = {.subject = subject, .totals = week, .monday = monday, .cursor_utc = from_utc};
    view_report_scan scan = {.subject = subject, .person = person, .visit = take_week_shift, .context = &walk, .buffer = 1};
    week->worked = 0;
    week->converted = 0;
    week->longest_rest_s = 0;
    walk.to_utc = eutime_local_to_utc(monday + VIEW_REPORT_WEEK_DAYS, 0, VENUE_CALENDAR_UTC_OFFSET_S);
    scan.window.from_utc = from_utc - (int64_t)VIEW_REPORT_WEEK_DAYS * VIEW_REPORT_SECONDS_DAY;
    scan.window.to_utc = walk.to_utc + (int64_t)VIEW_REPORT_LOOK_AFTER_DAYS * VIEW_REPORT_SECONDS_DAY;
    view_report_each_shift(&scan);
    if (walk.cursor_utc < walk.to_utc) take_gap(&walk, walk.to_utc);
}

static void take_period_shift(void *context, const view_report_item *shift) {
    period_walk *walk = context;
    contracts_minutes minutes;
    if (shift->night < walk->period->from_day || shift->night > walk->period->to_day) return;
    if (contracts_of(walk->subject->book, walk->contract->person, shift->night) != walk->contract) return;
    if (!contracts_shift_minutes(shift->start_utc, shift->end_utc, walk->contract->break_minutes, &minutes)) return;
    walk->converted = saturated_sum(walk->converted, minutes.converted);
}

int32_t view_report_period_converted(const view_report_subject *subject, const staff_contract *contract,
                                     const contracts_range *period) {
    period_walk walk = {.subject = subject, .contract = contract, .period = period};
    view_report_scan scan = {.subject = subject, .person = contract->person, .visit = take_period_shift, .context = &walk, .buffer = 1};
    scan.window.from_utc = view_report_night_start(period->from_day - 1);
    scan.window.to_utc = view_report_night_start(period->to_day + 2);
    view_report_each_shift(&scan);
    return walk.converted;
}
