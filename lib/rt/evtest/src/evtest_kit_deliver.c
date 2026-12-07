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

typedef struct evtest_numbers {
    uint32_t outputs;
    uint64_t next_seq;
} evtest_numbers;

static evtest_numbers numbers_of(const evtest *bench) {
    evtest_numbers numbers = {.outputs = bench->outputs, .next_seq = bench->next_seq};
    return numbers;
}

static void note_delivery(evtest_kit *kit, const evtest_numbers *before, const evtest_event *event,
                          evtest_rc delivered) {
    if (kit->bench.outputs != before->outputs || kit->bench.next_seq != before->next_seq) {
        evtest_kit_forget_delivery(kit);
    }
    if (delivered == EVTEST_OK) evtest_kit_note_delivery(kit, event);
}

evtest_rc evtest_kit_deliver(evtest_kit *kit, const evtest_event *event) {
    evstep_result result;
    ev_step_refused refused;
    evtest_rc delivered;
    evtest_numbers before;
    if (!evtest_kit_usable(kit)) return EVTEST_ARG;
    kit->refusal = evtest_no_refusal();
    before = numbers_of(&kit->bench);
    delivered = evtest_deliver_through(&kit->bench, event, &kit->extra, &result);
    note_delivery(kit, &before, event, delivered);
    if (delivered != EVTEST_REFUSED) return delivered;
    refused = refused_of(&result);
    evtest_kit_note_refusal(kit, &refused);
    evtest_kit_recover(kit);
    return EVTEST_REFUSED;
}
