#include <string.h>

#include "systems/money/books/view_match/tests/view_match_model.h"

static const char *const void_words[] = {"", "duplicate", "wrong_import", "other"};

static void part(const bankbook_book *book, uint32_t line, uint8_t field) {
    core_str_t value = bankbook_text(book, line, field);
    if (value.len == 0u) return;
    match_model_put(" | ");
    model_put_bytes(value.ptr, value.len);
}

static void match_ids(const uint32_t *matches, size_t count) {
    match_model_put("(match ");
    for (size_t place = 0; place < count; place++) {
        if (place > 0u) match_model_put(", ");
        match_model_u64(matches[place]);
    }
    match_model_put(")");
}

static uint32_t first_unbalanced(const model_state *state, const uint32_t *matches, size_t count) {
    for (size_t place = 0; place < count; place++) {
        const recon_match *held = recon_match_of(state->matches, matches[place]);
        if (held != NULL && (held->flags & RECON_MATCH_BALANCED) == 0u) return matches[place];
    }
    return 0;
}

static int64_t amount_of(const model_state *state, rules_inputs *inputs, uint8_t kind, uint32_t ref) {
    (void)state;
    return kind == BOOKS_MEMBER_LINE ? rules_line_euro(inputs, ref) : rules_cash_signed(inputs, ref);
}

static rules_inputs inputs_of(const model_state *state) {
    rules_inputs inputs = {.book = state->book, .matches = state->matches, .ledger = state->ledger,
                           .invoices = state->invoices, .bank = state->bank, .draft = NULL};
    return inputs;
}

static void held_state(const model_state *state, recon_ref subject, const uint32_t *matches, size_t count) {
    uint8_t kind = subject.kind;
    uint32_t ref = subject.ref;
    rules_inputs inputs = inputs_of(state);
    uint32_t unbalanced = first_unbalanced(state, matches, count);
    if (rules_settled(&inputs, kind, ref)) {
        match_model_put(count == 1u && recon_match_in_transit(state->matches, matches[0]) ? "in transit " : "matched ");
        match_ids(matches, count);
    } else if (unbalanced != 0u) {
        match_model_put("in unbalanced match ");
        match_model_u64(unbalanced);
    } else {
        match_model_put("partly matched ");
        match_model_cents(model_magnitude(recon_allocated_of(state->matches, kind, ref)));
        match_model_put(" of ");
        model_eur(model_magnitude(amount_of(state, &inputs, kind, ref)));
        match_model_put(" ");
        match_ids(matches, count);
    }
}

static uint32_t shared_matches[RECON_SUBJECT_MATCHES_MAX];

static void state_text(const model_state *state, uint8_t kind, uint32_t ref) {
    uint32_t *matches = shared_matches;
    recon_ref held = {.ref = ref, .kind = kind};
    size_t count = recon_matches_of(state->matches, held, matches, RECON_SUBJECT_MATCHES_MAX);
    if (count == 0u) {
        match_model_put("unmatched");
        return;
    }
    held_state(state, held, matches, count);
}

static void line_state(const model_state *state, const books_bankbook_line_set *line) {
    match_model_put(" | ");
    if (line->void_reason == 0u) {
        state_text(state, BOOKS_MEMBER_LINE, line->line);
        return;
    }
    match_model_put("voided (");
    if (line->void_reason < 4u) {
        match_model_put(void_words[line->void_reason]);
    } else {
        match_model_put("reason ");
        match_model_u64(line->void_reason);
    }
    match_model_put(")");
}

static void aggregate(const books_bankbook_line_set *line) {
    if ((line->flags & BOOKS_LINE_AGGREGATE) == 0u) return;
    match_model_put(" | sum of ");
    match_model_u64(line->rows);
    match_model_put(" rows");
    if (line->value_day == 0) return;
    match_model_put(" | night ");
    match_model_date(line->value_day);
}

static void bank_line(const model_state *state, uint32_t line) {
    const books_bankbook_line_set *held = bankbook_line_of(state->book, line);
    if (held == NULL) return;
    match_model_put("Line ");
    match_model_u64(line);
    match_model_put(" | ");
    match_model_date(held->booked_day);
    match_model_put(" | ");
    model_label(state->book, held->account);
    match_model_put(" | ");
    match_model_money(held->amount_cents, match_model_currency(state->book, held->account));
    match_model_put(" | ");
    core_str_t kind = bankbook_kind_name(held->kind);
    model_put_bytes(kind.ptr, kind.len);
    part(state->book, line, BOOKS_TEXT_NAME);
    part(state->book, line, BOOKS_TEXT_REFERENCE);
    part(state->book, line, BOOKS_TEXT_PARTY_ACCOUNT);
    line_state(state, held);
    aggregate(held);
    match_model_put("\n");
}

static void cash_line(const model_state *state, uint32_t entry) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(state->ledger, entry);
    core_str_t who;
    core_str_t category;
    if (record == NULL) return;
    who = money_ledger_shared_counterparty(state->ledger, entry);
    match_model_put("Cash ");
    match_model_u64(entry);
    match_model_put(" | night ");
    match_model_date(record->night);
    match_model_put(record->direction == LEDGER_SHARED_IN ? " | in " : " | out ");
    model_eur(record->amount_cents);
    match_model_put(" | ");
    category = money_ledger_shared_category_name(record->category);
    model_put_bytes(category.ptr, category.len);
    match_model_put(" | ");
    if (who.len == 0u) match_model_put("(none)"); else model_put_bytes(who.ptr, who.len);
    match_model_put(" | ");
    if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0u) match_model_put("voided"); else state_text(state, BOOKS_MEMBER_CASH, entry);
    match_model_put("\n");
}

void model_money_line(const model_state *state, uint8_t kind, uint32_t ref) {
    if (kind == BOOKS_MEMBER_LINE) bank_line(state, ref);
    if (kind == BOOKS_MEMBER_CASH) cash_line(state, ref);
}

void model_signed(const model_state *state, uint8_t kind, uint32_t ref) {
    const books_bankbook_line_set *line = kind == BOOKS_MEMBER_LINE ? bankbook_line_of(state->book, ref) : NULL;
    rules_inputs inputs = inputs_of(state);
    if (line == NULL) {
        model_eur(rules_cash_signed(&inputs, ref));
        return;
    }
    match_model_money(line->amount_cents, match_model_currency(state->book, line->account));
}

void model_item(uint8_t kind, uint32_t ref) {
    static const char *const words[] = {"item ", "line ", "cash entry ", "invoice ", "request ", "reason "};
    match_model_put(words[kind <= BOOKS_MEMBER_REASON ? kind : 0]);
    match_model_u64(ref);
}
