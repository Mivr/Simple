#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_match/src/view_match_glue.h"

static const char *const view_match_void_words[] = {"", "duplicate", "wrong_import", "other"};

static void view_match_put_ids(rows *builder, const uint32_t *matches, size_t count) {
    rows_literal(builder, "(match ");
    for (size_t place = 0; place < count; place++) {
        if (place > 0u) rows_literal(builder, ", ");
        rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, matches[place]);
    }
    rows_literal(builder, ")");
}

static uint32_t view_match_first_unbalanced(const recon_matches *book, const uint32_t *matches, size_t count) {
    for (size_t place = 0; place < count; place++) {
        const recon_match *held = recon_match_of(book, matches[place]);
        if (held != NULL && (held->flags & RECON_MATCH_BALANCED) == 0u) return matches[place];
    }
    return 0;
}

static int64_t view_match_amount_of(const view_match_subject *subject, uint8_t kind, uint32_t ref) {
    return kind == BOOKS_MEMBER_LINE ? rules_line_euro(&subject->rules, ref) : rules_cash_signed(&subject->rules, ref);
}

static void view_match_put_partly(rows *builder, const view_match_subject *subject, uint8_t kind, uint32_t ref) {
    int64_t allocated = recon_allocated_of(subject->reads.matches, kind, ref);
    rows_literal(builder, "partly matched ");
    rows_cents(builder, VIEW_MATCH_KEY_AMOUNT, view_match_magnitude(allocated));
    rows_literal(builder, " of ");
    words_put_euro(builder, VIEW_MATCH_KEY_AMOUNT, view_match_magnitude(view_match_amount_of(subject, kind, ref)));
    rows_literal(builder, " ");
}

static void view_match_put_held_state(rows *builder, const view_match_subject *subject, recon_ref held, size_t count) {
    const uint32_t *matches = subject->scratch->matches;
    uint32_t unbalanced = view_match_first_unbalanced(subject->reads.matches, matches, count);
    if (rules_settled(&subject->rules, held.kind, held.ref)) {
        bool transit = count == 1u && recon_match_in_transit(subject->reads.matches, matches[0]);
        rows_literal(builder, transit ? "in transit " : "matched ");
        view_match_put_ids(builder, matches, count);
    } else if (unbalanced != 0u) {
        rows_literal(builder, "in unbalanced match ");
        rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, unbalanced);
    } else {
        view_match_put_partly(builder, subject, held.kind, held.ref);
        view_match_put_ids(builder, matches, count);
    }
}

static void view_match_put_state(rows *builder, const view_match_subject *subject, uint8_t kind, uint32_t ref) {
    uint32_t *matches = subject->scratch->matches;
    recon_ref held = {.ref = ref, .kind = kind};
    size_t count = recon_matches_of(subject->reads.matches, held, matches, RECON_SUBJECT_MATCHES_MAX);
    if (count == 0u) {
        rows_literal(builder, "unmatched");
        return;
    }
    view_match_put_held_state(builder, subject, held, count);
}

static void view_match_put_part(rows *builder, uint8_t key, core_str_t value) {
    if (value.len == 0u) return;
    rows_literal(builder, " | ");
    rows_text(builder, key, value);
}

static void view_match_put_void_word(rows *builder, uint8_t reason) {
    if (reason < sizeof view_match_void_words / sizeof view_match_void_words[0]) {
        rows_literal(builder, view_match_void_words[reason]);
        return;
    }
    rows_literal(builder, "reason ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, reason);
}

static void view_match_put_line_state(rows *builder, const view_match_subject *subject, const books_bankbook_line_set *line) {
    rows_literal(builder, " | ");
    if (line->void_reason == 0u) {
        view_match_put_state(builder, subject, BOOKS_MEMBER_LINE, line->line);
        return;
    }
    rows_literal(builder, "voided (");
    view_match_put_void_word(builder, line->void_reason);
    rows_literal(builder, ")");
}

static void view_match_put_aggregate(rows *builder, const books_bankbook_line_set *line) {
    if ((line->flags & BOOKS_LINE_AGGREGATE) == 0u) return;
    rows_literal(builder, " | sum of ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, line->rows);
    rows_literal(builder, " rows");
    if (line->value_day == 0) return;
    rows_literal(builder, " | night ");
    words_put_date(builder, VIEW_MATCH_KEY_DATE, line->value_day);
}

static void view_match_put_bank_texts(rows *builder, const bankbook_book *book, uint32_t line) {
    view_match_put_part(builder, VIEW_MATCH_KEY_NAME, bankbook_text(book, line, BOOKS_TEXT_NAME));
    view_match_put_part(builder, VIEW_MATCH_KEY_REFERENCE, bankbook_text(book, line, BOOKS_TEXT_REFERENCE));
    view_match_put_part(builder, VIEW_MATCH_KEY_PARTY_ACCOUNT, bankbook_text(book, line, BOOKS_TEXT_PARTY_ACCOUNT));
}

void view_match_put_bank_line(rows *builder, const view_match_subject *subject, uint32_t line) {
    const bankbook_book *book = subject->reads.book;
    const books_bankbook_line_set *held = bankbook_line_of(book, line);
    if (held == NULL) return;
    rows_begin(builder, VIEW_MATCH_SHAPE_LINE);
    rows_literal(builder, "Line ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, line);
    rows_literal(builder, " | ");
    words_put_date(builder, VIEW_MATCH_KEY_DATE, held->booked_day);
    rows_literal(builder, " | ");
    view_match_put_label(builder, book, held->account);
    rows_literal(builder, " | ");
    words_put_money(builder, VIEW_MATCH_KEY_AMOUNT, held->amount_cents, view_match_currency_of(book, held->account));
    rows_literal(builder, " | ");
    rows_text(builder, VIEW_MATCH_KEY_TEXT, bankbook_kind_name(held->kind));
    view_match_put_bank_texts(builder, book, line);
    view_match_put_line_state(builder, subject, held);
    view_match_put_aggregate(builder, held);
    rows_literal(builder, "\n");
}

static void view_match_put_counterparty(rows *builder, core_str_t counterparty) {
    if (counterparty.len == 0u) {
        rows_literal(builder, "(none)");
        return;
    }
    rows_text(builder, VIEW_MATCH_KEY_COUNTERPARTY, counterparty);
}

static void view_match_put_cash_state(rows *builder, const view_match_subject *subject, uint32_t entry, uint8_t flags) {
    if ((flags & LEDGER_SHARED_FLAG_VOIDED) != 0u) {
        rows_literal(builder, "voided");
        return;
    }
    view_match_put_state(builder, subject, BOOKS_MEMBER_CASH, entry);
}

static void view_match_put_cash_line(rows *builder, const view_match_subject *subject, uint32_t entry) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(subject->reads.ledger, entry);
    if (record == NULL) return;
    rows_begin(builder, VIEW_MATCH_SHAPE_LINE);
    rows_literal(builder, "Cash ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, entry);
    rows_literal(builder, " | night ");
    words_put_date(builder, VIEW_MATCH_KEY_DATE, record->night);
    rows_literal(builder, record->direction == LEDGER_SHARED_IN ? " | in " : " | out ");
    words_put_euro(builder, VIEW_MATCH_KEY_AMOUNT, record->amount_cents);
    rows_literal(builder, " | ");
    rows_text(builder, VIEW_MATCH_KEY_TEXT, money_ledger_shared_category_name(record->category));
    rows_literal(builder, " | ");
    view_match_put_counterparty(builder, money_ledger_shared_counterparty(subject->reads.ledger, entry));
    rows_literal(builder, " | ");
    view_match_put_cash_state(builder, subject, entry, record->flags);
    rows_literal(builder, "\n");
}

void view_match_put_money_line(rows *builder, const view_match_subject *subject, uint8_t kind, uint32_t ref) {
    if (kind == BOOKS_MEMBER_LINE) view_match_put_bank_line(builder, subject, ref);
    if (kind == BOOKS_MEMBER_CASH) view_match_put_cash_line(builder, subject, ref);
}

void view_match_put_signed_money(rows *builder, const view_match_subject *subject, uint8_t kind, uint32_t ref) {
    const books_bankbook_line_set *line = kind == BOOKS_MEMBER_LINE ? bankbook_line_of(subject->reads.book, ref) : NULL;
    if (line == NULL) {
        words_put_euro(builder, VIEW_MATCH_KEY_AMOUNT, rules_cash_signed(&subject->rules, ref));
        return;
    }
    words_put_money(builder, VIEW_MATCH_KEY_AMOUNT, line->amount_cents, view_match_currency_of(subject->reads.book, line->account));
}
