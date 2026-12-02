#ifndef LIB_RT_EVREPLAY_SRC_EVREPLAY_INTERNAL_H
#define LIB_RT_EVREPLAY_SRC_EVREPLAY_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evreplay/evreplay.h"

enum {
    EVREPLAY_ALIGN = 8,
    EVREPLAY_FIRST_RECORD = RAWFILE_HEADER_BYTES,
    EVREPLAY_CRC_BYTES = 4,
    EVREPLAY_IMPORT_ENDED = 2,
    EVREPLAY_IMPORT_STATE_AT = 2,
    EVREPLAY_IMPORT_HEAD_BYTES = 8,
    EVREPLAY_IMPORT_SEQ_BYTES = 8,
    EVREPLAY_NO_SYSTEM = 0xFFFF
};

uint64_t evreplay_slot_bytes(uint32_t group_bytes);
unsigned char *evreplay_walk_buffer(const evreplay *replay);
unsigned char *evreplay_windows(const evreplay *replay);
unsigned char *evreplay_spare(const evreplay *replay);
uint16_t evreplay_systems(const evreplay *replay);

bool evreplay_visit(void *context, const rawfile_record *record);
evreplay_rc evreplay_after_walk(evreplay *replay);

evreplay_rc evreplay_check_stored(evreplay *replay, const rawfile_record *record);
evreplay_rc evreplay_link(evreplay *replay, const rawfile_record *record);
bool evreplay_in_range(const evreplay *replay);
evreplay_rc evreplay_unfinished_import(evreplay *replay);
evreplay_rc evreplay_pending_total(evreplay *replay);

evreplay_rc evreplay_start(evreplay *replay, const rawfile_record *record);
evreplay_rc evreplay_compare(evreplay *replay, const rawfile_record *record);

evreplay_rc evreplay_fold_stored(evreplay *replay, const rawfile_record *record);
evreplay_rc evreplay_fold_unrouted(evreplay *replay, const rawfile_record *record);
evreplay_rc evreplay_refold(evreplay *replay, uint16_t system, uint64_t end);

evreplay_rc evreplay_fail(evreplay *replay, evreplay_rc result, const rawfile_record *record);
evreplay_rc evreplay_differ(evreplay *replay, uint64_t offset, uint32_t byte);
evreplay_rc evreplay_of_link(evlink_rc result);
evreplay_rc evreplay_of_file(rawfile_rc result);
uint16_t evreplay_load16(const unsigned char *bytes);
uint64_t evreplay_load64(const unsigned char *bytes);

#endif
