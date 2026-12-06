#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_report/src/view_report_glue.h"

static const char *const rule_words[CONTRACTS_COVER_RULES] = {"presence", "load", "turnover"};
static const char *const register_words[CONTRACTS_REGISTERS] = {"bar", "door"};
static const char *const register_titles[CONTRACTS_REGISTERS] = {"Bar", "Door"};
static const char *const register_columns[CONTRACTS_REGISTERS] = {"Bar ", "Door"};

bool view_report_cover_night(const view_report_subject *subject, int32_t night) {
    contracts_night_cover *cover = &subject->scratch->cover;
    if (contracts_coverage(&subject->world, subject->money, night, cover)) return true;
    memset(cover, 0, sizeof *cover);
    cover->night = night;
    return false;
}

view_report_takings view_report_takings_of(const contracts_cover *cover) {
    view_report_takings takings = {0, 0};
    for (uint32_t hour = 0; hour < CONTRACTS_HOURS; hour++) {
        takings.receipts += cover->hours[hour].receipts;
        takings.cents += cover->hours[hour].cents;
    }
    return takings;
}

bool view_report_has_receipts(const contracts_night_cover *cover) {
    for (uint32_t reg = 0; reg < CONTRACTS_REGISTERS; reg++) {
        if (view_report_takings_of(&cover->registers[reg]).receipts > 0) return true;
    }
    return false;
}

bool view_report_any_fails(const contracts_night_cover *cover) {
    return cover->registers[CONTRACTS_COVER_BAR].fails != 0 || cover->registers[CONTRACTS_COVER_DOOR].fails != 0;
}

bool view_report_any_incomplete(const contracts_night_cover *cover) {
    return cover->registers[CONTRACTS_COVER_BAR].incomplete != 0 || cover->registers[CONTRACTS_COVER_DOOR].incomplete != 0;
}

static void put_failure(rows *builder, uint32_t reg, uint32_t rule, uint8_t hour) {
    rows_literal(builder, rule_words[rule]);
    rows_literal(builder, " at ");
    view_report_put_hour_label(builder, hour);
    rows_literal(builder, " (");
    rows_literal(builder, register_words[reg]);
    rows_literal(builder, ")");
}

void view_report_put_failures(rows *builder, const contracts_night_cover *cover) {
    bool any = false;
    for (uint32_t reg = 0; reg < CONTRACTS_REGISTERS; reg++) {
        for (uint32_t rule = 0; rule < CONTRACTS_COVER_RULES; rule++) {
            uint8_t hour = cover->registers[reg].fail_hour[rule];
            if (hour == CONTRACTS_NO_HOUR) continue;
            if (any) rows_literal(builder, ", ");
            put_failure(builder, reg, rule, hour);
            any = true;
        }
    }
}

void view_report_put_incomplete_registers(rows *builder, const contracts_night_cover *cover) {
    bool any = false;
    for (uint32_t reg = 0; reg < CONTRACTS_REGISTERS; reg++) {
        if (cover->registers[reg].incomplete == 0) continue;
        if (any) rows_literal(builder, ", ");
        rows_literal(builder, register_words[reg]);
        any = true;
    }
}

static bool device_hidden(const venue_money_device *device, uint8_t reg, int32_t night) {
    uint8_t kind = reg == CONTRACTS_COVER_BAR ? BOOKS_REGISTER_BAR : BOOKS_REGISTER_DOOR;
    if (device->mirror != BOOKS_MIRROR_NONE || device->register_kind != kind) return false;
    return device->from_day <= night && (device->to_day == 0 || device->to_day >= night);
}

static void put_hidden_devices(rows *builder, const view_report_subject *subject, uint8_t reg, int32_t night) {
    bool any = false;
    for (uint8_t device_id = 1; device_id <= VENUE_MONEY_DEVICES_CAP; device_id++) {
        const venue_money_device *device = venue_money_device_of(subject->money, device_id);
        if (device == NULL || !device_hidden(device, reg, night)) continue;
        if (!venue_money_device_active(subject->money, device_id, eutime_month_first(night))) continue;
        if (any) rows_literal(builder, ", ");
        rows_text(builder, VIEW_REPORT_KEY_NAME, venue_money_device_label(device));
        any = true;
    }
    if (!any) rows_literal(builder, "a fiscal device this system cannot see");
}

static void put_register_state(rows *builder, const view_report_subject *subject, uint8_t reg) {
    const contracts_night_cover *night = &subject->scratch->cover;
    const contracts_cover *cover = &night->registers[reg];
    rows_literal(builder, register_titles[reg]);
    rows_literal(builder, ": ");
    if (cover->fails != 0) {
        rows_literal(builder, "fails.\n");
    } else if (cover->incomplete != 0) {
        rows_literal(builder, "incomplete: sales on ");
        put_hidden_devices(builder, subject, reg, night->night);
        rows_literal(builder, " are not visible here.\n");
    } else {
        rows_literal(builder, "ok.\n");
    }
}

static void put_hour_verdict(rows *builder, const contracts_hour *bucket) {
    uint32_t needed = ((uint32_t)bucket->receipts + CONTRACTS_LOAD_RECEIPTS_PER_HOUR - 1u) / CONTRACTS_LOAD_RECEIPTS_PER_HOUR;
    if (bucket->declared == 0) {
        rows_literal(builder, "presence: nobody declared\n");
    } else if (bucket->declared < needed) {
        rows_literal(builder, "load: needs ");
        rows_unsigned(builder, VIEW_REPORT_KEY_COUNT, needed);
        rows_literal(builder, " declared\n");
    } else {
        rows_literal(builder, "ok\n");
    }
}

static void put_hour(rows *builder, uint8_t reg, uint32_t hour, const contracts_hour *bucket) {
    rows_literal(builder, register_columns[reg]);
    rows_literal(builder, " | ");
    view_report_put_hour_label(builder, hour);
    rows_literal(builder, " ");
    rows_unsigned(builder, VIEW_REPORT_KEY_COUNT, bucket->receipts);
    rows_literal(builder, " rc ");
    rows_cents(builder, VIEW_REPORT_KEY_MONEY, bucket->cents);
    rows_literal(builder, " | ");
    rows_unsigned(builder, VIEW_REPORT_KEY_COUNT, bucket->declared);
    rows_literal(builder, " declared");
    if (bucket->not_declared > 0) {
        rows_literal(builder, ", ");
        rows_unsigned(builder, VIEW_REPORT_KEY_COUNT, bucket->not_declared);
        rows_literal(builder, " not declared");
    }
    rows_literal(builder, " | ");
    put_hour_verdict(builder, bucket);
}

static void put_turnover(rows *builder, const contracts_cover *cover) {
    rows_literal(builder, "Bar turnover per declared staff-hour: ");
    if (cover->turnover_per_staff_hour_cents < 0) {
        rows_literal(builder, "none");
    } else {
        words_put_euro(builder, VIEW_REPORT_KEY_MONEY, cover->turnover_per_staff_hour_cents);
    }
    rows_literal(builder, " (");
    words_put_hours_minutes(builder, VIEW_REPORT_KEY_HOURS, cover->declared_staff_minutes);
    rows_literal(builder, " declared hours): ");
    rows_literal(builder, cover->fail_hour[CONTRACTS_COVER_TURNOVER] == CONTRACTS_NO_HOUR ? "ok.\n" : "above 300.00 EUR.\n");
}

void view_report_put_register_detail(rows *builder, const view_report_subject *subject, uint8_t reg) {
    const contracts_cover *cover = &subject->scratch->cover.registers[reg];
    if (view_report_takings_of(cover).receipts == 0) return;
    put_register_state(builder, subject, reg);
    for (uint32_t hour = 0; hour < CONTRACTS_HOURS; hour++) {
        if (cover->hours[hour].receipts > 0) put_hour(builder, reg, hour, &cover->hours[hour]);
    }
    if (reg == CONTRACTS_COVER_BAR) put_turnover(builder, cover);
}
