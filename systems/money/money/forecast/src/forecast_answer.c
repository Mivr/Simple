#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/forecast/src/forecast_glue.h"

bool forecast_emit_set(ev_out *out, const forecast_record *record) {
    money_forecast_set set;
    memcpy(&set, record, sizeof set);
    return forecast_emit_money_forecast_set(out, &set);
}

bool forecast_emit_rejected(ev_out *out, int32_t night, uint8_t reason) {
    money_forecast_rejected rejected = {.night = night, .command = MONEY_FORECAST_COMMAND_PUT, .reason = reason};
    return forecast_emit_money_forecast_rejected(out, &rejected);
}

static void note_replaced(money_answered_money *answered, const forecast_record *replaced) {
    if (replaced == NULL) return;
    answered->replaced = 1;
    answered->replaced_made_utc = replaced->made_utc;
    answered->replaced_expected_cents = replaced->expected_cents;
    answered->replaced_source = replaced->source;
}

bool forecast_emit_answered(ev_out *out, const call_request *call, const forecast_result *result) {
    money_answered_money answered = {.call = *call, .night = result->night, .outcome = result->outcome,
                                     .reason = result->reason};
    note_replaced(&answered, result->replaced);
    return forecast_emit_money_answered_money(out, &answered);
}
