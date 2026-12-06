#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_lines/src/view_lines_glue.h"

static const words_noun view_lines_line_noun = {"line", "lines"};

static bool view_lines_account_failed(const view_lines_subject *subject) {
    const books_answered *answered = subject->answered;
    if (answered->outcome == BOOKS_OUTCOME_UNCHANGED) return false;
    return answered->outcome == BOOKS_OUTCOME_REFUSED || bankbook_account(subject->reads.book, answered->account) == NULL;
}

static bool view_lines_statement_failed(const view_lines_subject *subject) {
    const books_answered *answered = subject->answered;
    bool held = bankbook_statement(subject->reads.book, answered->subject) != NULL;
    if (answered->outcome == BOOKS_OUTCOME_REFUSED) return true;
    if (answered->outcome == BOOKS_OUTCOME_DONE) return !held;
    return answered->added == 0u ? !held : answered->subject == 0u;
}

bool view_lines_write_failed(const view_lines_subject *subject) {
    if (subject->answered->call.ticket.tool == VIEW_LINES_TOOL_SET_ACCOUNT) return view_lines_account_failed(subject);
    return view_lines_statement_failed(subject);
}

static void view_lines_put_label_taken(rows *builder, const view_lines_subject *subject) {
    rows_literal(builder, "Refused: ");
    rows_text(builder, VIEW_LINES_KEY_LABEL, subject->text);
    rows_literal(builder, " is already used by account ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, subject->answered->subject);
    rows_literal(builder, "; nothing changed.\n");
}

static void view_lines_put_special(rows *builder, const char *words, uint32_t number, const char *rest) {
    rows_literal(builder, "Refused: ");
    rows_literal(builder, words);
    if (rest != NULL) {
        rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, number);
        rows_literal(builder, rest);
    }
    rows_literal(builder, "; nothing changed.\n");
}

static void view_lines_account_refused(rows *builder, const view_lines_subject *subject) {
    const books_answered *answered = subject->answered;
    view_lines_refusal refusal = {.object = VIEW_LINES_OBJECT_ACCOUNT, .reason = answered->reason,
                                  .account = answered->account, .subject = answered->subject, .day = answered->from_day};
    if (answered->refusal == VIEW_LINES_REFUSAL_LABEL_TAKEN) {
        view_lines_put_label_taken(builder, subject);
    } else if (answered->reason == BOOKS_BANKBOOK_REJECT_BAD_DATE) {
        view_lines_put_special(builder, "closed_date is before opened_date", 0, NULL);
    } else if (answered->reason == BOOKS_BANKBOOK_REJECT_UNKNOWN) {
        view_lines_put_special(builder, "account ", answered->account, " is not known");
    } else {
        view_lines_put_refusal(builder, subject->reads.book, &refusal);
    }
}

static void view_lines_put_account_done(rows *builder, const view_lines_subject *subject,
                                        const books_bankbook_account_set *account) {
    bool adding = subject->answered->added != 0u;
    rows_literal(builder, adding ? "Added account " : "Changed account ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, account->account);
    if (adding) {
        rows_literal(builder, " ");
        rows_text(builder, VIEW_LINES_KEY_LABEL, view_lines_label_of(account));
    }
    rows_literal(builder, ".\n");
    view_lines_put_account_line(builder, subject->reads.book, subject->answered->account);
}

void view_lines_fill_set_account(rows *builder, const void *subject) {
    const view_lines_subject *held = subject;
    const books_answered *answered = held->answered;
    const books_bankbook_account_set *account = bankbook_account(held->reads.book, answered->account);
    rows_begin(builder, VIEW_LINES_SHAPE_HEAD);
    if (answered->outcome == BOOKS_OUTCOME_REFUSED) {
        view_lines_account_refused(builder, held);
    } else if (answered->outcome == BOOKS_OUTCOME_UNCHANGED) {
        rows_literal(builder, "Unchanged.\n");
        view_lines_put_account_line(builder, held->reads.book, answered->account);
    } else if (account == NULL) {
        view_lines_put_not_recorded(builder, answered->added != 0u ? "added" : "changed");
    } else {
        view_lines_put_account_done(builder, held, account);
    }
}

static void view_lines_put_recorded(rows *builder, const bankbook_book *book, const books_bankbook_statement_set *fact) {
    uint16_t currency = view_lines_currency_of(book, fact->account);
    rows_literal(builder, "Recorded statement ");
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, fact->statement);
    rows_literal(builder, " of ");
    view_lines_put_label(builder, book, fact->account);
    rows_literal(builder, ", ");
    words_put_date(builder, VIEW_LINES_KEY_DATE, fact->from_day);
    rows_literal(builder, " to ");
    words_put_date(builder, VIEW_LINES_KEY_DATE, fact->to_day);
    rows_literal(builder, ": ");
    words_put_count(builder, VIEW_LINES_KEY_NUMBER, fact->n_lines, &view_lines_line_noun);
    rows_literal(builder, " expected, ");
    words_put_money(builder, VIEW_LINES_KEY_AMOUNT, fact->opening_cents, currency);
    rows_literal(builder, " to ");
    words_put_money(builder, VIEW_LINES_KEY_AMOUNT, fact->closing_cents, currency);
    rows_literal(builder, ".\n");
}

typedef struct view_lines_sentence {
    const char *start;
    const char *middle;
} view_lines_sentence;

static void view_lines_put_file_sentence(rows *builder, const view_lines_sentence *sentence, uint32_t first, uint32_t second) {
    rows_literal(builder, sentence->start);
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, first);
    rows_literal(builder, sentence->middle);
    rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, second);
    rows_literal(builder, ".\n");
}

static const view_lines_sentence view_lines_attached = {"Attached file ", " to statement "};
static const view_lines_sentence view_lines_unchanged = {"Unchanged: statement ", " already has file "};

static void view_lines_statement_refused(rows *builder, const view_lines_subject *subject) {
    const books_answered *answered = subject->answered;
    view_lines_refusal refusal = {.object = VIEW_LINES_OBJECT_STATEMENT, .reason = answered->reason,
                                  .account = answered->account, .subject = answered->subject, .day = answered->from_day};
    switch (answered->reason) {
    case BOOKS_BANKBOOK_REJECT_BAD_DATE:
        view_lines_put_special(builder, "the days are not valid (to_date before from_date, or more than 400 days)", 0, NULL);
        break;
    case BOOKS_BANKBOOK_REJECT_BAD_AMOUNT:
        view_lines_put_special(builder, "a balance is above 100000000 in size", 0, NULL);
        break;
    case BOOKS_BANKBOOK_REJECT_UNKNOWN:
        view_lines_put_special(builder, "the account or statement is not known", 0, NULL);
        break;
    default: view_lines_put_refusal(builder, subject->reads.book, &refusal); break;
    }
}

static void view_lines_statement_done(rows *builder, const view_lines_subject *subject) {
    const books_answered *answered = subject->answered;
    const books_bankbook_statement_set *held = bankbook_statement(subject->reads.book, answered->subject);
    if (held == NULL) {
        view_lines_put_not_recorded(builder, "recorded");
    } else if (answered->added == 0u) {
        view_lines_put_file_sentence(builder, &view_lines_attached, held->file, held->statement);
    } else {
        view_lines_put_recorded(builder, subject->reads.book, held);
    }
}

static void view_lines_statement_unchanged(rows *builder, const view_lines_subject *subject) {
    const books_answered *answered = subject->answered;
    const books_bankbook_statement_set *held = bankbook_statement(subject->reads.book, answered->subject);
    if (view_lines_write_failed(subject)) {
        view_lines_put_not_recorded(builder, "recorded");
    } else if (answered->added == 0u) {
        view_lines_put_file_sentence(builder, &view_lines_unchanged, held->statement, held->file);
    } else {
        rows_literal(builder, "Already recorded as statement ");
        rows_unsigned(builder, VIEW_LINES_KEY_NUMBER, answered->subject);
        rows_literal(builder, ".\n");
    }
}

void view_lines_fill_statement(rows *builder, const void *subject) {
    const view_lines_subject *held = subject;
    rows_begin(builder, VIEW_LINES_SHAPE_HEAD);
    if (held->answered->outcome == BOOKS_OUTCOME_REFUSED) {
        view_lines_statement_refused(builder, held);
    } else if (held->answered->outcome == BOOKS_OUTCOME_UNCHANGED) {
        view_lines_statement_unchanged(builder, held);
    } else {
        view_lines_statement_done(builder, held);
    }
}
