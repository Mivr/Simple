#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_report/src/view_report_glue.h"

static bool shown_now(const view_report_subject *subject, const contracts_finding *finding) {
    if (finding->rule == CONTRACTS_RULE_TIMES_NOT_CONFIRMED) return finding->night < subject->tonight;
    if (finding->rule == CONTRACTS_RULE_ABOVE_NORM || finding->rule == CONTRACTS_RULE_BELOW_NORM) {
        return finding->night < subject->today;
    }
    return true;
}

static size_t collect(const view_report_subject *subject, const view_report_range *range) {
    contracts_finding *findings = subject->scratch->finding;
    contracts_range window = {.from_day = range->from_day, .to_day = range->to_day};
    contracts_found found = {.items = findings, .cap = VIEW_REPORT_FINDINGS_CAP};
    size_t written = contracts_findings(&subject->world, &window, &found);
    size_t kept = 0;
    for (size_t index = 0; index < written && index < VIEW_REPORT_FINDINGS_CAP; index++) {
        if (shown_now(subject, &findings[index])) findings[kept++] = findings[index];
    }
    return kept;
}

size_t view_report_collect_findings(const view_report_subject *subject, const view_report_range *range) {
    view_report_scratch *scratch = subject->scratch;
    if (scratch->findings_ready == 0) {
        scratch->findings_kept = (uint32_t)collect(subject, range);
        scratch->findings_ready = 1;
    }
    return scratch->findings_kept;
}

static bool month_rule(uint8_t rule) {
    return rule == CONTRACTS_RULE_NOT_APPROVED || rule == CONTRACTS_RULE_APPROVED_LATE ||
           rule == CONTRACTS_RULE_CHANGED_SINCE_APPROVAL;
}

static bool period_rule(uint8_t rule) {
    return rule == CONTRACTS_RULE_ABOVE_NORM || rule == CONTRACTS_RULE_BELOW_NORM;
}

static contracts_range period_bounds(const view_report_subject *subject, const contracts_finding *finding) {
    const staff_contract *contract = contracts_of(subject->book, finding->person, finding->night);
    contracts_range period = {.from_day = finding->night, .to_day = finding->night};
    contracts_range found = {0, 0};
    if (contract != NULL && contracts_period(contract, finding->night, &found)) return found;
    return period;
}

static void put_when(rows *builder, const view_report_subject *subject, const contracts_finding *finding) {
    contracts_range period;
    if (month_rule(finding->rule)) {
        words_put_month(builder, VIEW_REPORT_KEY_DAY, finding->night);
    } else if (period_rule(finding->rule)) {
        period = period_bounds(subject, finding);
        rows_literal(builder, "period ");
        words_put_date(builder, VIEW_REPORT_KEY_DAY, period.from_day);
        rows_literal(builder, " to ");
        words_put_date(builder, VIEW_REPORT_KEY_DAY, period.to_day);
    } else {
        view_report_put_wkd(builder, finding->night);
        rows_literal(builder, " ");
        words_put_date(builder, VIEW_REPORT_KEY_DAY, finding->night);
    }
    rows_literal(builder, " (rule ");
    rows_unsigned(builder, VIEW_REPORT_KEY_NUMBER, finding->rule);
    rows_literal(builder, ")");
}

static void put_finding(rows *builder, const view_report_subject *subject, const contracts_finding *finding) {
    rows_literal(builder, view_report_rule_word(finding->rule));
    rows_literal(builder, " ");
    put_when(builder, subject, finding);
}

static bool belongs(const contracts_finding *finding, uint32_t person, bool with_months) {
    if (finding->person == person) return true;
    return with_months && finding->person == 0 && month_rule(finding->rule);
}

void view_report_report_findings(view_report_run *run, uint32_t person, bool with_months) {
    const contracts_finding *findings = run->subject->scratch->finding;
    bool any = false;
    view_report_page_begin(run);
    rows_literal(run->builder, "Findings: ");
    for (size_t index = 0; index < run->n_findings; index++) {
        if (!belongs(&findings[index], person, with_months)) continue;
        if (any) rows_literal(run->builder, ", ");
        put_finding(run->builder, run->subject, &findings[index]);
        any = true;
    }
    rows_literal(run->builder, any ? "." : "none.");
    view_report_page_end(run);
}

typedef struct undeclared_walk {
    const view_report_subject *subject;
    const view_report_range *range;
    view_report_undeclared *totals;
} undeclared_walk;

static void take_undeclared(void *context, const view_report_item *shift) {
    undeclared_walk *walk = context;
    contracts_minutes minutes;
    if (shift->night < walk->range->from_day || shift->night > walk->range->to_day) return;
    if (contracts_declared(walk->subject->book, shift->person, shift->night)) return;
    if (walk->totals->shifts == 0 || shift->night < walk->totals->first_night) walk->totals->first_night = shift->night;
    walk->totals->shifts++;
    if (view_report_shift_minutes(walk->subject, shift, &minutes)) {
        walk->totals->worked = minutes.worked > INT32_MAX - walk->totals->worked ? INT32_MAX : walk->totals->worked + minutes.worked;
    }
}

static void count_undeclared(const view_report_run *run, uint32_t person, view_report_undeclared *totals) {
    undeclared_walk walk = {.subject = run->subject, .range = &run->range, .totals = totals};
    view_report_scan scan = {.subject = run->subject, .person = person, .visit = take_undeclared, .context = &walk, .buffer = 1};
    scan.window.from_utc = view_report_night_start(run->range.from_day - 1);
    scan.window.to_utc = view_report_night_start(run->range.to_day + 2);
    totals->shifts = 0;
    totals->worked = 0;
    totals->first_night = 0;
    view_report_each_shift(&scan);
}

static uint32_t next_undeclared(const view_report_run *run, uint32_t after, view_report_undeclared *found) {
    uint32_t person = view_report_next_person(run->subject, after);
    while (person != 0) {
        if (run->person == 0 || run->person == person) {
            count_undeclared(run, person, found);
            if (found->shifts > 0) return person;
        }
        person = view_report_next_person(run->subject, person);
    }
    return 0;
}

static void put_undeclared(view_report_run *run, uint32_t person, const view_report_undeclared *found) {
    view_report_page_begin(run);
    rows_literal(run->builder, "  ");
    view_report_put_person(run->builder, run->subject, person);
    rows_literal(run->builder, ": ");
    words_put_count(run->builder, VIEW_REPORT_KEY_COUNT, found->shifts, &(words_noun){"shift, ", "shifts, "});
    words_put_hours_minutes(run->builder, VIEW_REPORT_KEY_HOURS, found->worked);
    rows_literal(run->builder, "; first ");
    words_put_date(run->builder, VIEW_REPORT_KEY_DAY, found->first_night);
    view_report_page_end(run);
}

void view_report_report_undeclared(view_report_run *run) {
    view_report_undeclared found;
    uint32_t person = next_undeclared(run, 0, &found);
    view_report_page_begin(run);
    rows_literal(run->builder, "Not declared in ");
    view_report_put_range(run->builder, &run->range);
    rows_literal(run->builder, " (shifts by people without a labour contract):");
    rows_literal(run->builder, person == 0 ? " none." : "");
    view_report_page_end(run);
    while (person != 0) {
        put_undeclared(run, person, &found);
        person = next_undeclared(run, person, &found);
    }
}
