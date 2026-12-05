#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_lines/src/view_lines_glue.h"

static const view_lines_noun view_lines_line_noun = {"line", "lines"};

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
    view_lines_put_number(builder, subject->answered->subject);
    rows_literal(builder, "; nothing changed.\n");
}

static void view_lines_put_special(rows *builder, const char *words, uint32_t number, const char *rest) {
    rows_literal(builder, "Refused: ");
    rows_literal(builder, words);
    if (rest != NULL) {
        view_lines_put_number(builder, number);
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

void view_lines_fill_set_account(rows *builder, const void *subject) {
    const view_lines_subject *held = subject;
    const books_answered *answered = held->answered;
    const bankbook_book *book = held->reads.book;
    bool adding = answered->added != 0u;
    const books_bankbook_account_set *account = bankbook_account(book, answered->account);
    rows_begin(builder, VIEW_LINES_SHAPE_HEAD);
    if (answered->outcome == BOOKS_OUTCOME_REFUSED) {
        view_lines_account_refused(builder, held);
    } else if (answered->outcome == BOOKS_OUTCOME_UNCHANGED) {
        rows_literal(builder, "Unchanged.\n");
        view_lines_put_account_line(builder, book, answered->account);
    } else if (account == NULL) {
        view_lines_put_not_recorded(builder, adding ? "added" : "changed");
    } else {
        rows_literal(builder, adding ? "Added account " : "Changed account ");
        view_lines_put_number(builder, account->account);
        if (adding) rows_literal(builder, " ");
        if (adding) rows_text(builder, VIEW_LINES_KEY_LABEL, view_lines_label_of(account));
        rows_literal(builder, ".\n");
        view_lines_put_account_line(builder, book, answered->account);
    }
}

static void view_lines_put_recorded(rows *builder, const bankbook_book *book, const books_bankbook_statement_set *fact) {
    uint16_t currency = view_lines_currency_of(book, fact->account);
    rows_literal(builder, "Recorded statement ");
    view_lines_put_number(builder, fact->statement);
    rows_literal(builder, " of ");
    view_lines_put_label(builder, book, fact->account);
    rows_literal(builder, ", ");
    view_lines_put_date(builder, fact->from_day);
    rows_literal(builder, " to ");
    view_lines_put_date(builder, fact->to_day);
    rows_literal(builder, ": ");
    view_lines_put_count(builder, fact->n_lines, &view_lines_line_noun);
    rows_literal(builder, " expected, ");
    view_lines_put_money(builder, fact->opening_cents, currency);
    rows_literal(builder, " to ");
    view_lines_put_money(builder, fact->closing_cents, currency);
    rows_literal(builder, ".\n");
}

static void view_lines_put_file_sentence(rows *builder, const char *start, uint32_t first, const char *middle,
                                         uint32_t second) {
    rows_literal(builder, start);
    view_lines_put_number(builder, first);
    rows_literal(builder, middle);
    view_lines_put_number(builder, second);
    rows_literal(builder, ".\n");
}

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
        view_lines_put_file_sentence(builder, "Attached file ", held->file, " to statement ", held->statement);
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
        view_lines_put_file_sentence(builder, "Unchanged: statement ", held->statement, " already has file ", held->file);
    } else {
        rows_literal(builder, "Already recorded as statement ");
        view_lines_put_number(builder, answered->subject);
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
