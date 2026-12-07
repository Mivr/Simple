#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_match/src/view_match_glue.h"

static const words_noun view_match_item_noun = {"item", "items"};

typedef struct view_match_page {
    uint64_t seen;
    uint64_t shown;
    bool cut;
} view_match_page;

static void view_match_put_suggested(rows *builder, const view_match_subject *subject, rules_item *item) {
    view_match_put_money_line(builder, subject, item->source == BOOKS_FROM_BANK ? BOOKS_MEMBER_LINE : BOOKS_MEMBER_CASH,
                              item->item);
    if (!rules_find(&subject->rules, item)) {
        rows_begin(builder, VIEW_MATCH_SHAPE_LINE);
        rows_literal(builder, "  -> no suggestion\n");
        return;
    }
    for (uint32_t position = 0; position < item->count && position < RULES_CANDIDATES_MAX; position++) {
        view_match_put_candidate(builder, subject, item, &item->candidates[position]);
    }
}

static bool view_match_put_page_item(rows *builder, const view_match_subject *subject, rules_item *item,
                                     view_match_page *page) {
    rows mark = *builder;
    if (page->seen++ < subject->answered->offset) return true;
    view_match_put_suggested(builder, subject, item);
    if (rows_shown(builder) > VIEW_MATCH_TEXT_BUDGET - VIEW_MATCH_NOT_SHOWN_RESERVE) {
        rows_restore(builder, &mark);
        page->cut = true;
        return false;
    }
    page->shown++;
    return true;
}

static void view_match_put_not_shown(rows *builder, const books_answered *answered, const view_match_page *page) {
    uint64_t consumed = (uint64_t)answered->offset + page->shown;
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, answered->count > consumed ? answered->count - consumed : 0u);
    rows_literal(builder, " more not shown; call again with offset ");
    rows_unsigned(builder, VIEW_MATCH_KEY_OFFSET, consumed);
    rows_literal(builder, ".\n");
}

static void view_match_put_items(rows *builder, const view_match_subject *subject) {
    const books_answered *answered = subject->answered;
    rules_range range = {.from_day = answered->from_day, .to_day = answered->to_day, .account = answered->account,
                         .source = answered->source};
    view_match_page page = {0, 0, false};
    rules_cursor cursor;
    rules_item item;
    rules_cursor_start(&cursor);
    while (rules_next_item(&subject->rules, &range, &cursor, &item)) {
        if (!view_match_put_page_item(builder, subject, &item, &page)) break;
    }
    if (page.cut) view_match_put_not_shown(builder, answered, &page);
}

void view_match_fill_suggest(rows *builder, const void *subject) {
    const view_match_subject *held = subject;
    const books_answered *answered = held->answered;
    rows_begin(builder, VIEW_MATCH_SHAPE_HEAD);
    rows_literal(builder, "Suggestions ");
    words_put_month(builder, VIEW_MATCH_KEY_DATE, answered->from_day);
    view_match_put_of_label(builder, held->reads.book, answered->account);
    rows_literal(builder, ": ");
    words_put_count(builder, VIEW_MATCH_KEY_NUMBER, answered->count, &view_match_item_noun);
    rows_literal(builder, ", ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, answered->item);
    rows_literal(builder, " certain.\n");
    view_match_put_items(builder, held);
}
