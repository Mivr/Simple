#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_shifts/src/view_shifts_glue.h"

enum { DAY_SECONDS = 86400 };

static size_t view_shifts_append_orphan(const view_shifts_subject *subject, uint32_t person, const shifts_event *event,
                                        size_t start) {
    size_t count = view_shifts_view_of(subject, event);
    size_t kept = 0;
    for (size_t index = 0; index < count; index++) {
        if (subject->scratch->view[index].person != person) continue;
        if (start + kept < VIEW_SHIFTS_MINE_CAP) {
            subject->scratch->mine[start + kept].event = *event;
            subject->scratch->mine[start + kept].shift = subject->scratch->view[index];
        }
        kept++;
    }
    return kept;
}

static size_t view_shifts_collect_orphans(const view_shifts_subject *subject, uint32_t person, size_t start) {
    shifts_reader reader = view_shifts_reader(subject);
    size_t kept = 0;
    for (uint32_t index = 0; index < SHIFTS_EVENTS_CAP; index++) {
        const shifts_entry *entry = &subject->roster->event[index];
        shifts_event event;
        if (entry->state != SHIFTS_ENTRY_OPEN || !shifts_event_of(&reader, entry->identity, &event)) continue;
        if (event.state == SHIFTS_STATE_ORPHAN) kept += view_shifts_append_orphan(subject, person, &event, start + kept);
    }
    return kept;
}

static size_t view_shifts_collect_nights(const view_shifts_subject *subject, uint32_t person, const view_shifts_span *span) {
    shifts_reader reader = view_shifts_reader(subject);
    int64_t first = eutime_night_start_utc(span->from_night, VENUE_CALENDAR_UTC_OFFSET_S);
    int64_t last = eutime_night_start_utc(span->to_night + 1, VENUE_CALENDAR_UTC_OFFSET_S);
    shifts_query query = {.person = person, .from_utc = first - DAY_SECONDS, .to_utc = last + DAY_SECONDS};
    size_t found = shifts_of_person(&reader, &query, subject->scratch->mine, VIEW_SHIFTS_MINE_CAP);
    size_t kept = 0;
    for (size_t index = 0; index < found && index < VIEW_SHIFTS_MINE_CAP; index++) {
        int64_t start = subject->scratch->mine[index].event.start_utc;
        if (start >= first && start < last) subject->scratch->mine[kept++] = subject->scratch->mine[index];
    }
    return kept;
}

static size_t view_shifts_collect_upcoming(const view_shifts_subject *subject, uint32_t person) {
    shifts_reader reader = view_shifts_reader(subject);
    shifts_query query = {.person = person, .from_utc = subject->now_utc, .to_utc = INT64_MAX};
    size_t found = shifts_of_person(&reader, &query, subject->scratch->mine, VIEW_SHIFTS_MINE_CAP);
    subject->scratch->first = (uint32_t)(found < VIEW_SHIFTS_MINE_CAP ? found : VIEW_SHIFTS_MINE_CAP);
    subject->scratch->second = (uint32_t)view_shifts_collect_orphans(subject, person, subject->scratch->first);
    return found;
}

static bool view_shifts_person_item(const view_shifts_subject *subject, rows *builder, size_t index) {
    view_shifts_scratch *scratch = subject->scratch;
    if (index >= VIEW_SHIFTS_MINE_CAP) return false;
    if (index >= scratch->first && scratch->second_started == 0u) {
        scratch->second_started = 1;
        rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
        rows_unsigned(builder, VIEW_SHIFTS_KEY_COUNT, scratch->second);
        rows_literal(builder, " more on events no longer in the calendar:\n");
    }
    view_shifts_put_person_line(builder, subject, &scratch->mine[index]);
    return true;
}

static void view_shifts_put_person_title(rows *builder, const view_shifts_subject *subject, size_t count,
                                         const view_shifts_span *span) {
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    rows_unsigned(builder, VIEW_SHIFTS_KEY_COUNT, count);
    rows_literal(builder, span->upcoming != 0u ? " upcoming" : "");
    rows_literal(builder, count == 1u ? " shift " : " shifts ");
    rows_literal(builder, span->mine != 0u ? "for " : "of ");
    view_shifts_put_who(builder, subject, span->person);
    if (span->upcoming == 0u) {
        rows_literal(builder, span->one_night != 0u ? " on " : " from ");
        words_put_date(builder, VIEW_SHIFTS_KEY_DAY, span->from_night);
    }
    if (span->upcoming == 0u && span->one_night == 0u) {
        rows_literal(builder, " to ");
        words_put_date(builder, VIEW_SHIFTS_KEY_DAY, span->to_night);
    }
    rows_literal(builder, ".\n");
}

void view_shifts_put_person_list(rows *builder, const view_shifts_subject *subject, const view_shifts_span *span) {
    view_shifts_range range = {.offset = span->offset};
    size_t count;
    size_t shown;
    subject->scratch->second = 0;
    subject->scratch->second_started = 0;
    if (span->upcoming != 0u) {
        count = view_shifts_collect_upcoming(subject, span->person);
    } else {
        count = view_shifts_collect_nights(subject, span->person, span);
        subject->scratch->first = (uint32_t)count;
    }
    view_shifts_put_person_title(builder, subject, count, span);
    range.total = (size_t)subject->scratch->first + subject->scratch->second;
    if (range.total > VIEW_SHIFTS_MINE_CAP) range.total = VIEW_SHIFTS_MINE_CAP;
    shown = view_shifts_items(subject, builder, &range, view_shifts_person_item);
    if (range.offset < range.total) view_shifts_put_more(builder, range.total - range.offset - shown, "shifts", range.offset + shown);
    view_shifts_put_warning(builder, subject);
}

static bool view_shifts_overlap_line(const view_shifts_subject *subject, rows *builder, size_t index) {
    const shifts_person_shift *item = &subject->scratch->mine[index];
    rows_begin(builder, VIEW_SHIFTS_SHAPE_LINE);
    rows_literal(builder, "Overlap: ");
    view_shifts_put_who(builder, subject, item->shift.person);
    rows_literal(builder, " is also on ");
    view_shifts_put_key(builder, subject, item->shift.position, item->shift.slot);
    rows_literal(builder, " ");
    view_shifts_put_span(builder, item->shift.start_utc, item->shift.end_utc);
    rows_literal(builder, " at ");
    view_shifts_put_ename(builder, &item->event);
    rows_literal(builder, " on ");
    words_put_date(builder, VIEW_SHIFTS_KEY_DAY, eutime_night(item->event.start_utc, VENUE_CALENDAR_UTC_OFFSET_S));
    rows_literal(builder, " (event ");
    words_put_uuid(builder, VIEW_SHIFTS_KEY_ID, item->event.identity);
    rows_literal(builder, ").\n");
    return true;
}

static size_t view_shifts_others_only(const view_shifts_subject *subject, const shifts_event *event, size_t found) {
    size_t kept = 0;
    for (size_t index = 0; index < found && index < VIEW_SHIFTS_MINE_CAP; index++) {
        if (memcmp(subject->scratch->mine[index].event.identity, event->identity, STAFF_ID_BYTES) == 0) continue;
        subject->scratch->mine[kept++] = subject->scratch->mine[index];
    }
    return kept;
}

static bool view_shifts_find_shift(const view_shifts_subject *subject, const shifts_event *event, shifts_place place,
                                   shifts_shift *found) {
    size_t count = view_shifts_view_of(subject, event);
    for (size_t index = 0; index < count; index++) {
        const shifts_shift *shift = &subject->scratch->view[index];
        if (shift->position != place.position || shift->slot != place.slot) continue;
        *found = *shift;
        return true;
    }
    return false;
}

void view_shifts_put_overlaps(rows *builder, const view_shifts_subject *subject, const shifts_event *event,
                              shifts_place place) {
    shifts_reader reader = view_shifts_reader(subject);
    shifts_shift shift;
    shifts_query query;
    size_t count;
    size_t shown;
    if (!view_shifts_find_shift(subject, event, place, &shift) || shift.person == 0u) return;
    if (event->state == SHIFTS_STATE_ORPHAN) return;
    query = (shifts_query){.person = shift.person, .from_utc = shift.start_utc, .to_utc = shift.end_utc};
    count = shifts_of_person(&reader, &query, subject->scratch->mine, VIEW_SHIFTS_MINE_CAP);
    count = view_shifts_others_only(subject, event, count);
    shown = view_shifts_items(subject, builder, &(view_shifts_range){.offset = 0, .total = count}, view_shifts_overlap_line);
    if (shown >= count) return;
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    rows_literal(builder, "More not shown: ");
    words_put_count(builder, VIEW_SHIFTS_KEY_COUNT, count - shown, &(words_noun){"overlap", "overlaps"});
    rows_literal(builder, "; list_shifts with person shows them.\n");
}
