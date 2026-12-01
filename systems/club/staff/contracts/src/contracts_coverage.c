#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/contracts/src/contracts_internal.h"

typedef struct {
    const contracts_slice_t *slice;
    const contracts_source_t *source;
    int32_t night;
    int64_t from_utc;
    int64_t to_utc;
} night_t;

static uint32_t hours_covered(const contracts_item_t *item, int64_t night_start_utc) {
    uint32_t mask = 0, hour;
    for (hour = 0; hour < CONTRACTS_HOURS; hour++) {
        int64_t from_utc = night_start_utc + (int64_t)hour * CONTRACTS_HOUR_S;
        int64_t low = item->start_utc > from_utc ? item->start_utc : from_utc;
        int64_t high = item->end_utc < from_utc + CONTRACTS_HOUR_S ? item->end_utc : from_utc + CONTRACTS_HOUR_S;
        if (high - low >= CONTRACTS_HALF_HOUR_S) mask |= 1u << hour;
    }
    return mask;
}

static void add_counts(contracts_staffing_t *out, const uint32_t *masks, bool declared) {
    uint32_t reg, hour;
    for (reg = 0; reg < CONTRACTS_REGISTERS; reg++) {
        for (hour = 0; hour < CONTRACTS_HOURS; hour++) {
            uint8_t *count = declared ? &out->declared[reg][hour] : &out->not_declared[reg][hour];
            if ((masks[reg] & (1u << hour)) != 0 && *count < UINT8_MAX) (*count)++;
        }
    }
}

static void take_shift(const night_t *night, const contracts_item_t *item, bool declared, uint32_t *masks,
                       contracts_staffing_t *out) {
    uint8_t role = contracts_role(night->slice, item->position);
    contracts_minutes_t minutes;
    if (role == CONTRACTS_ROLE_NONE || item->end_utc <= night->from_utc) return;
    masks[role - 1u] |= hours_covered(item, night->from_utc);
    if (!declared || item->night != night->night) return;
    if (contracts_item_minutes(night->slice, item, &minutes)) {
        out->declared_minutes[role - 1u] += (uint32_t)minutes.worked;
    }
}

static void person_staffing(const night_t *night, uint32_t person, contracts_staffing_t *out) {
    int64_t from_utc = night->from_utc - CONTRACTS_DAY_S;
    bool declared = contracts_declared(night->slice, person, night->night);
    uint32_t masks[CONTRACTS_REGISTERS] = {0, 0};
    contracts_item_t items[2];
    int current = 0;
    bool more = contracts_next_shift(night->source, person, NULL, from_utc, night->to_utc, &items[0]);
    while (more) {
        take_shift(night, &items[current], declared, masks, out);
        more = contracts_next_shift(night->source, person, &items[current], from_utc, night->to_utc,
                                    &items[1 - current]);
        current = 1 - current;
    }
    add_counts(out, masks, declared);
}

void contracts_staffing(const contracts_slice_t *slice, const contracts_source_t *source, int32_t night,
                        contracts_staffing_t *out) {
    night_t scope = {slice, source, night, 0, 0};
    uint32_t person = contracts_next_person(source->shifts, 0);
    memset(out, 0, sizeof *out);
    scope.from_utc = eutime_night_start_utc(night, CLUB_UTC_OFFSET_S);
    scope.to_utc = eutime_night_start_utc(night + 1, CLUB_UTC_OFFSET_S);
    while (person != 0) {
        person_staffing(&scope, person, out);
        person = contracts_next_person(source->shifts, person);
    }
}

static uint32_t sales_row(uint8_t reg) {
    return reg == CONTRACTS_COVER_BAR ? SALES_SPLIT_BAR : SALES_SPLIT_DOOR;
}

static void judge_turnover(uint32_t minutes, int64_t turnover_cents, uint8_t first_hour, contracts_verdict_t *out) {
    if (minutes == 0) {
        out->per_staff_hour_cents = -1;
        out->fail_hour[CONTRACTS_COVER_TURNOVER] = first_hour;
        return;
    }
    out->per_staff_hour_cents = turnover_cents * CONTRACTS_MINUTE_S / (int64_t)minutes;
    if (out->per_staff_hour_cents > CONTRACTS_TURNOVER_PER_HOUR_CENTS) {
        out->fail_hour[CONTRACTS_COVER_TURNOVER] = first_hour;
    }
}

static void judge_hour(const sales_hour_t *hour, uint8_t declared, uint8_t index, contracts_verdict_t *out) {
    uint32_t needed = ((uint32_t)hour->receipts + CONTRACTS_LOAD_RECEIPTS_PER_HOUR - 1u) /
                      CONTRACTS_LOAD_RECEIPTS_PER_HOUR;
    if (declared < 1 && out->fail_hour[CONTRACTS_COVER_PRESENCE] == CONTRACTS_NO_HOUR) {
        out->fail_hour[CONTRACTS_COVER_PRESENCE] = index;
    }
    if (declared < needed && out->fail_hour[CONTRACTS_COVER_LOAD] == CONTRACTS_NO_HOUR) {
        out->fail_hour[CONTRACTS_COVER_LOAD] = index;
    }
}

void contracts_judge(const contracts_staffing_t *staffing, const sales_night_t *sales, uint8_t reg,
                     contracts_verdict_t *out) {
    uint8_t hour, first_hour = CONTRACTS_NO_HOUR;
    int64_t turnover_cents = 0;
    memset(out, 0, sizeof *out);
    memset(out->fail_hour, CONTRACTS_NO_HOUR, sizeof out->fail_hour);
    if (sales == NULL) return;
    for (hour = 0; hour < CONTRACTS_HOURS; hour++) {
        const sales_hour_t *bucket = &sales->hours[sales_row(reg)][hour];
        turnover_cents += bucket->cents;
        if (bucket->receipts == 0) continue;
        if (first_hour == CONTRACTS_NO_HOUR) first_hour = hour;
        judge_hour(bucket, staffing->declared[reg][hour], hour, out);
    }
    if (reg == CONTRACTS_COVER_BAR && first_hour != CONTRACTS_NO_HOUR) {
        judge_turnover(staffing->declared_minutes[reg], turnover_cents, first_hour, out);
    }
}

bool contracts_verdict_fails(const contracts_verdict_t *verdict) {
    uint32_t rule;
    for (rule = 0; rule < CONTRACTS_COVER_RULES; rule++) {
        if (verdict->fail_hour[rule] != CONTRACTS_NO_HOUR) return true;
    }
    return false;
}
