#include <stdbool.h>
#include <stdint.h>

#include "systems/front/notify/notify_view/src/notify_view_glue.h"

typedef struct notify_view_paging {
    const notify_view_subject *subject;
    size_t limit;
    size_t shown;
} notify_view_paging;

static size_t notify_view_matched(const alerts_list *list, const alerts_filter *filter) {
    alerts_page page = {.ids = NULL, .cap = 0, .skip = 0};
    (void)alerts_list_page(list, filter, &page);
    return page.matched;
}

static size_t notify_view_page(const alerts_list *list, const alerts_filter *filter, size_t skip, uint32_t *ids) {
    alerts_page page = {.ids = ids, .cap = NOTIFY_VIEW_PAGE_LINES, .skip = skip};
    if (!alerts_list_page(list, filter, &page)) return 0;
    return page.written;
}

static void notify_view_put_range(rows *builder, const notify_answered *answered) {
    bool from_given = answered->from_day != 0;
    bool to_given = answered->to_day != NOTIFY_VIEW_NO_UPPER_DAY;
    if (from_given) {
        rows_literal(builder, to_given ? " raised " : " raised from ");
        words_put_date(builder, NOTIFY_VIEW_KEY_DATE, answered->from_day);
    }
    if (to_given) {
        rows_literal(builder, from_given ? " to " : " raised up to ");
        words_put_date(builder, NOTIFY_VIEW_KEY_DATE, answered->to_day);
    }
}

static void notify_view_put_header(rows *builder, const notify_answered *answered, size_t matched) {
    if (answered->show == NOTIFY_SHOW_OPEN) {
        words_put_count(builder, NOTIFY_VIEW_KEY_COUNT, matched, &(words_noun){"open notification", "open notifications"});
    } else if (answered->show == NOTIFY_SHOW_DONE) {
        words_put_count(builder, NOTIFY_VIEW_KEY_COUNT, matched, &(words_noun){"done notification", "done notifications"});
    } else {
        words_put_count(builder, NOTIFY_VIEW_KEY_COUNT, matched, &(words_noun){"notification", "notifications"});
    }
    notify_view_put_range(builder, answered);
    rows_literal(builder, matched == 0 ? ".\n" : ", newest first.\n");
}

static bool notify_view_below_tenth(uint64_t room, uint64_t capacity) {
    return room * 100u < capacity * NOTIFY_VIEW_NEARLY_FULL_PERCENT;
}

static void notify_view_put_list_warning(rows *builder, uint32_t free_slots) {
    if (free_slots == 0) {
        rows_literal(builder, "Warning: the notification list is full (");
        rows_unsigned(builder, NOTIFY_VIEW_KEY_NUMBER, NOTIFY_CAP);
        rows_literal(builder, "); new notifications are not recorded.\n");
    } else if (notify_view_below_tenth(free_slots, NOTIFY_CAP)) {
        rows_literal(builder, "Warning: room for ");
        words_put_count(builder, NOTIFY_VIEW_KEY_COUNT, free_slots, &(words_noun){"more notification", "more notifications"});
        rows_literal(builder, "; when the list is full, new ones are not recorded.\n");
    }
}

static void notify_view_put_warnings(rows *builder, const alerts_list *list) {
    uint32_t room = alerts_note_room(list);
    notify_view_put_list_warning(builder, alerts_free(list));
    if (!notify_view_below_tenth(room, ALERTS_NOTE_POOL)) return;
    rows_literal(builder, "Warning: room for ");
    words_put_count(builder, NOTIFY_VIEW_KEY_COUNT, room, &(words_noun){"more byte of notes.", "more bytes of notes."});
    rows_literal(builder, "\n");
}

static size_t notify_view_warning_bytes(rows *builder, const alerts_list *list) {
    rows mark = *builder;
    size_t before = rows_shown(builder);
    size_t bytes;
    notify_view_put_warnings(builder, list);
    bytes = rows_shown(builder) - before;
    rows_restore(builder, &mark);
    return bytes;
}

static bool notify_view_put_page(rows *builder, notify_view_paging *paging, const uint32_t *ids, size_t got) {
    for (size_t place = 0; place < got; place++) {
        rows mark = *builder;
        notify_view_put_line(builder, paging->subject, ids[place]);
        if (rows_shown(builder) > paging->limit) {
            rows_restore(builder, &mark);
            return false;
        }
        paging->shown++;
    }
    return true;
}

static size_t notify_view_put_lines(rows *builder, const notify_view_subject *subject, const alerts_filter *filter,
                                    size_t limit) {
    notify_view_paging paging = {.subject = subject, .limit = limit, .shown = 0};
    uint32_t ids[NOTIFY_VIEW_PAGE_LINES];
    size_t got;
    do {
        got = notify_view_page(subject->list, filter, subject->answered->offset + paging.shown, ids);
        if (!notify_view_put_page(builder, &paging, ids, got)) break;
    } while (got > 0);
    return paging.shown;
}

static void notify_view_put_not_shown(rows *builder, size_t not_shown, size_t next_offset) {
    words_put_count(builder, NOTIFY_VIEW_KEY_COUNT, not_shown, &(words_noun){"more notification not shown", "more notifications not shown"});
    rows_literal(builder, "; call again with offset ");
    rows_unsigned(builder, NOTIFY_VIEW_KEY_OFFSET, next_offset);
    rows_literal(builder, " to see them.\n");
}

void notify_view_fill_list(rows *builder, const void *subject) {
    const notify_view_subject *view_subject = subject;
    const notify_answered *answered = view_subject->answered;
    alerts_filter filter = notify_view_filter(answered);
    size_t matched = notify_view_matched(view_subject->list, &filter);
    size_t shown = 0;
    size_t limit;
    rows_begin(builder, NOTIFY_VIEW_SHAPE_HEAD);
    notify_view_put_header(builder, answered, matched);
    limit = NOTIFY_VIEW_TEXT_BUDGET - NOTIFY_VIEW_NOT_SHOWN_RESERVE - notify_view_warning_bytes(builder, view_subject->list);
    if (answered->offset < matched) shown = notify_view_put_lines(builder, view_subject, &filter, limit);
    if (answered->offset + shown < matched) {
        notify_view_put_not_shown(builder, matched - answered->offset - shown, answered->offset + shown);
    }
    notify_view_put_warnings(builder, view_subject->list);
}
