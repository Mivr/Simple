#include <string.h>

#include "systems/venue/calendar/cal/src/cal_glue.h"

static bool brand_unchanged(const venue_calendar_calendar *calendar, uint8_t brand, core_str_t name, core_str_t url) {
    const venue_calendar_brand *stored = venue_calendar_brand_of(calendar, brand);
    if (stored == NULL || stored->brand != brand) return false;
    return cal_padded_equal(stored->name, sizeof stored->name, name) &&
           cal_padded_equal(stored->url_base, sizeof stored->url_base, url);
}

static bool emit_brand(ev_out *out, const calendar_put_brand *event, core_str_t name, core_str_t url) {
    calendar_brand_set fact = {.brand = event->brand, .name_bytes = event->name_bytes, .url_bytes = event->url_bytes};
    unsigned char *tail = cal_emit_calendar_brand_set(out, &fact, (uint32_t)(name.len + url.len));
    if (tail == NULL) return false;
    if (name.len > 0) memcpy(tail, name.ptr, name.len);
    if (url.len > 0) memcpy(tail + name.len, url.ptr, url.len);
    ev_commit(out);
    return true;
}

void cal_on_put_brand(const ev_view *view, const ev_head *head, const calendar_put_brand *event, ev_out *out) {
    const venue_calendar_calendar *calendar = cal_read_calendar(view);
    core_str_t name;
    core_str_t url;
    uint8_t subject[CAL_ID_BYTES] = {0};
    bool shaped = cal_brand_tail(view, event, &name, &url);
    uint8_t problem = cal_brand_problem(event, name, url);
    (void)head;
    if (calendar == NULL) return;
    if (problem == CAL_NO_PROBLEM && !shaped) problem = CALENDAR_REJECTED_BAD_TEXT;
    if (problem != CAL_NO_PROBLEM) {
        subject[0] = event->brand;
        (void)cal_reject(out, subject, problem);
        return;
    }
    if (brand_unchanged(calendar, event->brand, name, url)) return;
    (void)emit_brand(out, event, name, url);
}
