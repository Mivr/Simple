#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/contracts/src/contracts_internal.h"

enum { PERIODS_MAX = 1300 };

typedef struct {
    int32_t first_day;
    int32_t last_day;
    int32_t norm_from_day;
    int32_t norm_to_day;
} period_t;

static bool counts_for(const contracts_walk_t *walk, const contracts_contract_t *contract, const period_t *period,
                       const contracts_item_t *item) {
    if (item->night < period->first_day || item->night > period->last_day) return false;
    return contracts_of(walk->slice, item->person, item->night) == contract;
}

static int32_t period_converted(const contracts_walk_t *walk, const contracts_contract_t *contract,
                                const period_t *period) {
    int64_t from_utc = eutime_night_start_utc(period->first_day - 1, CLUB_UTC_OFFSET_S);
    int64_t to_utc = eutime_night_start_utc(period->last_day + 2, CLUB_UTC_OFFSET_S);
    contracts_item_t items[2];
    contracts_minutes_t minutes;
    int32_t converted = 0;
    int current = 0;
    bool more = contracts_next_shift(&walk->source, contract->person, NULL, from_utc, to_utc, &items[0]);
    while (more) {
        const contracts_item_t *item = &items[current];
        if (counts_for(walk, contract, period, item) && contracts_item_minutes(walk->slice, item, &minutes)) {
            converted += minutes.converted;
        }
        more = contracts_next_shift(&walk->source, contract->person, item, from_utc, to_utc, &items[1 - current]);
        current = 1 - current;
    }
    return converted;
}

static void judge_period(const contracts_walk_t *walk, const contracts_contract_t *contract, const period_t *period) {
    int32_t converted = period_converted(walk, contract, period);
    int32_t norm = contracts_norm_minutes(contract, period->norm_from_day, period->norm_to_day);
    contracts_finding_t finding;
    if (converted == norm) return;
    memset(&finding, 0, sizeof finding);
    finding.night = period->last_day;
    finding.person = contract->person;
    finding.rule = converted > norm ? CONTRACTS_RULE_ABOVE_NORM : CONTRACTS_RULE_BELOW_NORM;
    finding.value = converted - norm;
    contracts_report(walk, &finding);
}

static bool period_of(const contracts_contract_t *contract, int32_t day, period_t *out) {
    if (!contracts_period(contract, day, &out->norm_from_day, &out->norm_to_day)) return false;
    out->first_day = out->norm_from_day > contract->start_day ? out->norm_from_day : contract->start_day;
    out->last_day = out->norm_to_day < contracts_last_day(contract) ? out->norm_to_day : contracts_last_day(contract);
    return true;
}

static void contract_periods(const contracts_walk_t *walk, const contracts_contract_t *contract) {
    int32_t day = walk->from_day - CONTRACTS_PERIOD_LOOKBACK_DAYS;
    period_t period;
    int round;
    if (day < contract->period_start_day) day = contract->period_start_day;
    if (day < contract->start_day) day = contract->start_day;
    for (round = 0; round < PERIODS_MAX && contracts_summarised_on(contract, day); round++) {
        if (!period_of(contract, day, &period) || period.norm_from_day > walk->to_day) return;
        if (period.first_day > contracts_last_day(contract)) return;
        if (period.first_day <= period.last_day && period.last_day >= walk->from_day &&
            period.last_day <= walk->to_day) {
            judge_period(walk, contract, &period);
        }
        day = period.norm_to_day + 1;
    }
}

void contracts_walk_periods(const contracts_walk_t *walk) {
    uint32_t used = contracts_used(walk->slice), index;
    for (index = 0; index < used; index++) {
        const contracts_contract_t *contract = &walk->slice->contracts[index];
        if (contracts_employed_kind(contract->kind) && contract->reference_months > 0) {
            contract_periods(walk, contract);
        }
    }
}
