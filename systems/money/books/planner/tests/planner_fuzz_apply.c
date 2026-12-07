#include <stdio.h>
#include <string.h>

#include "systems/money/books/planner/tests/planner_fuzz.h"

enum { APPLY_ROOM = 64, APPLY_ATTEMPTS = 200, APPLY_KEPT = 224, APPLY_FEE_MEMBERS = 2, APPLY_NO_MATCH = 0 };

static const int64_t APPLY_AMOUNT_MAX = 10000000000;

static bool apply_listed(const model_line *line, int32_t month) {
    if (model_month_first(line->day) != month || line->voided != 0u || line->match != APPLY_NO_MATCH) return false;
    return line->cents < 0 && line->cents != INT64_MIN;
}

static bool apply_before(const model_world *model, uint32_t left, uint32_t right) {
    int32_t left_day = model->lines[left].day, right_day = model->lines[right].day;
    return left_day < right_day || (left_day == right_day && left < right);
}

static void apply_collect(const model_world *model, int32_t month, uint8_t account, model_applied *applied) {
    if (account > 1u) return;
    for (uint32_t index = 0; index < model->n_lines && index < MODEL_LINES; index++) {
        uint32_t place;
        if (!apply_listed(&model->lines[index], month)) continue;
        place = applied->count++;
        while (place > 0u && apply_before(model, index, applied->items[place - 1u].line - 1u)) {
            applied->items[place] = applied->items[place - 1u];
            place--;
        }
        applied->items[place].line = index + 1u;
    }
}

static bool apply_refused(const model_world *model, const model_item *item) {
    return model->lines[item->line - 1u].cents < -APPLY_AMOUNT_MAX;
}

static void apply_attempt(const model_world *model, model_applied *applied, model_item *item) {
    if (apply_refused(model, item)) {
        item->failure = PLANNER_FAIL_REJECTED;
        item->match = BOOKS_RECON_REJECT_BAD_FIELD;
        if (applied->rejected < APPLY_ROOM) applied->rejected++;
        return;
    }
    item->failure = PLANNER_FAIL_NONE;
    item->match = model->n_matches + applied->members / APPLY_FEE_MEMBERS + 1u;
    applied->members += APPLY_FEE_MEMBERS;
}

void model_apply_month(const model_world *model, int32_t month, uint8_t account, model_applied *applied) {
    memset(applied, 0, sizeof *applied);
    applied->closed = planner_model_closed(model, month) ? 1u : 0u;
    if (applied->closed != 0u) return;
    apply_collect(model, month, account, applied);
    while (applied->processed < applied->count && applied->processed < APPLY_KEPT && applied->processed < APPLY_ATTEMPTS) {
        model_item *item = &applied->items[applied->processed];
        if (applied->members + APPLY_FEE_MEMBERS > APPLY_ROOM) return;
        apply_attempt(model, applied, item);
        applied->processed++;
    }
}

void model_apply_made(model_world *model, const model_applied *applied) {
    for (uint32_t index = 0; index < applied->processed && index < MODEL_LINES; index++) {
        const model_item *item = &applied->items[index];
        if (item->failure != PLANNER_FAIL_NONE || model->n_matches >= MODEL_MATCHES) continue;
        model->n_matches++;
        model->match_line[model->n_matches] = item->line;
        model->lines[item->line - 1u].match = model->n_matches;
    }
}

static bool apply_item_seen(uint32_t index, const model_item *item) {
    uint32_t item_word = 0, outcome_word = 0;
    planner_outcome outcome;
    if (!planner_apply_line(direct_answer_text(), index, &item_word, &outcome_word)) return false;
    outcome = planner_outcome_of(outcome_word);
    if (item_word != item->line - 1u || outcome.failure != item->failure) return false;
    if (item->failure == PLANNER_FAIL_NONE) return outcome.match == item->match && outcome.note == PLANNER_NOTE_NONE;
    return outcome.member == 0u && outcome.aux == item->match;
}

static bool apply_counts_hold(const model_applied *expected) {
    const books_answered *answered = direct_answer();
    if (answered->outcome != BOOKS_OUTCOME_DONE || answered->count != expected->count) return false;
    if (answered->item != expected->processed || direct_total() != expected->members + expected->rejected + 1u) return false;
    return direct_count(BOOKS_RECON_MEMBER_ADDED) == expected->members &&
           direct_count(BOOKS_RECON_REJECTED) == expected->rejected;
}

static void apply_report(const model_applied *expected, uint32_t index) {
    const books_answered *answered = direct_answer();
    fprintf(stderr, "apply: count %u/%u item %u/%u members %u/%u rejected %u/%u first wrong line %u\n", answered->count,
            expected->count, answered->item, expected->processed, direct_count(BOOKS_RECON_MEMBER_ADDED),
            expected->members, direct_count(BOOKS_RECON_REJECTED), expected->rejected, index);
    planner_fuzz_require(false);
}

void fuzz_check_applied(const call_request *call, const model_applied *expected) {
    const books_answered *answered = direct_answer();
    if (expected->closed != 0u) {
        planner_fuzz_require(answered->outcome == BOOKS_OUTCOME_REFUSED && answered->refusal == PLANNER_FAIL_CLOSED);
        planner_fuzz_require(direct_total() == 1u);
        fuzz_check_sound(BOOKS_APPLY_SUGGESTIONS, call);
        return;
    }
    if (!apply_counts_hold(expected)) apply_report(expected, UINT32_MAX);
    for (uint32_t index = 0; index < expected->processed && index < MODEL_LINES; index++) {
        if (!apply_item_seen(index, &expected->items[index])) apply_report(expected, index);
    }
    fuzz_check_sound(BOOKS_APPLY_SUGGESTIONS, call);
}
