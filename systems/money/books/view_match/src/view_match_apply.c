#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/view_match/src/view_match_glue.h"

static const words_noun view_match_match_noun = {"match", "matches"};
static const words_noun view_match_bank_noun = {"bank line", "bank lines"};
static const words_noun view_match_cash_noun = {"cash entry", "cash entries"};
static const words_noun view_match_suggestion_noun = {"more certain suggestion", "more certain suggestions"};

enum { PASS_MADE = 0, PASS_NOT_MADE = 1, PASS_NOTES = 2, PASS_WARNINGS = 3, PASSES = 4 };

typedef struct view_match_applied {
    uint32_t made;
    uint32_t failed;
} view_match_applied;

static bool view_match_made(const view_match_pick *pick) {
    return pick->outcome.failure == PLANNER_FAIL_NONE;
}

static bool view_match_not_made(const view_match_pick *pick) {
    return pick->outcome.failure != PLANNER_FAIL_NONE && pick->outcome.failure != PLANNER_FAIL_SKIPPED;
}

static view_match_applied view_match_count_applied(const view_match_subject *subject) {
    view_match_applied applied = {0, 0};
    view_match_pick *pick = &subject->scratch->pick;
    for (uint32_t index = 0; index < subject->answered->item; index++) {
        if (!view_match_apply_pick(subject, index, pick)) continue;
        if (view_match_made(pick)) applied.made++;
        if (view_match_not_made(pick)) applied.failed++;
    }
    return applied;
}

static void view_match_put_head(rows *builder, const view_match_subject *subject) {
    const books_answered *answered = subject->answered;
    view_match_applied applied = view_match_count_applied(subject);
    rows_begin(builder, VIEW_MATCH_SHAPE_HEAD);
    rows_literal(builder, answered->count == 0u ? "No certain suggestions for " : "Applied certain suggestions for ");
    words_put_month(builder, VIEW_MATCH_KEY_DATE, answered->month_day);
    view_match_put_of_label(builder, subject->reads.book, answered->account);
    if (answered->count == 0u) {
        rows_literal(builder, ".\n");
        return;
    }
    rows_literal(builder, ": ");
    words_put_count(builder, VIEW_MATCH_KEY_NUMBER, applied.made, &view_match_match_noun);
    rows_literal(builder, " made, ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, applied.failed);
    rows_literal(builder, " not made.\n");
}

static void view_match_put_made(rows *builder, const view_match_subject *subject, const view_match_pick *pick) {
    rows_begin(builder, VIEW_MATCH_SHAPE_LINE);
    rows_literal(builder, "Match ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, pick->outcome.match);
    rows_literal(builder, ": ");
    view_match_put_match_items(builder, subject, pick->outcome.match);
    rows_literal(builder, " (");
    view_match_put_rule(builder, subject, &pick->item, &pick->item.candidates[0]);
    rows_literal(builder, ")\n");
}

static void view_match_put_not_made(rows *builder, const view_match_subject *subject, const view_match_pick *pick) {
    rows_begin(builder, VIEW_MATCH_SHAPE_LINE);
    rows_literal(builder, "Not made: ");
    view_match_put_plan_items(builder, subject, pick);
    rows_literal(builder, ": ");
    view_match_put_apply_failure(builder, subject, pick);
    rows_literal(builder, ".\n");
}

static void view_match_put_noted(rows *builder, const view_match_pick *pick, bool warnings) {
    view_match_noted noted = {.note = pick->outcome.note, .code = pick->outcome.code, .match = pick->outcome.match};
    if (!view_match_made(pick) || noted.note == PLANNER_NOTE_NONE) return;
    if (warnings) {
        view_match_put_warning(builder, &pick->plan, pick->outcome.member, &noted);
    } else {
        view_match_put_note(builder, &pick->plan, pick->outcome.member, &noted);
    }
}

static recon_open view_match_open_of(const view_match_subject *subject, int32_t month) {
    recon_open open;
    memset(&open, 0, sizeof open);
    (void)recon_open_cash(subject->reads.matches, subject->reads.ledger, month, &open);
    for (uint32_t line = 1; line <= subject->reads.book->n_lines && line <= BOOKS_LINES_MAX; line++) {
        recon_line facts = rules_line_facts(&subject->rules, line);
        (void)recon_open_line(subject->reads.matches, &facts, &open);
    }
    return open;
}

static void view_match_put_still_open(rows *builder, const view_match_subject *subject) {
    int32_t month = subject->answered->month_day;
    recon_open open = view_match_open_of(subject, month);
    rows_begin(builder, VIEW_MATCH_SHAPE_LINE);
    rows_literal(builder, "Still unmatched in ");
    words_put_month(builder, VIEW_MATCH_KEY_DATE, month);
    rows_literal(builder, ": ");
    words_put_count(builder, VIEW_MATCH_KEY_NUMBER, open.lines, &view_match_bank_noun);
    rows_literal(builder, ", ");
    words_put_euro(builder, VIEW_MATCH_KEY_AMOUNT, open.lines_cents);
    rows_literal(builder, "; ");
    words_put_count(builder, VIEW_MATCH_KEY_NUMBER, open.entries, &view_match_cash_noun);
    rows_literal(builder, ", ");
    words_put_euro(builder, VIEW_MATCH_KEY_AMOUNT, open.entries_cents);
    rows_literal(builder, ".\n");
}

static void view_match_put_continuation(rows *builder, const books_answered *answered) {
    if (answered->item >= answered->count) return;
    rows_begin(builder, VIEW_MATCH_SHAPE_LINE);
    words_put_count(builder, VIEW_MATCH_KEY_NUMBER, (uint64_t)answered->count - answered->item, &view_match_suggestion_noun);
    rows_literal(builder, "; call again for the rest.\n");
}

static void view_match_put_each_pick(rows *builder, const view_match_subject *subject, uint32_t pass) {
    view_match_pick *pick = &subject->scratch->pick;
    for (uint32_t index = 0; index < subject->answered->item; index++) {
        if (!view_match_apply_pick(subject, index, pick)) continue;
        if (pass == PASS_MADE && view_match_made(pick)) view_match_put_made(builder, subject, pick);
        if (pass == PASS_NOT_MADE && view_match_not_made(pick)) view_match_put_not_made(builder, subject, pick);
        if (pass == PASS_NOTES) view_match_put_noted(builder, pick, false);
        if (pass == PASS_WARNINGS) view_match_put_noted(builder, pick, true);
    }
}

void view_match_fill_apply(rows *builder, const void *subject) {
    const view_match_subject *held = subject;
    view_match_put_head(builder, held);
    for (uint32_t pass = 0; pass < PASSES; pass++) view_match_put_each_pick(builder, held, pass);
    view_match_put_still_open(builder, held);
    view_match_put_continuation(builder, held->answered);
}

void view_match_fill_apply_closed(rows *builder, const void *subject) {
    const view_match_subject *held = subject;
    view_match_failure failure;
    view_match_failure_of(held, &failure);
    rows_begin(builder, VIEW_MATCH_SHAPE_HEAD);
    view_match_put_refusal(builder, &failure);
}
