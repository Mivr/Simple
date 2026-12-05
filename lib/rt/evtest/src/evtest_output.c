#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/src/evtest_internal.h"

static bool parse_at(const evtest *bench, uint32_t offset, rawfile_record *record) {
    if (offset >= bench->output_bytes) return false;
    return rawfile_parse(bench->config.area + offset, bench->output_bytes - offset, offset, record);
}

bool evtest_record_at(const evtest *bench, uint32_t index, rawfile_record *record) {
    uint32_t offset = 0;
    if (!evtest_ready(bench) || index >= bench->outputs) return false;
    for (uint32_t number = 0; number < index; number++) {
        if (!parse_at(bench, offset, record)) return false;
        offset += record->size;
    }
    return parse_at(bench, offset, record);
}

static bool output_holds(const evtest *bench, const rawfile_record *record) {
    const ev_entry *entry = evtest_entry_of(bench, record->head.kind);
    if (record->type != RAWFILE_EVENT || entry == NULL) return false;
    if (evcat_layout(entry, record->payload, record->head.len) != EVCAT_VALID) return false;
    return evcat_values(entry, record->payload, record->head.len) == EVCAT_VALID;
}

bool evtest_outputs_hold(const evtest *bench) {
    rawfile_record record;
    uint32_t offset = 0;
    if (!evtest_ready(bench)) return false;
    for (uint32_t index = 0; index < bench->outputs; index++) {
        if (!parse_at(bench, offset, &record) || !output_holds(bench, &record)) return false;
        offset += record.size;
    }
    return offset == bench->output_bytes;
}

uint32_t evtest_output_count(const evtest *bench) {
    evtest_scan scan;
    if (!evtest_ready(bench)) return 0;
    if (bench->need.need == NULL) return bench->outputs;
    return evtest_scan_outputs(bench, &scan) ? scan.visible : 0;
}

bool evtest_output(const evtest *bench, uint32_t index, ev_head *head, const unsigned char **payload) {
    rawfile_record record;
    bool found = !evtest_ready(bench) || bench->need.need == NULL ? evtest_record_at(bench, index, &record)
                                           : evtest_visible_at(bench, index, &record);
    if (head != NULL) *head = found ? record.head : (ev_head){0};
    if (payload != NULL) *payload = found ? record.payload : NULL;
    return found;
}

ev_refusal evtest_refusal(const evtest *bench) {
    return evtest_ready(bench) ? bench->refusal : EV_REFUSED_NONE;
}

uint64_t evtest_next_seq(const evtest *bench) {
    return evtest_ready(bench) ? bench->next_seq : 0;
}

const void *evtest_state(const evtest *bench, const char *selector, uint32_t *bytes) {
    uint32_t unused = 0;
    uint16_t number;
    uint32_t *size = bytes == NULL ? &unused : bytes;
    *size = 0;
    if (!evtest_ready(bench) || selector == NULL) return NULL;
    number = evplan_selector_named(&bench->plan, EVTEST_SYSTEM, selector);
    if (number == EVPLAN_NONE) return NULL;
    return evplan_state(&bench->plan, EVTEST_SYSTEM, number, size);
}
