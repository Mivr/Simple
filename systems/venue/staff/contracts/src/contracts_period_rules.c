#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/src/contracts_glue.h"

enum { PERIODS_MAX = 1300 };

typedef struct period_span {
    int32_t first_day;
    int32_t last_day;
    contracts_range norm;
} period_span;

static bool counts_for(const contracts_walk *walk, const staff_contract *contract, const period_span *period,
                       const contracts_item *item) {
    if (item->night < period->first_day || item->night > period->last_day) return false;
    return contracts_of(walk->world->book, item->person, item->night) == contract;
}

static int32_t period_converted(const contracts_walk *walk, const staff_contract *contract,
                                const period_span *period) {
    contracts_pick pick = {.world = walk->world, .person = contract->person,
                           .from_utc = eutime_night_start_utc(period->first_day - 1, CONTRACTS_UTC_OFFSET_S),
                           .to_utc = eutime_night_start_utc(period->last_day + 2, CONTRACTS_UTC_OFFSET_S)};
    contracts_item items[2];
    contracts_minutes minutes;
    int32_t converted = 0;
    int current = 0;
    bool more = contracts_next_shift(&pick, NULL, &items[0]);
    while (more) {
        const contracts_item *item = &items[current];
        if (counts_for(walk, contract, period, item) && contracts_item_minutes(walk->world->book, item, &minutes)) {
            converted += minutes.converted;
        }
        more = contracts_next_shift(&pick, item, &items[1 - current]);
        current = 1 - current;
    }
    return converted;
}

static void judge_period(const contracts_walk *walk, const staff_contract *contract, const period_span *period) {
    int32_t converted = period_converted(walk, contract, period);
    int32_t norm = contracts_norm_minutes(contract, period->norm.from_day, period->norm.to_day);
    contracts_finding finding;
    if (converted == norm) return;
    memset(&finding, 0, sizeof finding);
    finding.night = period->last_day;
    finding.person = contract->person;
    finding.rule = converted > norm ? CONTRACTS_RULE_ABOVE_NORM : CONTRACTS_RULE_BELOW_NORM;
    finding.value = converted - norm;
    contracts_report(walk, &finding);
}

static bool period_of(const staff_contract *contract, int32_t day, period_span *result) {
    if (!contracts_period(contract, day, &result->norm)) return false;
    result->first_day = result->norm.from_day > contract->start_day ? result->norm.from_day : contract->start_day;
    result->last_day = result->norm.to_day < contracts_last_day(contract) ? result->norm.to_day : contracts_last_day(contract);
    return true;
}

static bool period_in_range(const contracts_walk *walk, const period_span *period) {
    return period->first_day <= period->last_day && period->last_day >= walk->range.from_day &&
           period->last_day <= walk->range.to_day;
}

static void contract_periods(const contracts_walk *walk, const staff_contract *contract) {
    int32_t day = walk->range.from_day - CONTRACTS_PERIOD_LOOKBACK_DAYS;
    period_span period;
    if (day < contract->period_start_day) day = contract->period_start_day;
    if (day < contract->start_day) day = contract->start_day;
    for (int round = 0; round < PERIODS_MAX && contracts_summarised_on(contract, day); round++) {
        if (!period_of(contract, day, &period) || period.norm.from_day > walk->range.to_day) return;
        if (period.first_day > contracts_last_day(contract)) return;
        if (period_in_range(walk, &period)) judge_period(walk, contract, &period);
        day = period.norm.to_day + 1;
    }
}

void contracts_walk_periods(const contracts_walk *walk) {
    const contracts_book *book = walk->world->book;
    uint32_t used = contracts_used(book);
    for (uint32_t index = 0; index < used; index++) {
        const staff_contract *contract = &book->contract[index];
        if (contracts_employed_kind(contract->kind) && contract->reference_months > 0) {
            contract_periods(walk, contract);
        }
    }
}
