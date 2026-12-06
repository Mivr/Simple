#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_match/src/view_match_glue.h"

static int64_t view_match_money_of(const recon_member *const *members, size_t count) {
    int64_t sum = 0;
    for (size_t place = 0; place < count; place++) {
        if (rules_is_money(members[place]->kind)) sum = view_match_sum(sum, members[place]->amount_cents);
    }
    return sum;
}

static void view_match_put_explained(rows *builder, const view_match_subject *subject, const recon_member *const *members,
                                     size_t count) {
    size_t listed = 0;
    for (size_t place = 0; place < count; place++) {
        view_match_why why = {members[place]->reason, members[place]->undocumented, members[place]->night,
                              members[place]->payee};
        if (rules_is_money(members[place]->kind)) continue;
        if (listed++ > 0u) rows_literal(builder, ", ");
        if (members[place]->kind == BOOKS_MEMBER_REASON) {
            view_match_put_why(builder, subject, &why);
        } else {
            view_match_put_item(builder, members[place]->kind, members[place]->ref);
        }
    }
    if (listed == 0u) rows_literal(builder, "each other");
}

static void view_match_put_matched_notes(rows *builder, const view_match_subject *subject, const rules_plan *plan,
                                         bool warnings) {
    for (uint32_t member = 0; member < view_match_members_in(plan); member++) {
        view_match_noted noted = {0};
        if (!planner_note_line(subject->text, member, &noted.note, &noted.code)) continue;
        if (warnings) {
            view_match_put_warning(builder, plan, member, &noted);
        } else {
            view_match_put_note(builder, plan, member, &noted);
        }
    }
}

void view_match_fill_matched(rows *builder, const void *subject) {
    const view_match_subject *held = subject;
    const recon_member *members[RECON_MATCH_MEMBERS_MAX];
    size_t count = view_match_members_of(held, held->answered->match, members);
    rules_plan *plan = &held->scratch->plan;
    view_match_plan_of_members(plan, members, count);
    rows_begin(builder, VIEW_MATCH_SHAPE_HEAD);
    rows_literal(builder, "Matched ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, held->answered->count);
    rows_literal(builder, " items as match ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, held->answered->match);
    rows_literal(builder, ": money ");
    words_put_euro(builder, VIEW_MATCH_KEY_AMOUNT, view_match_money_of(members, count));
    rows_literal(builder, ", explained by ");
    view_match_put_explained(builder, held, members, count);
    rows_literal(builder, ".\n");
    view_match_put_documents(builder, held, members, count);
    view_match_put_matched_notes(builder, held, plan, false);
    view_match_put_matched_notes(builder, held, plan, true);
}

static void view_match_put_each_line(rows *builder, const view_match_subject *subject, uint32_t match) {
    const recon_member *members[RECON_MATCH_MEMBERS_MAX];
    size_t count = view_match_members_of(subject, match, members);
    rows_begin(builder, VIEW_MATCH_SHAPE_LINE);
    rows_literal(builder, "Match ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, match);
    rows_literal(builder, ": ");
    if (count > 0u) {
        view_match_put_item(builder, members[0]->kind, members[0]->ref);
        rows_literal(builder, " ");
        view_match_put_signed_money(builder, subject, members[0]->kind, members[0]->ref);
    }
    rows_literal(builder, ", reason ");
    rows_text(builder, VIEW_MATCH_KEY_TEXT, recon_reason_name(subject->answered->reason));
    rows_literal(builder, "\n");
}

void view_match_fill_each(rows *builder, const void *subject) {
    const view_match_subject *held = subject;
    const books_answered *answered = held->answered;
    rows_begin(builder, VIEW_MATCH_SHAPE_HEAD);
    rows_literal(builder, "Made ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, answered->count);
    rows_literal(builder, " matches:\n");
    for (uint32_t position = 0; position < answered->count; position++) {
        view_match_put_each_line(builder, held, answered->match + position);
    }
    for (uint32_t position = 0; position < answered->count; position++) {
        const recon_member *members[RECON_MATCH_MEMBERS_MAX];
        size_t count = view_match_members_of(held, answered->match + position, members);
        if (count > 0u) view_match_put_money_line(builder, held, members[0]->kind, members[0]->ref);
    }
}

static void view_match_put_made_of(rows *builder, const books_answered *answered) {
    if (answered->status == 0u || answered->added == 0u) return;
    rows_literal(builder, "Made ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, answered->offset);
    rows_literal(builder, " of ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, answered->count);
    rows_literal(builder, " matches; then: ");
}

void view_match_fill_match_refused(rows *builder, const void *subject) {
    const view_match_subject *held = subject;
    view_match_failure failure;
    view_match_failure_of(held, &failure);
    if (held->answered->status != 0u) failure.members = VIEW_MATCH_EACH_MEMBERS;
    rows_begin(builder, VIEW_MATCH_SHAPE_HEAD);
    view_match_put_made_of(builder, held->answered);
    if (failure.kind == PLANNER_FAIL_NOT_RECORDED) {
        rows_literal(builder, "Not matched: the change could not be recorded.\n");
        return;
    }
    view_match_put_refusal(builder, &failure);
}
