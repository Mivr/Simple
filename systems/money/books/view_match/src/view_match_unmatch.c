#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_match/src/view_match_glue.h"

static void view_match_put_member_line(rows *builder, const view_match_subject *subject, const recon_member *member) {
    if (member->kind == BOOKS_MEMBER_INVOICE) view_match_put_invoice_line(builder, subject, member->ref);
    if (member->kind == BOOKS_MEMBER_REQUEST) view_match_put_request_line(builder, subject, member->ref);
    if (member->kind == BOOKS_MEMBER_REASON) view_match_put_reason_line(builder, subject, member);
}

static view_match_noted view_match_noted_of(const view_match_subject *subject, uint32_t member) {
    view_match_noted noted = {.match = subject->answered->match};
    if (!planner_note_line(subject->text, member, &noted.note, &noted.code)) noted.note = PLANNER_NOTE_NONE;
    return noted;
}

static void view_match_put_removals(rows *builder, const view_match_subject *subject, const rules_plan *plan,
                                    bool warnings) {
    for (uint32_t member = 0; member < view_match_members_in(plan); member++) {
        view_match_noted noted = view_match_noted_of(subject, member);
        if (warnings) {
            view_match_put_removal_warning(builder, plan, member, &noted);
        } else {
            view_match_put_removed(builder, plan, member, &noted);
        }
    }
}

void view_match_fill_dissolved(rows *builder, const void *subject) {
    const view_match_subject *held = subject;
    const recon_member *members[RECON_MATCH_MEMBERS_MAX];
    size_t count = view_match_members_of(held, held->answered->match, members);
    rules_plan *plan = &held->scratch->plan;
    view_match_plan_of_members(plan, members, count);
    rows_begin(builder, VIEW_MATCH_SHAPE_HEAD);
    rows_literal(builder, "Dissolved match ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, held->answered->match);
    rows_literal(builder, ".\n");
    for (size_t place = 0; place < count; place++) {
        view_match_put_money_line(builder, held, members[place]->kind, members[place]->ref);
    }
    for (size_t place = 0; place < count; place++) view_match_put_member_line(builder, held, members[place]);
    view_match_put_removals(builder, held, plan, false);
    view_match_put_removals(builder, held, plan, true);
}

void view_match_fill_unmatch_refused(rows *builder, const void *subject) {
    const view_match_subject *held = subject;
    view_match_failure failure;
    view_match_failure_of(held, &failure);
    rows_begin(builder, VIEW_MATCH_SHAPE_HEAD);
    if (failure.kind == PLANNER_FAIL_NOT_RECORDED) {
        rows_literal(builder, "Not dissolved: the change could not be recorded.\n");
        return;
    }
    if (failure.kind != PLANNER_FAIL_DISSOLVED) {
        view_match_put_refusal(builder, &failure);
        return;
    }
    rows_literal(builder, "Refused: match ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, failure.match);
    rows_literal(builder, " is already dissolved; nothing changed.\n");
}

static const char *const view_match_void_words[VIEW_MATCH_VOID_REASONS] = {"duplicate", "wrong_import", "other"};

static void view_match_put_what(rows *builder, uint8_t what, uint32_t subject) {
    rows_literal(builder, what == BOOKS_VOID_LINE ? "line " : "statement ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, subject);
}

static uint32_t view_match_lines_of(const bankbook_book *book, uint32_t statement) {
    uint32_t count = 0;
    uint32_t used = book->n_lines < BOOKS_LINES_MAX ? book->n_lines : BOOKS_LINES_MAX;
    for (uint32_t line = 1; line <= used; line++) {
        const books_bankbook_line_set *held = bankbook_line_of(book, line);
        if (held != NULL && held->statement == statement) count++;
    }
    return count;
}

static void view_match_put_statement_words(rows *builder, const view_match_subject *subject, uint32_t statement) {
    static const words_noun line_noun = {"line", "lines"};
    const books_bankbook_statement_set *held = bankbook_statement(subject->reads.book, statement);
    if (held == NULL) return;
    rows_literal(builder, " of ");
    view_match_put_label(builder, subject->reads.book, held->account);
    rows_literal(builder, ", ");
    words_put_date(builder, VIEW_MATCH_KEY_DATE, held->from_day);
    rows_literal(builder, " to ");
    words_put_date(builder, VIEW_MATCH_KEY_DATE, held->to_day);
    rows_literal(builder, ", and its ");
    words_put_count(builder, VIEW_MATCH_KEY_NUMBER, view_match_lines_of(subject->reads.book, statement), &line_noun);
}

void view_match_fill_voided(rows *builder, const void *subject) {
    const view_match_subject *held = subject;
    const books_answered *answered = held->answered;
    rows_begin(builder, VIEW_MATCH_SHAPE_HEAD);
    rows_literal(builder, "Voided ");
    view_match_put_what(builder, answered->what, answered->subject);
    if (answered->what != BOOKS_VOID_LINE) view_match_put_statement_words(builder, held, answered->subject);
    rows_literal(builder, " (");
    rows_literal(builder, view_match_void_words[(answered->reason - 1u) % VIEW_MATCH_VOID_REASONS]);
    rows_literal(builder, ").\n");
    if (answered->what == BOOKS_VOID_LINE) view_match_put_bank_line(builder, held, answered->subject);
}

static void view_match_put_already_voided(rows *builder, const books_answered *answered) {
    rows_literal(builder, "Refused: ");
    view_match_put_what(builder, answered->what, answered->subject);
    rows_literal(builder, " is already voided; nothing changed.\n");
}

static void view_match_put_void_words(rows *builder, const books_answered *answered) {
    rows_literal(builder, "Refused: ");
    switch (answered->reopens) {
    case BOOKS_BANKBOOK_REJECT_BAD_FIELD:
        rows_literal(builder, answered->what == BOOKS_VOID_LINE ? "the line" : "the statement");
        rows_literal(builder, " is not valid (a field outside its limits); nothing changed.\n");
        break;
    case BOOKS_BANKBOOK_REJECT_UNKNOWN:
        rows_literal(builder, "the account, statement or line is not known; nothing changed.\n");
        break;
    default:
        rows_literal(builder, "the change is not valid (reason ");
        rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, answered->reopens);
        rows_literal(builder, "); nothing changed.\n");
        break;
    }
}

static void view_match_put_void_rejected(rows *builder, const books_answered *answered) {
    if (answered->reopens == BOOKS_BANKBOOK_REJECT_VOIDED) {
        view_match_put_already_voided(builder, answered);
    } else if (answered->reopens == BOOKS_BANKBOOK_REJECT_CLOSED) {
        rows_literal(builder, "Refused: ");
        view_match_put_closed(builder, answered->month_day);
        rows_literal(builder, ". Nothing changed.\n");
    } else {
        view_match_put_void_words(builder, answered);
    }
}

static void view_match_put_void_refusal(rows *builder, const books_answered *answered) {
    if (answered->refusal == PLANNER_FAIL_IN_MATCH) {
        rows_literal(builder, "Refused: line ");
        rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, answered->subject);
        rows_literal(builder, " is in match ");
        rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, answered->match);
        rows_literal(builder, "; dissolve it with unmatch first. Nothing changed.\n");
    } else if (answered->refusal == PLANNER_FAIL_ALREADY_VOIDED) {
        view_match_put_already_voided(builder, answered);
    } else if (answered->refusal == PLANNER_FAIL_REJECTED) {
        view_match_put_void_rejected(builder, answered);
    } else {
        rows_literal(builder, "Not voided: the change could not be recorded.\n");
    }
}

void view_match_fill_void_refused(rows *builder, const void *subject) {
    const view_match_subject *held = subject;
    rows_begin(builder, VIEW_MATCH_SHAPE_HEAD);
    view_match_put_void_refusal(builder, held->answered);
}
