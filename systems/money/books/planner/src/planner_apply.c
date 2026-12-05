#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/planner/src/planner_glue.h"

static void planner_collect_from(planner_run *run, const rules_range *range) {
    planner_scratch *scratch = run->scratch;
    rules_cursor cursor;
    uint32_t word = 0;
    rules_cursor_start(&cursor);
    while (rules_next_item(&run->rules, range, &cursor, &scratch->item)) {
        if (!rules_find(&run->rules, &scratch->item) || !planner_item_word(&scratch->item, &word)) continue;
        if (scratch->stored < PLANNER_STORED_MAX) scratch->words[scratch->stored++] = word;
        if (scratch->total < UINT32_MAX) scratch->total++;
    }
}

static bool planner_drafted_holds(const planner_run *run, uint8_t kind, uint32_t ref) {
    const recon_draft *draft = &run->scratch->draft;
    uint32_t count = draft->count < RECON_DRAFT_MAX ? draft->count : RECON_DRAFT_MAX;
    for (uint32_t position = 0; position < count; position++) {
        if (draft->member[position].kind == kind && draft->member[position].ref == ref) return true;
    }
    return false;
}

static bool planner_taken(const planner_run *run, const rules_plan *plan) {
    for (uint32_t member = 0; member < planner_members_used(plan); member++) {
        const books_match_member *held = &plan->members[member];
        if (held->kind != BOOKS_MEMBER_REASON && planner_drafted_holds(run, held->kind, held->ref)) return true;
    }
    return false;
}

static bool planner_room_for(const planner_run *run, const rules_plan *plan) {
    uint32_t used = run->scratch->draft.count + run->scratch->rejected;
    return used <= PLANNER_RECORDS_MAX && planner_members_used(plan) <= PLANNER_RECORDS_MAX - used;
}

static uint32_t planner_apply_one(planner_run *run, uint32_t word) {
    planner_scratch *scratch = run->scratch;
    planner_failure failure = planner_failing(PLANNER_FAIL_NOT_RECORDED, 0, 0, 0);
    (void)planner_item_of(run->rules.book, word, &scratch->item);
    if (!rules_plan_of(&run->rules, &scratch->item, &scratch->item.candidates[0], &scratch->plan)) {
        return planner_failed_word(&failure);
    }
    failure = planner_failing(PLANNER_FAIL_SKIPPED, 0, 0, 0);
    if (planner_taken(run, &scratch->plan)) return planner_failed_word(&failure);
    scratch->full = planner_room_for(run, &scratch->plan) ? 0u : 1u;
    if (scratch->full != 0u) return planner_failed_word(&failure);
    failure = planner_check(run, &scratch->plan);
    if (failure.kind == PLANNER_FAIL_NONE) failure = planner_commit(run, &scratch->plan);
    if (failure.kind != PLANNER_FAIL_NONE) return planner_failed_word(&failure);
    planner_notes_clear(run);
    planner_link(run, &scratch->plan, failure.match);
    return planner_made_word(run, planner_members_used(&scratch->plan), failure.match);
}

static uint32_t planner_apply_all(planner_run *run) {
    planner_scratch *scratch = run->scratch;
    uint32_t processed = 0, attempts = 0;
    for (; processed < scratch->stored && processed < PLANNER_KEPT_MAX && attempts < PLANNER_APPLY_MAX; processed++) {
        uint32_t outcome = planner_apply_one(run, scratch->words[processed]);
        if (scratch->full != 0u) break;
        scratch->outcomes[processed] = outcome;
        if (planner_outcome_of(outcome).failure != PLANNER_FAIL_SKIPPED) attempts++;
    }
    return processed;
}

static uint32_t planner_put_applied(const planner_run *run, uint32_t processed) {
    planner_scratch *scratch = run->scratch;
    uint32_t used = 0;
    for (uint32_t position = 0; position < processed && position < PLANNER_KEPT_MAX; position++) {
        planner_put_word(scratch->text + used, scratch->words[position]);
        scratch->text[used + PLANNER_WORD_DIGITS] = ' ';
        planner_put_word(scratch->text + used + PLANNER_WORD_DIGITS + 1u, scratch->outcomes[position]);
        scratch->text[used + PLANNER_APPLY_LINE_BYTES - 1u] = '\n';
        used += PLANNER_APPLY_LINE_BYTES;
    }
    return used;
}

static void planner_apply_range(planner_run *run, int32_t first, uint8_t account) {
    rules_range range = {.from_day = first, .to_day = eutime_month_next(first) - 1, .account = account,
                         .source = BOOKS_FROM_BANK};
    run->scratch->stored = 0;
    run->scratch->total = 0;
    run->scratch->rejected = 0;
    run->scratch->full = 0;
    planner_collect_from(run, &range);
    if (account != 0u) return;
    range.source = BOOKS_FROM_CASH;
    planner_collect_from(run, &range);
}

static bool planner_apply_holds(const books_apply_suggestions *event, int32_t first) {
    if (!planner_call_holds(&event->call) || first == 0 || event->account > BOOKS_ACCOUNTS_MAX) return false;
    return event->reserved[0] == 0u && event->reserved[1] == 0u && event->reserved[2] == 0u;
}

static bool planner_apply_refused(planner_run *run, books_answered *answered, const books_apply_suggestions *event,
                                  int32_t first) {
    planner_failure closed = planner_failing(PLANNER_FAIL_CLOSED, 0, 0, 0);
    run->person = event->call.ticket.person;
    answered->month_day = first;
    answered->account = event->account;
    if (!monthend_month_closed(run->months, first)) return false;
    planner_refuse(run, answered, &closed);
    return true;
}

void planner_on_apply(const ev_view *view, const ev_head *head, const books_apply_suggestions *event, ev_out *out) {
    int32_t first = eutime_month_first(event->month_day);
    books_answered answered = planner_answer_of(&event->call, BOOKS_OUTCOME_DONE);
    planner_run run;
    uint32_t processed;
    if (!planner_apply_holds(event, first)) return;
    if (!planner_run_open(&run, view, head, out)) {
        planner_broken(out, &event->call);
        return;
    }
    if (planner_apply_refused(&run, &answered, event, first)) return;
    planner_apply_range(&run, first, event->account);
    processed = planner_apply_all(&run);
    answered.count = run.scratch->total;
    answered.item = processed;
    planner_answer(&run, &answered, planner_put_applied(&run, processed));
}
