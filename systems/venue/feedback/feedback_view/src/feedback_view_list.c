#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/feedback_view/src/feedback_view_glue.h"

typedef struct feedback_view_word {
    const char *word;
    uint8_t status;
    uint8_t open;
} feedback_view_word;

static const feedback_view_word feedback_view_words[] = {
    [FEEDBACK_WORD_ANY] = {"any", 0, 0},
    [FEEDBACK_WORD_OPEN] = {"open", 0, 1},
    [FEEDBACK_WORD_IDEA] = {"idea", FEEDBACK_STATUS_NEW, 0},
    [FEEDBACK_WORD_REPORTED] = {"reported", FEEDBACK_STATUS_NEW, 0},
    [FEEDBACK_WORD_ACCEPTED] = {"accepted", FEEDBACK_STATUS_ACCEPTED, 0},
    [FEEDBACK_WORD_CONFIRMED] = {"confirmed", FEEDBACK_STATUS_ACCEPTED, 0},
    [FEEDBACK_WORD_PLANNED] = {"planned", FEEDBACK_STATUS_PLANNED, 0},
    [FEEDBACK_WORD_IN_PROGRESS] = {"in_progress", FEEDBACK_STATUS_IN_PROGRESS, 0},
    [FEEDBACK_WORD_IMPLEMENTED] = {"implemented", FEEDBACK_STATUS_DONE, 0},
    [FEEDBACK_WORD_FIXED] = {"fixed", FEEDBACK_STATUS_DONE, 0},
    [FEEDBACK_WORD_DECLINED] = {"declined", FEEDBACK_STATUS_DECLINED, 0},
    [FEEDBACK_WORD_DUPLICATE] = {"duplicate", FEEDBACK_STATUS_DUPLICATE, 0},
    [FEEDBACK_WORD_WITHDRAWN] = {"withdrawn", FEEDBACK_STATUS_WITHDRAWN, 0},
};

requests_filter feedback_view_filter(const feedback_view_subject *subject) {
    const feedback_answered *answered = subject->answered;
    const feedback_view_word *word = &feedback_view_words[answered->word];
    requests_filter filter = {.kind = answered->kind};
    if (answered->mine != 0) filter.author = answered->call.ticket.person;
    if (word->open != 0) filter.statuses = REQUESTS_OPEN_STATUSES;
    else if (word->status != 0) filter.statuses = (uint16_t)(1u << word->status);
    return filter;
}

size_t feedback_view_list_total(const feedback_view_subject *subject) {
    requests_filter filter = feedback_view_filter(subject);
    requests_page page = {.skip = 0, .room = 0, .total = 0};
    (void)requests_list(subject->book, &filter, NULL, &page);
    return page.total;
}

static void feedback_view_put_first_line(rows *builder, const feedback_view_subject *subject, size_t total, size_t shown) {
    const feedback_answered *answered = subject->answered;
    const char *kind = answered->kind == 0 ? "any" : feedback_view_kind_word(answered->kind);
    words_put_count(builder, FEEDBACK_VIEW_KEY_COUNT, total, &(words_noun){"request matches", "requests match"});
    rows_literal(builder, " status=");
    rows_literal(builder, feedback_view_words[answered->word].word);
    rows_literal(builder, " kind=");
    rows_literal(builder, kind);
    rows_literal(builder, answered->mine != 0 ? " author=you" : " author=anyone");
    if (shown == 0) {
        rows_literal(builder, ".\n");
        return;
    }
    rows_literal(builder, "; showing ");
    rows_unsigned(builder, FEEDBACK_VIEW_KEY_OFFSET, (uint64_t)answered->position + 1u);
    rows_literal(builder, "-");
    rows_unsigned(builder, FEEDBACK_VIEW_KEY_OFFSET, (uint64_t)answered->position + shown);
    rows_literal(builder, ", latest status change first.\n");
}

static void feedback_view_put_more(rows *builder, const feedback_view_subject *subject, size_t total, size_t shown) {
    uint64_t next = (uint64_t)subject->answered->position + shown;
    if (shown == 0 || next >= total) return;
    words_put_count(builder, FEEDBACK_VIEW_KEY_COUNT, total - next, &(words_noun){"more request", "more requests"});
    rows_literal(builder, " not shown; call list_requests with offset ");
    rows_unsigned(builder, FEEDBACK_VIEW_KEY_OFFSET, next);
    rows_literal(builder, total - next == 1 ? " and the same filters to see it.\n" : " and the same filters to see them.\n");
}

void feedback_view_fill_list(rows *builder, const void *subject) {
    const feedback_view_subject *view_subject = subject;
    requests_filter filter = feedback_view_filter(view_subject);
    uint32_t ids[FEEDBACK_VIEW_PAGE];
    requests_page page = {.skip = view_subject->answered->position, .room = FEEDBACK_VIEW_PAGE, .total = 0};
    size_t shown = requests_list(view_subject->book, &filter, ids, &page);
    rows_begin(builder, FEEDBACK_VIEW_SHAPE_HEAD);
    feedback_view_put_first_line(builder, view_subject, page.total, shown);
    for (size_t place = 0; place < shown; place++) feedback_view_put_line(builder, view_subject, ids[place]);
    feedback_view_put_more(builder, view_subject, page.total, shown);
}
