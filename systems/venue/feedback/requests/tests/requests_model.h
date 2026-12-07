#ifndef SYSTEMS_VENUE_FEEDBACK_REQUESTS_TESTS_REQUESTS_MODEL_H
#define SYSTEMS_VENUE_FEEDBACK_REQUESTS_TESTS_REQUESTS_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/feedback/requests/requests.h"

enum { MODEL_MAX = 24, MODEL_TEXT = 4400, MODEL_RECORDS = 3, MODEL_RECORD_BYTES = 4400 };

typedef struct model_request {
    int64_t created;
    int64_t changed;
    int64_t edited;
    int64_t commented;
    uint32_t author;
    uint32_t changed_by;
    uint32_t duplicate_of;
    uint32_t title_len;
    uint32_t body_len;
    uint16_t n_comments;
    uint8_t kind;
    uint8_t status;
    uint8_t prev_status;
    uint8_t missing;
    char title[FEEDBACK_TITLE_MAX];
    char body[FEEDBACK_BODY_MAX];
} model_request;

typedef struct model_comment {
    int64_t created;
    uint32_t request;
    uint32_t author;
    uint32_t len;
    uint8_t missing;
    char text[FEEDBACK_COMMENT_MAX];
} model_comment;

typedef struct model_change {
    int64_t time;
    uint32_t request;
    uint32_t person;
    uint32_t duplicate_of;
    uint8_t status;
    uint8_t from;
    uint8_t edits;
    uint8_t note_len;
    char note[FEEDBACK_NOTE_MAX];
} model_change;

typedef struct model_state {
    uint32_t base_requests;
    uint32_t base_comments;
    uint32_t base_changes;
    uint32_t n_requests;
    uint32_t n_comments;
    uint32_t n_changes;
    uint64_t body_used;
    uint64_t comment_used;
    uint32_t n_rejected;
    uint32_t n_unapplied;
    uint32_t n_zero;
    uint32_t zero_id[MODEL_MAX];
    model_request zero[MODEL_MAX];
    model_request request[MODEL_MAX];
    model_comment comment[MODEL_MAX];
    model_change change[MODEL_MAX];
} model_state;

typedef struct model_record {
    uint16_t kind;
    uint32_t length;
    unsigned char bytes[MODEL_RECORD_BYTES];
} model_record;

typedef struct model_output {
    uint32_t count;
    model_record record[MODEL_RECORDS];
} model_output;

typedef struct model_input {
    uint16_t kind;
    const void *fixed;
    uint32_t fixed_bytes;
    const unsigned char *tail;
    uint32_t tail_bytes;
    int64_t time_us;
} model_input;

void requests_model_reset(model_state *model, const uint32_t counts[3], const uint64_t pools[2]);
void requests_model_fold(model_state *model, const model_input *input);
void requests_model_run(const model_state *model, const model_input *input, model_output *output);
bool requests_model_matches(const model_state *model, const requests_book *book);

#endif
