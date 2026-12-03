#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/calendar/cal/src/cal_glue.h"

static void cal_thunk_put_event(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    calendar_put_event event;
    memcpy(&event, payload, sizeof event);
    cal_on_put_event(view, head, &event, out);
}

static void cal_thunk_put_name(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    calendar_put_name event;
    memcpy(&event, payload, sizeof event);
    cal_on_put_name(view, head, &event, out);
}

static void cal_thunk_put_slug(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    calendar_put_name event;
    memcpy(&event, payload, sizeof event);
    cal_on_put_slug(view, head, &event, out);
}

static void cal_thunk_put_brand(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    calendar_put_brand event;
    memcpy(&event, payload, sizeof event);
    cal_on_put_brand(view, head, &event, out);
}

static void cal_thunk_drop_event(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    calendar_drop_event event;
    memcpy(&event, payload, sizeof event);
    cal_on_drop_event(view, head, &event, out);
}

static void cal_thunk_put_event_series(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    calendar_put_event_series event;
    memcpy(&event, payload, sizeof event);
    cal_on_put_event_series(view, head, &event, out);
}

static void cal_thunk_put_series(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    calendar_put_series event;
    memcpy(&event, payload, sizeof event);
    cal_on_put_series(view, head, &event, out);
}

static void cal_thunk_drop_series(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    calendar_drop_series event;
    memcpy(&event, payload, sizeof event);
    cal_on_drop_series(view, head, &event, out);
}

static void cal_thunk_drop_event_gap(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    calendar_drop_event_gap event;
    memcpy(&event, payload, sizeof event);
    cal_on_drop_event_gap(view, head, &event, out);
}

static void cal_thunk_drop_series_gap(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    calendar_drop_event_gap event;
    memcpy(&event, payload, sizeof event);
    cal_on_drop_series_gap(view, head, &event, out);
}

static const ev_emit cal_put_event_emits[] = {
    {.kind = CALENDAR_EVENT_SET, .most = 1, .entry = &calendar_event_set_entry},
    {.kind = CALENDAR_REJECTED, .most = 1, .entry = &calendar_rejected_entry},
};

static const ev_emit cal_put_name_emits[] = {
    {.kind = CALENDAR_EVENT_NAMED, .most = 1, .entry = &calendar_event_named_entry},
    {.kind = CALENDAR_REJECTED, .most = 1, .entry = &calendar_rejected_entry},
};

static const ev_emit cal_put_slug_emits[] = {
    {.kind = CALENDAR_EVENT_SLUGGED, .most = 1, .entry = &calendar_event_slugged_entry},
    {.kind = CALENDAR_REJECTED, .most = 1, .entry = &calendar_rejected_entry},
};

static const ev_emit cal_put_brand_emits[] = {
    {.kind = CALENDAR_BRAND_SET, .most = 1, .entry = &calendar_brand_set_entry},
    {.kind = CALENDAR_REJECTED, .most = 1, .entry = &calendar_rejected_entry},
};

static const ev_emit cal_drop_event_emits[] = {
    {.kind = CALENDAR_EVENT_REMOVED, .most = 1, .entry = &calendar_event_removed_entry},
};

static const ev_emit cal_put_event_series_emits[] = {
    {.kind = CALENDAR_EVENT_SERIES_SET, .most = 1, .entry = &calendar_event_series_set_entry},
    {.kind = CALENDAR_REJECTED, .most = 1, .entry = &calendar_rejected_entry},
};

static const ev_emit cal_put_series_emits[] = {
    {.kind = CALENDAR_SERIES_SET, .most = 1, .entry = &calendar_series_set_entry},
    {.kind = CALENDAR_REJECTED, .most = 1, .entry = &calendar_rejected_entry},
};

static const ev_emit cal_drop_series_emits[] = {
    {.kind = CALENDAR_SERIES_REMOVED, .most = 1, .entry = &calendar_series_removed_entry},
};

static const ev_emit cal_drop_event_gap_emits[] = {
    {.kind = CALENDAR_EVENT_REMOVED, .most = CAL_REMOVES_MAX, .entry = &calendar_event_removed_entry},
    {.kind = CALENDAR_REJECTED, .most = 1, .entry = &calendar_rejected_entry},
};

static const ev_emit cal_drop_series_gap_emits[] = {
    {.kind = CALENDAR_SERIES_REMOVED, .most = CAL_REMOVES_MAX, .entry = &calendar_series_removed_entry},
    {.kind = CALENDAR_REJECTED, .most = 1, .entry = &calendar_rejected_entry},
};

static const ev_handler cal_handlers[] = {
    {.kind = CALENDAR_PUT_EVENT, .least = sizeof(calendar_put_event), .entry = &calendar_put_event_entry,
     .handle = cal_thunk_put_event, .emits = cal_put_event_emits,
     .emit_count = sizeof cal_put_event_emits / sizeof cal_put_event_emits[0]},
    {.kind = CALENDAR_PUT_NAME, .least = sizeof(calendar_put_name), .entry = &calendar_put_name_entry,
     .handle = cal_thunk_put_name, .emits = cal_put_name_emits,
     .emit_count = sizeof cal_put_name_emits / sizeof cal_put_name_emits[0]},
    {.kind = CALENDAR_PUT_SLUG, .least = sizeof(calendar_put_name), .entry = &calendar_put_slug_entry,
     .handle = cal_thunk_put_slug, .emits = cal_put_slug_emits,
     .emit_count = sizeof cal_put_slug_emits / sizeof cal_put_slug_emits[0]},
    {.kind = CALENDAR_PUT_BRAND, .least = sizeof(calendar_put_brand), .entry = &calendar_put_brand_entry,
     .handle = cal_thunk_put_brand, .emits = cal_put_brand_emits,
     .emit_count = sizeof cal_put_brand_emits / sizeof cal_put_brand_emits[0]},
    {.kind = CALENDAR_DROP_EVENT, .least = sizeof(calendar_drop_event), .entry = &calendar_drop_event_entry,
     .handle = cal_thunk_drop_event, .emits = cal_drop_event_emits,
     .emit_count = sizeof cal_drop_event_emits / sizeof cal_drop_event_emits[0]},
    {.kind = CALENDAR_PUT_EVENT_SERIES, .least = sizeof(calendar_put_event_series), .entry = &calendar_put_event_series_entry,
     .handle = cal_thunk_put_event_series, .emits = cal_put_event_series_emits,
     .emit_count = sizeof cal_put_event_series_emits / sizeof cal_put_event_series_emits[0]},
    {.kind = CALENDAR_PUT_SERIES, .least = sizeof(calendar_put_series), .entry = &calendar_put_series_entry,
     .handle = cal_thunk_put_series, .emits = cal_put_series_emits,
     .emit_count = sizeof cal_put_series_emits / sizeof cal_put_series_emits[0]},
    {.kind = CALENDAR_DROP_SERIES, .least = sizeof(calendar_drop_series), .entry = &calendar_drop_series_entry,
     .handle = cal_thunk_drop_series, .emits = cal_drop_series_emits,
     .emit_count = sizeof cal_drop_series_emits / sizeof cal_drop_series_emits[0]},
    {.kind = CALENDAR_DROP_EVENT_GAP, .least = sizeof(calendar_drop_event_gap), .entry = &calendar_drop_event_gap_entry,
     .handle = cal_thunk_drop_event_gap, .emits = cal_drop_event_gap_emits,
     .emit_count = sizeof cal_drop_event_gap_emits / sizeof cal_drop_event_gap_emits[0]},
    {.kind = CALENDAR_DROP_SERIES_GAP, .least = sizeof(calendar_drop_event_gap), .entry = &calendar_drop_series_gap_entry,
     .handle = cal_thunk_drop_series_gap, .emits = cal_drop_series_gap_emits,
     .emit_count = sizeof cal_drop_series_gap_emits / sizeof cal_drop_series_gap_emits[0]},
};

static const ev_read cal_reads[] = {
    {.selector = "venue.calendar", .bytes = sizeof(venue_calendar_calendar)},
};

const ev_module cal_module = {
    .name = "calendar.cal",
    .handlers = cal_handlers,
    .handler_count = sizeof cal_handlers / sizeof cal_handlers[0],
    .reads = cal_reads,
    .read_count = sizeof cal_reads / sizeof cal_reads[0],
    .state_bytes = 0,
};

const venue_calendar_calendar *cal_read_calendar(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(venue_calendar_calendar));
}

bool cal_emit_calendar_event_set(ev_out *out, const calendar_event_set *event) {
    unsigned char *payload = ev_reserve(out, CALENDAR_EVENT_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *cal_emit_calendar_event_named(ev_out *out, const calendar_put_name *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CALENDAR_EVENT_NAMED, CALENDAR_TEXT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *cal_emit_calendar_event_slugged(ev_out *out, const calendar_put_name *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CALENDAR_EVENT_SLUGGED, CALENDAR_TEXT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *cal_emit_calendar_brand_set(ev_out *out, const calendar_brand_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CALENDAR_BRAND_SET, CALENDAR_BRAND_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool cal_emit_calendar_event_removed(ev_out *out, const calendar_drop_event *event) {
    unsigned char *payload = ev_reserve(out, CALENDAR_EVENT_REMOVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool cal_emit_calendar_rejected(ev_out *out, const calendar_rejected *event) {
    unsigned char *payload = ev_reserve(out, CALENDAR_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool cal_emit_calendar_event_series_set(ev_out *out, const calendar_put_event_series *event) {
    unsigned char *payload = ev_reserve(out, CALENDAR_EVENT_SERIES_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *cal_emit_calendar_series_set(ev_out *out, const calendar_put_series *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CALENDAR_SERIES_SET, CALENDAR_SERIES_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool cal_emit_calendar_series_removed(ev_out *out, const calendar_drop_series *event) {
    unsigned char *payload = ev_reserve(out, CALENDAR_SERIES_REMOVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
