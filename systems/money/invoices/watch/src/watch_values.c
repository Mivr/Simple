#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/watch/src/watch_inner.h"

enum { NUMBER_BYTES = 4, BYTE_BITS = 8 };

bool watch_invoice_valid(uint32_t invoice) {
    return invoice >= 1u && invoice <= WATCH_INVOICES_CAP;
}

void watch_subject_put(uint8_t subject[INVOICES_SUBJECT_BYTES], uint32_t invoice) {
    memset(subject, 0, INVOICES_SUBJECT_BYTES);
    for (uint32_t index = 0; index < NUMBER_BYTES; index++) subject[index] = (uint8_t)(invoice >> (BYTE_BITS * index));
}

bool watch_subject_get(const uint8_t subject[INVOICES_SUBJECT_BYTES], uint32_t *invoice) {
    uint32_t value = 0;
    *invoice = 0;
    for (uint32_t index = NUMBER_BYTES; index < INVOICES_SUBJECT_BYTES; index++) {
        if (subject[index] != 0) return false;
    }
    for (uint32_t index = 0; index < NUMBER_BYTES; index++) value |= (uint32_t)subject[index] << (BYTE_BITS * index);
    *invoice = value;
    return watch_invoice_valid(value);
}

watch_scene_state watch_now_s(int64_t time_us, int64_t *now_s) {
    *now_s = 0;
    if (time_us == INT64_MIN) return WATCH_SCENE_UNKNOWN;
    if (time_us < WATCH_MICROSECONDS) return WATCH_SCENE_NONE;
    *now_s = time_us / WATCH_MICROSECONDS;
    return *now_s <= (int64_t)UINT32_MAX ? WATCH_SCENE_OPEN : WATCH_SCENE_NONE;
}
