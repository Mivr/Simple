#include <string.h>

#include "systems/venue/feedback/requests/tests/requests_fuzz.h"

static uint32_t pick_comment(reader *input, uint32_t count) {
    uint8_t pick = fuzz_byte(input) % 8u;
    uint32_t raw = requests_fuzz_u32(input);
    if (pick <= 4) return count < UINT32_MAX ? count + 1u : count;
    if (pick == 5) return 0;
    return pick == 6 ? UINT32_MAX : raw % 5u;
}

static void stored_opened(reader *input, const model_state *model, unsigned char *buffer, fuzz_message *message) {
    feedback_opened event = {.request = fuzz_byte(input) % 4u == 0 ? fuzz_pick_request(input, model->n_requests) : 0u};
    uint32_t title;
    uint32_t body;
    if (event.request == 0) event.request = model->n_requests < UINT32_MAX ? model->n_requests + 1u : model->n_requests;
    event.author = fuzz_pick_person(input);
    event.kind = (uint8_t)(fuzz_byte(input) % 4u);
    event.missing = (uint8_t)(fuzz_byte(input) % 5u);
    title = requests_fuzz_text(input, buffer + sizeof event, FEEDBACK_TITLE_MAX);
    body = requests_fuzz_text(input, buffer + sizeof event + title, FEEDBACK_BODY_MAX);
    event.title_bytes = (uint16_t)fuzz_declared(input, title);
    event.body_bytes = (uint16_t)fuzz_declared(input, body);
    memcpy(buffer, &event, sizeof event);
    message->kind = FEEDBACK_OPENED;
    message->fixed_bytes = sizeof event;
    message->tail_bytes = title + body;
}

static void stored_edited(reader *input, const model_state *model, unsigned char *buffer, fuzz_message *message) {
    feedback_edited event = {.request = fuzz_pick_request(input, model->n_requests)};
    uint32_t title;
    uint32_t body;
    event.editor = fuzz_pick_person(input);
    event.edits = (uint8_t)(fuzz_byte(input) % 6u);
    event.missing = (uint8_t)(fuzz_byte(input) % 5u);
    title = requests_fuzz_text(input, buffer + sizeof event, FEEDBACK_TITLE_MAX);
    body = requests_fuzz_text(input, buffer + sizeof event + title, FEEDBACK_BODY_MAX);
    event.title_bytes = (uint16_t)fuzz_declared(input, title);
    event.body_bytes = (uint16_t)fuzz_declared(input, body);
    memcpy(buffer, &event, sizeof event);
    message->kind = FEEDBACK_EDITED;
    message->fixed_bytes = sizeof event;
    message->tail_bytes = title + body;
}

static void stored_status(reader *input, const model_state *model, unsigned char *buffer, fuzz_message *message) {
    feedback_status_set event = {.request = fuzz_pick_request(input, model->n_requests)};
    uint32_t note;
    event.changer = fuzz_pick_person(input);
    event.duplicate_of = fuzz_byte(input) % 3u == 0 ? fuzz_pick_request(input, model->n_requests) : 0u;
    event.status = fuzz_status(input);
    event.from_status = (uint8_t)(fuzz_byte(input) % 10u);
    note = requests_fuzz_text(input, buffer + sizeof event, FEEDBACK_NOTE_MAX);
    event.note_bytes = (uint16_t)fuzz_declared(input, note);
    memcpy(buffer, &event, sizeof event);
    message->kind = FEEDBACK_STATUS_SET;
    message->fixed_bytes = sizeof event;
    message->tail_bytes = note;
}

static void stored_commented(reader *input, const model_state *model, unsigned char *buffer, fuzz_message *message) {
    feedback_commented event = {.comment = pick_comment(input, model->n_comments)};
    uint32_t text;
    event.request = fuzz_pick_request(input, model->n_requests);
    event.author = fuzz_pick_person(input);
    event.missing = (uint8_t)(fuzz_byte(input) % 3u);
    text = requests_fuzz_text(input, buffer + sizeof event, FEEDBACK_COMMENT_MAX);
    event.text_bytes = (uint16_t)fuzz_declared(input, text);
    memcpy(buffer, &event, sizeof event);
    message->kind = FEEDBACK_COMMENTED;
    message->fixed_bytes = sizeof event;
    message->tail_bytes = text;
}

static void stored_rejected(reader *input, unsigned char *buffer, fuzz_message *message) {
    feedback_rejected event = {.subject = requests_fuzz_u32(input)};
    event.command = (uint8_t)(1u + fuzz_byte(input) % 5u);
    event.reason = (uint8_t)(1u + fuzz_byte(input) % 16u);
    memcpy(buffer, &event, sizeof event);
    message->kind = FEEDBACK_REJECTED;
    message->fixed_bytes = sizeof event;
    message->tail_bytes = 0;
}

void fuzz_stored(reader *input, const model_state *model, unsigned char *buffer, fuzz_message *message) {
    uint8_t pick = fuzz_byte(input) % 5u;
    memset(buffer, 0, FUZZ_SENT_BYTES);
    message->time_us = requests_fuzz_time(input);
    message->fixed = buffer;
    if (pick == 0) stored_opened(input, model, buffer, message);
    if (pick == 1) stored_edited(input, model, buffer, message);
    if (pick == 2) stored_status(input, model, buffer, message);
    if (pick == 3) stored_commented(input, model, buffer, message);
    if (pick == 4) stored_rejected(input, buffer, message);
    message->tail = buffer + message->fixed_bytes;
}
