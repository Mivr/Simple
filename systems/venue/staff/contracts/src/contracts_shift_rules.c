#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/src/contracts_glue.h"

typedef struct shift_pass {
    const contracts_walk *walk;
    bool has_previous;
    int64_t previous_end_utc;
} shift_pass;

bool contracts_blocking(uint8_t rule) {
    return (rule >= CONTRACTS_RULE_SHIFT_TOO_LONG && rule <= CONTRACTS_RULE_ABOVE_NORM) ||
           (rule >= CONTRACTS_RULE_OUTSIDE_CONTRACT && rule <= CONTRACTS_RULE_NOT_REGISTERED);
}

void contracts_finding_of(const contracts_item *item, uint8_t rule, int32_t value, contracts_finding *result) {
    memset(result, 0, sizeof *result);
    result->night = item->night;
    result->person = item->person;
    result->rule = rule;
    result->value = value;
    result->event_first = item->event_first;
    result->position = item->position;
    result->slot = item->slot;
}

void contracts_report(const contracts_walk *walk, const contracts_finding *finding) {
    if (finding->night < walk->range.from_day || finding->night > walk->range.to_day) return;
    if (walk->blocking_only && !contracts_blocking(finding->rule)) return;
    walk->visit(walk->context, finding);
}

static void report_rule(const contracts_walk *walk, const contracts_item *item, uint8_t rule, int32_t value) {
    contracts_finding finding;
    contracts_finding_of(item, rule, value, &finding);
    contracts_report(walk, &finding);
}

static void employed_findings(const shift_pass *pass, const staff_contract *contract, const contracts_item *item,
                              const contracts_minutes *minutes) {
    int32_t longest = contracts_summarised_on(contract, item->night) ? CONTRACTS_SUMMARISED_SHIFT_MAX
                                                                     : (int32_t)contract->daily_minutes;
    int64_t rest_s = contracts_gap_s(item->start_utc, pass->previous_end_utc);
    if (minutes->worked > longest) report_rule(pass->walk, item, CONTRACTS_RULE_SHIFT_TOO_LONG, minutes->worked);
    if (pass->has_previous && rest_s < (int64_t)CONTRACTS_REST_MINUTES * CONTRACTS_MINUTE_S) {
        int64_t rest_minutes = rest_s / CONTRACTS_MINUTE_S;
        int32_t shown = rest_minutes < INT32_MIN ? INT32_MIN : (int32_t)rest_minutes;
        report_rule(pass->walk, item, CONTRACTS_RULE_REST_SHORT, shown);
    }
    if (minutes->night > 0 && contract->medical_day == 0) {
        report_rule(pass->walk, item, CONTRACTS_RULE_NO_MEDICAL, minutes->night);
    }
    if (contract->register_day == 0 || item->night < contract->register_day) {
        report_rule(pass->walk, item, CONTRACTS_RULE_NOT_REGISTERED, minutes->worked);
    }
}

static void undeclared_findings(const contracts_walk *walk, const staff_contract *contract,
                                const contracts_item *item, int32_t worked) {
    if (contract != NULL) {
        report_rule(walk, item, CONTRACTS_RULE_CIVIL_ON_SHIFT, worked);
    } else if (contracts_ever_declared(walk->world->book, item->person)) {
        report_rule(walk, item, CONTRACTS_RULE_OUTSIDE_CONTRACT, worked);
    } else {
        report_rule(walk, item, CONTRACTS_RULE_NOT_DECLARED, worked);
    }
}

static void raw_minutes(const contracts_item *item, contracts_minutes *result) {
    int64_t length = contracts_gap_s(item->end_utc, item->start_utc) / CONTRACTS_MINUTE_S;
    memset(result, 0, sizeof *result);
    result->worked = length > INT32_MAX ? INT32_MAX : (length < INT32_MIN ? INT32_MIN : (int32_t)length);
    result->converted = result->worked;
}

static void shift_findings(const shift_pass *pass, const contracts_item *item) {
    const contracts_book *book = pass->walk->world->book;
    const staff_contract *contract = contracts_of(book, item->person, item->night);
    contracts_minutes minutes;
    if (!contracts_item_minutes(book, item, &minutes)) raw_minutes(item, &minutes);
    if (contract != NULL && contracts_employed_kind(contract->kind)) {
        employed_findings(pass, contract, item, &minutes);
    } else if (contract == NULL || contract->kind == STAFF_KIND_CIVIL) {
        undeclared_findings(pass->walk, contract, item, minutes.worked);
    }
    if ((item->flags & STAFF_ROW_TIMES_FIXED) == 0) {
        report_rule(pass->walk, item, CONTRACTS_RULE_TIMES_NOT_CONFIRMED, minutes.worked);
    }
}

void contracts_walk_shifts(const contracts_walk *walk, uint32_t person) {
    contracts_pick pick = {.world = walk->world, .person = person,
                           .from_utc = eutime_night_start_utc(walk->range.from_day - CONTRACTS_LOOKBACK_DAYS,
                                                              CONTRACTS_UTC_OFFSET_S),
                           .to_utc = eutime_night_start_utc(walk->range.to_day + 2, CONTRACTS_UTC_OFFSET_S)};
    shift_pass pass = {walk, false, 0};
    contracts_item items[2];
    int current = 0;
    bool more = contracts_next_shift(&pick, NULL, &items[0]);
    while (more) {
        const contracts_item *item = &items[current];
        if (item->night >= walk->range.from_day && item->night <= walk->range.to_day) shift_findings(&pass, item);
        if (!pass.has_previous || item->end_utc > pass.previous_end_utc) pass.previous_end_utc = item->end_utc;
        pass.has_previous = true;
        more = contracts_next_shift(&pick, item, &items[1 - current]);
        current = 1 - current;
    }
}
