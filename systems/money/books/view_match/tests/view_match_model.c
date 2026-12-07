#include <string.h>

#include "systems/money/books/view_match/tests/view_match_model.h"

static const char not_available[] = "the bank books are not available.\n";

static model_reply finished(bool is_error) {
    return (model_reply){.is_error = is_error, .text = {match_model_chars(), match_model_length()}};
}

static model_reply broken(void) {
    match_model_reset();
    match_model_put(not_available);
    return finished(true);
}

static model_reply text_reply(const model_call *call) {
    if (call->tail_bytes == 0u) return broken();
    match_model_reset();
    model_put_bytes(call->tail, call->tail_bytes);
    match_model_put("\n");
    return finished(true);
}

static bool query_ok(const books_answered *answered) {
    bool source = answered->source == BOOKS_FROM_BANK || answered->source == BOOKS_FROM_CASH;
    bool account = answered->account <= BOOKS_ACCOUNTS_MAX && (answered->account == 0u || answered->source == BOOKS_FROM_BANK);
    bool days = answered->from_day <= answered->to_day && (int64_t)answered->to_day - answered->from_day < 62;
    return source && account && days && answered->offset <= BOOKS_OFFSET_MAX;
}

static bool apply_lines_hold(const model_state *state, const model_call *call) {
    const books_answered *answered = call->answered;
    core_str_t tail = {(const char *)call->tail, call->tail_bytes};
    uint32_t item_word = 0;
    uint32_t outcome_word = 0;
    rules_item item;
    if (call->tail_bytes % PLANNER_APPLY_LINE_BYTES != 0u || call->tail_bytes / PLANNER_APPLY_LINE_BYTES != answered->item) return false;
    if (answered->item > answered->count) return false;
    for (uint32_t index = 0; index < answered->item; index++) {
        if (!planner_apply_line(tail, index, &item_word, &outcome_word)) return false;
        if (!planner_item_of(state->book, item_word, &item)) return false;
    }
    return true;
}

static model_reply apply_reply(const model_state *state, const model_call *call) {
    const books_answered *answered = call->answered;
    if (answered->outcome == BOOKS_OUTCOME_REFUSED && call->tail_bytes == 0u && answered->refusal == PLANNER_FAIL_CLOSED) {
        match_model_reset();
        model_apply_closed(answered);
        return finished(true);
    }
    if (answered->outcome != BOOKS_OUTCOME_DONE || !apply_lines_hold(state, call)) return broken();
    match_model_reset();
    match_model_apply(state, call);
    return finished(false);
}

static bool notes_hold(const model_state *state, const model_call *call) {
    const recon_member *members[RECON_MATCH_MEMBERS_MAX];
    core_str_t tail = {(const char *)call->tail, call->tail_bytes};
    size_t count = model_members(state, call->answered->match, members);
    uint8_t note = 0;
    uint8_t code = 0;
    if (call->answered->count == 0u || call->answered->count != count || call->tail_bytes != count * PLANNER_NOTE_LINE_BYTES) return false;
    for (uint32_t member = 0; member < count; member++) {
        if (!planner_note_line(tail, member, &note, &code)) return false;
    }
    return true;
}

static bool each_holds(const model_state *state, const books_answered *answered) {
    const recon_member *members[RECON_MATCH_MEMBERS_MAX];
    if (answered->count == 0u || answered->count > PLANNER_EACH_MAX) return false;
    for (uint32_t position = 0; position < answered->count; position++) {
        if (model_members(state, answered->match + position, members) == 0u) return false;
    }
    return true;
}

static model_reply match_done(const model_state *state, const model_call *call) {
    const books_answered *answered = call->answered;
    if (answered->status == 1u) {
        if (call->tail_bytes != 0u || !each_holds(state, answered)) return broken();
        match_model_reset();
        model_each(state, answered);
        return finished(false);
    }
    if (!notes_hold(state, call)) return broken();
    match_model_reset();
    model_matched(state, call);
    return finished(false);
}

static model_reply match_reply(const model_state *state, const model_call *call) {
    const books_answered *answered = call->answered;
    if (answered->outcome == BOOKS_OUTCOME_REFUSED && call->tail_bytes == 0u && answered->status <= 1u) {
        match_model_reset();
        model_match_refused(state, answered);
        return finished(true);
    }
    if (answered->outcome != BOOKS_OUTCOME_DONE || answered->status > 1u) return broken();
    return match_done(state, call);
}

static model_reply unmatch_reply(const model_state *state, const model_call *call) {
    const books_answered *answered = call->answered;
    if (answered->outcome == BOOKS_OUTCOME_REFUSED && call->tail_bytes == 0u) {
        match_model_reset();
        model_unmatch_refused(state, answered);
        return finished(true);
    }
    if (answered->outcome != BOOKS_OUTCOME_DONE || !notes_hold(state, call)) return broken();
    match_model_reset();
    model_dissolved(state, call);
    return finished(false);
}

static bool void_holds(const model_state *state, const books_answered *answered) {
    bool known = answered->what == BOOKS_VOID_LINE ? bankbook_line_of(state->book, answered->subject) != NULL
                                                   : bankbook_statement(state->book, answered->subject) != NULL;
    bool what = answered->what == BOOKS_VOID_LINE || answered->what == BOOKS_VOID_STATEMENT;
    return what && known && answered->reason >= 1u && answered->reason <= 3u;
}

static model_reply void_reply(const model_state *state, const model_call *call) {
    const books_answered *answered = call->answered;
    if (call->tail_bytes != 0u) return broken();
    if (answered->outcome == BOOKS_OUTCOME_REFUSED) {
        match_model_reset();
        model_void_refused(answered);
        return finished(true);
    }
    if (answered->outcome != BOOKS_OUTCOME_DONE || !void_holds(state, answered)) return broken();
    match_model_reset();
    model_voided(state, answered);
    return finished(false);
}

static model_reply suggest_reply(const model_state *state, const model_call *call) {
    if (call->answered->outcome != BOOKS_OUTCOME_READ || call->tail_bytes != 0u || !query_ok(call->answered)) return broken();
    match_model_reset();
    model_suggest(state, call->answered);
    return finished(false);
}

static model_reply by_tool(const model_state *state, const model_call *call) {
    switch (call->answered->call.ticket.tool) {
    case 5: return suggest_reply(state, call);
    case 6: return apply_reply(state, call);
    case 7: return match_reply(state, call);
    case 8: return unmatch_reply(state, call);
    default: return void_reply(state, call);
    }
}

model_reply match_model_answered(const model_state *state, const model_call *call) {
    const books_answered *answered = call->answered;
    uint16_t tool = answered->call.ticket.tool;
    bool text = answered->outcome == BOOKS_OUTCOME_BAD_ARGUMENTS || answered->outcome == BOOKS_OUTCOME_BROKEN;
    if (tool < 5u || tool > 9u) return (model_reply){.silent = true};
    if (answered->text_bytes != call->tail_bytes) return broken();
    if (text) return text_reply(call);
    if (!state->complete) return broken();
    return by_tool(state, call);
}
