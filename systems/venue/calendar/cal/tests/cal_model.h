#ifndef SYSTEMS_VENUE_CALENDAR_CAL_TESTS_CAL_MODEL_H
#define SYSTEMS_VENUE_CALENDAR_CAL_TESTS_CAL_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { MODEL_FACTS = 8, MODEL_BYTES = 160 };

typedef struct model_fact {
    uint16_t kind;
    uint32_t length;
    unsigned char bytes[MODEL_BYTES];
} model_fact;

typedef struct model_result {
    model_fact facts[MODEL_FACTS];
    uint32_t count;
} model_result;

typedef struct model_input {
    uint16_t kind;
    const unsigned char *fixed;
    uint32_t fixed_bytes;
    const unsigned char *tail;
    uint32_t tail_bytes;
} model_input;

void model_decide(const venue_calendar_calendar *state, const model_input *input, model_result *result);
bool cal_model_text_ok(const unsigned char *bytes, size_t count);

#endif
