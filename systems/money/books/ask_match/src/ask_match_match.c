#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "systems/money/books/ask_match/src/ask_match_glue.h"

enum { ASK_MATCH_MATCH_KEYS = 11, ASK_MATCH_INVOICE_LIST = 2, ASK_MATCH_REQUEST_LIST = 3 };

static const char *const ask_match_match_names[ASK_MATCH_MATCH_KEYS] = {
    "line_ids", "cash_ids", "invoice_ids", "request_ids", "amounts", "reason", "class", "night", "payee", "note",
    "each"};

static ask_match_plan *ask_match_plan_of(const ask_match_run *run) {
    ask_match_plan *plan = core_arena_alloc(run->reader->arena, sizeof *plan, _Alignof(ask_match_plan));
    if (plan == NULL) {
        args_fail(run->reader, NULL);
        return NULL;
    }
    memset(plan, 0, sizeof *plan);
    plan->request.call = *run->call;
    return plan;
}

static void ask_match_money_given(const ask_match_run *run, const ask_match_plan *plan) {
    if (args_failing(run->reader) || plan->ids[0].used > 0u || plan->ids[1].used > 0u) return;
    args_fail(run->reader, "line_ids: give line_ids or cash_ids.");
}

static void ask_match_each_rule(const ask_match_run *run, const ask_match_plan *plan) {
    bool documents = plan->ids[ASK_MATCH_INVOICE_LIST].used > 0u || plan->ids[ASK_MATCH_REQUEST_LIST].used > 0u;
    if (args_failing(run->reader) || plan->request.each == 0u) return;
    if (plan->request.reason != 0u && !documents) return;
    args_fail(run->reader, "each: give a reason and no invoice or request with each.");
}

static void ask_match_send(const ask_match_run *run, ask_match_plan *plan) {
    uint32_t bytes = plan->count * (uint32_t)sizeof(books_match_member);
    plan->request.member_count = (uint8_t)plan->count;
    ask_match_commit(run->out, ask_match_emit_books_match(run->out, &plan->request, bytes), plan->members, bytes);
}

void ask_match_match(const ask_match_run *run) {
    ask_match_plan *plan = NULL;
    if (ask_match_keys(run, ask_match_match_names, ASK_MATCH_MATCH_KEYS)) {
        plan = ask_match_plan_of(run);
    }
    if (plan != NULL) {
        ask_match_formats(run, plan);
        ask_match_money_given(run, plan);
        ask_match_exist(run, plan);
        ask_match_build(run, plan);
        ask_match_why_rules(run, plan);
        ask_match_each_rule(run, plan);
        ask_match_amounts_named(run, plan);
    }
    if (ask_match_settled(run) || plan == NULL) return;
    ask_match_send(run, plan);
}
