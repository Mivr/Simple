#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/src/evtest_kit_internal.h"

evtest_rc evtest_kit_fold(evtest_kit *kit, const evtest_event *event) {
    static const unsigned char none[EV_ALIGN] = {0};
    evtest_rc checked;
    ev_head head;
    if (!evtest_kit_usable(kit)) return EVTEST_ARG;
    kit->refusal = evtest_no_refusal();
    checked = evtest_check_event(&kit->bench, event);
    if (checked != EVTEST_OK) return checked;
    if (!evtest_seq_has_room(&kit->bench)) return EVTEST_ARG;
    head = evtest_head_of(event, kit->bench.next_seq);
    if (!evtest_kit_take(kit, &head, event->payload == NULL ? none : event->payload, event->stored)) {
        return EVTEST_MEMORY;
    }
    kit->bench.next_seq++;
    evtest_kit_forget_delivery(kit);
    return EVTEST_OK;
}

static evtest_journal_head preset_entry(uint16_t selector, uint32_t len) {
    evtest_journal_head entry;
    memset(&entry, 0, sizeof entry);
    entry.kind = EVTEST_PRESET_KIND;
    entry.selector = selector;
    entry.len = len;
    return entry;
}

evtest_rc evtest_kit_preset(evtest_kit *kit, const char *selector, const void *bytes, uint32_t len) {
    uint32_t size = 0;
    uint16_t number;
    unsigned char *place = NULL;
    uint32_t start;
    evtest_journal_head entry;
    if (!evtest_kit_usable(kit)) return EVTEST_ARG;
    kit->refusal = evtest_no_refusal();
    number = selector == NULL ? EVPLAN_NONE : evplan_selector_named(&kit->bench.plan, EVTEST_SYSTEM, selector);
    if (number != EVPLAN_NONE) place = evtest_selector_place(&kit->bench, number, &size);
    if (place == NULL || size != len || (bytes == NULL && len > 0)) return EVTEST_ARG;
    entry = preset_entry(number, len);
    start = kit->journal_used;
    if (!evtest_journal_add(kit, &entry, bytes)) return EVTEST_MEMORY;
    if (len > 0) memcpy(place, kit->extra.journal + start + EVTEST_JOURNAL_HEAD_BYTES, len);
    return EVTEST_OK;
}

uint64_t evtest_outputs_need(const evtest *bench) {
    rawfile_record record;
    uint32_t offset = 0;
    uint64_t need = 0;
    for (uint32_t index = 0; index < bench->outputs; index++) {
        if (!evtest_next_record(bench->config.area, bench->output_bytes, &offset, &record)) return UINT64_MAX;
        need += evtest_journal_need(record.head.len);
    }
    return need;
}

evtest_rc evtest_take_outputs(evtest_kit *kit) {
    rawfile_record record;
    uint32_t offset = 0;
    for (uint32_t index = 0; index < kit->bench.outputs; index++) {
        bool parsed = evtest_next_record(kit->bench.config.area, kit->bench.output_bytes, &offset, &record);
        if (!parsed || !evtest_kit_take(kit, &record.head, record.payload, false)) return EVTEST_MEMORY;
    }
    return EVTEST_OK;
}

evtest_rc evtest_kit_fold_outputs(evtest_kit *kit) {
    rawfile_record first;
    if (!evtest_kit_usable(kit)) return EVTEST_ARG;
    kit->refusal = evtest_no_refusal();
    if (kit->bench.refusal != EV_REFUSED_NONE) return EVTEST_ARG;
    if (kit->bench.outputs == 0) return EVTEST_OK;
    if (!evtest_record_at(&kit->bench, 0, &first)) return EVTEST_ARG;
    if (evtest_journal_has_seq(kit, first.head.seq)) return EVTEST_OK;
    if (evtest_outputs_need(&kit->bench) > evtest_journal_room(kit)) return EVTEST_MEMORY;
    return evtest_take_outputs(kit);
}
