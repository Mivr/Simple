#include <string.h>

#include "systems/outside/d1/d1_parse/src/d1_parse_glue.h"

typedef unsigned char *(*tail_put_fn)(ev_out *out, const void *fixed, uint32_t tail_bytes);
typedef bool (*fixed_put_fn)(ev_out *out, const void *fixed);

static unsigned char *put_name(ev_out *out, const void *fixed, uint32_t tail_bytes) {
    return d1_parse_emit_calendar_put_name(out, fixed, tail_bytes);
}

static unsigned char *put_slug(ev_out *out, const void *fixed, uint32_t tail_bytes) {
    return d1_parse_emit_calendar_put_slug(out, fixed, tail_bytes);
}

static unsigned char *put_brand(ev_out *out, const void *fixed, uint32_t tail_bytes) {
    return d1_parse_emit_calendar_put_brand(out, fixed, tail_bytes);
}

static unsigned char *put_series(ev_out *out, const void *fixed, uint32_t tail_bytes) {
    return d1_parse_emit_calendar_put_series(out, fixed, tail_bytes);
}

static unsigned char *put_resv(ev_out *out, const void *fixed, uint32_t tail_bytes) {
    return d1_parse_emit_reservations_put(out, fixed, tail_bytes);
}

static bool put_event(ev_out *out, const void *fixed) { return d1_parse_emit_calendar_put_event(out, fixed); }

static bool put_event_series(ev_out *out, const void *fixed) {
    return d1_parse_emit_calendar_put_event_series(out, fixed);
}

static bool put_event_gap(ev_out *out, const void *fixed) { return d1_parse_emit_calendar_drop_event_gap(out, fixed); }

static bool put_series_gap(ev_out *out, const void *fixed) {
    return d1_parse_emit_calendar_drop_series_gap(out, fixed);
}

static bool put_cancelled(ev_out *out, const void *fixed) {
    return d1_parse_emit_reservations_put_cancelled(out, fixed);
}

static bool put_drop(ev_out *out, const void *fixed) { return d1_parse_emit_reservations_drop(out, fixed); }

static const tail_put_fn tail_puts[D1_PARSE_PUTS] = {
    [D1_PARSE_PUT_NAME] = put_name,     [D1_PARSE_PUT_SLUG] = put_slug, [D1_PARSE_PUT_BRAND] = put_brand,
    [D1_PARSE_PUT_SERIES] = put_series, [D1_PARSE_PUT_RESV] = put_resv};

static const fixed_put_fn fixed_puts[D1_PARSE_PUTS] = {
    [D1_PARSE_PUT_EVENT] = put_event,           [D1_PARSE_PUT_EVENT_SERIES] = put_event_series,
    [D1_PARSE_PUT_EVENT_GAP] = put_event_gap,   [D1_PARSE_PUT_SERIES_GAP] = put_series_gap,
    [D1_PARSE_PUT_CANCELLED] = put_cancelled, [D1_PARSE_PUT_DROP] = put_drop};

bool d1_parse_put(ev_out *out, int put, const void *fixed, const void *tail, uint32_t tail_bytes) {
    unsigned char *place;
    if (put < 0 || put >= D1_PARSE_PUTS) return false;
    if (fixed_puts[put] != NULL) return fixed_puts[put](out, fixed);
    place = tail_puts[put](out, fixed, tail_bytes);
    if (place == NULL) return false;
    if (tail_bytes > 0) memcpy(place, tail, tail_bytes);
    ev_commit(out);
    return true;
}
