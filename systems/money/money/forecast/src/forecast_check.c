#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/forecast/src/forecast_glue.h"

int64_t forecast_seconds(const ev_head *head) {
    if (!ev_time_known(head)) return 0;
    return head->time_us / FORECAST_US_PER_SECOND;
}

bool forecast_call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool fields_valid(const money_forecast_put *put, int64_t made_utc) {
    if ((put->has & ~MONEY_FORECAST_HAS_ALL) != 0) return false;
    if (put->reserved[0] != 0u || put->reserved[1] != 0u || put->reserved[2] != 0u) return false;
    return made_utc > 0;
}

static bool cents_in_range(int64_t cents) {
    return cents >= 0 && cents <= MONEY_FORECAST_MAX_CENTS;
}

static bool amounts_in_range(const money_forecast_put *put) {
    return cents_in_range(put->low_cents) && cents_in_range(put->expected_cents) && cents_in_range(put->high_cents) &&
           cents_in_range(put->bar_cents) && cents_in_range(put->door_cents);
}

static bool part_declared(int64_t cents, uint8_t has, uint8_t bit) {
    return cents == 0 || (has & bit) != 0;
}

static bool parts_declared(const money_forecast_put *put) {
    return part_declared(put->low_cents, put->has, FORECAST_PART_LOW) &&
           part_declared(put->high_cents, put->has, FORECAST_PART_HIGH) &&
           part_declared(put->bar_cents, put->has, FORECAST_PART_BAR) &&
           part_declared(put->door_cents, put->has, FORECAST_PART_DOOR);
}

static bool parts_ordered(const money_forecast_put *put) {
    if ((put->has & FORECAST_PART_LOW) != 0 && put->low_cents > put->expected_cents) return false;
    if ((put->has & FORECAST_PART_HIGH) != 0 && put->high_cents < put->expected_cents) return false;
    return put->bar_cents + put->door_cents <= put->expected_cents;
}

uint8_t forecast_put_problem(const money_forecast_put *put, int64_t made_utc) {
    if (!fields_valid(put, made_utc)) return MONEY_FORECAST_REJECT_BAD_FIELD;
    if (put->night < MONEY_NIGHT_MIN || put->night > MONEY_NIGHT_MAX) return FORECAST_REJECT_BAD_NIGHT;
    if (!amounts_in_range(put) || !parts_declared(put) || !parts_ordered(put)) return FORECAST_REJECT_BAD_AMOUNT;
    return FORECAST_VALID;
}

uint8_t forecast_stored_problem(const forecast_nights *nights, const forecast_record *stored, int64_t made_utc) {
    if (stored != NULL && stored->made_utc > made_utc) return MONEY_FORECAST_REJECT_OLDER;
    if (stored == NULL && forecast_full(nights)) return MONEY_FORECAST_REJECT_FULL;
    return FORECAST_VALID;
}

forecast_record forecast_candidate(const money_forecast_put *put, int64_t made_utc) {
    forecast_record record;
    memset(&record, 0, sizeof record);
    record.night = put->night;
    record.has = put->has;
    record.source = MONEY_FORECAST_HAND;
    record.low_cents = put->low_cents;
    record.expected_cents = put->expected_cents;
    record.high_cents = put->high_cents;
    record.bar_cents = put->bar_cents;
    record.door_cents = put->door_cents;
    record.made_utc = made_utc;
    return record;
}

bool forecast_same_figures(const forecast_record *stored, const forecast_record *candidate) {
    forecast_record at_stored_time = *candidate;
    at_stored_time.made_utc = stored->made_utc;
    return memcmp(stored, &at_stored_time, sizeof at_stored_time) == 0;
}
