#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_records/src/view_records_glue.h"

static bool view_records_month_rule(uint8_t rule) {
    return rule == CONTRACTS_RULE_NOT_APPROVED || rule == CONTRACTS_RULE_APPROVED_LATE ||
           rule == CONTRACTS_RULE_CHANGED_SINCE_APPROVAL;
}

static bool view_records_period_rule(uint8_t rule) {
    return rule == CONTRACTS_RULE_ABOVE_NORM || rule == CONTRACTS_RULE_BELOW_NORM;
}

static contracts_range view_records_period_of(const view_records_subject *subject, const contracts_finding *finding) {
    const staff_contract *contract = contracts_of(subject->book, finding->person, finding->night);
    contracts_range range = {finding->night, finding->night};
    contracts_range found;
    if (contract != NULL && contracts_period(contract, finding->night, &found)) return found;
    return range;
}

void view_records_put_finding_when(rows *builder, const view_records_subject *subject, const contracts_finding *finding) {
    if (view_records_month_rule(finding->rule)) {
        words_put_month(builder, VIEW_RECORDS_KEY_DAY, finding->night);
    } else if (view_records_period_rule(finding->rule)) {
        contracts_range range = view_records_period_of(subject, finding);
        rows_literal(builder, "period ");
        words_put_date(builder, VIEW_RECORDS_KEY_DAY, range.from_day);
        rows_literal(builder, " to ");
        words_put_date(builder, VIEW_RECORDS_KEY_DAY, range.to_day);
    } else {
        view_records_put_weekday(builder, finding->night);
        rows_literal(builder, " ");
        words_put_date(builder, VIEW_RECORDS_KEY_DAY, finding->night);
    }
    rows_literal(builder, " (rule ");
    rows_unsigned(builder, VIEW_RECORDS_KEY_NUMBER, finding->rule);
    rows_literal(builder, ")");
}

static uint32_t view_records_count_bits(uint32_t seen) {
    uint32_t total = 0;
    for (unsigned index = 0; index < VIEW_RECORDS_RULES; index++) total += (seen >> index) & 1u;
    return total;
}

size_t view_records_blocking(const view_records_subject *subject, int32_t month_day, uint32_t *rules_broken) {
    contracts_finding *findings = subject->scratch->findings;
    contracts_range range = {month_day, eutime_month_next(month_day) - 1};
    contracts_found found = {.items = findings, .cap = VIEW_RECORDS_FINDINGS_CAP};
    size_t written = contracts_findings(&subject->world, &range, &found);
    size_t kept = 0;
    uint32_t seen = 0;
    for (size_t index = 0; index < written; index++) {
        if (!contracts_blocking(findings[index].rule)) continue;
        seen |= 1u << findings[index].rule;
        findings[kept++] = findings[index];
    }
    *rules_broken = view_records_count_bits(seen);
    return kept;
}

static bool view_records_shown_now(const view_records_subject *subject, const contracts_finding *finding) {
    int32_t today = eutime_local_day(subject->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    int32_t tonight = eutime_night(subject->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    if (finding->rule == CONTRACTS_RULE_TIMES_NOT_CONFIRMED) return finding->night < tonight;
    if (view_records_period_rule(finding->rule)) return finding->night < today;
    return true;
}

size_t view_records_shown_findings(const view_records_subject *subject, const view_records_days *days) {
    contracts_finding *findings = subject->scratch->findings;
    contracts_range range = {days->from_day, days->to_day};
    contracts_found found = {.items = findings, .cap = VIEW_RECORDS_FINDINGS_CAP};
    size_t written = contracts_findings(&subject->world, &range, &found);
    size_t kept = 0;
    for (size_t index = 0; index < written; index++) {
        if (view_records_shown_now(subject, &findings[index])) findings[kept++] = findings[index];
    }
    return kept;
}
