#include <string.h>

#include "systems/money/books/view_match/tests/view_match_model.h"

static rules_inputs inputs_of(const model_state *state) {
    rules_inputs inputs = {.book = state->book, .matches = state->matches, .ledger = state->ledger,
                           .invoices = state->invoices, .bank = state->bank, .draft = NULL};
    return inputs;
}

static uint32_t shared_ids[RULES_LINKED_MAX];

static void invoices_what(const model_state *state, const uint32_t *invoices, size_t count) {
    rules_inputs inputs = inputs_of(state);
    int64_t sum = 0;
    match_model_put(count == 1u ? "invoice " : "invoices ");
    for (size_t place = 0; place < count; place++) {
        if (place > 0u) match_model_put(" + ");
        match_model_u64(invoices[place]);
        sum = match_model_add(sum, rules_open(&inputs, BOOKS_MEMBER_INVOICE, invoices[place]));
    }
    match_model_put(", ");
    model_eur(sum);
    match_model_put(" open");
}

static void what_text(const model_state *state, const rules_item *item, const rules_candidate *candidate) {
    rules_inputs inputs = inputs_of(state);
    uint32_t *invoices = shared_ids;
    model_why why = {candidate->reason, candidate->undocumented, candidate->night, 0};
    const books_bankbook_line_set *line;
    if (candidate->kind == BOOKS_MEMBER_LINE) {
        line = bankbook_line_of(state->book, candidate->refs[0]);
        model_item(BOOKS_MEMBER_LINE, candidate->refs[0]);
        match_model_put(" of ");
        model_label(state->book, line == NULL ? 0u : line->account);
    } else if (candidate->kind == BOOKS_MEMBER_CASH || candidate->kind == BOOKS_MEMBER_REQUEST) {
        model_item(candidate->kind, candidate->refs[0]);
    } else if (candidate->kind == BOOKS_MEMBER_INVOICE) {
        invoices_what(state, invoices, rules_invoices_of(&inputs, item, candidate, invoices));
    } else {
        match_model_put("reason ");
        model_why_words(state, &why);
    }
}

static void list_text(const char *name, const uint32_t *ids, size_t count, bool *first) {
    if (count == 0u) return;
    match_model_put(*first ? "\"" : ",\"");
    *first = false;
    match_model_put(name);
    match_model_put("\":[");
    for (size_t place = 0; place < count; place++) {
        if (place > 0u) match_model_put(",");
        match_model_u64(ids[place]);
    }
    match_model_put("]");
}

static void word_text(const char *name, core_str_t word, bool *first) {
    if (word.len == 0u) return;
    match_model_put(*first ? "\"" : ",\"");
    *first = false;
    match_model_put(name);
    match_model_put("\":\"");
    model_put_bytes(word.ptr, word.len);
    match_model_put("\"");
}

static void arguments(const model_state *state, const rules_item *item, const rules_candidate *candidate) {
    rules_inputs inputs = inputs_of(state);
    uint32_t *ids = shared_ids;
    bool first = true;
    match_model_put("{");
    list_text("line_ids", ids, rules_line_ids(&inputs, item, candidate, ids), &first);
    list_text("cash_ids", ids, rules_cash_ids(item, candidate, ids), &first);
    if (candidate->kind == BOOKS_MEMBER_INVOICE) list_text("invoice_ids", ids, rules_invoices_of(&inputs, item, candidate, ids), &first);
    if (candidate->kind == BOOKS_MEMBER_REQUEST) list_text("request_ids", candidate->refs, 1, &first);
    word_text("reason", recon_reason_name(candidate->reason), &first);
    word_text("class", recon_undocumented_name(candidate->undocumented), &first);
    if (candidate->night != 0) {
        match_model_put(first ? "\"night\":\"" : ",\"night\":\"");
        match_model_date(candidate->night);
        match_model_put("\"");
    }
    match_model_put("}");
}

static void candidate_line(const model_state *state, const rules_item *item, const rules_candidate *candidate) {
    rules_inputs inputs = inputs_of(state);
    core_str_t words = rules_words(&inputs, item, candidate);
    match_model_put(candidate->certain != 0u ? "  -> certain: " : "  -> maybe: ");
    what_text(state, item, candidate);
    match_model_put(" (R");
    match_model_u64(candidate->rule);
    match_model_put(" ");
    model_put_bytes(words.ptr, words.len);
    match_model_put(") | match ");
    arguments(state, item, candidate);
    match_model_put("\n");
}

static void item_text(const model_state *state, rules_item *item) {
    rules_inputs inputs = inputs_of(state);
    model_money_line(state, item->source == BOOKS_FROM_BANK ? BOOKS_MEMBER_LINE : BOOKS_MEMBER_CASH, item->item);
    if (!rules_find(&inputs, item)) {
        match_model_put("  -> no suggestion\n");
        return;
    }
    for (uint32_t place = 0; place < item->count && place < RULES_CANDIDATES_MAX; place++) {
        candidate_line(state, item, &item->candidates[place]);
    }
}

static rules_item shared_item;

static void items(const model_state *state, const books_answered *answered) {
    rules_inputs inputs = inputs_of(state);
    rules_range range = {.from_day = answered->from_day, .to_day = answered->to_day, .account = answered->account,
                         .source = answered->source};
    uint64_t seen = 0;
    uint64_t shown = 0;
    rules_cursor cursor;
    rules_item *item = &shared_item;
    rules_cursor_start(&cursor);
    while (rules_next_item(&inputs, &range, &cursor, item)) {
        size_t mark = match_model_length();
        uint64_t consumed;
        if (seen++ < answered->offset) continue;
        item_text(state, item);
        if (match_model_length() > MODEL_BUDGET - MODEL_RESERVE) {
            match_model_truncate(mark);
            consumed = (uint64_t)answered->offset + shown;
            match_model_u64(answered->count > consumed ? answered->count - consumed : 0u);
            match_model_put(" more not shown; call again with offset ");
            match_model_u64(consumed);
            match_model_put(".\n");
            return;
        }
        shown++;
    }
}

void model_suggest(const model_state *state, const books_answered *answered) {
    match_model_put("Suggestions ");
    match_model_month(answered->from_day);
    model_of_label(state->book, answered->account);
    match_model_put(": ");
    match_model_count(answered->count, "item", "items");
    match_model_put(", ");
    match_model_u64(answered->item);
    match_model_put(" certain.\n");
    items(state, answered);
}
