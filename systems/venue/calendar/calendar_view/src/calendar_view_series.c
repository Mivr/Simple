#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

size_t calendar_view_listed_series(const calendar_view_subject *subject) {
    const venue_calendar_series_entry **series = subject->scratch->series;
    size_t count = venue_calendar_series_list(subject->calendar, series, CALENDAR_VIEW_SERIES_CAP);
    size_t kept = 0;
    for (size_t index = 0; index < count; index++) {
        if (venue_calendar_series(subject->calendar, series[index]->series_id) == series[index]) series[kept++] = series[index];
    }
    return kept;
}

static bool calendar_view_put_series_line(rows *builder, const calendar_view_subject *subject,
                                          const venue_calendar_series_entry *series) {
    core_str_t name = calendar_view_padded(series->name, sizeof series->name);
    size_t upcoming = venue_calendar_series_upcoming(subject->calendar, series->series_id, subject->now_utc);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_LINE);
    if (!calendar_view_put_plain(builder, CALENDAR_VIEW_KEY_NAME, name)) return false;
    rows_literal(builder, " | upcoming: ");
    rows_unsigned(builder, CALENDAR_VIEW_KEY_UPCOMING, upcoming);
    rows_literal(builder, " | id: ");
    words_put_uuid(builder, CALENDAR_VIEW_KEY_ID, series->series_id);
    rows_literal(builder, "\n");
    return true;
}

void calendar_view_fill_series(rows *builder, const void *subject) {
    const calendar_view_subject *view_subject = subject;
    size_t count = calendar_view_listed_series(view_subject);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_HEAD);
    words_put_count(builder, CALENDAR_VIEW_KEY_COUNT, count, &(words_noun){"series.\n", "series.\n"});
    for (size_t index = 0; index < count; index++) {
        if (calendar_view_put_series_line(builder, view_subject, view_subject->scratch->series[index])) continue;
        *view_subject->invalid = true;
        return;
    }
}
