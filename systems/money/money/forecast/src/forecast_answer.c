#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/forecast/src/forecast_glue.h"

bool forecast_emit_set(ev_out *out, const forecast_record *record) {
    money_forecast_set set;
    unsigned char *payload;
    memcpy(&set, record, sizeof set);
    payload = ev_reserve(out, MONEY_FORECAST_SET, sizeof set);
    if (payload == NULL) return false;
    memcpy(payload, &set, sizeof set);
    ev_commit(out);
    return true;
}

bool forecast_emit_rejected(ev_out *out, int32_t night, uint8_t reason) {
    money_forecast_rejected rejected = {.night = night, .command = MONEY_FORECAST_COMMAND_PUT, .reason = reason};
    unsigned char *payload = ev_reserve(out, MONEY_FORECAST_REJECTED, sizeof rejected);
    if (payload == NULL) return false;
    memcpy(payload, &rejected, sizeof rejected);
    ev_commit(out);
    return true;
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
    unsigned char *payload;
    note_replaced(&answered, result->replaced);
    payload = ev_reserve(out, MONEY_ANSWERED_MONEY, sizeof answered);
    if (payload == NULL) return false;
    memcpy(payload, &answered, sizeof answered);
    ev_commit(out);
    return true;
}
