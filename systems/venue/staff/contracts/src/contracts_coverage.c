#include <stdbool.h>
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
                       contracts_cover *out) {
    uint32_t lane = reg == CONTRACTS_COVER_BAR ? VENUE_MONEY_LANE_BAR : VENUE_MONEY_LANE_DOOR;
    for (uint32_t hour = 0; hour < CONTRACTS_HOURS; hour++) {
        out->hours[hour].declared = staffing->declared[reg][hour];
        out->hours[hour].not_declared = staffing->not_declared[reg][hour];
        if (figures == NULL) continue;
        out->hours[hour].receipts = figures->hours[lane][hour].receipts;
        out->hours[hour].cents = figures->hours[lane][hour].cents;
    }
}

static void fill_register(const contracts_staffing *staffing, const venue_money_night *figures, uint8_t reg,
                          contracts_cover *out) {
    contracts_verdict verdict;
    contracts_judge(staffing, figures, reg, &verdict);
    copy_hours(staffing, figures, reg, out);
    out->turnover_per_staff_hour_cents = reg == CONTRACTS_COVER_BAR ? verdict.per_staff_hour_cents : 0;
    out->declared_staff_minutes = staffing->declared_minutes[reg];
    memcpy(out->fail_hour, verdict.fail_hour, sizeof out->fail_hour);
    out->fails = contracts_verdict_fails(&verdict) ? 1u : 0u;
}

bool contracts_coverage(const contracts_world *world, const venue_money_money *money, int32_t night,
                        contracts_night_cover *out) {
    contracts_staffing staffing;
    const venue_money_night *figures;
    if (world == NULL || world->book == NULL || world->reader == NULL || money == NULL || out == NULL) return false;
    if (world->reader->roster == NULL || world->reader->calendar == NULL || !contracts_day_ok(night)) return false;
    memset(out, 0, sizeof *out);
    out->night = night;
    out->clock_change = clock_changes(night) ? 1u : 0u;
    contracts_staff_night(world, night, &staffing);
    figures = venue_money_night_of(money, night);
    for (uint8_t reg = 0; reg < CONTRACTS_REGISTERS; reg++) {
        fill_register(&staffing, figures, reg, &out->registers[reg]);
        out->registers[reg].incomplete = unmirrored_active(money, reg, night) ? 1u : 0u;
        out->registers[reg].ok = out->registers[reg].fails == 0 && out->registers[reg].incomplete == 0 ? 1u : 0u;
    }
    return true;
}
