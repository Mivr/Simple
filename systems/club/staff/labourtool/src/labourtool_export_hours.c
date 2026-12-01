#include "systems/club/staff/labourtool/src/labourtool_export.h"

static const char k_periods_header[] =
    "person;contract;period_from;period_to;norm;worked;night;converted;difference;findings";

static void put_shift_row(labourtool_export_t *part, const labourtool_shift_t *shift) {
    const labourtool_run_t *run = part->run;
    core_buf_t *text = part->page.text;
    contracts_minutes_t minutes = {0, 0, 0, 0};
    if (!labourtool_shift_minutes(run, shift, &minutes)) minutes.worked = 0;
    labourtool_page_begin(&part->page);
    labourtool_put_csv_name(text, run, shift->person);
    core_buf_put_char(text, ';');
    labourtool_put_contract_id(text, run, shift->person, shift->night);
    core_buf_put_char(text, ';');
    labourtool_put_date(text, shift->night);
    core_buf_put_char(text, ';');
    labourtool_put_clock(text, shift->start_utc);
    core_buf_put_char(text, ';');
    labourtool_put_clock(text, shift->end_utc);
    labourtool_put(text, (shift->flags & SHIFTS_ROW_TIMES_FIXED) != 0 ? ";yes;" : ";planned;");
    labourtool_put_minutes(text, &minutes);
    labourtool_page_end(&part->page);
}

static void person_rows(labourtool_export_t *part, uint32_t person) {
    const labourtool_run_t *run = part->run;
    int64_t from_utc = labourtool_night_start(part->range.from_day - 1);
    int64_t to_utc = labourtool_night_start(part->range.to_day + 2);
    labourtool_shift_t shifts[2];
    int current = 0;
    bool more = labourtool_next_shift(run, person, NULL, from_utc, to_utc, &shifts[0]);
    while (more) {
        const labourtool_shift_t *shift = &shifts[current];
        if (shift->night >= part->range.from_day && shift->night <= part->range.to_day &&
            contracts_declared(run->contracts, person, shift->night)) {
            put_shift_row(part, shift);
        }
        more = labourtool_next_shift(run, person, shift, from_utc, to_utc, &shifts[1 - current]);
        current = 1 - current;
    }
}

void labourtool_export_hours(labourtool_export_t *part) {
    uint32_t person;
    labourtool_put_line(part->page.text, "person;contract;date;start;end;confirmed;worked;night;converted");
    labourtool_page_start(&part->page, part->page.text, part->page.offset);
    person = labourtool_next_person(part->run->shifts, 0);
    while (person != 0) {
        person_rows(part, person);
        person = labourtool_next_person(part->run->shifts, person);
    }
}

static void put_rule_names(core_buf_t *text, const labourtool_run_t *run, uint32_t person, size_t count) {
    const contracts_finding_t *findings = run->ctx->findings;
    uint32_t seen = 0, rule;
    size_t index;
    bool any = false;
    for (index = 0; index < count; index++) {
        if (findings[index].person == person && findings[index].rule < LABOURTOOL_RULES) {
            seen |= 1u << findings[index].rule;
        }
    }
    for (rule = 1; rule < LABOURTOOL_RULES; rule++) {
        if (((seen >> rule) & 1u) == 0) continue;
        if (any) core_buf_put_char(text, ' ');
        labourtool_put(text, labourtool_rule_word((uint8_t)rule));
        any = true;
    }
}

static void put_period_row(labourtool_export_t *part, const contracts_contract_t *contract, int32_t from_day,
                           int32_t to_day) {
    const labourtool_run_t *run = part->run;
    core_buf_t *text = part->page.text;
    contracts_minutes_t sums;
    int32_t norm = contracts_norm_minutes(contract, from_day, to_day);
    int32_t converted = labourtool_period_converted(run, contract, from_day, to_day, &sums);
    size_t found = labourtool_collect_findings(run, from_day, to_day);
    labourtool_page_begin(&part->page);
    labourtool_put_csv_name(text, run, contract->person);
    core_buf_put_char(text, ';');
    core_buf_put_u64(text, contract->contract);
    core_buf_put_char(text, ';');
    labourtool_put_date(text, from_day);
    core_buf_put_char(text, ';');
    labourtool_put_date(text, to_day);
    core_buf_put_char(text, ';');
    labourtool_put_hm(text, norm);
    core_buf_put_char(text, ';');
    labourtool_put_minutes(text, &sums);
    core_buf_put_char(text, ';');
    labourtool_put_hm(text, converted - norm);
    core_buf_put_char(text, ';');
    put_rule_names(text, run, contract->person, found);
    labourtool_page_end(&part->page);
}

static void contract_periods(labourtool_export_t *part, const contracts_contract_t *contract) {
    int32_t day = part->range.from_day, from_day = 0, to_day = 0;
    int32_t last = contract->end_day == 0 ? CONTRACTS_DAY_MAX : contract->end_day;
    if (day < contract->start_day) day = contract->start_day;
    if (day < contract->period_start_day) day = contract->period_start_day;
    while (day <= part->range.to_day && day <= last) {
        if (!contracts_period(contract, day, &from_day, &to_day) || to_day < day) return;
        put_period_row(part, contract, from_day, to_day);
        day = to_day + 1;
    }
}

static bool summarised_in(const contracts_contract_t *contract, const labourtool_range_t *range) {
    if (contract->kind != CONTRACTS_PART_TIME && contract->kind != CONTRACTS_FULL_TIME) return false;
    if (contract->reference_months == 0 || contract->start_day > range->to_day) return false;
    return contract->end_day == 0 || contract->end_day >= range->from_day;
}

static void put_periods_header(labourtool_page_t *page) {
    if (page->not_shown > 0) return;
    if (core_buf_len(page->text) + sizeof k_periods_header > page->limit) return;
    labourtool_put_line(page->text, k_periods_header);
}

void labourtool_export_periods(labourtool_export_t *part) {
    const contracts_slice_t *slice = part->run->contracts;
    uint32_t person = labourtool_next_declared(part->run, 0, &part->range), index;
    put_periods_header(&part->page);
    while (person != 0) {
        for (index = 0; index < slice->n_contracts && index < CONTRACTS_CAP; index++) {
            const contracts_contract_t *contract = &slice->contracts[index];
            if (contract->person == person && summarised_in(contract, &part->range)) {
                contract_periods(part, contract);
            }
        }
        person = labourtool_next_declared(part->run, person, &part->range);
    }
}
