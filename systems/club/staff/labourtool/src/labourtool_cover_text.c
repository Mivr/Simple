#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/labourtool/src/labourtool_coverage.h"

static const char *const rule_words[CONTRACTS_COVER_RULES] = {"presence", "load", "turnover"};
static const char *const register_words[CONTRACTS_REGISTERS] = {"bar", "door"};
static const char *const register_titles[CONTRACTS_REGISTERS] = {"Bar", "Door"};
static const char *const register_columns[CONTRACTS_REGISTERS] = {"Bar ", "Door"};

bool labourtool_cover_night(const labourtool_run_t *run, int32_t night) {
    contracts_coverage_t *coverage = &run->ctx->coverage;
    if (contracts_coverage(run->contracts, run->shifts, run->cal, run->sales, run->fiscal, night, coverage)) {
        return true;
    }
    memset(coverage, 0, sizeof *coverage);
    coverage->night = night;
    return false;
}

labourtool_takings_t labourtool_takings(const contracts_cover_t *cover) {
    labourtool_takings_t takings = {0, 0};
    uint32_t hour;
    for (hour = 0; hour < CONTRACTS_HOURS; hour++) {
        takings.receipts += cover->hours[hour].receipts;
        takings.cents += cover->hours[hour].cents;
    }
    return takings;
}

bool labourtool_has_receipts(const contracts_coverage_t *coverage) {
    uint32_t reg;
    for (reg = 0; reg < CONTRACTS_REGISTERS; reg++) {
        if (labourtool_takings(&coverage->registers[reg]).receipts > 0) return true;
    }
    return false;
}

bool labourtool_any_fails(const contracts_coverage_t *coverage) {
    return coverage->registers[CONTRACTS_COVER_BAR].fails != 0 || coverage->registers[CONTRACTS_COVER_DOOR].fails != 0;
}

bool labourtool_any_incomplete(const contracts_coverage_t *coverage) {
    return coverage->registers[CONTRACTS_COVER_BAR].incomplete != 0 ||
           coverage->registers[CONTRACTS_COVER_DOOR].incomplete != 0;
}

void labourtool_put_failures(core_buf_t *text, const contracts_coverage_t *coverage) {
    uint32_t reg, rule;
    bool any = false;
    for (reg = 0; reg < CONTRACTS_REGISTERS; reg++) {
        for (rule = 0; rule < CONTRACTS_COVER_RULES; rule++) {
            uint8_t hour = coverage->registers[reg].fail_hour[rule];
            if (hour == CONTRACTS_NO_HOUR) continue;
            if (any) labourtool_put(text, ", ");
            labourtool_put(text, rule_words[rule]);
            labourtool_put(text, " at ");
            labourtool_put_hour_label(text, hour);
            labourtool_put(text, " (");
            labourtool_put(text, register_words[reg]);
            core_buf_put_char(text, ')');
            any = true;
        }
    }
}

void labourtool_put_incomplete_registers(core_buf_t *text, const contracts_coverage_t *coverage) {
    uint32_t reg;
    bool any = false;
    for (reg = 0; reg < CONTRACTS_REGISTERS; reg++) {
        if (coverage->registers[reg].incomplete == 0) continue;
        if (any) labourtool_put(text, ", ");
        labourtool_put(text, register_words[reg]);
        any = true;
    }
}

static bool device_hidden(const fiscal_device_t *device, uint8_t reg, int32_t night) {
    uint8_t kind = reg == CONTRACTS_COVER_BAR ? SALES_REG_BAR : SALES_REG_DOOR;
    if (device->mirror != FISCAL_MIRROR_NONE || device->register_kind != kind) return false;
    return device->from_day <= night && (device->to_day == 0 || device->to_day >= night);
}

static void put_hidden_devices(core_buf_t *text, const labourtool_run_t *run, uint8_t reg, int32_t night) {
    uint8_t device_id;
    bool any = false;
    for (device_id = 1; run->fiscal != NULL && device_id <= FISCAL_DEVICES_CAP; device_id++) {
        const fiscal_device_t *device = fiscal_device(run->fiscal, device_id);
        if (device == NULL || !device_hidden(device, reg, night)) continue;
        if (!fiscal_active(run->fiscal, device_id, eutime_month_first(night))) continue;
        if (any) labourtool_put(text, ", ");
        core_buf_put(text, device->label, device->label_len < FISCAL_LABEL_MAX ? device->label_len : FISCAL_LABEL_MAX);
        any = true;
    }
    if (!any) labourtool_put(text, "a fiscal device this system cannot see");
}

static void put_register_state(core_buf_t *text, const labourtool_run_t *run, uint8_t reg) {
    const contracts_cover_t *cover = &run->ctx->coverage.registers[reg];
    labourtool_put(text, register_titles[reg]);
    labourtool_put(text, ": ");
    if (cover->fails != 0) {
        labourtool_put_line(text, "fails.");
    } else if (cover->incomplete != 0) {
        labourtool_put(text, "incomplete: sales on ");
        put_hidden_devices(text, run, reg, run->ctx->coverage.night);
        labourtool_put_line(text, " are not visible here.");
    } else {
        labourtool_put_line(text, "ok.");
    }
}

static void put_hour(core_buf_t *text, uint8_t reg, uint32_t hour, const contracts_hour_t *bucket) {
    uint32_t needed = ((uint32_t)bucket->receipts + CONTRACTS_LOAD_RECEIPTS_PER_HOUR - 1u) /
                      CONTRACTS_LOAD_RECEIPTS_PER_HOUR;
    labourtool_put(text, register_columns[reg]);
    labourtool_put(text, " | ");
    labourtool_put_hour_label(text, hour);
    core_buf_put_char(text, ' ');
    core_buf_put_u64(text, bucket->receipts);
    labourtool_put(text, " rc ");
    labourtool_put_cents(text, bucket->cents);
    labourtool_put(text, " | ");
    core_buf_put_u64(text, bucket->declared);
    labourtool_put(text, " declared");
    if (bucket->not_declared > 0) {
        labourtool_put(text, ", ");
        core_buf_put_u64(text, bucket->not_declared);
        labourtool_put(text, " not declared");
    }
    labourtool_put(text, " | ");
    if (bucket->declared == 0) {
        labourtool_put_line(text, "presence: nobody declared");
    } else if (bucket->declared < needed) {
        labourtool_put(text, "load: needs ");
        core_buf_put_u64(text, needed);
        labourtool_put_line(text, " declared");
    } else {
        labourtool_put_line(text, "ok");
    }
}

static void put_turnover(core_buf_t *text, const contracts_cover_t *cover) {
    labourtool_put(text, "Bar turnover per declared staff-hour: ");
    if (cover->turnover_per_staff_hour_cents < 0) {
        labourtool_put(text, "none");
    } else {
        labourtool_put_cents(text, cover->turnover_per_staff_hour_cents);
        labourtool_put(text, " EUR");
    }
    labourtool_put(text, " (");
    labourtool_put_hm(text, cover->declared_staff_minutes);
    labourtool_put(text, " declared hours): ");
    labourtool_put_line(text, cover->fail_hour[CONTRACTS_COVER_TURNOVER] == CONTRACTS_NO_HOUR ? "ok."
                                                                                              : "above 300.00 EUR.");
}

void labourtool_put_register_detail(core_buf_t *text, const labourtool_run_t *run, uint8_t reg) {
    const contracts_cover_t *cover = &run->ctx->coverage.registers[reg];
    uint32_t hour;
    if (labourtool_takings(cover).receipts == 0) return;
    put_register_state(text, run, reg);
    for (hour = 0; hour < CONTRACTS_HOURS; hour++) {
        if (cover->hours[hour].receipts > 0) put_hour(text, reg, hour, &cover->hours[hour]);
    }
    if (reg == CONTRACTS_COVER_BAR) put_turnover(text, cover);
}
