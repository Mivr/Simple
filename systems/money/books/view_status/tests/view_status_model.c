#include "systems/money/books/view_status/tests/view_status_model.h"

#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthend/monthend.h"

enum { TEXT_CAPACITY = 32768, REOPEN_NOTE_LIMIT = 56 };

static char reply_bytes[TEXT_CAPACITY];

static const char not_available[] = "the month-end tools are not available.\n";
static const char not_computed[] = "Refused: the checklist could not be computed.\n";

static bool model_owned(uint16_t tool) {
    return tool == 10u || tool == 11u || tool == 19u || tool == 20u;
}

static model_reply model_make(model_buffer *buffer, bool is_error) {
    return (model_reply){.silent = false, .is_error = is_error, .text = {buffer->bytes, buffer->length}};
}

static model_reply model_fixed(model_buffer *buffer, const char *text) {
    buffer->length = 0;
    model_text(buffer, text);
    return model_make(buffer, true);
}

static bool model_readable(const model_state *state) {
    const monthcheck_inputs *reads = &state->reads;
    return state->complete && reads->bank != NULL && reads->months != NULL && reads->recon != NULL && reads->fiscal != NULL &&
           reads->ledger != NULL && reads->invoices != NULL && reads->sales != NULL && reads->venue != NULL;
}

static void model_prepare(model_frame *frame, const model_state *state, const model_call *call) {
    frame->state = state;
    frame->answered = call->answered;
    frame->tail = call->tail;
    frame->tail_bytes = call->tail_bytes;
}

static monthcheck_list computed_list;
static books_month_figures computed_figures;

static bool model_collect(model_frame *frame) {
    const model_state *state = frame->state;
    bool listed;
    if (state->injected != NULL) {
        frame->list = state->injected;
        frame->figured = true;
        return true;
    }
    listed = monthcheck_check(&state->reads, frame->answered->month_day, state->today, &computed_list);
    frame->list = listed ? &computed_list : NULL;
    frame->figured = listed && monthcheck_figures(&state->reads, frame->answered->month_day, &computed_figures);
    return listed;
}

static model_reply model_text_reply(model_buffer *buffer, model_frame *frame) {
    if (frame->tail_bytes > 0u) {
        model_bytes(buffer, frame->tail, frame->tail_bytes);
        model_text(buffer, "\n");
        return model_make(buffer, true);
    }
    if (frame->answered->call.ticket.tool != 19u || !model_readable(frame->state)) return model_fixed(buffer, not_available);
    if (!model_collect(frame)) return model_fixed(buffer, not_computed);
    if (!frame->figured) return model_fixed(buffer, "Refused: the figures could not be computed; nothing changed.\n");
    return model_fixed(buffer, not_available);
}

static model_reply model_status_reply(model_buffer *buffer, model_frame *frame) {
    if (frame->answered->outcome != BOOKS_OUTCOME_READ || frame->tail_bytes != 0u) return model_fixed(buffer, not_available);
    if (!model_collect(frame)) return model_fixed(buffer, not_computed);
    model_status(buffer, frame);
    return model_make(buffer, false);
}

static model_reply model_confirm_reply(model_buffer *buffer, model_frame *frame) {
    uint8_t outcome = frame->answered->outcome;
    bool known = outcome == BOOKS_OUTCOME_DONE || outcome == BOOKS_OUTCOME_UNCHANGED || outcome == BOOKS_OUTCOME_REFUSED;
    if (!known || frame->tail_bytes > BOOKS_MARK_NOTE_MAX) return model_fixed(buffer, not_available);
    (void)model_collect(frame);
    model_confirm(buffer, frame);
    return model_make(buffer, outcome == BOOKS_OUTCOME_REFUSED);
}

static model_reply model_close_reply(model_buffer *buffer, model_frame *frame) {
    const books_answered *answered = frame->answered;
    bool done = answered->outcome == BOOKS_OUTCOME_DONE;
    bool refused = answered->outcome == BOOKS_OUTCOME_REFUSED;
    if (frame->tail_bytes != 0u || (!done && !refused)) return model_fixed(buffer, not_available);
    if (done && monthend_month_of(frame->state->reads.months, answered->month_day) == NULL) return model_fixed(buffer, not_available);
    view_status_model_close(buffer, frame);
    return model_make(buffer, !done);
}

static model_reply model_reopen_reply(model_buffer *buffer, model_frame *frame) {
    bool done = frame->answered->outcome == BOOKS_OUTCOME_DONE;
    if (!done && frame->answered->outcome != BOOKS_OUTCOME_REFUSED) return model_fixed(buffer, not_available);
    if (frame->tail_bytes > REOPEN_NOTE_LIMIT || (done && frame->tail_bytes == 0u)) return model_fixed(buffer, not_available);
    model_reopen(buffer, frame);
    return model_make(buffer, !done);
}

static model_reply model_stored_reply(model_buffer *buffer, model_frame *frame) {
    switch (frame->answered->call.ticket.tool) {
    case 10: return model_status_reply(buffer, frame);
    case 11: return model_confirm_reply(buffer, frame);
    case 19: return model_close_reply(buffer, frame);
    default: return model_reopen_reply(buffer, frame);
    }
}

model_reply model_answered(const model_state *state, const model_call *call) {
    model_buffer buffer = {.bytes = reply_bytes, .length = 0};
    model_frame frame;
    uint8_t outcome = call->answered->outcome;
    bool text = outcome == BOOKS_OUTCOME_BAD_ARGUMENTS || outcome == BOOKS_OUTCOME_BROKEN;
    memset(&frame, 0, sizeof frame);
    model_prepare(&frame, state, call);
    if (!model_owned(call->answered->call.ticket.tool)) return (model_reply){.silent = true};
    if (call->answered->text_bytes != call->tail_bytes) return model_fixed(&buffer, not_available);
    if (text) return model_text_reply(&buffer, &frame);
    if (!model_readable(state) && state->injected == NULL) return model_fixed(&buffer, not_available);
    return model_stored_reply(&buffer, &frame);
}
