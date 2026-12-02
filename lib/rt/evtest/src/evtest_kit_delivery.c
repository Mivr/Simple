#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/src/evtest_kit_internal.h"

static uint32_t payload_crc(const evtest_event *event) {
    static const unsigned char none[EV_ALIGN] = {0};
    return rawfile_crc32c(event->len == 0 ? none : event->payload, event->len);
}

void evtest_kit_forget_delivery(evtest_kit *kit) {
    kit->delivered_crc = 0;
    kit->delivered_len = 0;
    kit->delivered_kind = EV_NO_KIND;
    memset(kit->delivered_reserved, 0, sizeof kit->delivered_reserved);
}

void evtest_kit_note_delivery(evtest_kit *kit, const evtest_event *event) {
    evtest_kit_forget_delivery(kit);
    kit->delivered_crc = payload_crc(event);
    kit->delivered_len = event->len;
    kit->delivered_kind = event->kind;
}

static bool given_back(const evtest_kit *kit, const evtest_event *event) {
    if (event == NULL || (event->payload == NULL && event->len > 0)) return false;
    if (kit->delivered_kind == EV_NO_KIND || event->kind != kit->delivered_kind) return false;
    return event->len == kit->delivered_len && payload_crc(event) == kit->delivered_crc;
}

static bool input_seq(const evtest *bench, uint64_t *seq) {
    rawfile_record first;
    if (bench->next_seq < (uint64_t)bench->outputs + 2u) return false;
    *seq = bench->next_seq - 1u - bench->outputs;
    if (bench->outputs == 0) return true;
    return evtest_record_at(bench, 0, &first) && first.head.cause == *seq && first.head.seq == *seq + 1u;
}

static bool folded_already(const evtest_kit *kit, uint64_t seq) {
    return evtest_journal_has_seq(kit, seq) || (kit->bench.outputs > 0 && evtest_journal_has_seq(kit, seq + 1u));
}

evtest_rc evtest_kit_fold_delivery(evtest_kit *kit, const evtest_event *event) {
    static const unsigned char none[EV_ALIGN] = {0};
    uint64_t seq = 0;
    uint64_t outputs_need;
    uint32_t room;
    ev_head head;
    if (!evtest_kit_usable(kit)) return EVTEST_ARG;
    kit->refusal = evtest_no_refusal();
    if (kit->bench.refusal != EV_REFUSED_NONE || !given_back(kit, event)) return EVTEST_ARG;
    if (!input_seq(&kit->bench, &seq) || folded_already(kit, seq)) return EVTEST_ARG;
    outputs_need = evtest_outputs_need(&kit->bench);
    room = evtest_journal_room(kit);
    if (outputs_need > room || evtest_journal_need(event->len) > room - outputs_need) return EVTEST_MEMORY;
    head = evtest_head_of(event, seq);
    if (!evtest_kit_take(kit, &head, event->len == 0 ? none : event->payload, event->stored)) return EVTEST_MEMORY;
    return evtest_take_outputs(kit);
}
