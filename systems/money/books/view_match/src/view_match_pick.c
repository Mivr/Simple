#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_match/src/view_match_glue.h"

bool view_match_apply_pick(const view_match_subject *subject, uint32_t index, view_match_pick *pick) {
    uint32_t item_word = 0;
    uint32_t outcome_word = 0;
    if (!planner_apply_line(subject->text, index, &item_word, &outcome_word)) return false;
    pick->outcome = planner_outcome_of(outcome_word);
    if (!planner_item_of(subject->reads.book, item_word, &pick->item)) return false;
    (void)rules_plan_of(&subject->rules, &pick->item, &pick->item.candidates[0], &pick->plan);
    return true;
}

static void view_match_put_listed(rows *builder, const view_match_subject *subject, const books_match_member *member,
                                  const view_match_why *why) {
    view_match_why shown = *why;
    shown.payee = 0;
    if (member->kind == BOOKS_MEMBER_REASON) {
        view_match_put_why(builder, subject, &shown);
        return;
    }
    if (member->kind == BOOKS_MEMBER_CASH) {
        rows_literal(builder, "cash ");
        rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, member->ref);
    } else {
        view_match_put_item(builder, member->kind, member->ref);
    }
    if (!rules_is_money(member->kind)) return;
    rows_literal(builder, " ");
    view_match_put_signed_money(builder, subject, member->kind, member->ref);
}

void view_match_put_plan_items(rows *builder, const view_match_subject *subject, const view_match_pick *pick) {
    view_match_why why = {pick->plan.reason, pick->plan.undocumented, pick->plan.night, 0};
    for (uint32_t member = 0; member < view_match_members_in(&pick->plan); member++) {
        if (member > 0u) rows_literal(builder, ", ");
        view_match_put_listed(builder, subject, &pick->plan.members[member], &why);
    }
}

size_t view_match_members_of(const view_match_subject *subject, uint32_t match, const recon_member **members) {
    size_t count = recon_members_of(subject->reads.matches, match, members, RECON_MATCH_MEMBERS_MAX);
    return count < RECON_MATCH_MEMBERS_MAX ? count : RECON_MATCH_MEMBERS_MAX;
}

void view_match_put_match_items(rows *builder, const view_match_subject *subject, uint32_t match) {
    const recon_member *members[RECON_MATCH_MEMBERS_MAX];
    size_t count = view_match_members_of(subject, match, members);
    for (size_t place = 0; place < count; place++) {
        books_match_member listed = {.ref = members[place]->ref, .kind = members[place]->kind};
        view_match_why why = {members[place]->reason, members[place]->undocumented, members[place]->night, 0};
        if (place > 0u) rows_literal(builder, ", ");
        view_match_put_listed(builder, subject, &listed, &why);
    }
}

void view_match_put_rule(rows *builder, const view_match_subject *subject, const rules_item *item,
                         const rules_candidate *candidate) {
    rows_literal(builder, "R");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, candidate->rule);
    rows_literal(builder, " ");
    rows_text(builder, VIEW_MATCH_KEY_TEXT, rules_words(&subject->rules, item, candidate));
}
