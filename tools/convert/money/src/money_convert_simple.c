#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/money/src/money_convert_internal.h"

static const char COMMAND[] = "command";
static const char RESERVED[] = "reserved";

convert_rc money_convert_rejected(money_convert *money, const convert_old *record, convert *frame) {
    const money_convert_row *row = money_convert_row_of(record->type);
    uint16_t command = 0;
    uint16_t ordinal;
    memcpy(&command, record->payload + row->command_at, sizeof command);
    if (command < row->first_command || command - row->first_command >= row->commands) {
        return money_convert_stop(frame, row->copy_kind, COMMAND, command);
    }
    ordinal = (uint16_t)(command - row->first_command + 1u);
    memcpy(money->payload, record->payload, row->old_bytes);
    memcpy(money->payload + row->command_at, &ordinal, sizeof ordinal);
    return money_convert_rules(money, frame, row->copy_kind, row->old_bytes);
}

convert_rc money_convert_forecast(money_convert *money, const convert_old *record, convert *frame) {
    old_forecast_t old;
    money_forecast_set event;
    money_convert_out out = {MONEY_FORECAST_SET, sizeof event, CONVERT_TIME_WHEN, 0, 0};
    memcpy(&old, record->payload, sizeof old);
    memset(&event, 0, sizeof event);
    event.night = old.night;
    event.has = old.has;
    event.source = old.source;
    memcpy(event.reserved, old.reserved, sizeof event.reserved);
    event.low_cents = old.low_cents;
    event.expected_cents = old.expected_cents;
    event.high_cents = old.high_cents;
    event.bar_cents = old.bar_cents;
    event.door_cents = old.door_cents;
    out.when = old.made_utc;
    if (!money_convert_zero(old.reserved, sizeof old.reserved)) return money_convert_stop(frame, out.kind, RESERVED, old.reserved[0]);
    memcpy(money->payload, &event, sizeof event);
    return money_convert_emit(money, frame, &out);
}
