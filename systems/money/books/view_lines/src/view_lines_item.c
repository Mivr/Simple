#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_lines/src/view_lines_glue.h"

static const char *const view_lines_void_words[] = {"", "duplicate", "wrong_import", "other"};

static recon_line view_lines_facts_of(const view_lines_subject *subject, uint32_t line) {
    const books_bankbook_line_set *held = bankbook_line_of(subject->reads.book, line);
    recon_line facts = {0};
    int64_t euro = 0;
    if (held == NULL) return facts;
    facts.line = line;
    facts.known = 1;
    facts.booked_day = held->booked_day;
    facts.voided = held->void_reason != 0u ? 1u : 0u;
    facts.has_euro = bankbook_line_euro(subject->reads.book, line, &euro) ? 1u : 0u;
    facts.euro_cents = euro;
    return facts;
}

static bool view_lines_is_bank(const view_lines_subject *subject) {
    return subject->answered->source == BOOKS_FROM_BANK;
}

static int64_t view_lines_cash_signed(const view_lines_subject *subject, uint32_t entry) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(subject->reads.ledger, entry);
    if (record == NULL) return 0;
    if (record->direction == LEDGER_SHARED_IN) return record->amount_cents;
    return record->direction == LEDGER_SHARED_OUT ? -(int64_t)record->amount_cents : 0;
}

int64_t view_lines_item_amount(const view_lines_subject *subject, uint32_t item) {
    int64_t euro = 0;
    if (!view_lines_is_bank(subject)) return view_lines_cash_signed(subject, item);
    return bankbook_line_euro(subject->reads.book, item, &euro) ? euro : 0;
}

bool view_lines_item_voided(const view_lines_subject *subject, uint32_t item) {
    const books_bankbook_line_set *line = bankbook_line_of(subject->reads.book, item);
    const money_ledger_shared_record *entry = money_ledger_shared_entry(subject->reads.ledger, item);
    if (view_lines_is_bank(subject)) return line != NULL && line->void_reason != 0u;
    return entry != NULL && (entry->flags & LEDGER_SHARED_FLAG_VOIDED) != 0u;
}

bool view_lines_item_settled(const view_lines_subject *subject, uint32_t item) {
    recon_line facts;
    if (view_lines_item_voided(subject, item)) return true;
    if (!view_lines_is_bank(subject)) return recon_cash_matched(subject->reads.matches, subject->reads.ledger, item);
    facts = view_lines_facts_of(subject, item);
    return recon_line_matched(subject->reads.matches, &facts);
}

static uint8_t view_lines_kind_of(const view_lines_subject *subject) {
    return view_lines_is_bank(subject) ? (uint8_t)BOOKS_MEMBER_LINE : (uint8_t)BOOKS_MEMBER_CASH;
}

int64_t view_lines_item_open(const view_lines_subject *subject, uint32_t item) {
    int64_t allocated = recon_allocated_of(subject->reads.matches, view_lines_kind_of(subject), item);
    return view_lines_sub(view_lines_item_amount(subject, item), allocated);
}

static void view_lines_put_ids(rows *builder, const uint32_t *matches, size_t count) {
    rows_literal(builder, "(match ");
    for (size_t place = 0; place < count; place++) {
        if (place > 0u) rows_literal(builder, ", ");
        rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, matches[place]);
    }
    rows_literal(builder, ")");
}

static uint32_t view_lines_first_unbalanced(const recon_matches *book, const uint32_t *matches, size_t count) {
    for (size_t place = 0; place < count; place++) {
        const recon_match *held = recon_match_of(book, matches[place]);
        if (held != NULL && (held->flags & RECON_MATCH_BALANCED) == 0u) return matches[place];
    }
    return 0;
}

static void view_lines_put_partly(rows *builder, const view_lines_subject *subject, uint32_t item, size_t count) {
    int64_t allocated = recon_allocated_of(subject->reads.matches, view_lines_kind_of(subject), item);
    rows_literal(builder, "partly matched ");
    rows_cents(builder, VIEW_LINES_KEY_AMOUNT, view_lines_magnitude(allocated));
    rows_literal(builder, " of ");
    words_put_euro(builder, VIEW_LINES_KEY_AMOUNT, view_lines_magnitude(view_lines_item_amount(subject, item)));
    rows_literal(builder, " ");
    view_lines_put_ids(builder, subject->reads.scratch->matches, count);
}

static void view_lines_put_held_state(rows *builder, const view_lines_subject *subject, uint32_t item, size_t count) {
    const uint32_t *matches = subject->reads.scratch->matches;
    uint32_t unbalanced = view_lines_first_unbalanced(subject->reads.matches, matches, count);
    if (view_lines_item_settled(subject, item)) {
        rows_literal(builder, count == 1u && recon_match_in_transit(subject->reads.matches, matches[0]) ? "in transit " : "matched ");
        view_lines_put_ids(builder, matches, count);
    } else if (unbalanced != 0u) {
        rows_literal(builder, "in unbalanced match ");
        rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, unbalanced);
    } else {
        view_lines_put_partly(builder, subject, item, count);
    }
}

static void view_lines_put_state(rows *builder, const view_lines_subject *subject, uint32_t item) {
    recon_ref held = {.ref = item, .kind = view_lines_kind_of(subject)};
    size_t count = recon_matches_of(subject->reads.matches, held, subject->reads.scratch->matches,
                                    RECON_SUBJECT_MATCHES_MAX);
    if (count == 0u) {
        rows_literal(builder, "unmatched");
        return;
    }
    view_lines_put_held_state(builder, subject, item, count);
}

static void view_lines_put_part(rows *builder, uint8_t key, core_str_t value) {
    if (value.len == 0u) return;
    rows_literal(builder, " | ");
    rows_text(builder, key, value);
}

static void view_lines_put_void_word(rows *builder, uint8_t reason) {
    if (reason < sizeof view_lines_void_words / sizeof view_lines_void_words[0]) {
        rows_literal(builder, view_lines_void_words[reason]);
        return;
    }
    rows_literal(builder, "reason ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, reason);
}

static void view_lines_put_line_state(rows *builder, const view_lines_subject *subject, const books_bankbook_line_set *line) {
    rows_literal(builder, " | ");
    if (line->void_reason == 0u) {
        view_lines_put_state(builder, subject, line->line);
        return;
    }
    rows_literal(builder, "voided (");
    view_lines_put_void_word(builder, line->void_reason);
    rows_literal(builder, ")");
}

static void view_lines_put_aggregate(rows *builder, const books_bankbook_line_set *line) {
    if ((line->flags & BOOKS_LINE_AGGREGATE) == 0u) return;
    rows_literal(builder, " | sum of ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, line->rows);
    rows_literal(builder, " rows");
    if (line->value_day == 0) return;
    rows_literal(builder, " | night ");
    words_put_date(builder, VIEW_LINES_KEY_DATE, line->value_day);
}

static void view_lines_put_bank_texts(rows *builder, const bankbook_book *book, uint32_t line) {
    view_lines_put_part(builder, VIEW_LINES_KEY_NAME, bankbook_text(book, line, BOOKS_TEXT_NAME));
    view_lines_put_part(builder, VIEW_LINES_KEY_REFERENCE, bankbook_text(book, line, BOOKS_TEXT_REFERENCE));
    view_lines_put_part(builder, VIEW_LINES_KEY_PARTY_ACCOUNT, bankbook_text(book, line, BOOKS_TEXT_PARTY_ACCOUNT));
}

static void view_lines_put_bank_line(rows *builder, const view_lines_subject *subject, uint32_t line) {
    const bankbook_book *book = subject->reads.book;
    const books_bankbook_line_set *held = bankbook_line_of(book, line);
    if (held == NULL) return;
    rows_begin(builder, VIEW_LINES_SHAPE_LINE);
    rows_literal(builder, "Line ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, line);
    rows_literal(builder, " | ");
    words_put_date(builder, VIEW_LINES_KEY_DATE, held->booked_day);
    rows_literal(builder, " | ");
    view_lines_put_label(builder, book, held->account);
    rows_literal(builder, " | ");
    words_put_money(builder, VIEW_LINES_KEY_AMOUNT, held->amount_cents, view_lines_currency_of(book, held->account));
    rows_literal(builder, " | ");
    rows_text(builder, VIEW_LINES_KEY_TEXT, bankbook_kind_name(held->kind));
    view_lines_put_bank_texts(builder, book, line);
    view_lines_put_line_state(builder, subject, held);
    view_lines_put_aggregate(builder, held);
    rows_literal(builder, "\n");
}

static void view_lines_put_counterparty(rows *builder, core_str_t counterparty) {
    if (counterparty.len == 0u) {
        rows_literal(builder, "(none)");
        return;
    }
    rows_text(builder, VIEW_LINES_KEY_COUNTERPARTY, counterparty);
}

static void view_lines_put_cash_state(rows *builder, const view_lines_subject *subject, uint32_t entry, uint8_t flags) {
    if ((flags & LEDGER_SHARED_FLAG_VOIDED) != 0u) {
        rows_literal(builder, "voided");
        return;
    }
    view_lines_put_state(builder, subject, entry);
}

static void view_lines_put_cash_line(rows *builder, const view_lines_subject *subject, uint32_t entry) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(subject->reads.ledger, entry);
    if (record == NULL) return;
    rows_begin(builder, VIEW_LINES_SHAPE_LINE);
    rows_literal(builder, "Cash ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, entry);
    rows_literal(builder, " | night ");
    words_put_date(builder, VIEW_LINES_KEY_DATE, record->night);
    rows_literal(builder, record->direction == LEDGER_SHARED_IN ? " | in " : " | out ");
    words_put_euro(builder, VIEW_LINES_KEY_AMOUNT, record->amount_cents);
    rows_literal(builder, " | ");
    rows_text(builder, VIEW_LINES_KEY_TEXT, money_ledger_shared_category_name(record->category));
    rows_literal(builder, " | ");
    view_lines_put_counterparty(builder, money_ledger_shared_counterparty(subject->reads.ledger, entry));
    rows_literal(builder, " | ");
    view_lines_put_cash_state(builder, subject, entry, record->flags);
    rows_literal(builder, "\n");
}

void view_lines_put_item(rows *builder, const view_lines_subject *subject, uint32_t item) {
    if (view_lines_is_bank(subject)) {
        view_lines_put_bank_line(builder, subject, item);
    } else {
        view_lines_put_cash_line(builder, subject, item);
    }
}

bool view_lines_listed(const view_lines_subject *subject, uint32_t item) {
    if (subject->answered->status == BOOKS_STATUS_ALL) return true;
    return view_lines_item_settled(subject, item) == (subject->answered->status == BOOKS_STATUS_MATCHED);
}
