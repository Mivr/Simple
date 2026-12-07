#include <string.h>

#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/rules/tests/rules_model.h"
#include "systems/money/invoices/catalog/invoices_limits.h"

static void model_member(model_plan *plan, uint8_t kind, uint32_t ref) {
    if (plan->count >= 32u) {
        plan->fits = false;
        return;
    }
    plan->kinds[plan->count] = kind;
    plan->refs[plan->count] = ref;
    plan->count++;
}

static void model_lines(const model_world *world, const model_item *item, const model_candidate *chosen,
                        model_plan *plan) {
    bool paired = chosen->kind == BOOKS_MEMBER_LINE && chosen->ref_count > 0;
    bool swapped = paired && world->lines[chosen->refs[0] - 1u].day < world->lines[item->item - 1u].day;
    if (swapped) model_member(plan, BOOKS_MEMBER_LINE, chosen->refs[0]);
    model_member(plan, BOOKS_MEMBER_LINE, item->item);
    if (paired && !swapped) model_member(plan, BOOKS_MEMBER_LINE, chosen->refs[0]);
}

static void model_money(const model_world *world, const model_item *item, const model_candidate *chosen,
                        model_plan *plan) {
    if (item->source != BOOKS_FROM_CASH) model_lines(world, item, chosen, plan);
    if (item->source == BOOKS_FROM_CASH) model_member(plan, BOOKS_MEMBER_CASH, item->item);
    if (chosen->kind == BOOKS_MEMBER_CASH && chosen->ref_count > 0) model_member(plan, BOOKS_MEMBER_CASH, chosen->refs[0]);
}

static void model_explained(const model_world *world, const model_item *item, const model_candidate *chosen,
                            model_plan *plan) {
    uint32_t linked[MODEL_LINKED];
    size_t count = 0;
    if (chosen->kind == BOOKS_MEMBER_INVOICE && chosen->rule == 8) {
        count = model_linked(world, INVOICES_PAID_BY_LEDGER, item->item, linked);
    }
    if (chosen->kind == BOOKS_MEMBER_INVOICE && chosen->rule != 8) {
        count = chosen->ref_count;
        memcpy(linked, chosen->refs, sizeof chosen->refs);
    }
    if (chosen->kind == BOOKS_MEMBER_REQUEST) count = model_linked(world, INVOICES_PAID_BY_REQUEST, chosen->refs[0], linked);
    for (size_t place = 0; place < count && place < MODEL_LINKED; place++) {
        model_member(plan, BOOKS_MEMBER_INVOICE, linked[place]);
    }
    if (chosen->kind == BOOKS_MEMBER_REQUEST) model_member(plan, BOOKS_MEMBER_REQUEST, chosen->refs[0]);
    if (chosen->kind == BOOKS_MEMBER_REASON) model_member(plan, BOOKS_MEMBER_REASON, 0);
}

static void model_reason_cents(model_plan *plan) {
    int64_t others = 0;
    bool summed = true;
    for (uint32_t place = 0; place < plan->count; place++) {
        if (plan->kinds[place] != BOOKS_MEMBER_REASON && summed) summed = rules_model_add(others, plan->cents[place], &others);
    }
    for (uint32_t place = 0; place < plan->count; place++) {
        if (plan->kinds[place] != BOOKS_MEMBER_REASON) continue;
        plan->cents[place] = summed && others != INT64_MIN ? -others : INT64_MIN;
    }
}

void rules_model_plan_of(const model_world *world, const model_item *item, const model_candidate *chosen, model_plan *plan) {
    memset(plan, 0, sizeof *plan);
    plan->fits = true;
    model_money(world, item, chosen, plan);
    model_explained(world, item, chosen, plan);
    for (uint32_t place = 0; place < plan->count; place++) {
        plan->cents[place] = model_open(world, plan->kinds[place], plan->refs[place]);
    }
    model_reason_cents(plan);
}
