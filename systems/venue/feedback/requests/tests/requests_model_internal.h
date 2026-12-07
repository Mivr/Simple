#ifndef SYSTEMS_VENUE_FEEDBACK_REQUESTS_TESTS_REQUESTS_MODEL_INTERNAL_H
#define SYSTEMS_VENUE_FEEDBACK_REQUESTS_TESTS_REQUESTS_MODEL_INTERNAL_H

#include "systems/venue/feedback/requests/tests/requests_model.h"

typedef struct model_problem {
    uint8_t reason;
    uint8_t field;
} model_problem;

typedef struct model_ask {
    const model_state *model;
    const call_request *call;
    const unsigned char *tail;
    uint32_t tail_bytes;
    int64_t seconds;
    uint8_t command;
    uint32_t duplicate_of;
} model_ask;

int64_t requests_model_seconds(int64_t time_us);
uint32_t model_known(uint32_t count, uint32_t limit);
const model_request *model_find(const model_state *model, uint32_t request);
model_request *model_find_mutable(model_state *model, uint32_t request);
bool model_fits(uint64_t used, uint64_t freed, uint64_t added, uint64_t capacity);
bool requests_model_text_ok(const unsigned char *bytes, uint32_t count, bool breaks_allowed);
bool model_is_open(uint8_t status);

void model_emit_refusal(model_output *output, const model_ask *ask, uint32_t subject, const model_problem *problem);
void model_emit_answer(model_output *output, const model_ask *ask, uint32_t request);
model_record *model_begin(model_output *output, uint16_t kind, const void *fixed, uint32_t fixed_bytes);
void requests_model_append(model_record *record, const void *bytes, uint32_t count);

model_problem model_open_problem(const model_ask *ask, const feedback_open *event);
model_problem model_edit_problem(const model_ask *ask, const feedback_edit *event);
model_problem model_status_problem(const model_ask *ask, const feedback_set_status *event);
model_problem model_comment_problem(const model_ask *ask, const feedback_comment *event);

#endif
