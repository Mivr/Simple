#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_match/src/view_match_glue.h"

static const char view_match_not_usable[] =
    " cannot take money (voided, not read, a proforma, no euro amount, or a cancelled request)";

void view_match_put_not_usable(rows *builder) {
    rows_literal(builder, view_match_not_usable);
}

void view_match_failure_of(const view_match_subject *subject, view_match_failure *failure) {
    const books_answered *answered = subject->answered;
    const recon_match *held = recon_match_of(subject->reads.matches, answered->match);
    *failure = (view_match_failure){.kind = answered->refusal, .reject = (uint8_t)answered->reopens,
                                    .member_kind = answered->item_kind, .plan_reason = answered->reason,
                                    .member_ref = answered->subject, .match = answered->match,
                                    .members = answered->count, .day = answered->month_day,
                                    .match_day = answered->from_day, .money = answered->money_cents,
                                    .explained = answered->explained_cents, .open = answered->amount_cents};
    if (held == NULL) return;
    failure->held = held->n_members;
    if (failure->match_day == 0) failure->match_day = held->month_day;
    if (answered->call.ticket.tool == VIEW_MATCH_TOOL_UNMATCH && failure->kind == PLANNER_FAIL_REJECTED) {
        failure->day = held->month_day;
    }
}

void view_match_put_closed(rows *builder, int32_t day) {
    words_put_month(builder, VIEW_MATCH_KEY_DATE, day);
    rows_literal(builder, " is closed; reopen it first");
}

void view_match_put_member(rows *builder, const view_match_failure *failure) {
    if (failure->member_kind != BOOKS_MEMBER_REASON) {
        view_match_put_item(builder, failure->member_kind, failure->member_ref);
        return;
    }
    rows_literal(builder, "reason ");
    rows_text(builder, VIEW_MATCH_KEY_TEXT, recon_reason_name(failure->plan_reason));
}

void view_match_put_span(rows *builder, const view_match_failure *failure) {
    view_match_put_member(builder, failure);
    rows_literal(builder, " is of ");
    words_put_month(builder, VIEW_MATCH_KEY_DATE, failure->day);
    rows_literal(builder, ", not of the match's month ");
    words_put_month(builder, VIEW_MATCH_KEY_DATE, failure->match_day);
    rows_literal(builder, " or the next");
}

static void view_match_put_unbalanced(rows *builder, const view_match_failure *failure) {
    rows_literal(builder, "the match does not balance: money ");
    words_put_euro(builder, VIEW_MATCH_KEY_AMOUNT, failure->money);
    rows_literal(builder, ", explained ");
    words_put_euro(builder, VIEW_MATCH_KEY_AMOUNT, failure->explained);
    rows_literal(builder, ", difference ");
    words_put_euro(builder, VIEW_MATCH_KEY_AMOUNT, view_match_sum(failure->money, failure->explained));
    rows_literal(builder, ". Give amounts, add a reason, or add the missing item");
}

static void view_match_put_needs(rows *builder, const view_match_failure *failure, const char *what) {
    rows_literal(builder, "reason ");
    rows_text(builder, VIEW_MATCH_KEY_TEXT, recon_reason_name(failure->plan_reason));
    rows_literal(builder, what);
}

static void view_match_put_incomplete(rows *builder, const view_match_failure *failure, uint32_t held) {
    rows_literal(builder, "match ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, failure->match);
    rows_literal(builder, " holds ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, held);
    rows_literal(builder, " of ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, failure->members);
    rows_literal(builder, " members and does not balance; dissolve it with unmatch and match again");
}

static bool view_match_put_member_words(rows *builder, const view_match_failure *failure) {
    const char *after = NULL;
    switch (failure->kind) {
    case PLANNER_FAIL_VOIDED: after = " is voided"; break;
    case PLANNER_FAIL_CANCELLED: after = " is cancelled"; break;
    case PLANNER_FAIL_SIGN: after = " has the wrong sign for this match"; break;
    case PLANNER_FAIL_UNUSABLE:
        after = failure->member_kind == BOOKS_MEMBER_INVOICE ? " cannot take money (not read, a proforma, or no euro amount)"
                                                             : view_match_not_usable;
        break;
    default: return false;
    }
    view_match_put_member(builder, failure);
    rows_literal(builder, after);
    return true;
}

static const char *view_match_needs_of(uint8_t kind) {
    switch (kind) {
    case PLANNER_FAIL_NIGHT: return " needs night";
    case PLANNER_FAIL_PAYEE: return " needs payee";
    case PLANNER_FAIL_NOTE: return " needs note";
    case PLANNER_FAIL_NOTHING_TO_BALANCE: return " has nothing to balance";
    default: return NULL;
    }
}

static bool view_match_put_plan_words(rows *builder, const view_match_failure *failure) {
    const char *needs = view_match_needs_of(failure->kind);
    if (needs != NULL) {
        view_match_put_needs(builder, failure, needs);
        return true;
    }
    switch (failure->kind) {
    case PLANNER_FAIL_CLOSED: view_match_put_closed(builder, failure->day); return true;
    case PLANNER_FAIL_SPAN: view_match_put_span(builder, failure); return true;
    case PLANNER_FAIL_UNBALANCED: view_match_put_unbalanced(builder, failure); return true;
    default: return false;
    }
}

static void view_match_put_held(rows *builder, const view_match_failure *failure) {
    view_match_put_member(builder, failure);
    rows_literal(builder, " is already matched (match ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, failure->match);
    rows_literal(builder, ")");
}

void view_match_put_over(rows *builder, const view_match_failure *failure) {
    view_match_put_member(builder, failure);
    rows_literal(builder, " has only ");
    words_put_euro(builder, VIEW_MATCH_KEY_AMOUNT, failure->open);
    rows_literal(builder, " open");
}

void view_match_put_failure(rows *builder, const view_match_failure *failure) {
    if (view_match_put_member_words(builder, failure) || view_match_put_plan_words(builder, failure)) return;
    if (failure->kind == PLANNER_FAIL_HELD) {
        view_match_put_held(builder, failure);
    } else if (failure->kind == PLANNER_FAIL_OVER) {
        view_match_put_over(builder, failure);
    } else if (failure->kind == PLANNER_FAIL_REJECTED) {
        view_match_put_recon_words(builder, failure);
    } else if (failure->kind == PLANNER_FAIL_INCOMPLETE) {
        view_match_put_incomplete(builder, failure, failure->held);
    } else {
        rows_literal(builder, "the change could not be recorded");
    }
}

static bool view_match_words_hold_semicolon(const view_match_failure *failure) {
    if (failure->kind == PLANNER_FAIL_CLOSED) return true;
    return failure->kind == PLANNER_FAIL_REJECTED && failure->reject == BOOKS_RECON_REJECT_CLOSED;
}

void view_match_put_refusal(rows *builder, const view_match_failure *failure) {
    if (failure->kind == PLANNER_FAIL_INCOMPLETE) {
        rows_literal(builder, "Not matched completely: ");
        view_match_put_failure(builder, failure);
        rows_literal(builder, ".\n");
        return;
    }
    rows_literal(builder, "Refused: ");
    view_match_put_failure(builder, failure);
    if (failure->kind == PLANNER_FAIL_UNBALANCED || view_match_words_hold_semicolon(failure)) {
        rows_literal(builder, ". Nothing changed.\n");
        return;
    }
    rows_literal(builder, "; nothing changed.\n");
}
