#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/front/src/front_convert_internal.h"

enum { WORD_BYTES = 4, BYTE_BITS = 8 };

static uint32_t word_at(const uint8_t *bytes) {
    uint32_t value = 0;
    for (uint32_t index = 0; index < WORD_BYTES; index++) value |= (uint32_t)bytes[index] << (BYTE_BITS * index);
    return value;
}

static bool viva_pair(const old_notify_opened_t *old, int32_t *night) {
    const unsigned char *rest = old->subject + VIVA_SYNC_SUBJECT_USED_BYTES;
    uint32_t bits;
    if (old->kind != VIVA_NOTIFY_ADAPTER_FAILING || word_at(old->subject) != VIVA_SYNC_ADAPTER) return false;
    if (!front_convert_zero(rest, OLD_NOTIFY_SUBJECT_BYTES - VIVA_SYNC_SUBJECT_USED_BYTES)) return false;
    bits = word_at(old->subject + VIVA_SYNC_SUBJECT_NIGHT_AT);
    memcpy(night, &bits, sizeof *night);
    return true;
}

static bool night_known(const front_convert *front, int32_t night) {
    uint32_t count = front->viva_count < FRONT_CONVERT_VIVA_NIGHTS ? front->viva_count : FRONT_CONVERT_VIVA_NIGHTS;
    for (uint32_t index = 0; index < count; index++) {
        if (front->viva_nights[index] == night) return true;
    }
    return false;
}

bool front_convert_viva_room(front_convert *front, const old_notify_opened_t *old) {
    int32_t night = 0;
    if (!viva_pair(old, &night) || night_known(front, night)) return true;
    if (front->viva_count >= FRONT_CONVERT_VIVA_NIGHTS) return false;
    front->viva_nights[front->viva_count] = night;
    front->viva_count++;
    return true;
}
