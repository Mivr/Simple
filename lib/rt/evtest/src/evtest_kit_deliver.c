#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/src/evtest_kit_internal.h"

static ev_step_refused refused_of(const evstep_result *result) {
    ev_step_refused refused;
    memset(&refused, 0, sizeof refused);
    refused.at_seq = result->at_seq;
    refused.reason = (uint16_t)result->reason;
    refused.module = result->instance;
    refused.kind = result->kind;
    refused.emit_kind = result->emit_kind;
    return refused;
}

evtest_rc evtest_kit_deliver(evtest_kit *kit, const evtest_event *event) {
    evstep_result result;
    ev_step_refused refused;
    evtest_rc delivered;
    if (!evtest_kit_usable(kit)) return EVTEST_ARG;
    kit->refusal = evtest_no_refusal();
    delivered = evtest_deliver_through(&kit->bench, event, &kit->extra, &result);
    if (delivered != EVTEST_REFUSED) return delivered;
    refused = refused_of(&result);
    evtest_kit_note_refusal(kit, &refused);
    evtest_kit_recover(kit);
    return EVTEST_REFUSED;
}
