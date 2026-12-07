#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_report/src/view_report_glue.h"

typedef struct walk_state {
    view_report_run *run;
    uint32_t person;
    int32_t monday;
    bool has_previous;
    int64_t previous_end_utc;
} walk_state;

static void put_block_head(view_report_run *run, uint32_t person) {
    const staff_contract *contract = view_report_contract_in(run->subject, person, &run->range);
    if (contract == NULL) return;
    view_report_page_begin(run);
    view_report_put_person(run->builder, run->subject, person);
    rows_literal(run->builder, ": ");
    rows_literal(run->builder, view_report_kind_word(contract->kind));
    rows_literal(run->builder, " ");
    view_report_put_terms(run->builder, contract);
    rows_literal(run->builder, ".");
    view_report_page_end(run);
}

static void put_week_line(walk_state *walk) {
    view_report_week week;
    rows *builder = walk->run->builder;
    view_report_week_totals(walk->run->subject, walk->person, walk->monday, &week);
    view_report_page_begin(walk->run);
    rows_literal(builder, "  week: ");
    words_put_hours_minutes(builder, VIEW_REPORT_KEY_HOURS, week.worked);
    rows_literal(builder, " worked, ");
    words_put_hours_minutes(builder, VIEW_REPORT_KEY_HOURS, week.converted);
    rows_literal(builder, " converted; longest rest ");
    words_put_hours_minutes(builder, VIEW_REPORT_KEY_HOURS, week.longest_rest_s / VIEW_REPORT_SECONDS_MINUTE);
    view_report_page_end(walk->run);
}

static void open_week(walk_state *walk, int32_t monday) {
    if (walk->monday == monday) return;
    if (walk->monday != 0) put_week_line(walk);
    walk->monday = monday;
    view_report_page_begin(walk->run);
    rows_literal(walk->run->builder, "Week ");
    words_put_date(walk->run->builder, VIEW_REPORT_KEY_DAY, monday);
    rows_literal(walk->run->builder, ":");
    view_report_page_end(walk->run);
}

static void put_rest(const walk_state *walk, const view_report_item *shift) {
    rows_literal(walk->run->builder, " | rest before ");
    if (!walk->has_previous) {
        rows_literal(walk->run->builder, "-");
        return;
    }
    words_put_hours_minutes(walk->run->builder, VIEW_REPORT_KEY_HOURS,
                            view_report_gap_s(shift->start_utc, walk->previous_end_utc) / VIEW_REPORT_SECONDS_MINUTE);
}

static void put_clock_span(rows *builder, const view_report_item *shift) {
    view_report_put_wkd(builder, shift->night);
    rows_literal(builder, " ");
    words_put_date(builder, VIEW_REPORT_KEY_DAY, shift->night);
    rows_literal(builder, " ");
    words_put_clock(builder, VIEW_REPORT_KEY_TIME, shift->start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    rows_literal(builder, "-");
    words_put_clock(builder, VIEW_REPORT_KEY_TIME, shift->end_utc, VENUE_CALENDAR_UTC_OFFSET_S);
}

static void put_minutes(rows *builder, const contracts_minutes *minutes) {
    rows_literal(builder, " | worked ");
    words_put_hours_minutes(builder, VIEW_REPORT_KEY_HOURS, minutes->worked);
    rows_literal(builder, " | night ");
    words_put_hours_minutes(builder, VIEW_REPORT_KEY_HOURS, minutes->night);
    rows_literal(builder, " | converted ");
    words_put_hours_minutes(builder, VIEW_REPORT_KEY_HOURS, minutes->converted);
}

static void put_shift_line(walk_state *walk, const view_report_item *shift) {
    rows *builder = walk->run->builder;
    contracts_minutes minutes = {0, 0, 0, 0};
    if (!view_report_shift_minutes(walk->run->subject, shift, &minutes)) minutes.worked = 0;
    view_report_page_begin(walk->run);
    rows_literal(builder, "  ");
    put_clock_span(builder, shift);
    put_minutes(builder, &minutes);
    put_rest(walk, shift);
    if ((shift->flags & STAFF_ROW_TIMES_FIXED) == 0) rows_literal(builder, " | planned, not confirmed");
    view_report_page_end(walk->run);
}

static void take_shift(walk_state *walk, const view_report_item *shift) {
    const view_report_range *range = &walk->run->range;
    bool shown = shift->night >= range->from_day && shift->night <= range->to_day &&
                 contracts_declared(walk->run->subject->book, walk->person, shift->night);
    if (shown) {
        open_week(walk, eutime_week_monday(shift->night));
        put_shift_line(walk, shift);
    }
    walk->has_previous = true;
    walk->previous_end_utc = shift->end_utc;
}

static void put_weeks(view_report_run *run, uint32_t person) {
    walk_state walk = {.run = run, .person = person};
    view_report_scan scan = {.subject = run->subject, .person = person, .visit = NULL, .context = NULL, .buffer = 0};
    view_report_item shift;
    size_t count;
    scan.window.to_utc = view_report_night_start(run->range.to_day + VIEW_REPORT_LOOK_AFTER_DAYS);
    count = view_report_shift_load(&scan);
    for (size_t index = 0; index < count; index++) {
        if (view_report_shift_take(&scan, index, &shift)) take_shift(&walk, &shift);
    }
    if (walk.monday != 0) put_week_line(&walk);
}

static void put_comparison(rows *builder, int32_t converted, int32_t norm) {
    if (converted < norm) {
        rows_literal(builder, "below the norm by ");
        words_put_hours_minutes(builder, VIEW_REPORT_KEY_HOURS, (int64_t)norm - converted);
        rows_literal(builder, " (idle time)");
    } else if (converted > norm) {
        rows_literal(builder, "above the norm by ");
        words_put_hours_minutes(builder, VIEW_REPORT_KEY_HOURS, (int64_t)converted - norm);
        rows_literal(builder, " (excess)");
    } else {
        rows_literal(builder, "at the norm");
    }
}

static void put_norm(rows *builder, const staff_contract *contract, int32_t norm) {
    uint64_t days = contract->daily_minutes == 0 || norm < 0 ? 0u : (uint64_t)norm / contract->daily_minutes;
    rows_literal(builder, ": norm ");
    words_put_hours_minutes(builder, VIEW_REPORT_KEY_HOURS, norm);
    rows_literal(builder, " (");
    rows_unsigned(builder, VIEW_REPORT_KEY_COUNT, days);
    rows_literal(builder, " working days x ");
    words_put_hours_minutes(builder, VIEW_REPORT_KEY_HOURS, contract->daily_minutes);
    rows_literal(builder, "), converted ");
}

static void put_period(view_report_run *run, const staff_contract *contract, const contracts_range *period) {
    rows *builder = run->builder;
    int32_t norm = contracts_norm_minutes(contract, period->from_day, period->to_day);
    int32_t converted = view_report_period_converted(run->subject, contract, period);
    view_report_page_begin(run);
    rows_literal(builder, "Period ");
    words_put_date(builder, VIEW_REPORT_KEY_DAY, period->from_day);
    rows_literal(builder, " to ");
    words_put_date(builder, VIEW_REPORT_KEY_DAY, period->to_day);
    put_norm(builder, contract, norm);
    words_put_hours_minutes(builder, VIEW_REPORT_KEY_HOURS, converted);
    rows_literal(builder, ", ");
    put_comparison(builder, converted, norm);
    if (period->to_day >= run->subject->today) rows_literal(builder, "; the period has not ended");
    rows_literal(builder, ".");
    view_report_page_end(run);
}

static void contract_periods(view_report_run *run, const staff_contract *contract) {
    int32_t day = run->range.from_day;
    int32_t last = contract->end_day == 0 ? VIEW_REPORT_DAY_MAX : contract->end_day;
    contracts_range period = {0, 0};
    if (day < contract->start_day) day = contract->start_day;
    if (day < contract->period_start_day) day = contract->period_start_day;
    for (int round = 0; round <= VIEW_REPORT_MONTHS_MAX && day <= run->range.to_day && day <= last; round++) {
        if (!contracts_period(contract, day, &period)) return;
        put_period(run, contract, &period);
        day = period.to_day + 1;
    }
}

static void put_periods(view_report_run *run, uint32_t person) {
    uint32_t count = run->subject->book->n_contracts < CONTRACTS_CAP ? run->subject->book->n_contracts : CONTRACTS_CAP;
    for (uint32_t index = 0; index < count; index++) {
        const staff_contract *contract = &run->subject->book->contract[index];
        if (contract->person != person || contract->reference_months == 0) continue;
        if (contract->kind != STAFF_KIND_PART_TIME && contract->kind != STAFF_KIND_FULL_TIME) continue;
        contract_periods(run, contract);
    }
}

void view_report_report_person(view_report_run *run, uint32_t person) {
    if (run->person == 0) put_block_head(run, person);
    put_weeks(run, person);
    put_periods(run, person);
}
