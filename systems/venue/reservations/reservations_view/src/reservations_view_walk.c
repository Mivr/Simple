#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/reservations/reservations_view/src/reservations_view_glue.h"

static bool reservations_view_over_budget(const rows *builder) {
    return rows_shown(builder) > RESERVATIONS_VIEW_TEXT_BUDGET - RESERVATIONS_VIEW_CLOSING_RESERVE;
}

static void reservations_view_stop(reservations_view_walk *walk, uint64_t position) {
    walk->stopped = true;
    walk->resume = position;
}

static resv_filter reservations_view_filter(const uint8_t event[16], bool with_cancelled) {
    resv_filter filter = {.with_cancelled = with_cancelled};
    memcpy(filter.event, event, sizeof filter.event);
    return filter;
}

uint64_t reservations_view_event_total(const reservations_view_subject *subject, const uint8_t event[16], bool with_cancelled) {
    resv_filter filter = reservations_view_filter(event, with_cancelled);
    return resv_list_event(subject->book, &filter, NULL, 0);
}

static void reservations_view_put_line(rows *builder, const reservations_view_subject *subject, const resv_view_row *row) {
    rows_begin(builder, RESERVATIONS_VIEW_SHAPE_LINE);
    words_put_uuid(builder, RESERVATIONS_VIEW_KEY_RESERVATION, row->core.reservation);
    rows_literal(builder, " | ");
    reservations_view_put_arrival(builder, row->core.arrival_min);
    rows_literal(builder, " | table ");
    reservations_view_put_padded(builder, RESERVATIONS_VIEW_KEY_TABLE, row->core.table, RESERVATIONS_TABLE_BYTES);
    rows_literal(builder, " | party ");
    rows_unsigned(builder, RESERVATIONS_VIEW_KEY_PARTY, row->core.party);
    rows_literal(builder, " | ");
    reservations_view_put_value(builder, RESERVATIONS_VIEW_KEY_NAME,
                                resv_view_text(subject->book, row->core.reservation, RESERVATIONS_FIELD_NAME));
    rows_literal(builder, " | ");
    rows_literal(builder, reservations_view_status_word(row->core.status));
    rows_literal(builder, " | ");
    rows_literal(builder, reservations_view_mark_word(row->mark));
    rows_literal(builder, "\n");
}

static bool reservations_view_header_fits(reservations_view_walk *walk, const uint8_t event[16], uint64_t total) {
    rows mark = *walk->builder;
    rows_begin(walk->builder, RESERVATIONS_VIEW_SHAPE_HEAD);
    words_put_count(walk->builder, RESERVATIONS_VIEW_KEY_COUNT, total, &(words_noun){"reservation", "reservations"});
    rows_literal(walk->builder, " for event ");
    reservations_view_put_event(walk->builder, walk->subject, event);
    rows_literal(walk->builder, ".\n");
    if (!reservations_view_over_budget(walk->builder)) return true;
    rows_restore(walk->builder, &mark);
    return false;
}

static void reservations_view_put_lines(reservations_view_walk *walk, const uint8_t event[16], size_t first) {
    resv_view_row *views = walk->subject->scratch->views;
    resv_filter filter = reservations_view_filter(event, walk->with_cancelled);
    size_t wanted = first + RESERVATIONS_VIEW_LIST_CAP;
    size_t want = wanted < RESERVATIONS_VIEW_VIEWS_CAP ? wanted : RESERVATIONS_VIEW_VIEWS_CAP;
    size_t total = resv_list_event(walk->subject->book, &filter, views, want);
    size_t last = total < want ? total : want;
    for (size_t index = first; index < last; index++) {
        rows mark = *walk->builder;
        reservations_view_put_line(walk->builder, walk->subject, &views[index]);
        if (!reservations_view_over_budget(walk->builder)) continue;
        rows_restore(walk->builder, &mark);
        reservations_view_stop(walk, walk->position + index);
        return;
    }
    if (last < total) reservations_view_stop(walk, walk->position + last);
}

void reservations_view_walk_event(reservations_view_walk *walk, const uint8_t event[16]) {
    uint64_t total = reservations_view_event_total(walk->subject, event, walk->with_cancelled);
    uint64_t end = walk->position + total;
    size_t first = walk->offset > walk->position ? (size_t)(walk->offset - walk->position) : 0;
    if (walk->stopped) return;
    if (end <= walk->offset && (total > 0 || walk->position < walk->offset)) {
        walk->position = end;
        return;
    }
    if (!reservations_view_header_fits(walk, event, total)) {
        reservations_view_stop(walk, walk->position + first);
        return;
    }
    reservations_view_put_lines(walk, event, first);
    if (!walk->stopped) walk->position = end;
}

void reservations_view_put_closing(const reservations_view_walk *walk, uint64_t total) {
    if (!walk->stopped) return;
    words_put_count(walk->builder, RESERVATIONS_VIEW_KEY_COUNT, total > walk->resume ? total - walk->resume : 0,
                    &(words_noun){"more reservation", "more reservations"});
    rows_literal(walk->builder, " not shown; call list_reservations with offset ");
    rows_unsigned(walk->builder, RESERVATIONS_VIEW_KEY_OFFSET, walk->resume);
    rows_literal(walk->builder, " and the same other arguments to see them.\n");
}
