#ifndef LIB_MOD_CALLER_TESTS_CALLER_MODEL_H
#define LIB_MOD_CALLER_TESTS_CALLER_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/caller/caller.h"

typedef struct caller_model_pair {
    uint32_t person;
    uint32_t length;
    unsigned char bytes[CALLER_ENTRY_EMAIL_MAX];
} caller_model_pair;

typedef struct caller_model {
    caller_model_pair pairs[CALLER_EMAILS_CAP];
    uint32_t count;
    uint32_t full;
    uint32_t ignored;
} caller_model;

typedef struct caller_model_fact {
    uint32_t person;
    uint32_t declared;
    uint32_t available;
    const unsigned char *email;
} caller_model_fact;

void caller_model_known(caller_model *model, const caller_model_fact *fact);
void caller_model_known_plain(caller_model *model, uint32_t person, const unsigned char *email, uint32_t bytes);
void caller_model_gone(caller_model *model, uint32_t person);
void caller_model_start(caller_model *model);
void caller_model_image(const caller_model *model, caller_emails *image);
bool caller_model_matches(const caller_model *model, const caller_emails *state);
uint32_t caller_model_find(const caller_model *model, const unsigned char *email, uint32_t length);

#endif
