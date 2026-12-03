#include <string.h>

#include "systems/outside/d1/d1_parse/src/d1_parse_glue.h"

static unsigned char *place_of(ev_out *out, int put, const void *fixed, uint32_t bytes) {
    switch (put) {
    case D1_PARSE_PUT_NAME: return d1_parse_emit_calendar_put_name(out, fixed, bytes);
    case D1_PARSE_PUT_SLUG: return d1_parse_emit_calendar_put_slug(out, fixed, bytes);
    case D1_PARSE_PUT_BRAND: return d1_parse_emit_calendar_put_brand(out, fixed, bytes);
    case D1_PARSE_PUT_SERIES: return d1_parse_emit_calendar_put_series(out, fixed, bytes);
    case D1_PARSE_PUT_RESV: return d1_parse_emit_reservations_put(out, fixed, bytes);
    default: return NULL;
    }
}

static bool put_fixed(ev_out *out, int put, const void *fixed) {
    switch (put) {
    case D1_PARSE_PUT_EVENT: return d1_parse_emit_calendar_put_event(out, fixed);
    case D1_PARSE_PUT_EVENT_SERIES: return d1_parse_emit_calendar_put_event_series(out, fixed);
    case D1_PARSE_PUT_EVENT_GAP: return d1_parse_emit_calendar_drop_event_gap(out, fixed);
    case D1_PARSE_PUT_SERIES_GAP: return d1_parse_emit_calendar_drop_series_gap(out, fixed);
    case D1_PARSE_PUT_CANCELLED: return d1_parse_emit_reservations_put_cancelled(out, fixed);
    case D1_PARSE_PUT_DROP: return d1_parse_emit_reservations_drop(out, fixed);
    default: return false;
    }
}

static bool has_tail(int put) {
    return put == D1_PARSE_PUT_NAME || put == D1_PARSE_PUT_SLUG || put == D1_PARSE_PUT_BRAND ||
           put == D1_PARSE_PUT_SERIES || put == D1_PARSE_PUT_RESV;
}

bool d1_parse_put(ev_out *out, int put, const void *fixed, core_str_t tail) {
    unsigned char *place;
    if (!has_tail(put)) return put_fixed(out, put, fixed);
    place = place_of(out, put, fixed, (uint32_t)tail.len);
    if (place == NULL) return false;
    if (tail.len > 0) memcpy(place, tail.ptr, tail.len);
    ev_commit(out);
    return true;
}
