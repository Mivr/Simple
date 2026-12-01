#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/contracts/src/contracts_internal.h"

typedef struct {
    const contracts_walk_t *walk;
    bool has_previous;
    int64_t previous_end_utc;
} shift_pass_t;

bool contracts_blocking(uint8_t rule) {
    return (rule >= CONTRACTS_RULE_SHIFT_TOO_LONG && rule <= CONTRACTS_RULE_ABOVE_NORM) ||
           (rule >= CONTRACTS_RULE_OUTSIDE_CONTRACT && rule <= CONTRACTS_RULE_NOT_REGISTERED);
}

void contracts_finding_of(const contracts_item_t *item, uint8_t rule, int32_t value, contracts_finding_t *out) {
    memset(out, 0, sizeof *out);
    out->night = item->night;
    out->person = item->person;
    out->rule = rule;
    out->value = value;
    out->event_first = item->event_first;
    out->position = item->position;
    out->slot = item->slot;
}

void contracts_report(const contracts_walk_t *walk, const contracts_finding_t *finding) {
    if (finding->night < walk->from_day || finding->night > walk->to_day) return;
    if (walk->blocking_only && !contracts_blocking(finding->rule)) return;
    walk->visit(walk->context, finding);
}

static void report_rule(const contracts_walk_t *walk, const contracts_item_t *item, uint8_t rule, int32_t value) {
    contracts_finding_t finding;
    contracts_finding_of(item, rule, value, &finding);
    contracts_report(walk, &finding);
}

static void employed_findings(const shift_pass_t *pass, const contracts_contract_t *contract,
                              const contracts_item_t *item, const contracts_minutes_t *minutes) {
    int32_t longest = contracts_summarised_on(contract, item->night) ? CONTRACTS_SUMMARISED_SHIFT_MAX
                                                                     : (int32_t)contract->daily_minutes;
    int64_t rest_s = item->start_utc - pass->previous_end_utc;
    if (minutes->worked > longest) report_rule(pass->walk, item, CONTRACTS_RULE_SHIFT_TOO_LONG, minutes->worked);
    if (pass->has_previous && rest_s < (int64_t)CONTRACTS_REST_MINUTES * CONTRACTS_MINUTE_S) {
        report_rule(pass->walk, item, CONTRACTS_RULE_REST_SHORT, (int32_t)(rest_s / CONTRACTS_MINUTE_S));
    }
    if (minutes->night > 0 && contract->medical_day == 0) {
        report_rule(pass->walk, item, CONTRACTS_RULE_NO_MEDICAL, minutes->night);
    }
    if (contract->register_day == 0 || item->night < contract->register_day) {
        report_rule(pass->walk, item, CONTRACTS_RULE_NOT_REGISTERED, minutes->worked);
    }
}

static void undeclared_findings(const contracts_walk_t *walk, const contracts_contract_t *contract,
                                const contracts_item_t *item, int32_t worked) {
    if (contract != NULL) {
        report_rule(walk, item, CONTRACTS_RULE_CIVIL_ON_SHIFT, worked);
    } else if (contracts_ever_declared(walk->slice, item->person)) {
        report_rule(walk, item, CONTRACTS_RULE_OUTSIDE_CONTRACT, worked);
    } else {
        report_rule(walk, item, CONTRACTS_RULE_NOT_DECLARED, worked);
    }
}

static void raw_minutes(const contracts_item_t *item, contracts_minutes_t *out) {
    int64_t length = (item->end_utc - item->start_utc) / CONTRACTS_MINUTE_S;
    memset(out, 0, sizeof *out);
    out->worked = length > INT32_MAX ? INT32_MAX : (int32_t)length;
    out->converted = out->worked;
}

static void shift_findings(const shift_pass_t *pass, const contracts_item_t *item) {
    const contracts_contract_t *contract = contracts_of(pass->walk->slice, item->person, item->night);
    contracts_minutes_t minutes;
    if (!contracts_item_minutes(pass->walk->slice, item, &minutes)) raw_minutes(item, &minutes);
    if (contract != NULL && contracts_employed_kind(contract->kind)) {
        employed_findings(pass, contract, item, &minutes);
    } else if (contract == NULL || contract->kind == CONTRACTS_CIVIL) {
        undeclared_findings(pass->walk, contract, item, minutes.worked);
    }
    if ((item->flags & SHIFTS_ROW_TIMES_FIXED) == 0) {
        report_rule(pass->walk, item, CONTRACTS_RULE_TIMES_NOT_CONFIRMED, minutes.worked);
    }
}

void contracts_walk_shifts(const contracts_walk_t *walk, uint32_t person) {
    int64_t from_utc = eutime_night_start_utc(walk->from_day - CONTRACTS_LOOKBACK_DAYS, CLUB_UTC_OFFSET_S);
    int64_t to_utc = eutime_night_start_utc(walk->to_day + 2, CLUB_UTC_OFFSET_S);
    shift_pass_t pass = {walk, false, 0};
    contracts_item_t items[2];
    int current = 0;
    bool more = contracts_next_shift(&walk->source, person, NULL, from_utc, to_utc, &items[0]);
    while (more) {
        const contracts_item_t *item = &items[current];
        if (item->night >= walk->from_day && item->night <= walk->to_day) shift_findings(&pass, item);
        if (!pass.has_previous || item->end_utc > pass.previous_end_utc) pass.previous_end_utc = item->end_utc;
        pass.has_previous = true;
        more = contracts_next_shift(&walk->source, person, item, from_utc, to_utc, &items[1 - current]);
        current = 1 - current;
    }
}
