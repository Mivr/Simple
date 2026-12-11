#ifndef TOOLS_CONVERT_FRONT_SRC_FRONT_CONVERT_INTERNAL_H
#define TOOLS_CONVERT_FRONT_SRC_FRONT_CONVERT_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/outside/viva/viva_sync/viva_sync.h"
#include "tools/convert/front/front_convert.h"

typedef struct front_convert_out {
    uint16_t kind;
    uint32_t bytes;
    convert_time time;
    int64_t when;
} front_convert_out;

typedef struct front_convert_fault {
    uint16_t kind;
    const char *field;
    uint64_t value;
    bool in_tail;
} front_convert_fault;

_Static_assert(FRONT_CONVERT_PAYLOAD_BYTES == sizeof(notify_done) + NOTIFY_NOTE_MAX, "the payload holds the longest done");
_Static_assert(sizeof(front_convert) % 8u == 0, "the context keeps its alignment");
_Static_assert(OLD_NOTIFY_NOTE_MAX == NOTIFY_NOTE_MAX, "the note limit is the same");
_Static_assert(FRONT_CONVERT_VIVA_NIGHTS == VIVA_SYNC_RAISED_CAP, "the converter accepts what viva_sync's raised book holds");
_Static_assert(OLD_NOTIFY_NOTE_POOL == ALERTS_NOTE_POOL, "the note pool is the same");
_Static_assert(OLD_NOTIFY_TITLE_BYTES == NOTIFY_TITLE_MAX, "the title limit is the same");
_Static_assert(sizeof(old_notify_part_t) == sizeof(textparts_part_t), "an old part is a textparts part");

bool front_convert_zero(const unsigned char *bytes, uint32_t count);
convert_rc front_convert_stop(const front_convert *front, convert *frame, const front_convert_fault *fault);
convert_rc front_convert_emit(front_convert *front, convert *frame, const front_convert_out *out);

bool front_convert_viva_room(front_convert *front, const old_notify_opened_t *old);
convert_rc front_convert_opened(front_convert *front, const convert_old *record, convert *frame);
convert_rc front_convert_refused(front_convert *front, const convert_old *record, convert *frame);
convert_rc front_convert_done(front_convert *front, const convert_old *record, convert *frame);
convert_rc front_convert_part(front_convert *front, const convert_old *record, convert *frame);
convert_rc front_convert_cut(front_convert *front, convert *frame);

#endif
