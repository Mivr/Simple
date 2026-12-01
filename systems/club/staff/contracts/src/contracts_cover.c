#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/contracts/src/contracts_internal.h"

static uint8_t sales_register(uint8_t reg) {
    return reg == CONTRACTS_COVER_BAR ? SALES_REG_BAR : SALES_REG_DOOR;
}

static uint32_t sales_split(uint8_t reg) {
    return reg == CONTRACTS_COVER_BAR ? SALES_SPLIT_BAR : SALES_SPLIT_DOOR;
}

static bool clock_changes(int32_t night) {
    int64_t start_utc = eutime_night_start_utc(night, CLUB_UTC_OFFSET_S);
    int64_t length = eutime_night_start_utc(night + 1, CLUB_UTC_OFFSET_S) - start_utc;
    return length != CONTRACTS_DAY_S;
}

static bool in_use_on(const fiscal_device_t *device, int32_t night) {
    return device->from_day <= night && (device->to_day == 0 || device->to_day >= night);
}

static bool unmirrored_active(const fiscal_slice_t *fiscal, uint8_t reg, int32_t night) {
    uint8_t device_id;
    for (device_id = 1; device_id <= FISCAL_DEVICES_CAP; device_id++) {
        const fiscal_device_t *device = fiscal_device(fiscal, device_id);
        if (device == NULL || device->mirror != FISCAL_MIRROR_NONE) continue;
        if (device->register_kind != sales_register(reg)) continue;
        if (fiscal_active(fiscal, device_id, eutime_month_first(night)) && in_use_on(device, night)) return true;
    }
    return false;
}

static void copy_hours(const contracts_staffing_t *staffing, const sales_night_t *sales, uint8_t reg,
                       contracts_cover_t *out) {
    uint32_t row = sales_split(reg);
    uint32_t hour;
    for (hour = 0; hour < CONTRACTS_HOURS; hour++) {
        out->hours[hour].declared = staffing->declared[reg][hour];
        out->hours[hour].not_declared = staffing->not_declared[reg][hour];
        if (sales == NULL) continue;
        out->hours[hour].receipts = sales->hours[row][hour].receipts;
        out->hours[hour].cents = sales->hours[row][hour].cents;
    }
}

static void fill_register(const contracts_staffing_t *staffing, const sales_night_t *sales,
                          const fiscal_slice_t *fiscal, int32_t night, uint8_t reg, contracts_cover_t *out) {
    contracts_verdict_t verdict;
    contracts_judge(staffing, sales, reg, &verdict);
    copy_hours(staffing, sales, reg, out);
    out->turnover_per_staff_hour_cents = reg == CONTRACTS_COVER_BAR ? verdict.per_staff_hour_cents : 0;
    out->declared_staff_minutes = staffing->declared_minutes[reg];
    memcpy(out->fail_hour, verdict.fail_hour, sizeof out->fail_hour);
    out->fails = contracts_verdict_fails(&verdict) ? 1u : 0u;
    out->incomplete = fiscal == NULL || unmirrored_active(fiscal, reg, night) ? 1u : 0u;
    out->ok = out->fails == 0 && out->incomplete == 0 ? 1u : 0u;
}

bool contracts_coverage(const contracts_slice_t *slice, const shifts_slice_t *shifts, const cal_slice_t *cal,
                        const sales_slice_t *sales, const fiscal_slice_t *fiscal, int32_t night,
                        contracts_coverage_t *out) {
    contracts_source_t source = {shifts, cal};
    contracts_staffing_t staffing;
    const sales_night_t *seen;
    uint8_t reg;
    if (slice == NULL || shifts == NULL || cal == NULL || sales == NULL || out == NULL) return false;
    if (!contracts_day_ok(night)) return false;
    memset(out, 0, sizeof *out);
    out->night = night;
    out->clock_change = clock_changes(night) ? 1u : 0u;
    contracts_staffing(slice, &source, night, &staffing);
    seen = sales_night(sales, night);
    for (reg = 0; reg < CONTRACTS_REGISTERS; reg++) {
        fill_register(&staffing, seen, fiscal, night, reg, &out->registers[reg]);
    }
    return true;
}
