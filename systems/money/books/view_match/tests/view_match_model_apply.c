#include <string.h>

#include "systems/money/books/view_match/tests/view_match_model.h"

typedef struct pick_t {
    rules_item item;
    rules_plan plan;
    planner_outcome outcome;
} pick_t;

static rules_inputs inputs_of(const model_state *state) {
    rules_inputs inputs = {.book = state->book, .matches = state->matches, .ledger = state->ledger,
                           .invoices = state->invoices, .bank = state->bank, .draft = NULL};
    return inputs;
}

static pick_t scratch_pick;

static bool pick_of(const model_state *state, core_str_t tail, uint32_t index, pick_t *pick) {
    rules_inputs inputs = inputs_of(state);
    uint32_t item_word = 0;
    uint32_t outcome_word = 0;
    if (!planner_apply_line(tail, index, &item_word, &outcome_word)) return false;
    pick->outcome = planner_outcome_of(outcome_word);
    if (!planner_item_of(state->book, item_word, &pick->item)) return false;
    (void)rules_plan_of(&inputs, &pick->item, &pick->item.candidates[0], &pick->plan);
    return true;
}

static bool made(const pick_t *pick) {
    return pick->outcome.failure == PLANNER_FAIL_NONE;
}

static bool not_made(const pick_t *pick) {
    return pick->outcome.failure != PLANNER_FAIL_NONE && pick->outcome.failure != PLANNER_FAIL_SKIPPED;
}

static void listed(const model_state *state, const books_match_member *member, const model_why *why) {
    if (member->kind == BOOKS_MEMBER_REASON) {
        model_put("reason ");
        model_why_words(state, why);
        return;
    }
    if (member->kind == BOOKS_MEMBER_CASH) {
        model_put("cash ");
        model_u64(member->ref);
    } else {
        model_item(member->kind, member->ref);
    }
    if (member->kind != BOOKS_MEMBER_LINE && member->kind != BOOKS_MEMBER_CASH) return;
    model_put(" ");
    model_signed(state, member->kind, member->ref);
}

static void plan_items(const model_state *state, const pick_t *pick) {
    model_why why = {pick->plan.reason, pick->plan.undocumented, pick->plan.night, 0};
    for (uint32_t member = 0; member < pick->plan.count && member < RULES_PLAN_MAX; member++) {
        if (member > 0u) model_put(", ");
        listed(state, &pick->plan.members[member], &why);
    }
}

static void match_items(const model_state *state, uint32_t match) {
    const recon_member *members[RECON_MATCH_MEMBERS_MAX];
    size_t count = model_members(state, match, members);
    for (size_t place = 0; place < count; place++) {
        books_match_member entry = {.ref = members[place]->ref, .kind = members[place]->kind};
        model_why why = {members[place]->reason, members[place]->undocumented, members[place]->night, 0};
        if (place > 0u) model_put(", ");
        listed(state, &entry, &why);
    }
}

static void head_text(const model_state *state, const books_answered *answered, const model_call *call) {
    uint32_t made_count = 0;
    uint32_t failed = 0;
    pick_t *pick = &scratch_pick;
    core_str_t tail = {(const char *)call->tail, call->tail_bytes};
    for (uint32_t index = 0; index < answered->item; index++) {
        if (!pick_of(state, tail, index, pick)) continue;
        if (made(pick)) made_count++;
        if (not_made(pick)) failed++;
    }
    model_put(answered->count == 0u ? "No certain suggestions for " : "Applied certain suggestions for ");
    model_month(answered->month_day);
    model_of_label(state->book, answered->account);
    if (answered->count == 0u) {
        model_put(".\n");
        return;
    }
    model_put(": ");
    model_count(made_count, "match", "matches");
    model_put(" made, ");
    model_u64(failed);
    model_put(" not made.\n");
}

typedef struct day_facts {
    int32_t first_day;
    const recon_match *held;
} day_facts;

static day_facts facts_of(const model_state *state, const pick_t *pick) {
    rules_inputs inputs = inputs_of(state);
    day_facts facts = {0, pick->outcome.match == 0u ? NULL : recon_match_of(state->matches, pick->outcome.match)};
    for (uint32_t member = 0; member < pick->plan.count && member < RULES_PLAN_MAX; member++) {
        if (!rules_is_money(pick->plan.members[member].kind)) continue;
        facts.first_day = rules_money_day(&inputs, pick->plan.members[member].kind, pick->plan.members[member].ref);
        break;
    }
    return facts;
}

static void member_fields(const model_state *state, const pick_t *pick, const day_facts *facts, model_failure *failure) {
    rules_inputs inputs = inputs_of(state);
    const books_match_member *member;
    failure->day = facts->held != NULL ? facts->held->month_day : facts->first_day;
    if (pick->outcome.member >= failure->members) return;
    member = &pick->plan.members[pick->outcome.member];
    failure->member_kind = member->kind;
    failure->member_ref = member->ref;
    if (failure->kind == PLANNER_FAIL_HELD) failure->match = rules_first_match_of(&inputs, member->kind, member->ref);
    if (failure->kind == PLANNER_FAIL_OVER) failure->open = model_magnitude(rules_open(&inputs, member->kind, member->ref));
    if (rules_is_money(member->kind)) failure->day = rules_money_day(&inputs, member->kind, member->ref);
}

static void failure_words(const model_state *state, const pick_t *pick) {
    rules_inputs inputs = inputs_of(state);
    const planner_outcome *outcome = &pick->outcome;
    day_facts facts = facts_of(state, pick);
    model_failure failure;
    memset(&failure, 0, sizeof failure);
    failure.kind = outcome->failure;
    failure.plan_reason = pick->plan.reason;
    failure.match = outcome->match;
    failure.members = pick->plan.count < RULES_PLAN_MAX ? pick->plan.count : RULES_PLAN_MAX;
    if (outcome->failure == PLANNER_FAIL_REJECTED) failure.reject = (uint8_t)outcome->aux;
    if (facts.held != NULL) failure.held = facts.held->n_members;
    member_fields(state, pick, &facts, &failure);
    (void)rules_money_sum(&inputs, &pick->plan, &failure.money);
    (void)rules_explained_sum(&inputs, &pick->plan, &failure.explained);
    failure.match_day = facts.held != NULL ? facts.held->month_day : facts.first_day;
    model_failure_words(&failure);
}

static void rule_text(const model_state *state, const pick_t *pick) {
    rules_inputs inputs = inputs_of(state);
    core_str_t words = rules_words(&inputs, &pick->item, &pick->item.candidates[0]);
    model_put("R");
    model_u64(pick->item.candidates[0].rule);
    model_put(" ");
    model_put_bytes(words.ptr, words.len);
}

static void made_line(const model_state *state, const pick_t *pick) {
    model_put("Match ");
    model_u64(pick->outcome.match);
    model_put(": ");
    match_items(state, pick->outcome.match);
    model_put(" (");
    rule_text(state, pick);
    model_put(")\n");
}

static void not_made_line(const model_state *state, const pick_t *pick) {
    model_put("Not made: ");
    plan_items(state, pick);
    model_put(": ");
    failure_words(state, pick);
    model_put(".\n");
}

static void pass_pick_text(const model_state *state, const pick_t *pick, int pass) {
    if (pass == 1 && not_made(pick)) not_made_line(state, pick);
    if (!made(pick)) return;
    if (pass == 0) made_line(state, pick);
    if (pass == 2) model_note(&pick->plan, pick->outcome.member, pick->outcome.note, pick->outcome.match);
    if (pass == 3) model_warning(&pick->plan, pick->outcome.member, pick->outcome.note, pick->outcome.code);
}

static void one_pass(const model_state *state, const model_call *call, int pass) {
    core_str_t tail = {(const char *)call->tail, call->tail_bytes};
    pick_t *pick = &scratch_pick;
    for (uint32_t index = 0; index < call->answered->item; index++) {
        if (pick_of(state, tail, index, pick)) pass_pick_text(state, pick, pass);
    }
}

static void still_open(const model_state *state, int32_t month) {
    rules_inputs inputs = inputs_of(state);
    recon_open open;
    memset(&open, 0, sizeof open);
    (void)recon_open_cash(state->matches, state->ledger, month, &open);
    for (uint32_t line = 1; line <= state->book->n_lines && line <= BOOKS_LINES_MAX; line++) {
        recon_line facts = rules_line_facts(&inputs, line);
        (void)recon_open_line(state->matches, &facts, &open);
    }
    model_put("Still unmatched in ");
    model_month(month);
    model_put(": ");
    model_count(open.lines, "bank line", "bank lines");
    model_put(", ");
    model_eur(open.lines_cents);
    model_put("; ");
    model_count(open.entries, "cash entry", "cash entries");
    model_put(", ");
    model_eur(open.entries_cents);
    model_put(".\n");
}

void model_apply(const model_state *state, const model_call *call) {
    const books_answered *answered = call->answered;
    head_text(state, answered, call);
    for (int pass = 0; pass < 4; pass++) one_pass(state, call, pass);
    still_open(state, answered->month_day);
    if (answered->item >= answered->count) return;
    model_count((uint64_t)answered->count - answered->item, "more certain suggestion", "more certain suggestions");
    model_put("; call again for the rest.\n");
}

void model_apply_closed(const books_answered *answered) {
    model_put("Refused: ");
    model_month(answered->month_day);
    model_put(" is closed; reopen it first. Nothing changed.\n");
}
