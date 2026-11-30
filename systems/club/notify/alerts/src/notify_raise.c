#include "systems/club/notify/alerts/alerts.h"

static core_str_t notify_no_words(void) {
    core_str_t empty = {NULL, 0};
    return empty;
}

bool notify_kind_known(uint16_t kind) {
    (void)kind;
    return false;
}

core_str_t notify_kind_words(uint16_t kind) {
    (void)kind;
    return notify_no_words();
}

core_str_t notify_subject_words(uint16_t kind) {
    (void)kind;
    return notify_no_words();
}

bool notify_raise_ok(const notify_raise_t *raise) {
    (void)raise;
    return false;
}

bool notify_raise_make(ev_t *out, uint16_t kind, int32_t night, uint32_t raised_utc,
                       const uint8_t subject[CLUB_ID_BYTES], int64_t amount_cents, core_str_t title) {
    (void)out;
    (void)kind;
    (void)night;
    (void)raised_utc;
    (void)subject;
    (void)amount_cents;
    (void)title;
    return false;
}
