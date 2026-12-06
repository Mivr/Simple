#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_records/src/view_records_glue.h"

static const char view_records_periods_header[] =
    "person;contract;period_from;period_to;norm;worked;night;converted;difference;findings";

static bool view_records_minutes_of(const view_records_subject *subject, const shifts_person_shift *item,
                                    contracts_minutes *out) {
    const staff_contract *contract = contracts_of(subject->book, item->shift.person, view_records_night_of(item));
    uint8_t break_minutes = contract == NULL ? 0 : contract->break_minutes;
    return contracts_shift_minutes(item->shift.start_utc, item->shift.end_utc, break_minutes, out);
}

static void view_records_put_shift_row(view_records_export *part, const shifts_person_shift *item) {
    rows *builder = part->builder;
    int32_t night = view_records_night_of(item);
    contracts_minutes minutes = {0, 0, 0, 0};
    if (!view_records_minutes_of(part->subject, item, &minutes)) minutes.worked = 0;
    view_records_put_csv_name(part, item->shift.person);
    rows_literal(builder, ";");
    view_records_put_contract_id(part, item->shift.person, night);
    rows_literal(builder, ";");
    words_put_date(builder, VIEW_RECORDS_KEY_DAY, night);
    rows_literal(builder, ";");
    view_records_put_span(builder, item->shift.start_utc, item->shift.end_utc);
    rows_literal(builder, (item->shift.flags & STAFF_ROW_TIMES_FIXED) != 0 ? ";yes;" : ";planned;");
    view_records_put_minutes(builder, &minutes);
    rows_literal(builder, "\n");
}

static void view_records_person_rows(view_records_export *part, uint32_t person) {
    size_t count = view_records_collect(part->subject, person, &part->days);
    for (size_t index = 0; index < count; index++) {
        const shifts_person_shift *item = view_records_collected(part->subject, index);
        int32_t night = view_records_night_of(item);
        if (night < part->days.from_day || night > part->days.to_day) continue;
        if (!contracts_declared(part->subject->book, person, night)) continue;
        if (!view_records_page_begin(part)) continue;
        view_records_put_shift_row(part, item);
        view_records_page_end(part);
    }
}

void view_records_export_hours(view_records_export *part) {
    uint32_t person = view_records_next_declared(part->subject, 0, &part->days);
    rows_literal(part->builder, "person;contract;date;start;end;confirmed;worked;night;converted\n");
    while (person != 0) {
        view_records_person_rows(part, person);
        person = view_records_next_declared(part->subject, person, &part->days);
    }
}

static void view_records_period_sums(const view_records_subject *subject, const staff_contract *contract,
                                     const contracts_range *range, contracts_minutes *sums) {
    view_records_days days = {range->from_day, range->to_day};
    size_t count = view_records_collect(subject, contract->person, &days);
    contracts_minutes minutes;
    *sums = (contracts_minutes){0, 0, 0, 0};
    for (size_t index = 0; index < count; index++) {
        const shifts_person_shift *item = view_records_collected(subject, index);
        int32_t night = view_records_night_of(item);
        if (night < range->from_day || night > range->to_day) continue;
        if (contracts_of(subject->book, contract->person, night) != contract) continue;
        if (!contracts_shift_minutes(item->shift.start_utc, item->shift.end_utc, contract->break_minutes, &minutes)) continue;
        sums->worked += minutes.worked;
        sums->night += minutes.night;
        sums->converted += minutes.converted;
    }
}

static void view_records_put_rule_names(rows *builder, const view_records_subject *subject, uint32_t person,
                                        const contracts_range *range) {
    view_records_days days = {range->from_day, range->to_day};
    size_t count = view_records_shown_findings(subject, &days);
    uint32_t seen = 0;
    bool any = false;
    for (size_t index = 0; index < count; index++) {
        const contracts_finding *finding = &subject->scratch->findings[index];
        if (finding->person == person && finding->rule < VIEW_RECORDS_RULES) seen |= 1u << finding->rule;
    }
    for (unsigned rule = 1; rule < VIEW_RECORDS_RULES; rule++) {
        if (((seen >> rule) & 1u) == 0) continue;
        if (any) rows_literal(builder, " ");
        rows_literal(builder, view_records_rule_word((uint8_t)rule));
        any = true;
    }
}

static void view_records_put_period_head(view_records_export *part, const staff_contract *contract,
                                         const contracts_range *range) {
    rows *builder = part->builder;
    view_records_put_csv_name(part, contract->person);
    rows_literal(builder, ";");
    rows_unsigned(builder, VIEW_RECORDS_KEY_NUMBER, contract->contract);
    rows_literal(builder, ";");
    words_put_date(builder, VIEW_RECORDS_KEY_DAY, range->from_day);
    rows_literal(builder, ";");
    words_put_date(builder, VIEW_RECORDS_KEY_DAY, range->to_day);
    rows_literal(builder, ";");
}

static void view_records_put_period_row(view_records_export *part, const staff_contract *contract,
                                        const contracts_range *range) {
    rows *builder = part->builder;
    contracts_minutes sums;
    int64_t norm = contracts_norm_minutes(contract, range->from_day, range->to_day);
    view_records_period_sums(part->subject, contract, range, &sums);
    view_records_put_period_head(part, contract, range);
    words_put_hours_minutes(builder, VIEW_RECORDS_KEY_TIME, norm);
    rows_literal(builder, ";");
    view_records_put_minutes(builder, &sums);
    rows_literal(builder, ";");
    words_put_hours_minutes(builder, VIEW_RECORDS_KEY_TIME, (int64_t)sums.converted - norm);
    rows_literal(builder, ";");
    view_records_put_rule_names(builder, part->subject, contract->person, range);
    rows_literal(builder, "\n");
}

static void view_records_contract_periods(view_records_export *part, const staff_contract *contract) {
    int32_t day = part->days.from_day;
    int32_t last = contract->end_day == 0 ? STAFF_DAY_MAX : contract->end_day;
    contracts_range range;
    if (day < contract->start_day) day = contract->start_day;
    if (day < contract->period_start_day) day = contract->period_start_day;
    while (day <= part->days.to_day && day <= last) {
        if (!contracts_period(contract, day, &range) || range.to_day < day) return;
        if (view_records_page_begin(part)) {
            view_records_put_period_row(part, contract, &range);
            view_records_page_end(part);
        }
        day = range.to_day + 1;
    }
}

static bool view_records_summarised_in(const staff_contract *contract, const view_records_days *days) {
    if (contract->kind != STAFF_KIND_PART_TIME && contract->kind != STAFF_KIND_FULL_TIME) return false;
    if (contract->reference_months == 0 || contract->start_day > days->to_day) return false;
    return contract->end_day == 0 || contract->end_day >= days->from_day;
}

static void view_records_put_periods_header(view_records_export *part) {
    if (part->page.not_shown > 0) return;
    if (rows_shown(part->builder) + sizeof view_records_periods_header > VIEW_RECORDS_TEXT_BUDGET - VIEW_RECORDS_NOT_SHOWN_RESERVE) {
        return;
    }
    rows_begin(part->builder, VIEW_RECORDS_SHAPE_HEAD);
    rows_literal(part->builder, view_records_periods_header);
    rows_literal(part->builder, "\n");
}

void view_records_export_periods(view_records_export *part) {
    uint32_t person = view_records_next_declared(part->subject, 0, &part->days);
    uint32_t used = contracts_used(part->subject->book);
    view_records_put_periods_header(part);
    while (person != 0) {
        for (uint32_t index = 0; index < used; index++) {
            const staff_contract *contract = &part->subject->book->contract[index];
            if (contract->person == person && view_records_summarised_in(contract, &part->days)) {
                view_records_contract_periods(part, contract);
            }
        }
        person = view_records_next_declared(part->subject, person, &part->days);
    }
}
