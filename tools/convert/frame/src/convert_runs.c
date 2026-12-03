#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/frame/src/convert_internal.h"

void convert_begin_run(convert *frame, uint32_t corr, bool splittable) {
    memset(&frame->run, 0, sizeof frame->run);
    frame->run.open = true;
    frame->run.corr = corr;
    frame->run.splittable = splittable;
}

static convert_rc settled(convert *frame, convert_rc result) {
    if (frame->failure != CONVERT_OK) return frame->failure;
    return result == CONVERT_OK ? CONVERT_OK : convert_fail(frame, result);
}

convert_rc convert_end_run(convert *frame) {
    const convert_config *config = &frame->config;
    convert_rc result = CONVERT_OK;
    if (!frame->run.open) return CONVERT_OK;
    for (uint16_t index = 0; index < config->mapping_count && result == CONVERT_OK; index++) {
        const convert_mapping *mapping = &config->mappings[index];
        if (mapping->flush != NULL) result = settled(frame, mapping->flush(mapping->context, frame));
    }
    frame->run.open = false;
    if (result != CONVERT_OK) return result;
    return convert_close_group(frame);
}

static bool tail_zero(const unsigned char *payload) {
    for (uint32_t index = CONVERT_OLD_CALLED_BYTES; index < CONVERT_OLD_PAYLOAD_BYTES; index++) {
        if (payload[index] != 0) return false;
    }
    return true;
}

static convert_rc take_call(convert *frame, const convert_old *record) {
    convert_run_state *run = &frame->run;
    int64_t now;
    if (run->records != 1u || record->corr != (uint32_t)record->seq) return convert_fail(frame, CONVERT_CALL);
    if (record->version != CONVERT_OLD_CALLED_VERSION || !tail_zero(record->payload)) {
        return convert_fail(frame, CONVERT_CALL);
    }
    run->call.person = (uint32_t)convert_load(record->payload, 4);
    run->call.toolset = (uint16_t)convert_load(record->payload + 4, 2);
    run->call.tool = (uint16_t)convert_load(record->payload + 6, 2);
    now = (int64_t)convert_load(record->payload + CONVERT_CALLED_AT_NOW, 8);
    if (convert_time_of(frame, now, &run->call_time) != CONVERT_OK) return frame->failure;
    run->called = true;
    return CONVERT_OK;
}

convert_rc convert_claimed(const convert *frame, uint16_t type, const convert_mapping **mapping) {
    uint16_t count = type == CONVERT_OLD_CALLED ? 1u : 0u;
    *mapping = NULL;
    for (uint16_t index = 0; index < frame->config.mapping_count; index++) {
        if (!frame->config.mappings[index].claims(type)) continue;
        count++;
        if (*mapping == NULL) *mapping = &frame->config.mappings[index];
    }
    if (count == 0) return CONVERT_UNMAPPED;
    return count == 1u ? CONVERT_OK : CONVERT_CLAIMS;
}

static void note_record(convert *frame, const convert_old *record) {
    frame->report.old_seq = record->seq;
    frame->report.old_type = record->type;
    frame->report.old_offset = record->offset;
}

convert_rc convert_record(convert *frame, const convert_old *record) {
    const convert_mapping *mapping = NULL;
    convert_rc claimed;
    if (!frame->run.open || record->corr != frame->run.corr) {
        convert_rc result = convert_end_run(frame);
        if (result != CONVERT_OK) return result;
        convert_begin_run(frame, record->corr, record->corr == 0);
    }
    note_record(frame, record);
    frame->run.records++;
    claimed = convert_claimed(frame, record->type, &mapping);
    if (claimed != CONVERT_OK) return convert_fail(frame, claimed);
    if (record->type == CONVERT_OLD_CALLED) return take_call(frame, record);
    return settled(frame, mapping->record(mapping->context, record, frame));
}
