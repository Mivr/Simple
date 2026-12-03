#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/shared/venue_money/src/venue_money_part.h"

const venue_money_night *venue_money_night_at(const venue_money_money *state, size_t index) {
    if (state == NULL || index >= venue_money_night_count(state)) return NULL;
    return &state->night[index];
}

const venue_money_night *venue_money_night_of(const venue_money_money *state, int32_t night) {
    uint32_t position;
    if (state == NULL) return NULL;
    position = venue_money_night_lower(state, night);
    if (position >= venue_money_night_count(state) || state->night[position].night != night) return NULL;
    return &state->night[position];
}

bool venue_money_night_final(const venue_money_money *state, int32_t night) {
    const venue_money_night *record = venue_money_night_of(state, night);
    return record != NULL && record->final != 0;
}

const venue_money_hour *venue_money_hour_of(const venue_money_night *night, uint32_t lane, uint32_t hour) {
    if (night == NULL || lane >= VENUE_MONEY_LANES || hour >= VENUE_MONEY_LANE_HOURS) return NULL;
    return &night->hours[lane][hour];
}

const venue_money_device *venue_money_device_of(const venue_money_money *state, uint8_t device) {
    if (state == NULL || device == 0 || device > venue_money_device_count(state)) return NULL;
    return &state->device[device - 1u];
}

static bool month_ok(int32_t month_day) {
    if (month_day < VENUE_MONEY_NIGHT_MIN || month_day > VENUE_MONEY_NIGHT_MAX) return false;
    return eutime_month_first(month_day) == month_day;
}

bool venue_money_device_active(const venue_money_money *state, uint8_t device, int32_t month_day) {
    const venue_money_device *record = venue_money_device_of(state, device);
    if (record == NULL || !month_ok(month_day)) return false;
    return record->from_day <= eutime_month_next(month_day) - 1 && (record->to_day == 0 || record->to_day >= month_day);
}

core_str_t venue_money_device_label(const venue_money_device *device) {
    if (device == NULL) return (core_str_t){NULL, 0};
    return (core_str_t){device->label, device->label_len < VENUE_MONEY_LABEL_MAX ? device->label_len : VENUE_MONEY_LABEL_MAX};
}
