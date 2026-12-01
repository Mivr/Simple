#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/labourtool/src/labourtool_report.h"

enum { LOOK_AFTER_NIGHTS = 2 };

typedef struct {
    labourtool_report_t *report;
    uint32_t person;
    int32_t monday;
    bool has_previous;
    int64_t previous_end_utc;
} walk_t;

static void put_block_head(labourtool_report_t *report, uint32_t person) {
    const contracts_contract_t *contract = labourtool_contract_in(report->run, person, &report->range);
    core_buf_t *text = report->page.text;
    if (contract == NULL) return;
    labourtool_page_begin(&report->page);
    labourtool_put_person(text, report->run, person);
    labourtool_put(text, ": ");
    labourtool_put(text, labourtool_kind_word(contract->kind));
    core_buf_put_char(text, ' ');
    labourtool_put_terms(text, contract);
    core_buf_put_char(text, '.');
    labourtool_page_end(&report->page);
}

static void put_week_line(walk_t *walk) {
    labourtool_week_t week;
    core_buf_t *text = walk->report->page.text;
    labourtool_week_totals(walk->report->run, walk->person, walk->monday, &week);
    labourtool_page_begin(&walk->report->page);
    labourtool_put(text, "  week: ");
    labourtool_put_hm(text, week.worked);
    labourtool_put(text, " worked, ");
    labourtool_put_hm(text, week.converted);
    labourtool_put(text, " converted; longest rest ");
    labourtool_put_hm(text, week.longest_rest_s / LABOURTOOL_MINUTE_S);
    labourtool_page_end(&walk->report->page);
}

static void open_week(walk_t *walk, int32_t monday) {
    core_buf_t *text = walk->report->page.text;
    if (walk->monday == monday) return;
    if (walk->monday != 0) put_week_line(walk);
    walk->monday = monday;
    labourtool_page_begin(&walk->report->page);
    labourtool_put(text, "Week ");
    labourtool_put_date(text, monday);
    core_buf_put_char(text, ':');
    labourtool_page_end(&walk->report->page);
}

static void put_shift_line(walk_t *walk, const labourtool_shift_t *shift) {
    core_buf_t *text = walk->report->page.text;
    contracts_minutes_t minutes = {0, 0, 0, 0};
    if (!labourtool_shift_minutes(walk->report->run, shift, &minutes)) minutes.worked = 0;
    labourtool_page_begin(&walk->report->page);
    labourtool_put(text, "  ");
    labourtool_put_wkd(text, shift->night);
    core_buf_put_char(text, ' ');
    labourtool_put_date(text, shift->night);
    core_buf_put_char(text, ' ');
    labourtool_put_clock(text, shift->start_utc);
    core_buf_put_char(text, '-');
    labourtool_put_clock(text, shift->end_utc);
    labourtool_put(text, " | worked ");
    labourtool_put_hm(text, minutes.worked);
    labourtool_put(text, " | night ");
    labourtool_put_hm(text, minutes.night);
    labourtool_put(text, " | converted ");
    labourtool_put_hm(text, minutes.converted);
    labourtool_put(text, " | rest before ");
    if (walk->has_previous) {
        labourtool_put_hm(text, (shift->start_utc - walk->previous_end_utc) / LABOURTOOL_MINUTE_S);
    } else {
        core_buf_put_char(text, '-');
    }
    if ((shift->flags & SHIFTS_ROW_TIMES_FIXED) == 0) labourtool_put(text, " | planned, not confirmed");
    labourtool_page_end(&walk->report->page);
}

static void take_shift(walk_t *walk, const labourtool_shift_t *shift) {
    const labourtool_range_t *range = &walk->report->range;
    bool shown = shift->night >= range->from_day && shift->night <= range->to_day &&
                 contracts_declared(walk->report->run->contracts, walk->person, shift->night);
    if (shown) {
        open_week(walk, eutime_week_monday(shift->night));
        put_shift_line(walk, shift);
    }
    walk->has_previous = true;
    walk->previous_end_utc = shift->end_utc;
}

static void put_weeks(labourtool_report_t *report, uint32_t person) {
    walk_t walk = {report, person, 0, false, 0};
    int64_t to_utc = labourtool_night_start(report->range.to_day + LOOK_AFTER_NIGHTS);
    labourtool_shift_t shifts[2];
    int current = 0;
    bool more = labourtool_next_shift(report->run, person, NULL, 0, to_utc, &shifts[0]);
    while (more) {
        take_shift(&walk, &shifts[current]);
        more = labourtool_next_shift(report->run, person, &shifts[current], 0, to_utc, &shifts[1 - current]);
        current = 1 - current;
    }
    if (walk.monday != 0) put_week_line(&walk);
}

static void put_comparison(core_buf_t *text, int32_t converted, int32_t norm) {
    if (converted < norm) {
        labourtool_put(text, "below the norm by ");
        labourtool_put_hm(text, norm - converted);
        labourtool_put(text, " (idle time)");
    } else if (converted > norm) {
        labourtool_put(text, "above the norm by ");
        labourtool_put_hm(text, converted - norm);
        labourtool_put(text, " (excess)");
    } else {
        labourtool_put(text, "at the norm");
    }
}

static void put_period(labourtool_report_t *report, const contracts_contract_t *contract, int32_t from_day,
                       int32_t to_day) {
    core_buf_t *text = report->page.text;
    contracts_minutes_t sums;
    int32_t norm = contracts_norm_minutes(contract, from_day, to_day);
    int32_t converted = labourtool_period_converted(report->run, contract, from_day, to_day, &sums);
    labourtool_page_begin(&report->page);
    labourtool_put(text, "Period ");
    labourtool_put_date(text, from_day);
    labourtool_put(text, " to ");
    labourtool_put_date(text, to_day);
    labourtool_put(text, ": norm ");
    labourtool_put_hm(text, norm);
    labourtool_put(text, " (");
    core_buf_put_u64(text, contract->daily_minutes == 0 ? 0u : (uint64_t)norm / contract->daily_minutes);
    labourtool_put(text, " working days x ");
    labourtool_put_hm(text, contract->daily_minutes);
    labourtool_put(text, "), converted ");
    labourtool_put_hm(text, converted);
    labourtool_put(text, ", ");
    put_comparison(text, converted, norm);
    if (to_day >= report->run->today) labourtool_put(text, "; the period has not ended");
    core_buf_put_char(text, '.');
    labourtool_page_end(&report->page);
}

static void contract_periods(labourtool_report_t *report, const contracts_contract_t *contract) {
    int32_t day = report->range.from_day, from_day = 0, to_day = 0;
    int32_t last = contract->end_day == 0 ? CONTRACTS_DAY_MAX : contract->end_day;
    int round;
    if (day < contract->start_day) day = contract->start_day;
    if (day < contract->period_start_day) day = contract->period_start_day;
    for (round = 0; round <= LABOURTOOL_REPORT_MONTHS_MAX && day <= report->range.to_day && day <= last; round++) {
        if (!contracts_period(contract, day, &from_day, &to_day)) return;
        put_period(report, contract, from_day, to_day);
        day = to_day + 1;
    }
}

static void put_periods(labourtool_report_t *report, uint32_t person) {
    const contracts_slice_t *slice = report->run->contracts;
    uint32_t index;
    for (index = 0; index < slice->n_contracts && index < CONTRACTS_CAP; index++) {
        const contracts_contract_t *contract = &slice->contracts[index];
        if (contract->person != person || contract->reference_months == 0) continue;
        if (contract->kind != CONTRACTS_PART_TIME && contract->kind != CONTRACTS_FULL_TIME) continue;
        contract_periods(report, contract);
    }
}

void labourtool_report_person(labourtool_report_t *report, uint32_t person) {
    if (report->person == 0) put_block_head(report, person);
    put_weeks(report, person);
    put_periods(report, person);
}
