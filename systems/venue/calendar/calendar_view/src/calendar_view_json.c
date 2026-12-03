#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

enum { ESCAPE_BYTES = 6, URL_BYTES = VENUE_CALENDAR_BRAND_URL + VENUE_CALENDAR_TEXT };

void calendar_view_put_json_literal(rows *builder, const calendar_view_subject *subject, const char *literal) {
    if (!*subject->invalid) rows_literal(builder, literal);
}

static void calendar_view_put_escape(rows *builder, unsigned char byte) {
    static const char digits[] = "0123456789abcdef";
    char escape[ESCAPE_BYTES] = {'\\', 'u', '0', '0', digits[byte >> 4], digits[byte & 15u]};
    if (byte == '"') {
        rows_literal(builder, "\\\"");
    } else if (byte == '\\') {
        rows_literal(builder, "\\\\");
    } else {
        rows_text(builder, CALENDAR_VIEW_KEY_JSON, (core_str_t){escape, sizeof escape});
    }
}

static void calendar_view_put_run(rows *builder, core_str_t text, size_t first, size_t end) {
    if (end > first) rows_text(builder, CALENDAR_VIEW_KEY_JSON, (core_str_t){text.ptr + first, end - first});
}

static void calendar_view_put_escaped(rows *builder, core_str_t text) {
    size_t run = 0;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (byte >= 0x20u && byte != '"' && byte != '\\') continue;
        calendar_view_put_run(builder, text, run, index);
        calendar_view_put_escape(builder, byte);
        run = index + 1u;
    }
    calendar_view_put_run(builder, text, run, text.len);
}

void calendar_view_put_json_string(rows *builder, const calendar_view_subject *subject, core_str_t text) {
    if (*subject->invalid) return;
    if (!calendar_view_valid_utf8(text) && rows_shown(builder) < ROWS_TEXT_MAX) {
        *subject->invalid = true;
        return;
    }
    rows_literal(builder, "\"");
    calendar_view_put_escaped(builder, text);
    rows_literal(builder, "\"");
}

static void calendar_view_put_member(rows *builder, const calendar_view_subject *subject, const char *key, core_str_t text) {
    calendar_view_put_json_literal(builder, subject, key);
    calendar_view_put_json_string(builder, subject, text);
}

static void calendar_view_put_time_member(rows *builder, const char *key, int64_t seconds) {
    char iso[CALENDAR_VIEW_ISO_BYTES];
    calendar_view_iso(iso, seconds);
    rows_literal(builder, key);
    rows_literal(builder, "\"");
    rows_text(builder, CALENDAR_VIEW_KEY_TIME, (core_str_t){iso, sizeof iso});
    rows_literal(builder, "\"");
}

static void calendar_view_put_url(rows *builder, const calendar_view_subject *subject, const venue_calendar_brand *brand,
                                  const venue_calendar_entry *entry) {
    char url[URL_BYTES];
    core_str_t base = brand == NULL ? (core_str_t){NULL, 0} : calendar_view_padded(brand->url_base, sizeof brand->url_base);
    core_str_t slug = calendar_view_padded(entry->slug, sizeof entry->slug);
    if (base.len == 0 || slug.len == 0) return;
    memcpy(url, base.ptr, base.len);
    memcpy(url + base.len, slug.ptr, slug.len);
    calendar_view_put_member(builder, subject, ",\"url\":", (core_str_t){url, base.len + slug.len});
}

static const char *calendar_view_kind_word(uint8_t kind) {
    if (kind == 1) return "party";
    if (kind == 2) return "social";
    if (kind == 3) return "education";
    return "none";
}

static void calendar_view_put_kind(rows *builder, const calendar_view_subject *subject, const calendar_event_set *core) {
    calendar_view_put_json_literal(builder, subject, ",\"kind\":\"");
    calendar_view_put_json_literal(builder, subject, calendar_view_kind_word(core->kind));
    calendar_view_put_json_literal(builder, subject, "\",\"sold_out\":");
    calendar_view_put_json_literal(builder, subject, (core->flags & 1u) != 0u ? "true" : "false");
}

static void calendar_view_put_event(rows *builder, const calendar_view_subject *subject, const venue_calendar_entry *entry,
                                    bool first) {
    const venue_calendar_brand *brand = calendar_view_brand_record(subject->calendar, entry->core.brand);
    core_str_t brand_name = brand == NULL ? (core_str_t){NULL, 0} : calendar_view_padded(brand->name, sizeof brand->name);
    calendar_view_put_member(builder, subject, first ? "{\"name\":" : ",{\"name\":",
                             calendar_view_padded(entry->name, sizeof entry->name));
    if (*subject->invalid) return;
    calendar_view_put_time_member(builder, ",\"start_utc\":", entry->core.start_utc);
    calendar_view_put_time_member(builder, ",\"end_utc\":", entry->core.end_utc);
    calendar_view_put_member(builder, subject, ",\"brand\":", brand_name);
    calendar_view_put_kind(builder, subject, &entry->core);
    calendar_view_put_url(builder, subject, brand, entry);
    calendar_view_put_json_literal(builder, subject, "}");
}

static void calendar_view_put_head(rows *builder, const calendar_view_subject *subject, size_t count) {
    char iso[CALENDAR_VIEW_ISO_BYTES];
    calendar_view_iso(iso, subject->now_utc);
    rows_literal(builder, "{\"now_utc\":\"");
    rows_text(builder, CALENDAR_VIEW_KEY_TIME, (core_str_t){iso, sizeof iso});
    rows_literal(builder, "\",\"count\":");
    rows_unsigned(builder, CALENDAR_VIEW_KEY_COUNT, count);
    rows_literal(builder, ",\"events\":[");
}

void calendar_view_fill_upcoming(rows *builder, const void *subject) {
    const calendar_view_subject *view_subject = subject;
    venue_calendar_filter filter = {.now_utc = view_subject->now_utc, .brand = view_subject->answered->brand};
    size_t count = venue_calendar_upcoming(view_subject->calendar, &filter, view_subject->scratch->events,
                                           view_subject->answered->limit);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_JSON);
    calendar_view_put_head(builder, view_subject, count);
    for (size_t index = 0; index < count && !*view_subject->invalid; index++) {
        calendar_view_put_event(builder, view_subject, view_subject->scratch->events[index], index == 0);
    }
    calendar_view_put_json_literal(builder, view_subject, "]}");
}
