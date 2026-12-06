#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_match/src/view_match_glue.h"

static uint32_t view_match_first_cash(const rules_plan *plan) {
    for (uint32_t member = 0; member < view_match_members_in(plan); member++) {
        if (plan->members[member].kind == BOOKS_MEMBER_CASH) return plan->members[member].ref;
    }
    return 0;
}

static void view_match_put_bank_note(rows *builder, uint32_t ref) {
    rows_literal(builder, "Invoice ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, ref);
    rows_literal(builder, " is now marked paid by bank (it had no payment link).\n");
}

static void view_match_put_cash_note(rows *builder, const rules_plan *plan, uint32_t ref) {
    rows_literal(builder, "Invoice ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, ref);
    rows_literal(builder, " is now linked to cash entry ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, view_match_first_cash(plan));
    rows_literal(builder, ".\n");
}

void view_match_put_note(rows *builder, const rules_plan *plan, uint32_t member, const view_match_noted *noted) {
    uint32_t ref;
    if (member >= view_match_members_in(plan)) return;
    ref = plan->members[member].ref;
    if (noted->note != PLANNER_NOTE_BANK && noted->note != PLANNER_NOTE_CASH && noted->note != PLANNER_NOTE_PAID) return;
    rows_begin(builder, VIEW_MATCH_SHAPE_LINE);
    if (noted->note == PLANNER_NOTE_BANK) {
        view_match_put_bank_note(builder, ref);
    } else if (noted->note == PLANNER_NOTE_CASH) {
        view_match_put_cash_note(builder, plan, ref);
    } else {
        rows_literal(builder, "Request ");
        rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, ref);
        rows_literal(builder, " is now marked paid.\n");
    }
}

void view_match_put_warning(rows *builder, const rules_plan *plan, uint32_t member, const view_match_noted *noted) {
    bool invoice;
    if (member >= view_match_members_in(plan) || noted->note != PLANNER_NOTE_WARNED) return;
    invoice = plan->members[member].kind == BOOKS_MEMBER_INVOICE;
    rows_begin(builder, VIEW_MATCH_SHAPE_LINE);
    rows_literal(builder, invoice ? "Warning: invoice " : "Warning: request ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, plan->members[member].ref);
    rows_literal(builder, invoice ? " was not linked (reason " : " was not marked paid (reason ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, noted->code);
    rows_literal(builder, ").\n");
}

void view_match_put_removed(rows *builder, const rules_plan *plan, uint32_t member, const view_match_noted *noted) {
    if (member >= view_match_members_in(plan)) return;
    if (noted->note != PLANNER_NOTE_CASH && noted->note != PLANNER_NOTE_REMOVED) return;
    rows_begin(builder, VIEW_MATCH_SHAPE_LINE);
    rows_literal(builder, "Removed the payment link of invoice ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, plan->members[member].ref);
    if (noted->note == PLANNER_NOTE_REMOVED) {
        rows_literal(builder, " (paid by bank, match ");
    } else {
        rows_literal(builder, " (cash entry ");
        rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, view_match_first_cash(plan));
        rows_literal(builder, ", match ");
    }
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, noted->match);
    rows_literal(builder, ").\n");
}

void view_match_put_removal_warning(rows *builder, const rules_plan *plan, uint32_t member,
                                    const view_match_noted *noted) {
    if (member >= view_match_members_in(plan) || noted->note != PLANNER_NOTE_WARNED) return;
    rows_begin(builder, VIEW_MATCH_SHAPE_LINE);
    rows_literal(builder, "Warning: the payment link of invoice ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, plan->members[member].ref);
    rows_literal(builder, " was not removed (reason ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, noted->code);
    rows_literal(builder, ").\n");
}

void view_match_plan_of_members(rules_plan *plan, const recon_member *const *members, size_t count) {
    rules_plan_clear(plan);
    for (size_t place = 0; place < count && place < RULES_PLAN_MAX; place++) {
        plan->members[place].kind = members[place]->kind;
        plan->members[place].ref = members[place]->ref;
        plan->count++;
    }
}

uint32_t view_match_members_in(const rules_plan *plan) {
    return plan->count < RULES_PLAN_MAX ? plan->count : RULES_PLAN_MAX;
}
