#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/caller/tests/caller_model.h"

static unsigned char lowered(unsigned char value) {
    return value >= 'A' && value <= 'Z' ? (unsigned char)(value - 'A' + 'a') : value;
}

static bool same_email(const caller_model_pair *pair, const unsigned char *email, uint32_t length) {
    if (pair->length != length) return false;
    for (uint32_t place = 0; place < length; place++) {
        if (lowered(pair->bytes[place]) != lowered(email[place])) return false;
    }
    return true;
}

static int position_of(const caller_model *model, uint32_t person, const unsigned char *email, uint32_t length) {
    int by_email = -1;
    for (uint32_t index = 0; index < model->count; index++) {
        if (model->pairs[index].person == person) return (int)index;
        if (by_email < 0 && same_email(&model->pairs[index], email, length)) by_email = (int)index;
    }
    return by_email;
}

static bool admitted(uint32_t person, uint32_t declared, uint32_t available) {
    return person != 0u && declared >= 1u && declared <= CALLER_ENTRY_EMAIL_MAX && declared <= available;
}

static void rebuild(caller_model *model, int position, const caller_model_pair *fresh) {
    static caller_model next;
    memset(&next, 0, sizeof next);
    next.full = model->full;
    next.ignored = model->ignored;
    for (uint32_t index = 0; index < model->count; index++) {
        const caller_model_pair *old = &model->pairs[index];
        if ((int)index == position) next.pairs[next.count++] = *fresh;
        else if (old->person != fresh->person && !same_email(old, fresh->bytes, fresh->length)) {
            next.pairs[next.count++] = *old;
        }
    }
    if (position < 0) next.pairs[next.count++] = *fresh;
    *model = next;
}

void caller_model_known(caller_model *model, const caller_model_fact *fact) {
    caller_model_pair fresh;
    int position;
    uint32_t declared = fact->declared;
    if (!admitted(fact->person, declared, fact->available)) {
        model->ignored++;
        return;
    }
    memset(&fresh, 0, sizeof fresh);
    fresh.person = fact->person;
    fresh.length = declared;
    memcpy(fresh.bytes, fact->email, declared);
    position = position_of(model, fact->person, fresh.bytes, declared);
    if (position < 0 && model->count >= CALLER_EMAILS_CAP) {
        model->full++;
        return;
    }
    rebuild(model, position, &fresh);
}

void caller_model_known_plain(caller_model *model, uint32_t person, const unsigned char *email, uint32_t bytes) {
    caller_model_fact fact = {.person = person, .declared = bytes, .available = bytes, .email = email};
    caller_model_known(model, &fact);
}

void caller_model_gone(caller_model *model, uint32_t person) {
    uint32_t kept = 0;
    for (uint32_t index = 0; index < model->count; index++) {
        if (model->pairs[index].person == person) continue;
        model->pairs[kept++] = model->pairs[index];
    }
    for (uint32_t index = kept; index < model->count; index++) memset(&model->pairs[index], 0, sizeof model->pairs[0]);
    model->count = kept;
}

void caller_model_start(caller_model *model) {
    memset(model, 0, sizeof *model);
}

void caller_model_image(const caller_model *model, caller_emails *image) {
    memset(image, 0, sizeof *image);
    image->count = model->count;
    image->full = model->full;
    image->ignored = model->ignored;
    for (uint32_t index = 0; index < model->count; index++) {
        image->entries[index].person = model->pairs[index].person;
        image->entries[index].email_bytes = (uint16_t)model->pairs[index].length;
        memcpy(image->entries[index].email, model->pairs[index].bytes, model->pairs[index].length);
    }
}

bool caller_model_matches(const caller_model *model, const caller_emails *state) {
    static caller_emails image;
    caller_model_image(model, &image);
    return state != NULL && memcmp(state, &image, sizeof image) == 0;
}

uint32_t caller_model_find(const caller_model *model, const unsigned char *email, uint32_t length) {
    if (length == 0u) return 0;
    for (uint32_t index = 0; index < model->count; index++) {
        if (same_email(&model->pairs[index], email, length)) return model->pairs[index].person;
    }
    return 0;
}
