#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/src/contracts_glue.h"

typedef struct night_scope {
    const contracts_world *world;
    int32_t night;
    int64_t from_utc;
    int64_t to_utc;
} night_scope;

static uint32_t hours_covered(const contracts_item *item, int64_t night_start_utc) {
    uint32_t mask = 0;
    for (uint32_t hour = 0; hour < CONTRACTS_HOURS; hour++) {
        int64_t from_utc = night_start_utc + (int64_t)hour * CONTRACTS_HOUR_S;
        int64_t low = item->start_utc > from_utc ? item->start_utc : from_utc;
        int64_t high = item->end_utc < from_utc + CONTRACTS_HOUR_S ? item->end_utc : from_utc + CONTRACTS_HOUR_S;
        if (high - low >= CONTRACTS_HALF_HOUR_S) mask |= 1u << hour;
    }
    return mask;
}

static void add_counts(contracts_staffing *result, const uint32_t *masks, bool declared) {
    for (uint32_t reg = 0; reg < CONTRACTS_REGISTERS; reg++) {
        for (uint32_t hour = 0; hour < CONTRACTS_HOURS; hour++) {
            uint8_t *count = declared ? &result->declared[reg][hour] : &result->not_declared[reg][hour];
            if ((masks[reg] & (1u << hour)) != 0 && *count < UINT8_MAX) (*count)++;
        }
    }
}

typedef struct staffing_run {
    const night_scope *night;
    bool declared;
    uint32_t masks[CONTRACTS_REGISTERS];
    contracts_staffing *result;
} staffing_run;

static void take_shift(staffing_run *run, const contracts_item *item) {
    const contracts_book *book = run->night->world->book;
    uint8_t role = contracts_role_of(book, item->position);
    contracts_minutes minutes;
    if (role == STAFF_ROLE_NONE || item->end_utc <= run->night->from_utc) return;
    run->masks[role - 1u] |= hours_covered(item, run->night->from_utc);
    if (!run->declared || item->night != run->night->night) return;
    if (contracts_item_minutes(book, item, &minutes)) {
        run->result->declared_minutes[role - 1u] += (uint32_t)minutes.worked;
    }
}

static void person_staffing(const night_scope *night, uint32_t person, contracts_staffing *result) {
    contracts_pick pick = {.world = night->world, .person = person,
                           .from_utc = night->from_utc - CONTRACTS_DAY_S, .to_utc = night->to_utc};
    staffing_run run = {.night = night, .result = result};
    contracts_item items[2];
    int current = 0;
    bool more = contracts_next_shift(&pick, NULL, &items[0]);
    run.declared = contracts_declared(night->world->book, person, night->night);
    while (more) {
        take_shift(&run, &items[current]);
        more = contracts_next_shift(&pick, &items[current], &items[1 - current]);
        current = 1 - current;
    }
    add_counts(result, run.masks, run.declared);
}

void contracts_staff_night(const contracts_world *world, int32_t night, contracts_staffing *result) {
    night_scope scope = {.world = world, .night = night};
    const shifts_roster *roster = world->reader->roster;
    uint32_t person = contracts_next_person(roster, 0);
    memset(result, 0, sizeof *result);
    scope.from_utc = eutime_night_start_utc(night, CONTRACTS_UTC_OFFSET_S);
    scope.to_utc = eutime_night_start_utc(night + 1, CONTRACTS_UTC_OFFSET_S);
    while (person != 0) {
        person_staffing(&scope, person, result);
        person = contracts_next_person(roster, person);
    }
}

static uint32_t lane_of(uint8_t reg) {
    return reg == CONTRACTS_COVER_BAR ? VENUE_MONEY_LANE_BAR : VENUE_MONEY_LANE_DOOR;
}

static void judge_turnover(uint32_t minutes, int64_t turnover_cents, uint8_t first_hour, contracts_verdict *result) {
    if (minutes == 0) {
        result->per_staff_hour_cents = -1;
        result->fail_hour[CONTRACTS_COVER_TURNOVER] = first_hour;
        return;
    }
    result->per_staff_hour_cents = turnover_cents * CONTRACTS_MINUTE_S / (int64_t)minutes;
    if (result->per_staff_hour_cents > CONTRACTS_TURNOVER_PER_HOUR_CENTS) {
        result->fail_hour[CONTRACTS_COVER_TURNOVER] = first_hour;
    }
}

static void judge_hour(const venue_money_hour *hour, uint8_t declared, uint8_t index, contracts_verdict *result) {
    uint32_t needed = ((uint32_t)hour->receipts + CONTRACTS_LOAD_RECEIPTS_PER_HOUR - 1u) /
                      CONTRACTS_LOAD_RECEIPTS_PER_HOUR;
    if (declared < 1 && result->fail_hour[CONTRACTS_COVER_PRESENCE] == CONTRACTS_NO_HOUR) {
        result->fail_hour[CONTRACTS_COVER_PRESENCE] = index;
    }
    if (declared < needed && result->fail_hour[CONTRACTS_COVER_LOAD] == CONTRACTS_NO_HOUR) {
        result->fail_hour[CONTRACTS_COVER_LOAD] = index;
    }
}

void contracts_judge(const contracts_staffing *staffing, const venue_money_night *figures, uint8_t reg,
                     contracts_verdict *result) {
    uint8_t first_hour = CONTRACTS_NO_HOUR;
    int64_t turnover_cents = 0;
    memset(result, 0, sizeof *result);
    memset(result->fail_hour, CONTRACTS_NO_HOUR, sizeof result->fail_hour);
    if (figures == NULL || reg >= CONTRACTS_REGISTERS) return;
    for (uint8_t hour = 0; hour < CONTRACTS_HOURS; hour++) {
        const venue_money_hour *bucket = &figures->hours[lane_of(reg)][hour];
        turnover_cents += bucket->cents;
        if (bucket->receipts == 0) continue;
        if (first_hour == CONTRACTS_NO_HOUR) first_hour = hour;
        judge_hour(bucket, staffing->declared[reg][hour], hour, result);
    }
    if (reg == CONTRACTS_COVER_BAR && first_hour != CONTRACTS_NO_HOUR) {
        judge_turnover(staffing->declared_minutes[reg], turnover_cents, first_hour, result);
    }
}

bool contracts_verdict_fails(const contracts_verdict *verdict) {
    for (uint32_t rule = 0; rule < CONTRACTS_COVER_RULES; rule++) {
        if (verdict->fail_hour[rule] != CONTRACTS_NO_HOUR) return true;
    }
    return false;
}
