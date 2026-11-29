#include "systems/club/reservations/resv/resv.h"

size_t resv_list_event(const resv_slice_t *s, const uint8_t event[16], bool with_cancelled, resv_view_t *out,
                       size_t cap) {
    (void)s;
    (void)event;
    (void)with_cancelled;
    (void)out;
    (void)cap;
    return 0;
}

bool resv_view(const resv_slice_t *s, const uint8_t id[16], resv_view_t *out) {
    (void)s;
    (void)id;
    (void)out;
    return false;
}

core_str_t resv_view_text(const resv_slice_t *s, const resv_texts_t *t, const uint8_t id[16], uint8_t field) {
    (void)s;
    (void)t;
    (void)id;
    (void)field;
    return (core_str_t){NULL, 0};
}

size_t resv_history(const resv_slice_t *s, const uint8_t id[16], const resv_change_t **out, size_t cap) {
    (void)s;
    (void)id;
    (void)out;
    (void)cap;
    return 0;
}

const resv_change_t *resv_change(const resv_slice_t *s, uint32_t change) {
    (void)s;
    (void)change;
    return NULL;
}

bool resv_next_change(const resv_slice_t *s, const resv_texts_t *t, resv_outbound_t *out) {
    (void)s;
    (void)t;
    (void)out;
    return false;
}

bool resv_outbound(const resv_slice_t *s, const resv_texts_t *t, uint32_t change, resv_outbound_t *out) {
    (void)s;
    (void)t;
    (void)change;
    (void)out;
    return false;
}

void resv_counts(const resv_slice_t *s, resv_counts_t *out) {
    (void)s;
    (void)out;
}

size_t resv_record_ids(const resv_slice_t *s, const uint8_t after[16], uint8_t out[][16], size_t cap) {
    (void)s;
    (void)after;
    (void)out;
    (void)cap;
    return 0;
}
