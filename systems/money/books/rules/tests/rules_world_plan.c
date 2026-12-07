#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/rules/tests/rules_world.h"

static char text[WORLD_TEXT_BYTES];
static size_t used;
static rules_plan plan;

static const char *const kind_words[] = {"?", "line", "cash", "invoice", "request", "reason"};

static void text_start(void) {
    used = 0;
    text[0] = '\0';
}

static void text_put(const char *part) {
    int written = snprintf(text + used, sizeof text - used, "%s", part);
    if (written > 0 && (size_t)written < sizeof text - used) used += (size_t)written;
}

static void text_number(int64_t number) {
    int written = snprintf(text + used, sizeof text - used, "%lld", (long long)number);
    if (written > 0 && (size_t)written < sizeof text - used) used += (size_t)written;
}

rules_range rules_world_month(const char *month_first, uint8_t account, uint8_t source) {
    int32_t first = rules_world_day(month_first);
    rules_range range = {.from_day = first, .to_day = eutime_month_next(first) - 1, .account = account,
                         .source = source};
    return range;
}

static void text_member(uint32_t member) {
    const books_match_member *held = &plan.members[member];
    int64_t cents = 0;
    if (member > 0) text_put(", ");
    text_put(held->kind < sizeof kind_words / sizeof kind_words[0] ? kind_words[held->kind] : "?");
    if (held->kind != BOOKS_MEMBER_REASON) text_put(" ");
    if (held->kind != BOOKS_MEMBER_REASON) text_number(held->ref);
    text_put(" ");
    if (!rules_allocation(world_inputs(), &plan, member, &cents)) text_put("unknown");
    if (rules_allocation(world_inputs(), &plan, member, &cents)) text_number(cents);
}

static const rules_candidate *world_chosen(const rules_item *item) {
    const rules_candidate *chosen = rules_to_apply(item);
    if (chosen != NULL || item->count == 0) return chosen;
    return &item->candidates[0];
}

const char *world_plan(uint32_t item, uint8_t source) {
    rules_item held = {.item = item, .source = source};
    const rules_candidate *chosen;
    text_start();
    if (!rules_find(world_inputs(), &held)) return "no candidate";
    chosen = world_chosen(&held);
    if (!rules_plan_of(world_inputs(), &held, chosen, &plan)) text_put("not fitting: ");
    for (uint32_t member = 0; member < plan.count && member < RULES_PLAN_MAX; member++) text_member(member);
    return text;
}

const char *world_apply(const rules_range *range) {
    rules_cursor cursor;
    rules_item item;
    const rules_candidate *chosen;
    text_start();
    rules_cursor_start(&cursor);
    while (rules_next_item(world_inputs(), range, &cursor, &item)) {
        chosen = rules_find(world_inputs(), &item) ? rules_to_apply(&item) : NULL;
        if (chosen == NULL) continue;
        text_put(item.source == BOOKS_FROM_CASH ? "C" : "L");
        text_number(item.item);
        text_put(" R");
        text_number(chosen->rule);
        text_put(" ");
    }
    return text;
}

static books_recon_member_added world_fact_of(uint32_t match, uint32_t member, int64_t cents) {
    books_recon_member_added fact;
    memset(&fact, 0, sizeof fact);
    fact.match = match;
    fact.kind = plan.members[member].kind;
    fact.ref = plan.members[member].ref;
    fact.person = WORLD_PERSON;
    fact.amount_cents = cents;
    if (fact.kind != BOOKS_MEMBER_REASON) return fact;
    fact.reason = plan.reason;
    fact.undocumented = plan.undocumented;
    fact.night = plan.night;
    fact.payee = plan.payee;
    return fact;
}

uint32_t world_commit(uint32_t item, uint8_t source) {
    static int64_t allocations[RULES_PLAN_MAX];
    uint32_t match = world_matches()->n_matches + 1u, count;
    if (strcmp(world_plan(item, source), "no candidate") == 0) return 0;
    count = plan.count < RULES_PLAN_MAX ? plan.count : RULES_PLAN_MAX;
    for (uint32_t member = 0; member < count; member++) {
        if (!rules_allocation(world_inputs(), &plan, member, &allocations[member])) return 0;
    }
    for (uint32_t member = 0; member < count; member++) {
        books_recon_member_added fact = world_fact_of(member == 0 ? 0 : match, member, allocations[member]);
        if (world_add_member(&fact) != WORLD_ACCEPTED) return 0;
    }
    return match;
}
