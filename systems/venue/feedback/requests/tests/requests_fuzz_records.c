#include <stdbool.h>
#include <string.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/venue/feedback/requests/tests/requests_fuzz.h"

enum { NOW_SECONDS = 1795600000 };

uint8_t fuzz_byte(reader *input) {
    if (input->place < input->size) return input->data[input->place++];
    input->mix = input->mix * 1664525u + 1013904223u;
    return (uint8_t)(input->mix >> 24);
}

uint32_t requests_fuzz_u32(reader *input) {
    uint32_t value = 0;
    for (uint32_t index = 0; index < 4u; index++) value |= (uint32_t)fuzz_byte(input) << (8u * index);
    return value;
}

int64_t requests_fuzz_time(reader *input) {
    uint8_t pick = fuzz_byte(input) % 8u;
    if (pick == 5) return 0;
    if (pick == 6) return INT64_MIN;
    if (pick == 7) return -5000000;
    return ((int64_t)NOW_SECONDS + fuzz_byte(input) % 50u) * 1000000;
}

static void invalid_text(reader *input, unsigned char *out, uint32_t *length) {
    static const unsigned char lone[] = {'a', 0xFF}, overlong[] = {0xC0, 0xAF}, surrogate[] = {0xED, 0xA0, 0x80};
    static const unsigned char above[] = {0xF4, 0x90, 0x80, 0x80}, cut[] = {0xE2, 0x82}, control[] = {'a', 0x01, 'b'};
    static const unsigned char *const choice[] = {lone, overlong, surrogate, above, cut, control};
    static const uint32_t sizes[] = {sizeof lone, sizeof overlong, sizeof surrogate, sizeof above, sizeof cut, sizeof control};
    uint8_t pick = fuzz_byte(input) % 6u;
    memcpy(out, choice[pick], sizes[pick]);
    *length = sizes[pick];
}

static void valid_text(reader *input, unsigned char *out, uint32_t *length) {
    static const unsigned char mixed[] = {'C', 'a', 'f', 0xC3, 0xA9, ' ', 0xE2, 0x82, 0xAC, ' ', 0xF0, 0x9F, 0x8E, 0xB5};
    static const unsigned char breaks[] = {'a', '\t', 'b', '\n', 'c'};
    if (fuzz_byte(input) % 2u == 0) {
        memcpy(out, mixed, sizeof mixed);
        *length = sizeof mixed;
        return;
    }
    memcpy(out, breaks, sizeof breaks);
    *length = sizeof breaks;
}

uint32_t requests_fuzz_text(reader *input, unsigned char *out, uint32_t limit) {
    uint8_t variant = fuzz_byte(input) % 10u;
    uint32_t length = 0;
    if (variant <= 1) return 0;
    if (variant == 2) invalid_text(input, out, &length);
    if (variant == 3) valid_text(input, out, &length);
    if (variant >= 4 && variant <= 7) {
        length = 1u + fuzz_byte(input) % 12u;
        memset(out, 'k', length);
    }
    if (variant >= 8) {
        length = limit + (variant == 9 ? 1u : 0u);
        memset(out, 'x', length);
    }
    return length;
}

void fuzz_prelude(reader *input, uint32_t counts[3], uint64_t pools[2]) {
    static const uint32_t requests[] = {0, 0, 0, 0, FEEDBACK_CAP - 1u, FEEDBACK_CAP, FEEDBACK_CAP + 1u, UINT32_MAX};
    static const uint32_t others[] = {0, 0, 0, 0, FEEDBACK_COMMENTS_CAP - 1u, FEEDBACK_COMMENTS_CAP, FEEDBACK_COMMENTS_CAP + 1u, UINT32_MAX};
    static const uint32_t pool[] = {0, 0, 0, 0, REQUESTS_BODY_POOL_BYTES - 3u, REQUESTS_BODY_POOL_BYTES, REQUESTS_BODY_POOL_BYTES + 1u,
                                    UINT32_MAX};
    counts[0] = requests[fuzz_byte(input) % 8u];
    counts[1] = others[fuzz_byte(input) % 8u];
    counts[2] = others[fuzz_byte(input) % 8u];
    pools[0] = pool[fuzz_byte(input) % 8u];
    pools[1] = pool[fuzz_byte(input) % 8u];
}

uint32_t fuzz_pick_request(reader *input, uint32_t count) {
    uint8_t pick = fuzz_byte(input) % 10u;
    uint32_t raw = requests_fuzz_u32(input);
    if (pick == 0) return count < UINT32_MAX ? count + 1u : count;
    if (pick <= 3) return count;
    if (pick == 4) return 1;
    if (pick == 5) return 2;
    if (pick == 6) return 0;
    if (pick == 7) return FEEDBACK_CAP + raw % 3u;
    return pick == 8 ? UINT32_MAX : raw % 6u;
}

uint32_t fuzz_pick_person(reader *input) {
    static const uint32_t persons[] = {1, 2, 3, 5, 1, 2, 0, UINT32_MAX};
    return persons[fuzz_byte(input) % 8u];
}

static call_request pick_call(reader *input) {
    call_request call = {.address = {.system = 1, .slot = 5}};
    uint8_t spoil;
    call.starts = requests_fuzz_u32(input);
    call.ticket.conn = requests_fuzz_u32(input);
    call.ticket.person = fuzz_pick_person(input);
    call.ticket.tool = fuzz_byte(input) % 8u;
    call.ticket.caller = CALL_CALLER_PERSON;
    spoil = fuzz_byte(input) % 24u;
    if (spoil == 1) call.ticket.tool = 200;
    if (spoil == 2) call.ticket.reserved = 1;
    if (spoil == 3) call.ticket.caller = 0;
    if (spoil == 4) call.address.system = 17;
    if (spoil == 5) call.address.slot = 6;
    if (spoil == 6) call.args_bytes = CALL_ARGS_MAX + 1u;
    return call;
}

uint8_t fuzz_status(reader *input) {
    static const uint8_t statuses[] = {7, 7, 7, 1, 2, 3, 4, 5, 6, 8, 0, 9};
    return statuses[fuzz_byte(input) % sizeof statuses];
}

uint32_t fuzz_declared(reader *input, uint32_t actual) {
    uint8_t pick = fuzz_byte(input) % 16u;
    uint32_t raw = requests_fuzz_u32(input);
    return pick == 0 ? raw % 5000u : actual;
}

static void finish(fuzz_message *message, uint16_t kind, uint32_t fixed_bytes, uint32_t tail_bytes) {
    message->kind = kind;
    message->fixed = message->store;
    message->fixed_bytes = fixed_bytes;
    message->tail_bytes = tail_bytes;
}

static void request_open(reader *input, unsigned char *buffer, fuzz_message *message) {
    feedback_open event = {.call = pick_call(input)};
    uint32_t title;
    uint32_t body;
    event.kind = (uint8_t)(fuzz_byte(input) % 4u);
    title = requests_fuzz_text(input, buffer, FEEDBACK_TITLE_MAX);
    body = requests_fuzz_text(input, buffer + title, FEEDBACK_BODY_MAX);
    event.title_bytes = (uint16_t)fuzz_declared(input, title);
    event.body_bytes = (uint16_t)fuzz_declared(input, body);
    event.reserved[1] = fuzz_byte(input) % 32u == 0 ? 1u : 0u;
    memcpy(message->store, &event, sizeof event);
    finish(message, FEEDBACK_OPEN, sizeof event, title + body);
}

static void request_edit(reader *input, const model_state *model, unsigned char *buffer, fuzz_message *message) {
    feedback_edit event = {.call = pick_call(input)};
    uint32_t title;
    uint32_t body;
    event.request = fuzz_pick_request(input, model->n_requests);
    event.edits = (uint8_t)(fuzz_byte(input) % 5u);
    title = requests_fuzz_text(input, buffer, FEEDBACK_TITLE_MAX);
    body = requests_fuzz_text(input, buffer + title, FEEDBACK_BODY_MAX);
    event.title_bytes = (uint16_t)fuzz_declared(input, title);
    event.body_bytes = (uint16_t)fuzz_declared(input, body);
    event.reserved[2] = fuzz_byte(input) % 32u == 0 ? 1u : 0u;
    memcpy(message->store, &event, sizeof event);
    finish(message, FEEDBACK_EDIT, sizeof event, title + body);
}

static void request_status(reader *input, const model_state *model, unsigned char *buffer, fuzz_message *message) {
    feedback_set_status event = {.call = pick_call(input)};
    uint32_t note;
    event.request = fuzz_pick_request(input, model->n_requests);
    event.status = fuzz_status(input);
    note = requests_fuzz_text(input, buffer, FEEDBACK_NOTE_MAX);
    event.duplicate_of = fuzz_byte(input) % 3u == 0 ? fuzz_pick_request(input, model->n_requests) : 0u;
    event.note_bytes = (uint16_t)fuzz_declared(input, note);
    event.reserved[3] = fuzz_byte(input) % 32u == 0 ? 1u : 0u;
    memcpy(message->store, &event, sizeof event);
    finish(message, FEEDBACK_SET_STATUS, sizeof event, note);
}

static void request_comment(reader *input, const model_state *model, unsigned char *buffer, fuzz_message *message) {
    feedback_comment event = {.call = pick_call(input)};
    uint32_t text;
    event.request = fuzz_pick_request(input, model->n_requests);
    text = requests_fuzz_text(input, buffer, FEEDBACK_COMMENT_MAX);
    event.text_bytes = (uint16_t)fuzz_declared(input, text);
    event.reserved = fuzz_byte(input) % 32u == 0 ? 1u : 0u;
    memcpy(message->store, &event, sizeof event);
    finish(message, FEEDBACK_COMMENT, sizeof event, text);
}

void fuzz_request(reader *input, const model_state *model, unsigned char *buffer, fuzz_message *message) {
    uint8_t pick = fuzz_byte(input) % 4u;
    memset(message->store, 0, sizeof message->store);
    message->time_us = requests_fuzz_time(input);
    message->tail = buffer;
    if (pick == 0) request_open(input, buffer, message);
    if (pick == 1) request_edit(input, model, buffer, message);
    if (pick == 2) request_status(input, model, buffer, message);
    if (pick == 3) request_comment(input, model, buffer, message);
}
