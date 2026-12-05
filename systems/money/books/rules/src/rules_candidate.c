#include "systems/money/books/rules/src/rules_part.h"

static const char *const rules_rule_words[RULES_COUNT + 1] = {"",
                                                              "own transfer",
                                                              "cash deposit",
                                                              "fee row",
                                                              "card settlement",
                                                              "payment request by IBAN",
                                                              "invoice by IBAN",
                                                              "invoice number in the reference",
                                                              "cash entry linked to invoices",
                                                              "cash correction"};

static bool rules_inputs_hold(const rules_item *item, const rules_candidate *candidate) {
    return item != NULL && candidate != NULL;
}

size_t rules_invoices_of(const rules_inputs *reads, const rules_item *item, const rules_candidate *candidate,
                         uint32_t out[RULES_LINKED_MAX]) {
    size_t count;
    if (!rules_inputs_hold(item, candidate) || out == NULL) return 0;
    if (candidate->rule != RULES_LINKED_INVOICES) {
        count = candidate->ref_count < RULES_REFS_MAX ? candidate->ref_count : RULES_REFS_MAX;
        for (size_t position = 0; position < count; position++) out[position] = candidate->refs[position];
        return count;
    }
    count = rules_linked(reads, item->item, out, RULES_LINKED_MAX);
    return count > RULES_LINKED_MAX ? RULES_LINKED_MAX : count;
}

core_str_t rules_words(const rules_inputs *reads, const rules_item *item, const rules_candidate *candidate) {
    core_str_t none = {NULL, 0};
    if (!rules_inputs_hold(item, candidate)) return none;
    if (candidate->transit != 0) return core_str_from_cstr("in transit");
    if (candidate->rule == RULES_CASH_MOVEMENT && rules_line_euro(reads, item->item) < 0) {
        return core_str_from_cstr("cash withdrawal");
    }
    if (candidate->rule == RULES_CASH_ONLY && candidate->reason != BOOKS_REASON_COUNT_DIFFERENCE) {
        return core_str_from_cstr("staff advance");
    }
    if (candidate->rule == 0 || candidate->rule > RULES_COUNT) return none;
    return core_str_from_cstr(rules_rule_words[candidate->rule]);
}

static bool rules_other_first(const rules_inputs *reads, uint32_t mine, uint32_t other) {
    const books_bankbook_line_set *held = rules_line(reads, mine), *paired = rules_line(reads, other);
    return held != NULL && paired != NULL && paired->booked_day < held->booked_day;
}

size_t rules_line_ids(const rules_inputs *reads, const rules_item *item, const rules_candidate *candidate,
                      uint32_t ids[RULES_MONEY_IDS_MAX]) {
    size_t count = 0;
    if (!rules_inputs_hold(item, candidate) || ids == NULL) return 0;
    if (item->source != BOOKS_FROM_CASH) ids[count++] = item->item;
    if (candidate->kind != BOOKS_MEMBER_LINE || candidate->ref_count == 0) return count;
    ids[count++] = candidate->refs[0];
    if (count == RULES_MONEY_IDS_MAX && rules_other_first(reads, item->item, candidate->refs[0])) {
        ids[0] = candidate->refs[0];
        ids[1] = item->item;
    }
    return count;
}

size_t rules_cash_ids(const rules_item *item, const rules_candidate *candidate, uint32_t ids[RULES_MONEY_IDS_MAX]) {
    size_t count = 0;
    if (!rules_inputs_hold(item, candidate) || ids == NULL) return 0;
    if (item->source == BOOKS_FROM_CASH) ids[count++] = item->item;
    if (candidate->kind != BOOKS_MEMBER_CASH || candidate->ref_count == 0) return count;
    ids[count++] = candidate->refs[0];
    return count;
}

static bool rules_add_request(const rules_inputs *reads, rules_plan *plan, uint32_t request) {
    uint32_t invoices[RULES_LINKED_MAX];
    size_t count = money_invoices_of_request(reads->invoices, request, invoices, RULES_LINKED_MAX);
    bool fits = count <= RULES_LINKED_MAX;
    for (size_t position = 0; position < count && position < RULES_LINKED_MAX; position++) {
        fits = rules_plan_add(plan, BOOKS_MEMBER_INVOICE, invoices[position]) && fits;
    }
    return rules_plan_add(plan, BOOKS_MEMBER_REQUEST, request) && fits;
}

static bool rules_add_money(const rules_inputs *reads, const rules_item *item, const rules_candidate *candidate,
                            rules_plan *plan) {
    uint32_t ids[RULES_MONEY_IDS_MAX];
    size_t count = rules_line_ids(reads, item, candidate, ids);
    bool fits = true;
    for (size_t position = 0; position < count; position++) fits = rules_plan_add(plan, BOOKS_MEMBER_LINE, ids[position]);
    count = rules_cash_ids(item, candidate, ids);
    for (size_t position = 0; position < count; position++) fits = rules_plan_add(plan, BOOKS_MEMBER_CASH, ids[position]);
    return fits;
}

static bool rules_add_explained(const rules_inputs *reads, const rules_item *item, const rules_candidate *candidate,
                                rules_plan *plan) {
    uint32_t invoices[RULES_LINKED_MAX];
    size_t count = candidate->kind == BOOKS_MEMBER_INVOICE ? rules_invoices_of(reads, item, candidate, invoices) : 0;
    bool fits = true;
    for (size_t position = 0; position < count && fits; position++) {
        fits = rules_plan_add(plan, BOOKS_MEMBER_INVOICE, invoices[position]);
    }
    if (candidate->kind == BOOKS_MEMBER_REQUEST && fits) fits = rules_add_request(reads, plan, candidate->refs[0]);
    if (candidate->kind == BOOKS_MEMBER_REASON && fits) fits = rules_plan_add(plan, BOOKS_MEMBER_REASON, 0);
    return fits;
}

bool rules_plan_of(const rules_inputs *reads, const rules_item *item, const rules_candidate *candidate,
                   rules_plan *plan) {
    if (!rules_inputs_hold(item, candidate) || plan == NULL) return false;
    rules_plan_clear(plan);
    plan->reason = candidate->reason;
    plan->undocumented = candidate->undocumented;
    plan->night = candidate->night;
    if (!rules_add_money(reads, item, candidate, plan)) return false;
    return rules_add_explained(reads, item, candidate, plan);
}
