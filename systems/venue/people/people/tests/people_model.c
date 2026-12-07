#include "systems/venue/people/people/tests/people_model.h"

#include <string.h>

static unsigned char lower(unsigned char letter) {
    return letter >= 'A' && letter <= 'Z' ? (unsigned char)(letter + ('a' - 'A')) : letter;
}

static uint32_t lead_need(uint32_t lead) {
    if (lead >= 0xF0u && lead <= 0xF7u) return 3u;
    if (lead >= 0xE0u && lead <= 0xEFu) return 2u;
    return lead >= 0xC0u && lead <= 0xDFu ? 1u : 0u;
}

static bool code_ok(uint32_t code, uint32_t need) {
    uint32_t minimum = need == 3u ? 0x10000u : (need == 2u ? 0x800u : 0x80u);
    return code >= minimum && code <= 0x10FFFFu && !(code >= 0xD800u && code <= 0xDFFFu);
}

static uint32_t sequence_length(const model_span *name, uint32_t place) {
    uint32_t lead = name->text[place];
    uint32_t need = lead_need(lead);
    uint32_t code = lead & (0x7Fu >> (need + 1u));
    if (need == 0u || place + need >= name->bytes) return 0;
    for (uint32_t step = 1; step <= need; step++) {
        unsigned char next = name->text[place + step];
        if (next < 0x80u || next > 0xBFu) return 0;
        code = (code << 6) | (next & 0x3Fu);
    }
    return code_ok(code, need) ? need + 1u : 0u;
}

bool model_name_ok(const model_span *name) {
    uint32_t place = 0;
    if (name->bytes == 0 || name->bytes > PEOPLE_NAME_MAX) return false;
    if (name->text[0] == ' ' || name->text[name->bytes - 1u] == ' ') return false;
    while (place < name->bytes) {
        unsigned char lead = name->text[place];
        uint32_t length = 1;
        if (lead < 0x20u || lead == 0x7Fu) return false;
        if (lead >= 0x80u) length = sequence_length(name, place);
        if (length == 0) return false;
        place += length;
    }
    return true;
}

bool model_email_ok(const model_span *email) {
    uint32_t signs = 0;
    if (email->bytes < 3u || email->bytes > PEOPLE_EMAIL_MAX) return false;
    for (uint32_t place = 0; place < email->bytes; place++) {
        if (email->text[place] <= 0x20u || email->text[place] > 0x7Eu) return false;
        if (email->text[place] == '@') signs++;
    }
    return signs == 1u && email->text[0] != '@' && email->text[email->bytes - 1u] != '@';
}

bool model_exists(const venue_people_people *people, uint32_t person) {
    uint32_t last = people->n_people < PEOPLE_CAP ? people->n_people : PEOPLE_CAP;
    return person >= 1u && person <= last;
}

bool model_active(const venue_people_people *people, uint32_t person) {
    return model_exists(people, person) && people->person[person - 1u].active != 0;
}

static model_span span_of(const char *field, uint32_t capacity) {
    model_span span = {0};
    while (span.bytes < capacity && field[span.bytes] != 0) span.bytes++;
    memcpy(span.text, field, span.bytes);
    return span;
}

model_span model_email_of(const venue_people_people *people, uint32_t person) {
    model_span none = {0};
    return model_exists(people, person) ? span_of(people->person[person - 1u].email, PEOPLE_EMAIL_MAX) : none;
}

model_span model_name_of(const venue_people_people *people, uint32_t person) {
    model_span none = {0};
    return model_exists(people, person) ? span_of(people->person[person - 1u].name, PEOPLE_NAME_MAX) : none;
}

bool model_same(const model_span *left, const model_span *right) {
    return left->bytes == right->bytes && memcmp(left->text, right->text, left->bytes) == 0;
}

static bool same_email(const model_span *left, const model_span *right) {
    if (left->bytes != right->bytes) return false;
    for (uint32_t place = 0; place < left->bytes; place++) {
        if (lower(left->text[place]) != lower(right->text[place])) return false;
    }
    return true;
}

uint32_t model_holder(const venue_people_people *people, const model_span *email, uint32_t except) {
    if (email->bytes == 0 || email->bytes > PEOPLE_EMAIL_MAX) return 0;
    for (uint32_t person = 1; model_exists(people, person); person++) {
        model_span held = model_email_of(people, person);
        if (person != except && model_active(people, person) && same_email(&held, email)) return person;
    }
    return 0;
}

void model_clear(model_output *output) {
    memset(output, 0, sizeof *output);
}

unsigned char *people_model_push(model_output *output, uint16_t kind, const void *fixed, uint32_t fixed_bytes) {
    model_record *record;
    if (output->count >= MODEL_RECORDS) return NULL;
    record = &output->record[output->count++];
    record->kind = kind;
    record->length = fixed_bytes;
    memcpy(record->bytes, fixed, fixed_bytes);
    return record->bytes;
}

void model_append(model_output *output, const model_span *text) {
    model_record *record = &output->record[output->count - 1u];
    if (record->length + text->bytes > MODEL_RECORD_BYTES) return;
    memcpy(record->bytes + record->length, text->text, text->bytes);
    record->length += text->bytes;
}
