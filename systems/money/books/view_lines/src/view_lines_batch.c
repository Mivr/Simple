#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/view_lines/src/view_lines_glue.h"

enum { TEXT_NAMES = 4 };

static const char *const view_lines_text_names[TEXT_NAMES] = {"", "name", "reference", "party account"};
static const words_noun view_lines_line_noun = {"line", "lines"};

typedef struct view_lines_tally {
    size_t recorded;
    size_t held;
    size_t refused;
} view_lines_tally;

static books_line_result view_lines_result_at(const view_lines_batch_subject *subject, size_t index) {
    books_line_result result;
    memcpy(&result, subject->results + index * sizeof result, sizeof result);
    return result;
}

static view_lines_tally view_lines_tally_of(const view_lines_batch_subject *subject) {
    view_lines_tally counts = {0, 0, 0};
    for (size_t index = 0; index < subject->answered->line_count; index++) {
        uint8_t outcome = view_lines_result_at(subject, index).outcome;
        if (outcome == BOOKS_LINE_RECORDED) counts.recorded++;
        if (outcome == BOOKS_LINE_HELD) counts.held++;
        if (outcome == BOOKS_LINE_REFUSED) counts.refused++;
    }
    return counts;
}

bool view_lines_batch_succeeded(const view_lines_batch_subject *subject) {
    view_lines_tally counts = view_lines_tally_of(subject);
    return counts.recorded + counts.held > 0u || counts.refused == 0u;
}

static uint8_t view_lines_account_of_statement(const view_lines_batch_subject *subject) {
    const books_bankbook_statement_set *held = bankbook_statement(subject->book, subject->answered->statement);
    return held == NULL ? (uint8_t)0 : held->account;
}

static void view_lines_put_words_or_failure(rows *builder, const view_lines_batch_subject *subject,
                                            const view_lines_refusal *refusal) {
    if (refusal->reason != 0u) {
        view_lines_put_words(builder, subject->book, refusal);
        return;
    }
    rows_literal(builder, "could not be recorded");
}

static void view_lines_put_refused(rows *builder, const view_lines_batch_subject *subject, size_t index) {
    books_line_result result = view_lines_result_at(subject, index);
    uint8_t account = view_lines_account_of_statement(subject);
    view_lines_refusal refusal = {.object = VIEW_LINES_OBJECT_LINE, .reason = result.reason, .account = account,
                                  .subject = subject->answered->statement, .day = result.booked_day};
    rows_begin(builder, VIEW_LINES_SHAPE_LINE);
    rows_literal(builder, "- line ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, index);
    rows_literal(builder, " (");
    words_put_date(builder, VIEW_LINES_KEY_DATE, result.booked_day);
    rows_literal(builder, " ");
    words_put_money(builder, VIEW_LINES_KEY_AMOUNT, result.amount_cents, view_lines_currency_of(subject->book, account));
    rows_literal(builder, "): ");
    view_lines_put_words_or_failure(builder, subject, &refusal);
    rows_literal(builder, "\n");
}

static void view_lines_put_stopped(rows *builder, const view_lines_batch_subject *subject, size_t index) {
    books_line_result result = view_lines_result_at(subject, index);
    uint8_t account = view_lines_account_of_statement(subject);
    view_lines_refusal refusal = {.object = VIEW_LINES_OBJECT_TEXT, .reason = result.stopped_reason,
                                  .account = account, .subject = subject->answered->statement};
    rows_begin(builder, VIEW_LINES_SHAPE_LINE);
    rows_literal(builder, "- line ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, index);
    rows_literal(builder, ": its ");
    rows_literal(builder, view_lines_text_names[result.stopped_field < TEXT_NAMES ? result.stopped_field : 0]);
    rows_literal(builder, " was not recorded completely (");
    view_lines_put_words_or_failure(builder, subject, &refusal);
    rows_literal(builder, ").\n");
}

static void view_lines_put_head(rows *builder, const view_lines_batch_subject *subject, const view_lines_tally *counts) {
    rows_begin(builder, VIEW_LINES_SHAPE_HEAD);
    rows_literal(builder, "Statement ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, subject->answered->statement);
    rows_literal(builder, " of ");
    view_lines_put_label(builder, subject->book, view_lines_account_of_statement(subject));
    rows_literal(builder, ": ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, counts->recorded);
    rows_literal(builder, " recorded, ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, counts->held);
    rows_literal(builder, " already held, ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, counts->refused);
    rows_literal(builder, " refused.\n");
}

typedef struct view_lines_closing {
    const books_bankbook_statement_set *held;
    uint32_t lines;
    int64_t sum;
    uint16_t currency;
} view_lines_closing;

static void view_lines_put_complete(rows *builder, const view_lines_closing *closing) {
    rows_literal(builder, " is complete: ");
    words_put_count(builder, VIEW_LINES_KEY_NUMBER, closing->lines, &view_lines_line_noun);
    rows_literal(builder, ", ");
    words_put_sum(builder, VIEW_LINES_KEY_AMOUNT, closing->sum, closing->currency);
    rows_literal(builder, " from ");
    words_put_money(builder, VIEW_LINES_KEY_AMOUNT, closing->held->opening_cents, closing->currency);
    rows_literal(builder, " to ");
    words_put_money(builder, VIEW_LINES_KEY_AMOUNT, closing->held->closing_cents, closing->currency);
    rows_literal(builder, ".\n");
}

static void view_lines_put_incomplete(rows *builder, const view_lines_closing *closing) {
    rows_literal(builder, " is not complete yet: ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, closing->lines);
    rows_literal(builder, " of ");
    words_put_count(builder, VIEW_LINES_KEY_NUMBER, closing->held->n_lines, &view_lines_line_noun);
    rows_literal(builder, ", sum ");
    words_put_sum(builder, VIEW_LINES_KEY_AMOUNT, closing->sum, closing->currency);
    rows_literal(builder, ", expected ");
    words_put_sum(builder, VIEW_LINES_KEY_AMOUNT, view_lines_sub(closing->held->closing_cents, closing->held->opening_cents), closing->currency);
    rows_literal(builder, ".\n");
}

static void view_lines_put_completeness(rows *builder, const view_lines_batch_subject *subject) {
    uint32_t statement = subject->answered->statement;
    view_lines_closing closing = {.held = bankbook_statement(subject->book, statement)};
    if (closing.held == NULL) return;
    closing.currency = view_lines_currency_of(subject->book, closing.held->account);
    rows_begin(builder, VIEW_LINES_SHAPE_LINE);
    rows_literal(builder, "Statement ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, statement);
    if (bankbook_statement_done(subject->book, statement, &closing.lines, &closing.sum)) {
        view_lines_put_complete(builder, &closing);
    } else {
        view_lines_put_incomplete(builder, &closing);
    }
}

void view_lines_fill_batch(rows *builder, const void *subject) {
    const view_lines_batch_subject *held = subject;
    view_lines_tally counts = view_lines_tally_of(held);
    size_t line_count = held->answered->line_count;
    view_lines_put_head(builder, held, &counts);
    for (size_t index = 0; index < line_count; index++) {
        if (view_lines_result_at(held, index).outcome == BOOKS_LINE_REFUSED) view_lines_put_refused(builder, held, index);
    }
    for (size_t index = 0; index < line_count; index++) {
        if (view_lines_result_at(held, index).stopped_field != 0u) view_lines_put_stopped(builder, held, index);
    }
    view_lines_put_completeness(builder, held);
}
