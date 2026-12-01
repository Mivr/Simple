#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/labourtool/src/labourtool_report.h"

static bool shown_now(const labourtool_run_t *run, const contracts_finding_t *finding) {
    if (finding->rule == CONTRACTS_RULE_TIMES_NOT_CONFIRMED) return finding->night < run->tonight;
    if (finding->rule == CONTRACTS_RULE_ABOVE_NORM || finding->rule == CONTRACTS_RULE_BELOW_NORM) {
        return finding->night < run->today;
    }
    return true;
}

size_t labourtool_collect_findings(const labourtool_run_t *run, int32_t from_day, int32_t to_day) {
    contracts_finding_t *findings = run->ctx->findings;
    size_t matched = 0, kept = 0, index;
    size_t written = contracts_findings(run->contracts, run->shifts, run->cal, run->people, from_day, to_day,
                                        findings, LABOURTOOL_FINDINGS_MAX, &matched);
    for (index = 0; index < written; index++) {
        if (shown_now(run, &findings[index])) findings[kept++] = findings[index];
    }
    return kept;
}

static bool month_rule(uint8_t rule) {
    return rule == CONTRACTS_RULE_NOT_APPROVED || rule == CONTRACTS_RULE_APPROVED_LATE ||
           rule == CONTRACTS_RULE_CHANGED_SINCE_APPROVAL;
}

static bool period_rule(uint8_t rule) {
    return rule == CONTRACTS_RULE_ABOVE_NORM || rule == CONTRACTS_RULE_BELOW_NORM;
}

static void period_bounds(const labourtool_run_t *run, const contracts_finding_t *finding, int32_t *from_day,
                          int32_t *to_day) {
    const contracts_contract_t *contract = contracts_of(run->contracts, finding->person, finding->night);
    if (contract != NULL && contracts_period(contract, finding->night, from_day, to_day)) return;
    *from_day = finding->night;
    *to_day = finding->night;
}

void labourtool_put_finding_when(core_buf_t *text, const labourtool_run_t *run, const contracts_finding_t *finding) {
    int32_t from_day = 0, to_day = 0;
    if (month_rule(finding->rule)) {
        labourtool_put_month(text, finding->night);
    } else if (period_rule(finding->rule)) {
        period_bounds(run, finding, &from_day, &to_day);
        labourtool_put(text, "period ");
        labourtool_put_date(text, from_day);
        labourtool_put(text, " to ");
        labourtool_put_date(text, to_day);
    } else {
        labourtool_put_wkd(text, finding->night);
        core_buf_put_char(text, ' ');
        labourtool_put_date(text, finding->night);
    }
    labourtool_put(text, " (rule ");
    core_buf_put_u64(text, finding->rule);
    core_buf_put_char(text, ')');
}

void labourtool_put_finding(core_buf_t *text, const labourtool_run_t *run, const contracts_finding_t *finding) {
    labourtool_put(text, labourtool_rule_word(finding->rule));
    core_buf_put_char(text, ' ');
    labourtool_put_finding_when(text, run, finding);
}

static bool belongs(const contracts_finding_t *finding, uint32_t person, bool with_months) {
    if (finding->person == person) return true;
    return with_months && finding->person == 0 && month_rule(finding->rule);
}

void labourtool_report_findings(labourtool_report_t *report, uint32_t person, bool with_months) {
    const contracts_finding_t *findings = report->run->ctx->findings;
    core_buf_t *text = report->page.text;
    size_t index;
    bool any = false;
    labourtool_page_begin(&report->page);
    labourtool_put(text, "Findings: ");
    for (index = 0; index < report->n_findings; index++) {
        if (!belongs(&findings[index], person, with_months)) continue;
        if (any) labourtool_put(text, ", ");
        labourtool_put_finding(text, report->run, &findings[index]);
        any = true;
    }
    labourtool_put(text, any ? "." : "none.");
    labourtool_page_end(&report->page);
}

typedef struct {
    uint32_t shifts;
    int32_t worked;
    int32_t first_night;
} undeclared_t;

static void count_undeclared(const labourtool_report_t *report, uint32_t person, undeclared_t *out) {
    const labourtool_run_t *run = report->run;
    int64_t from_utc = labourtool_night_start(report->range.from_day - 1);
    int64_t to_utc = labourtool_night_start(report->range.to_day + 2);
    labourtool_shift_t shifts[2];
    contracts_minutes_t minutes;
    int current = 0;
    bool more = labourtool_next_shift(run, person, NULL, from_utc, to_utc, &shifts[0]);
    out->shifts = 0;
    out->worked = 0;
    out->first_night = 0;
    while (more) {
        const labourtool_shift_t *shift = &shifts[current];
        if (shift->night >= report->range.from_day && shift->night <= report->range.to_day &&
            !contracts_declared(run->contracts, person, shift->night)) {
            if (out->shifts == 0 || shift->night < out->first_night) out->first_night = shift->night;
            out->shifts++;
            if (labourtool_shift_minutes(run, shift, &minutes)) out->worked += minutes.worked;
        }
        more = labourtool_next_shift(run, person, shift, from_utc, to_utc, &shifts[1 - current]);
        current = 1 - current;
    }
}

static uint32_t next_undeclared(const labourtool_report_t *report, uint32_t after, undeclared_t *found) {
    uint32_t person = labourtool_next_person(report->run->shifts, after);
    while (person != 0) {
        if (report->person == 0 || report->person == person) {
            count_undeclared(report, person, found);
            if (found->shifts > 0) return person;
        }
        person = labourtool_next_person(report->run->shifts, person);
    }
    return 0;
}

static void put_undeclared(labourtool_report_t *report, uint32_t person, const undeclared_t *found) {
    core_buf_t *text = report->page.text;
    labourtool_page_begin(&report->page);
    labourtool_put(text, "  ");
    labourtool_put_person(text, report->run, person);
    labourtool_put(text, ": ");
    labourtool_put_count(text, found->shifts, "shift, ", "shifts, ");
    labourtool_put_hm(text, found->worked);
    labourtool_put(text, "; first ");
    labourtool_put_date(text, found->first_night);
    labourtool_page_end(&report->page);
}

void labourtool_report_undeclared(labourtool_report_t *report) {
    core_buf_t *text = report->page.text;
    undeclared_t found;
    uint32_t person = next_undeclared(report, 0, &found);
    labourtool_page_begin(&report->page);
    labourtool_put(text, "Not declared in ");
    labourtool_put_range(text, &report->range);
    labourtool_put(text, " (shifts by people without a labour contract):");
    labourtool_put(text, person == 0 ? " none." : "");
    labourtool_page_end(&report->page);
    while (person != 0) {
        put_undeclared(report, person, &found);
        person = next_undeclared(report, person, &found);
    }
}
