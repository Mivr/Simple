#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/feedback_view/src/feedback_view_glue.h"

static const char feedback_view_comment_missing[] = "(comment text not fully received)";

typedef struct feedback_view_window {
    const requests_comment_entry *window[FEEDBACK_VIEW_COMMENTS_PAGE];
    size_t got;
} feedback_view_window;

size_t feedback_view_comment_total(const feedback_view_subject *subject, uint32_t request) {
    const requests_comment_entry *none[1];
    requests_page page = {.skip = 0, .room = 0, .total = 0};
    (void)requests_comments_of(subject->book, request, none, &page);
    return page.total;
}

size_t feedback_view_comments_highest(const feedback_view_subject *subject) {
    size_t total = feedback_view_comment_total(subject, subject->answered->request);
    return total > 0 ? total : 1;
}

static size_t feedback_view_comment_bytes(const feedback_view_subject *subject, const requests_comment_entry *comment) {
    size_t text_bytes = sizeof feedback_view_comment_missing - 1;
    if (requests_comment_complete(comment)) {
        text_bytes = feedback_view_indented_bytes(requests_comment_text(subject->book, comment));
    }
    return 2 + FEEDBACK_VIEW_TIME_BYTES + 1 + feedback_view_name_bytes(subject->people, comment->author) + 2 + text_bytes + 1;
}

static size_t feedback_view_room_left(const rows *builder) {
    size_t used = (size_t)rows_shown(builder) + FEEDBACK_VIEW_CLOSING_RESERVE;
    return used < FEEDBACK_VIEW_TEXT_BUDGET ? FEEDBACK_VIEW_TEXT_BUDGET - used : 0;
}

static size_t feedback_view_fitting(const rows *builder, const feedback_view_subject *subject, const feedback_view_window *page) {
    size_t room = feedback_view_room_left(builder);
    size_t used = 0;
    size_t fit = 0;
    while (fit < page->got) {
        size_t bytes = feedback_view_comment_bytes(subject, page->window[page->got - 1 - fit]);
        if (used > 0 && used + bytes > room) break;
        used += bytes;
        fit++;
    }
    return fit;
}

static void feedback_view_put_comment(rows *builder, const feedback_view_subject *subject, const requests_comment_entry *comment) {
    rows_literal(builder, "- ");
    feedback_view_put_time(builder, comment->created_utc);
    rows_literal(builder, " ");
    feedback_view_put_name(builder, subject->people, comment->author);
    rows_literal(builder, ": ");
    if (requests_comment_complete(comment)) {
        feedback_view_put_indented(builder, FEEDBACK_VIEW_KEY_COMMENT, requests_comment_text(subject->book, comment));
    } else {
        rows_literal(builder, feedback_view_comment_missing);
    }
    rows_literal(builder, "\n");
}

static void feedback_view_put_range(rows *builder, const feedback_view_range *range) {
    rows_literal(builder, "Comments ");
    rows_unsigned(builder, FEEDBACK_VIEW_KEY_FROM, range->first);
    rows_literal(builder, "-");
    rows_unsigned(builder, FEEDBACK_VIEW_KEY_FROM, range->newest);
    rows_literal(builder, " of ");
    rows_unsigned(builder, FEEDBACK_VIEW_KEY_TOTAL, range->total);
    rows_literal(builder, ", oldest first:\n");
}

static void feedback_view_put_earlier(rows *builder, size_t first) {
    size_t earlier = first - 1;
    if (earlier == 0) return;
    words_put_count(builder, FEEDBACK_VIEW_KEY_COUNT, earlier, &(words_noun){"earlier comment", "earlier comments"});
    rows_literal(builder, " not shown; call get_request with comments_from ");
    rows_unsigned(builder, FEEDBACK_VIEW_KEY_FROM, earlier);
    rows_literal(builder, earlier == 1 ? " to see it.\n" : " to see them.\n");
}

static size_t feedback_view_newest(const feedback_view_subject *subject, size_t total) {
    size_t newest = subject->answered->position;
    return newest == 0 || newest > total ? total : newest;
}

void feedback_view_put_comments(rows *builder, const feedback_view_subject *subject, uint32_t request) {
    feedback_view_window page;
    feedback_view_range range = {.total = feedback_view_comment_total(subject, request)};
    size_t lowest, fit;
    requests_page asked;
    if (range.total == 0) {
        rows_literal(builder, "Comments: none\n");
        return;
    }
    range.newest = feedback_view_newest(subject, range.total);
    lowest = range.newest > FEEDBACK_VIEW_COMMENTS_PAGE ? range.newest - FEEDBACK_VIEW_COMMENTS_PAGE + 1 : 1;
    asked = (requests_page){.skip = lowest - 1, .room = range.newest - lowest + 1, .total = 0};
    page.got = requests_comments_of(subject->book, request, page.window, &asked);
    fit = feedback_view_fitting(builder, subject, &page);
    range.first = range.newest + 1 - fit;
    feedback_view_put_range(builder, &range);
    for (size_t place = page.got - fit; place < page.got; place++) feedback_view_put_comment(builder, subject, page.window[place]);
    feedback_view_put_earlier(builder, range.first);
}
