#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_match/src/view_match_glue.h"

static const words_noun view_match_item_noun = {"item", "items"};

typedef struct view_match_page {
    uint64_t seen;
    uint64_t shown;
    bool cut;
} view_match_page;

static void view_match_put_invoices_what(rows *builder, const view_match_subject *subject, const uint32_t *invoices,
                                         size_t count) {
    int64_t sum = 0;
    rows_literal(builder, count == 1u ? "invoice " : "invoices ");
    for (size_t place = 0; place < count; place++) {
        if (place > 0u) rows_literal(builder, " + ");
        rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, invoices[place]);
        sum = view_match_sum(sum, rules_open(&subject->rules, BOOKS_MEMBER_INVOICE, invoices[place]));
    }
    rows_literal(builder, ", ");
    words_put_euro(builder, VIEW_MATCH_KEY_AMOUNT, sum);
    rows_literal(builder, " open");
}

static view_match_why view_match_why_of(const rules_candidate *candidate) {
    return (view_match_why){candidate->reason, candidate->undocumented, candidate->night, 0};
}

static void view_match_put_what(rows *builder, const view_match_subject *subject, const rules_item *item,
                                const rules_candidate *candidate) {
    uint32_t invoices[RULES_LINKED_MAX];
    view_match_why why = view_match_why_of(candidate);
    const books_bankbook_line_set *line;
    switch (candidate->kind) {
    case BOOKS_MEMBER_LINE:
        line = bankbook_line_of(subject->reads.book, candidate->refs[0]);
        view_match_put_item(builder, BOOKS_MEMBER_LINE, candidate->refs[0]);
        rows_literal(builder, " of ");
        view_match_put_label(builder, subject->reads.book, line == NULL ? 0u : line->account);
        return;
    case BOOKS_MEMBER_CASH:
    case BOOKS_MEMBER_REQUEST: view_match_put_item(builder, candidate->kind, candidate->refs[0]); return;
    case BOOKS_MEMBER_INVOICE:
        view_match_put_invoices_what(builder, subject, invoices, rules_invoices_of(&subject->rules, item, candidate, invoices));
        return;
    default: view_match_put_why(builder, subject, &why); return;
    }
}

typedef struct view_match_list {
    const char *name;
    const uint32_t *ids;
    size_t count;
} view_match_list;

static void view_match_put_list(rows *builder, const view_match_list *list, bool *first) {
    if (list->count == 0u) return;
    rows_literal(builder, *first ? "\"" : ",\"");
    *first = false;
    rows_literal(builder, list->name);
    rows_literal(builder, "\":[");
    for (size_t place = 0; place < list->count; place++) {
        if (place > 0u) rows_literal(builder, ",");
        rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, list->ids[place]);
    }
    rows_literal(builder, "]");
}

static void view_match_put_word(rows *builder, const char *name, core_str_t word, bool *first) {
    if (word.len == 0u) return;
    rows_literal(builder, *first ? "\"" : ",\"");
    *first = false;
    rows_literal(builder, name);
    rows_literal(builder, "\":\"");
    rows_text(builder, VIEW_MATCH_KEY_TEXT, word);
    rows_literal(builder, "\"");
}

typedef struct view_match_pair {
    const rules_item *item;
    const rules_candidate *candidate;
} view_match_pair;

static void view_match_put_id_lists(rows *builder, const view_match_subject *subject, const view_match_pair *pair,
                                    bool *first) {
    const rules_item *item = pair->item;
    const rules_candidate *candidate = pair->candidate;
    uint32_t ids[RULES_LINKED_MAX];
    view_match_list lines = {"line_ids", ids, rules_line_ids(&subject->rules, item, candidate, ids)};
    view_match_put_list(builder, &lines, first);
    view_match_list cash = {"cash_ids", ids, rules_cash_ids(item, candidate, ids)};
    view_match_put_list(builder, &cash, first);
    if (candidate->kind == BOOKS_MEMBER_INVOICE) {
        view_match_list invoices = {"invoice_ids", ids, rules_invoices_of(&subject->rules, item, candidate, ids)};
        view_match_put_list(builder, &invoices, first);
    }
    if (candidate->kind == BOOKS_MEMBER_REQUEST) {
        view_match_list request = {"request_ids", candidate->refs, 1};
        view_match_put_list(builder, &request, first);
    }
}

static void view_match_put_arguments(rows *builder, const view_match_subject *subject, const rules_item *item,
                                     const rules_candidate *candidate) {
    bool first = true;
    rows_literal(builder, "{");
    view_match_pair pair = {item, candidate};
    view_match_put_id_lists(builder, subject, &pair, &first);
    view_match_put_word(builder, "reason", recon_reason_name(candidate->reason), &first);
    view_match_put_word(builder, "class", recon_undocumented_name(candidate->undocumented), &first);
    if (candidate->night != 0) {
        rows_literal(builder, first ? "\"night\":\"" : ",\"night\":\"");
        words_put_date(builder, VIEW_MATCH_KEY_DATE, candidate->night);
        rows_literal(builder, "\"");
    }
    rows_literal(builder, "}");
}

static void view_match_put_candidate(rows *builder, const view_match_subject *subject, const rules_item *item,
                                     const rules_candidate *candidate) {
    rows_begin(builder, VIEW_MATCH_SHAPE_LINE);
    rows_literal(builder, candidate->certain != 0u ? "  -> certain: " : "  -> maybe: ");
    view_match_put_what(builder, subject, item, candidate);
    rows_literal(builder, " (");
    view_match_put_rule(builder, subject, item, candidate);
    rows_literal(builder, ") | match ");
    view_match_put_arguments(builder, subject, item, candidate);
    rows_literal(builder, "\n");
}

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
