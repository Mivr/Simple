#ifndef SYSTEMS_VENUE_PEOPLE_PEOPLE_TESTS_PEOPLE_MODEL_H
#define SYSTEMS_VENUE_PEOPLE_PEOPLE_TESTS_PEOPLE_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/people/people/tests/people_bench.h"

enum { MODEL_RECORDS = 72, MODEL_RECORD_BYTES = 200, MODEL_TEXT = 130 };

typedef struct model_record {
    uint16_t kind;
    uint32_t length;
    unsigned char bytes[MODEL_RECORD_BYTES];
} model_record;

typedef struct model_output {
    model_record record[MODEL_RECORDS];
    uint32_t count;
} model_output;

typedef struct model_span {
    uint32_t bytes;
    unsigned char text[MODEL_TEXT];
} model_span;

typedef struct model_case {
    const venue_people_people *people;
    const people_seed *seed;
    call_request call;
    model_span first;
    model_span second;
    uint32_t person;
    uint8_t name_given;
    uint8_t email_given;
} model_case;

bool model_name_ok(const model_span *name);
bool model_email_ok(const model_span *email);
uint32_t model_holder(const venue_people_people *people, const model_span *email, uint32_t except);
bool model_active(const venue_people_people *people, uint32_t person);
bool model_exists(const venue_people_people *people, uint32_t person);
model_span model_email_of(const venue_people_people *people, uint32_t person);
model_span model_name_of(const venue_people_people *people, uint32_t person);
bool model_same(const model_span *left, const model_span *right);

void model_clear(model_output *output);
unsigned char *people_model_push(model_output *output, uint16_t kind, const void *fixed, uint32_t fixed_bytes);
void model_append(model_output *output, const model_span *text);

void people_model_add(const model_case *input, model_output *output);
void model_update(const model_case *input, model_output *output);
void model_remove(const model_case *input, model_output *output);
void model_ask(const model_case *input, uint64_t conn, model_output *output);
void model_resend(const model_case *input, uint32_t from, model_output *output);
void model_added(const model_case *input, model_output *output);
void model_email_set(const model_case *input, model_output *output);

#endif
