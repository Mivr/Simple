#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_match/src/view_match_glue.h"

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

void view_match_put_candidate(rows *builder, const view_match_subject *subject, const rules_item *item,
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
