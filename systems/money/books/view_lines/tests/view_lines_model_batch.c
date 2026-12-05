#include <string.h>

#include "systems/money/books/view_lines/tests/view_lines_model.h"

static const char *const text_names[4] = {"", "name", "reference", "party account"};

static books_line_result result_at(const unsigned char *tail, size_t index) {
    books_line_result result;
    memcpy(&result, tail + index * sizeof result, sizeof result);
    return result;
}

static uint8_t statement_account(const bankbook_book *book, uint32_t statement) {
    if (statement == 0u || statement > book->n_statements || statement > BOOKS_STATEMENTS_MAX) return 0;
    return book->statements[statement - 1u].account;
}

static void words_or_failure(const bankbook_book *book, const model_words *words) {
    if (words->reason == 0u) model_put("could not be recorded");
    else model_words_put(book, words);
}

static void refused_line(const bankbook_book *book, const books_answered_batch *answered, const books_line_result *result,
                         size_t index) {
    uint8_t account = statement_account(book, answered->statement);
    model_words words = {.object = 2, .reason = result->reason, .account = account, .subject = answered->statement,
                         .day = result->booked_day};
    model_put("- line ");
    model_u64(index);
    model_put(" (");
    model_date(result->booked_day);
    model_put(" ");
    model_money(result->amount_cents, model_currency(book, account));
    model_put("): ");
    words_or_failure(book, &words);
    model_put("\n");
}

static void stopped_line(const bankbook_book *book, const books_answered_batch *answered, const books_line_result *result,
                         size_t index) {
    model_words words = {.object = 3, .reason = result->stopped_reason, .account = statement_account(book, answered->statement),
                         .subject = answered->statement};
    model_put("- line ");
    model_u64(index);
    model_put(": its ");
    model_put(text_names[result->stopped_field < 4u ? result->stopped_field : 0u]);
    model_put(" was not recorded completely (");
    words_or_failure(book, &words);
    model_put(").\n");
}

static void done_text(const books_bankbook_statement_set *held, uint32_t lines, int64_t sum, uint16_t currency) {
    model_count(lines, "line", "lines");
    model_put(", ");
    model_sum(sum, currency);
    model_put(" from ");
    model_money(held->opening_cents, currency);
    model_put(" to ");
    model_money(held->closing_cents, currency);
}

static void missing_text(const books_bankbook_statement_set *held, uint32_t lines, int64_t sum, uint16_t currency) {
    model_u64(lines);
    model_put(" of ");
    model_count(held->n_lines, "line", "lines");
    model_put(", sum ");
    model_sum(sum, currency);
    model_put(", expected ");
    model_sum(model_subtract(held->closing_cents, held->opening_cents), currency);
}

static void completeness(const bankbook_book *book, uint32_t statement) {
    const books_bankbook_statement_set *held;
    uint32_t lines = 0;
    int64_t sum = 0;
    bool done;
    if (statement == 0u || statement > book->n_statements || statement > BOOKS_STATEMENTS_MAX) return;
    held = &book->statements[statement - 1u];
    done = bankbook_statement_done(book, statement, &lines, &sum);
    model_put("Statement ");
    model_u64(statement);
    model_put(done ? " is complete: " : " is not complete yet: ");
    if (done) done_text(held, lines, sum, model_currency(book, held->account));
    else missing_text(held, lines, sum, model_currency(book, held->account));
    model_put(".\n");
}

bool model_batch_failed(const books_answered_batch *answered, const unsigned char *tail) {
    size_t recorded = 0, held = 0, refused = 0;
    for (size_t index = 0; index < answered->line_count; index++) {
        uint8_t outcome = result_at(tail, index).outcome;
        recorded += outcome == BOOKS_LINE_RECORDED;
        held += outcome == BOOKS_LINE_HELD;
        refused += outcome == BOOKS_LINE_REFUSED;
    }
    return !(recorded + held > 0u || refused == 0u);
}

void model_batch_text(const model_state *state, const books_answered_batch *answered, const unsigned char *tail) {
    const bankbook_book *book = state->book;
    size_t recorded = 0, held = 0, refused = 0;
    for (size_t index = 0; index < answered->line_count; index++) {
        uint8_t outcome = result_at(tail, index).outcome;
        recorded += outcome == BOOKS_LINE_RECORDED;
        held += outcome == BOOKS_LINE_HELD;
        refused += outcome == BOOKS_LINE_REFUSED;
    }
    model_put("Statement ");
    model_u64(answered->statement);
    model_put(" of ");
    model_account_label(book, statement_account(book, answered->statement));
    model_put(": ");
    model_u64(recorded);
    model_put(" recorded, ");
    model_u64(held);
    model_put(" already held, ");
    model_u64(refused);
    model_put(" refused.\n");
    for (size_t index = 0; index < answered->line_count; index++) {
        books_line_result result = result_at(tail, index);
        if (result.outcome == BOOKS_LINE_REFUSED) refused_line(book, answered, &result, index);
    }
    for (size_t index = 0; index < answered->line_count; index++) {
        books_line_result result = result_at(tail, index);
        if (result.stopped_field != 0u) stopped_line(book, answered, &result, index);
    }
    completeness(book, answered->statement);
}
