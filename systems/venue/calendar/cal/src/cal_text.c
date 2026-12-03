#include <string.h>

#include "systems/venue/calendar/cal/src/cal_glue.h"

bool cal_tail_text(const ev_view *view, uint32_t bytes, core_str_t *text) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    *text = (core_str_t){NULL, 0};
    if (bytes > VENUE_CALENDAR_TEXT || tail_bytes != bytes || (tail == NULL && bytes != 0u)) return false;
    *text = (core_str_t){(const char *)tail, bytes};
    return true;
}

bool cal_brand_tail(const ev_view *view, const calendar_put_brand *event, core_str_t *name, core_str_t *url) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    uint32_t wanted = (uint32_t)event->name_bytes + event->url_bytes;
    *name = (core_str_t){NULL, 0};
    *url = (core_str_t){NULL, 0};
    if (event->name_bytes > VENUE_CALENDAR_BRAND_NAME || event->url_bytes > VENUE_CALENDAR_BRAND_URL) return false;
    if (tail_bytes != wanted || (tail == NULL && wanted != 0u)) return false;
    if (wanted == 0u) return true;
    *name = (core_str_t){(const char *)tail, event->name_bytes};
    *url = (core_str_t){(const char *)tail + event->name_bytes, event->url_bytes};
    return true;
}

bool cal_emit_text_fact(ev_out *out, const calendar_put_name *event, core_str_t text, bool slug) {
    unsigned char *tail = slug ? cal_emit_calendar_event_slugged(out, event, (uint32_t)text.len)
                               : cal_emit_calendar_event_named(out, event, (uint32_t)text.len);
    if (tail == NULL) return false;
    if (text.len > 0) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
    return true;
}
