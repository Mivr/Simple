#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/src/contracts_glue.h"

static uint8_t register_kind(uint8_t reg) {
    return reg == CONTRACTS_COVER_BAR ? BOOKS_REGISTER_BAR : BOOKS_REGISTER_DOOR;
}

static bool clock_changes(int32_t night) {
    int64_t start_utc = eutime_night_start_utc(night, CONTRACTS_UTC_OFFSET_S);
    int64_t length = eutime_night_start_utc(night + 1, CONTRACTS_UTC_OFFSET_S) - start_utc;
    return length != CONTRACTS_DAY_S;
}

static bool in_use_on(const venue_money_device *device, int32_t night) {
    return device->from_day <= night && (device->to_day == 0 || device->to_day >= night);
}

static bool unmirrored_active(const venue_money_money *money, uint8_t reg, int32_t night) {
    for (uint8_t device_id = 1; device_id <= VENUE_MONEY_DEVICES_CAP; device_id++) {
        const venue_money_device *device = venue_money_device_of(money, device_id);
        if (device == NULL || device->mirror != BOOKS_MIRROR_NONE) continue;
        if (device->register_kind != register_kind(reg)) continue;
        if (venue_money_device_active(money, device_id, eutime_month_first(night)) && in_use_on(device, night)) {
            return true;
        }
    }
    return false;
}

static void copy_hours(const contracts_staffing *staffing, const venue_money_night *figures, uint8_t reg,
                       contracts_cover *result) {
    uint32_t lane = reg == CONTRACTS_COVER_BAR ? VENUE_MONEY_LANE_BAR : VENUE_MONEY_LANE_DOOR;
    for (uint32_t hour = 0; hour < CONTRACTS_HOURS; hour++) {
        result->hours[hour].declared = staffing->declared[reg][hour];
        result->hours[hour].not_declared = staffing->not_declared[reg][hour];
        if (figures == NULL) continue;
        result->hours[hour].receipts = figures->hours[lane][hour].receipts;
        result->hours[hour].cents = figures->hours[lane][hour].cents;
    }
}

typedef struct cover_inputs {
    contracts_staffing staffing;
    const venue_money_night *figures;
    const venue_money_money *money;
    int32_t night;
} cover_inputs;

static void fill_register(const cover_inputs *inputs, uint8_t reg, contracts_cover *result) {
    contracts_verdict verdict;
    contracts_judge(&inputs->staffing, inputs->figures, reg, &verdict);
    copy_hours(&inputs->staffing, inputs->figures, reg, result);
    result->turnover_per_staff_hour_cents = reg == CONTRACTS_COVER_BAR ? verdict.per_staff_hour_cents : 0;
    result->declared_staff_minutes = inputs->staffing.declared_minutes[reg];
    memcpy(result->fail_hour, verdict.fail_hour, sizeof result->fail_hour);
    result->fails = contracts_verdict_fails(&verdict) ? 1u : 0u;
    result->incomplete = unmirrored_active(inputs->money, reg, inputs->night) ? 1u : 0u;
    result->passes = result->fails == 0 && result->incomplete == 0 ? 1u : 0u;
}

bool contracts_coverage(const contracts_world *world, const venue_money_money *money, int32_t night,
                        contracts_night_cover *result) {
    cover_inputs inputs = {.money = money, .night = night};
    if (!contracts_world_ok(world) || money == NULL || result == NULL || !contracts_day_ok(night)) return false;
    memset(result, 0, sizeof *result);
    result->night = night;
    result->clock_change = clock_changes(night) ? 1u : 0u;
    contracts_staff_night(world, night, &inputs.staffing);
    inputs.figures = venue_money_night_of(money, night);
    for (uint8_t reg = 0; reg < CONTRACTS_REGISTERS; reg++) fill_register(&inputs, reg, &result->registers[reg]);
    return true;
}
