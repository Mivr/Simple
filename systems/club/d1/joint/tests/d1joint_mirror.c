#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/d1/joint/tests/d1joint.h"

enum { MILLIS = 1000, SLUG_ROOM = 96 };

static const cal_entry_t *g_entries[CAL_EVENTS_CAP];
static const cal_series_t *g_series[CAL_SERIES_CAP];

static bool same_text(core_str_t text, const char *expected) { return core_str_eq(text, core_str_from_cstr(expected)); }

static bool core_matches(const dj_row_t *row, const resv_view_t *view) {
    char table[RESV_TABLE_BYTES];
    char lang[2] = {0, 0};
    uint16_t arrival = 0;
    int64_t updated = row->updated_ms > row->created_ms ? row->updated_ms : row->created_ms;
    memset(table, 0, sizeof table);
    memcpy(table, row->table, strlen(row->table));
    if (row->lang[0] != '\0') memcpy(lang, row->lang, 2);
    if (!dj_parse_arrival(row->arrival, &arrival) || view->core.arrival_min != arrival) return false;
    if (memcmp(view->core.event, row->event, 16) != 0 || memcmp(view->core.table, table, sizeof table) != 0)
        return false;
    if (view->core.party != row->party || view->core.status != (row->cancelled ? RESV_CANCELLED : RESV_ACTIVE)) {
        return false;
    }
    if (view->core.created_utc != row->created_ms / MILLIS || view->core.updated_utc != updated / MILLIS) return false;
    return memcmp(view->core.lang, lang, 2) == 0;
}

static bool row_matches(const dj_row_t *row) {
    resv_view_t view;
    if (!resv_view(dj_resv(), row->ident, &view) || !core_matches(row, &view)) return false;
    if (row->cancelled && row->cancelled_ms > 0 && view.cancelled_utc != row->cancelled_ms / MILLIS) return false;
    for (uint8_t field = 1; field <= RESV_TEXT_FIELDS; field++) {
        if (!same_text(resv_view_text(dj_resv(), dj_texts(), row->ident, field), row->text[field - 1])) return false;
    }
    return true;
}

size_t dj_row_mismatches(void) {
    resv_counts_t counts;
    size_t wrong = 0;
    for (size_t index = 0; index < dj_site.n_rows; index++) {
        const dj_row_t *row = &dj_site.rows[index];
        resv_view_t view;
        if (row->gone)
            wrong += resv_view(dj_resv(), row->ident, &view) ? 1u : 0u;
        else
            wrong += row_matches(row) ? 0u : 1u;
    }
    resv_counts(dj_resv(), &counts);
    return wrong + (counts.records == dj_live_rows() ? 0u : 1u);
}

static size_t slug_of(const char *name, int64_t start_utc, char out[SLUG_ROOM]) {
    core_buf_t slug;
    core_str_t trimmed = core_str_trim(core_str_from_cstr(name));
    int32_t day = eutime_local_day(start_utc, CLUB_UTC_OFFSET_S);
    char date[16];
    (void)core_buf_init(&slug, out, SLUG_ROOM);
    for (size_t pos = 0; pos < trimmed.len; pos++) {
        char glyph =
            trimmed.ptr[pos] >= 'A' && trimmed.ptr[pos] <= 'Z' ? (char)(trimmed.ptr[pos] + 32) : trimmed.ptr[pos];
        bool keep = (glyph >= 'a' && glyph <= 'z') || (glyph >= '0' && glyph <= '9') || glyph == '-';
        if (glyph == ' ') glyph = '-';
        if ((keep || glyph == '-') && !(glyph == '-' && slug.len > 0 && out[slug.len - 1] == '-'))
            core_buf_put_char(&slug, glyph);
    }
    (void)eutime_day_to_text(day, date, sizeof date);
    core_buf_put_char(&slug, '-');
    core_buf_put(&slug, date + 5, 5);
    return slug.len;
}

static size_t bounded_len(const char text[CAL_TEXT]) {
    size_t len = 0;
    while (len < CAL_TEXT && text[len] != '\0') len++;
    return len;
}

static bool event_core_matches(const dj_event_t *event, const cal_entry_t *entry) {
    uint8_t kind = event->series < 0 ? 0 : dj_site.series[event->series].kind;
    uint8_t extra = event->extra == 0 ? 0 : (uint8_t)(1u << (event->extra - 1));
    return entry->core.start_utc == event->start_utc && entry->core.end_utc == event->end_utc &&
           entry->core.brand == event->brand && entry->core.extra_brands == extra &&
           entry->core.status == event->status && entry->core.kind == kind && entry->core.flags == event->sold_out;
}

static bool event_matches(const dj_event_t *event) {
    char slug[SLUG_ROOM];
    uint8_t series[16], expected[16];
    const cal_entry_t *entry = cal_event(dj_cal(), event->ident);
    core_str_t name = core_str_trim(core_str_from_cstr(event->name));
    size_t slug_len = slug_of(event->name, event->start_utc, slug);
    if (entry == NULL || entry->core.brand == 0 || !event_core_matches(event, entry)) return false;
    if (bounded_len(entry->name) != name.len || memcmp(entry->name, name.ptr, name.len) != 0) return false;
    if (bounded_len(entry->slug) != slug_len || memcmp(entry->slug, slug, slug_len) != 0) return false;
    memset(expected, 0, sizeof expected);
    if (event->series >= 0) memcpy(expected, dj_site.series[event->series].ident, 16);
    memset(series, 0, sizeof series);
    (void)cal_event_series(dj_cal(), event->ident, series);
    return memcmp(series, expected, 16) == 0;
}

static size_t series_mismatches(void) {
    size_t wrong = 0;
    for (size_t index = 0; index < dj_site.n_series; index++) {
        const cal_series_t *series = cal_series(dj_cal(), dj_site.series[index].ident);
        wrong += series != NULL && strcmp(series->name, dj_site.series[index].name) == 0 ? 0u : 1u;
    }
    return wrong + (cal_series_list(dj_cal(), g_series, CAL_SERIES_CAP) == dj_site.n_series ? 0u : 1u);
}

size_t dj_calendar_mismatches(void) {
    size_t wrong = 0, live = 0;
    for (size_t index = 0; index < dj_site.n_events; index++) {
        const dj_event_t *event = &dj_site.events[index];
        if (event->gone) {
            wrong += cal_event(dj_cal(), event->ident) != NULL ? 1u : 0u;
        } else {
            live++;
            wrong += event_matches(event) ? 0u : 1u;
        }
    }
    wrong += cal_events_between(dj_cal(), INT64_MIN, INT64_MAX, g_entries, CAL_EVENTS_CAP) == live ? 0u : 1u;
    return wrong + series_mismatches();
}
