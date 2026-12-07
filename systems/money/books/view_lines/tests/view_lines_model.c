#include <string.h>

#include "systems/money/books/view_lines/tests/view_lines_model.h"

static const char not_available[] = "the bank books are not available.\n";

static model_reply broken(void) {
    view_lines_model_reset();
    view_lines_model_put(not_available);
    return (model_reply){.is_error = true, .text = {model_chars(), view_lines_model_length()}};
}

static model_reply silence(void) {
    return (model_reply){.silent = true};
}

static model_reply finished(bool is_error) {
    return (model_reply){.is_error = is_error, .text = {model_chars(), view_lines_model_length()}};
}

static bool query_ok(const books_answered *answered) {
    bool source = answered->source == BOOKS_FROM_BANK || answered->source == BOOKS_FROM_CASH;
    bool status = answered->status >= BOOKS_STATUS_UNMATCHED && answered->status <= BOOKS_STATUS_ALL;
    bool account = answered->account <= BOOKS_ACCOUNTS_MAX && (answered->account == 0u || answered->source == BOOKS_FROM_BANK);
    bool days = answered->from_day <= answered->to_day && (int64_t)answered->to_day - answered->from_day < 62;
    return source && status && account && days && answered->offset <= BOOKS_OFFSET_MAX;
}

static model_reply text_reply(const model_call *call) {
    if (call->tail_bytes == 0u) return broken();
    view_lines_model_reset();
    view_lines_model_put_bytes(call->tail, call->tail_bytes);
    view_lines_model_put("\n");
    return finished(true);
}

static model_reply read_reply(const model_state *state, const model_call *call) {
    const books_answered *answered = call->answered;
    if (answered->outcome != BOOKS_OUTCOME_READ || call->tail_bytes != 0u) return broken();
    view_lines_model_reset();
    if (answered->call.ticket.tool == 0u) {
        model_accounts(state, answered);
        return finished(false);
    }
    if (!query_ok(answered)) return broken();
    view_lines_model_lines(state, answered);
    return finished(false);
}

static bool write_outcome(uint8_t outcome) {
    return outcome == BOOKS_OUTCOME_DONE || outcome == BOOKS_OUTCOME_UNCHANGED || outcome == BOOKS_OUTCOME_REFUSED;
}

static model_reply write_reply(const model_state *state, const model_call *call) {
    const books_answered *answered = call->answered;
    bool outcome = write_outcome(answered->outcome);
    bool taken = answered->call.ticket.tool == 1u && answered->outcome == BOOKS_OUTCOME_REFUSED && answered->refusal == 1u;
    if (!outcome || (call->tail_bytes != 0u && !taken)) return broken();
    view_lines_model_reset();
    if (answered->call.ticket.tool == 1u) model_set_account(state, answered, call->tail, call->tail_bytes);
    else model_statement(state, answered);
    return finished(model_write_failed(state, answered));
}

static bool is_text(uint8_t outcome) {
    return outcome == BOOKS_OUTCOME_BAD_ARGUMENTS || outcome == BOOKS_OUTCOME_BROKEN;
}

static bool other_group(uint16_t tool) {
    return tool >= 5u && tool < BOOKS_TOOLS;
}

model_reply view_lines_model_answered(const model_state *state, const model_call *call) {
    const books_answered *answered = call->answered;
    uint16_t tool = answered->call.ticket.tool;
    if (other_group(tool)) return silence();
    if (answered->text_bytes != call->tail_bytes) return broken();
    if (is_text(answered->outcome)) return text_reply(call);
    if (!state->complete || tool >= 5u || tool == 3u) return broken();
    if (tool == 0u || tool == 4u) return read_reply(state, call);
    return write_reply(state, call);
}

model_reply model_batch(const model_state *state, const books_answered_batch *answered, const unsigned char *tail,
                        uint32_t tail_bytes) {
    uint16_t tool = answered->call.ticket.tool;
    bool outcome = write_outcome(answered->outcome);
    bool counted = answered->line_count >= 1u && answered->line_count <= BOOKS_SUBMIT_LINES_MAX;
    if (other_group(tool)) return silence();
    if (tool != 3u || !outcome || !counted || state->book == NULL) return broken();
    if (tail_bytes != (uint32_t)answered->line_count * sizeof(books_line_result)) return broken();
    view_lines_model_reset();
    model_batch_text(state, answered, tail);
    return finished(model_batch_failed(answered, tail));
}
