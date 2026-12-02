#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evreplay/src/evreplay_internal.h"

static bool is_stream(const rawfile_record *record) {
    return record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
}

evreplay_rc evreplay_fail(evreplay *replay, evreplay_rc result, const rawfile_record *record) {
    replay->report.offset = record->offset;
    replay->report.byte = 0;
    replay->report.system = record->system > 0 ? (uint16_t)(record->system - 1u) : (uint16_t)EVREPLAY_NO_SYSTEM;
    replay->report.step_seq = is_stream(record) ? record->head.seq : 0;
    return result;
}

evreplay_rc evreplay_differ(evreplay *replay, uint64_t offset, uint32_t byte) {
    replay->report.offset = offset;
    replay->report.byte = byte;
    return EVREPLAY_DIFFERENT;
}

evreplay_rc evreplay_of_link(evlink_rc result) {
    if (result == EVLINK_CATALOG) return EVREPLAY_CATALOG;
    if (result == EVLINK_SYSTEMS) return EVREPLAY_SYSTEMS;
    if (result == EVLINK_ORDER) return EVREPLAY_SEQUENCE;
    if (result == EVLINK_CORRUPT) return EVREPLAY_CORRUPT;
    if (result == EVLINK_IO) return EVREPLAY_IO;
    return EVREPLAY_LINK;
}

evreplay_rc evreplay_of_file(rawfile_rc result) {
    if (result == RAWFILE_MISSING) return EVREPLAY_MISSING;
    if (result == RAWFILE_POISONED) return EVREPLAY_POISONED;
    if (result == RAWFILE_CORRUPT) return EVREPLAY_CORRUPT;
    if (result == RAWFILE_ARG) return EVREPLAY_ARG;
    return EVREPLAY_IO;
}

uint16_t evreplay_load16(const unsigned char *bytes) {
    return (uint16_t)((uint16_t)bytes[0] | (uint16_t)((uint16_t)bytes[1] << 8));
}

uint64_t evreplay_load64(const unsigned char *bytes) {
    uint64_t value = 0;
    uint32_t index;
    for (index = 0; index < 8; index++) value |= (uint64_t)bytes[index] << (8u * index);
    return value;
}
