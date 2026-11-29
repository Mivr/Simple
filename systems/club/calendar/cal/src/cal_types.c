#include <string.h>

#include "systems/club/calendar/cal/src/cal_internal.h"

const ev_type_t cal_types[] = {
    {CAL_PUT_EVENT, CAL_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(cal_event_core_t), "cal.put_event"},
    {CAL_PUT_NAME, CAL_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(cal_event_text_t), "cal.put_name"},
    {CAL_PUT_SLUG, CAL_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(cal_event_text_t), "cal.put_slug"},
    {CAL_PUT_BRAND, CAL_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(cal_brand_t), "cal.put_brand"},
    {CAL_DROP_EVENT, CAL_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(cal_event_id_t), "cal.drop_event"},
    {CAL_EVENT_SET, CAL_TYPE_VERSION, EV_DURABLE, 0, sizeof(cal_event_core_t), "cal.event_set"},
    {CAL_EVENT_NAMED, CAL_TYPE_VERSION, EV_DURABLE, 0, sizeof(cal_event_text_t), "cal.event_named"},
    {CAL_EVENT_SLUGGED, CAL_TYPE_VERSION, EV_DURABLE, 0, sizeof(cal_event_text_t), "cal.event_slugged"},
    {CAL_BRAND_SET, CAL_TYPE_VERSION, EV_DURABLE, 0, sizeof(cal_brand_t), "cal.brand_set"},
    {CAL_EVENT_REMOVED, CAL_TYPE_VERSION, EV_DURABLE, 0, sizeof(cal_event_id_t), "cal.event_removed"},
    {CAL_REJECTED, CAL_TYPE_VERSION, EV_DURABLE, 0, sizeof(cal_rejected_t), "cal.rejected"},
};

const size_t cal_n_types = sizeof(cal_types) / sizeof(cal_types[0]);

_Static_assert(sizeof(cal_types) / sizeof(cal_types[0]) == CAL_TYPE_ROWS, "five commands and six facts");

const ev_type_t *cal_row(uint16_t id) {
    size_t i;
    for (i = 0; i < sizeof(cal_types) / sizeof(cal_types[0]); i++) {
        if (cal_types[i].id == id) return &cal_types[i];
    }
    return NULL;
}

uint32_t cal_find(const cal_slice_t *s, const uint8_t *id) {
    uint32_t i;
    for (i = 0; i < CAL_EVENTS_CAP; i++) {
        if (s->ev[i].used && memcmp(s->ev[i].core.id, id, sizeof s->ev[i].core.id) == 0) return i;
    }
    return CAL_NOT_FOUND;
}

bool cal_is_full(const cal_slice_t *s) {
    return s->n_events >= CAL_EVENTS_CAP;
}
