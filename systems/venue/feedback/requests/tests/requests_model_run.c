#include <stdint.h>
#include <string.h>

#include "systems/venue/feedback/requests/tests/requests_model_internal.h"

enum { NOT_A_POINT = 0x110000u };

static uint32_t unit_count(uint32_t lead) {
    if (lead < 0x80u) return 1;
    if (lead >= 0xF0u) return lead <= 0xF4u ? 4u : 0u;
    if (lead >= 0xE0u) return 3;
    return lead >= 0xC0u ? 2u : 0u;
}

static bool is_shortest(uint32_t point, uint32_t units) {
    static const uint32_t least[5] = {0, 0, 0x80u, 0x800u, 0x10000u};
    return point >= least[units] && !(point >= 0xD800u && point <= 0xDFFFu);
}

static uint32_t decode_one(const unsigned char *bytes, uint32_t available, uint32_t *length) {
    uint32_t units = unit_count(bytes[0]);
    uint32_t point = units == 1 ? bytes[0] : (bytes[0] & (0xFFu >> (units + 1u)));
    *length = units;
    if (units == 0 || units > available) return NOT_A_POINT;
    for (uint32_t place = 1; place < units; place++) {
        if ((bytes[place] & 0xC0u) != 0x80u) return NOT_A_POINT;
        point = (point << 6) | (bytes[place] & 0x3Fu);
    }
    return is_shortest(point, units) ? point : NOT_A_POINT;
}

bool requests_model_text_ok(const unsigned char *bytes, uint32_t count, bool breaks_allowed) {
    uint32_t place = 0;
    while (place < count) {
        uint32_t length;
        uint32_t point = decode_one(bytes + place, count - place, &length);
        bool control = point < 0x20u || point == 0x7Fu;
        bool allowed = breaks_allowed && (point == 9u || point == 10u);
        if (point > 0x10FFFFu || (control && !allowed)) return false;
        place += length;
    }
    return true;
}

model_record *model_begin(model_output *output, uint16_t kind, const void *fixed, uint32_t fixed_bytes) {
    model_record *record = &output->record[output->count++];
    record->kind = kind;
    record->length = fixed_bytes;
    memcpy(record->bytes, fixed, fixed_bytes);
    return record;
}

void requests_model_append(model_record *record, const void *bytes, uint32_t count) {
    if (count > 0) memcpy(record->bytes + record->length, bytes, count);
    record->length += count;
}

void model_emit_answer(model_output *output, const model_ask *ask, uint32_t request) {
    feedback_answered answered = {.call = *ask->call, .request = request, .outcome = FEEDBACK_OUTCOME_CHANGED,
                                  .duplicate_of = ask->duplicate_of};
    model_begin(output, FEEDBACK_ANSWERED, &answered, sizeof answered);
}

void model_emit_refusal(model_output *output, const model_ask *ask, uint32_t subject, const model_problem *problem) {
    feedback_rejected rejected = {.subject = subject, .command = ask->command, .reason = problem->reason,
                                  .field = problem->field};
    feedback_answered answered = {.call = *ask->call, .request = subject, .outcome = FEEDBACK_OUTCOME_REFUSED,
                                  .reason = problem->reason, .duplicate_of = ask->duplicate_of};
    model_begin(output, FEEDBACK_REJECTED, &rejected, sizeof rejected);
    model_begin(output, FEEDBACK_ANSWERED, &answered, sizeof answered);
}

static bool call_holds(const call_request *call) {
    return call->ticket.tool <= 159 && call->ticket.reserved == 0 && call->ticket.caller >= 1 && call->ticket.caller <= 3 &&
           call->args_bytes <= 65472 && call->address.system >= 1 && call->address.system <= 16 && call->address.slot >= 1 &&
           call->address.slot <= 5;
}

static void run_open(model_ask *ask, const model_input *input, model_output *output) {
    feedback_open event;
    model_problem problem;
    feedback_opened opened;
    memcpy(&event, input->fixed, sizeof event);
    if (!call_holds(&event.call)) return;
    ask->call = &event.call;
    ask->command = FEEDBACK_COMMAND_OPEN;
    problem = model_open_problem(ask, &event);
    if (problem.reason != 0) {
        model_emit_refusal(output, ask, 0, &problem);
        return;
    }
    opened = (feedback_opened){.request = ask->model->n_requests + 1u, .author = event.call.ticket.person,
                               .title_bytes = event.title_bytes, .body_bytes = event.body_bytes, .kind = event.kind};
    requests_model_append(model_begin(output, FEEDBACK_OPENED, &opened, sizeof opened), ask->tail, ask->tail_bytes);
    model_emit_answer(output, ask, opened.request);
}

static void run_edit(model_ask *ask, const model_input *input, model_output *output) {
    feedback_edit event;
    model_problem problem;
    feedback_edited edited;
    memcpy(&event, input->fixed, sizeof event);
    if (!call_holds(&event.call)) return;
    ask->call = &event.call;
    ask->command = FEEDBACK_COMMAND_EDIT;
    problem = model_edit_problem(ask, &event);
    if (problem.reason != 0) {
        model_emit_refusal(output, ask, event.request, &problem);
        return;
    }
    edited = (feedback_edited){.request = event.request, .editor = event.call.ticket.person,
                               .title_bytes = event.title_bytes, .body_bytes = event.body_bytes, .edits = event.edits};
    requests_model_append(model_begin(output, FEEDBACK_EDITED, &edited, sizeof edited), ask->tail, ask->tail_bytes);
    model_emit_answer(output, ask, event.request);
}

static uint8_t from_status(const model_ask *ask, uint32_t request) {
    const model_request *entry = model_find(ask->model, request);
    if (entry == NULL || entry->status < 1 || entry->status > 8) return 1;
    return entry->status;
}

static void run_status(model_ask *ask, const model_input *input, model_output *output) {
    feedback_set_status event;
    model_problem problem;
    feedback_status_set changed;
    memcpy(&event, input->fixed, sizeof event);
    if (!call_holds(&event.call)) return;
    ask->call = &event.call;
    ask->command = FEEDBACK_COMMAND_SET_STATUS;
    ask->duplicate_of = event.duplicate_of;
    problem = model_status_problem(ask, &event);
    if (problem.reason != 0) {
        model_emit_refusal(output, ask, event.request, &problem);
        return;
    }
    changed = (feedback_status_set){.request = event.request, .changer = event.call.ticket.person,
                                    .duplicate_of = event.duplicate_of, .note_bytes = event.note_bytes,
                                    .status = event.status, .from_status = from_status(ask, event.request)};
    requests_model_append(model_begin(output, FEEDBACK_STATUS_SET, &changed, sizeof changed), ask->tail, ask->tail_bytes);
    model_emit_answer(output, ask, event.request);
}

static void run_comment(model_ask *ask, const model_input *input, model_output *output) {
    feedback_comment event;
    model_problem problem;
    feedback_commented commented;
    memcpy(&event, input->fixed, sizeof event);
    if (!call_holds(&event.call)) return;
    ask->call = &event.call;
    ask->command = FEEDBACK_COMMAND_COMMENT;
    problem = model_comment_problem(ask, &event);
    if (problem.reason != 0) {
        model_emit_refusal(output, ask, event.request, &problem);
        return;
    }
    commented = (feedback_commented){.comment = ask->model->n_comments + 1u, .request = event.request,
                                     .author = event.call.ticket.person, .text_bytes = event.text_bytes};
    requests_model_append(model_begin(output, FEEDBACK_COMMENTED, &commented, sizeof commented), ask->tail, ask->tail_bytes);
    model_emit_answer(output, ask, event.request);
}

void requests_model_run(const model_state *model, const model_input *input, model_output *output) {
    model_ask ask = {.model = model, .tail = input->tail, .tail_bytes = input->tail_bytes,
                     .seconds = requests_model_seconds(input->time_us)};
    output->count = 0;
    switch (input->kind) {
    case FEEDBACK_OPEN: run_open(&ask, input, output); break;
    case FEEDBACK_EDIT: run_edit(&ask, input, output); break;
    case FEEDBACK_SET_STATUS: run_status(&ask, input, output); break;
    case FEEDBACK_COMMENT: run_comment(&ask, input, output); break;
    default: break;
    }
}
