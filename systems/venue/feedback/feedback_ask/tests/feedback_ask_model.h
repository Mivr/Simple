#ifndef SYSTEMS_VENUE_FEEDBACK_FEEDBACK_ASK_TESTS_FEEDBACK_ASK_MODEL_H
#define SYSTEMS_VENUE_FEEDBACK_FEEDBACK_ASK_TESTS_FEEDBACK_ASK_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/feedback/requests/requests.h"

enum { MODEL_JSON_CAP = 12288, MODEL_TEXT_CAP = 512, MODEL_SELECTORS = 14, MODEL_VALUE_CAP = 4200 };

enum { MODEL_ABSENT = 0, MODEL_GOOD, MODEL_WRONG, MODEL_BAD, MODEL_BAD_LINE, MODEL_EMPTY, MODEL_LONG };

enum { MODEL_DONE = 0, MODEL_FAILED = 1 };

typedef struct model_pick {
    const char *json;
    const char *value;
    int64_t integer;
    uint32_t number;
    uint8_t shape;
    uint8_t extra;
    uint8_t reserved[2];
} model_pick;

typedef struct model_bounds {
    const char *name;
    int64_t low;
    int64_t high;
    int64_t fallback;
} model_bounds;

typedef struct model_call {
    uint16_t tool;
    uint32_t person;
    const char *unknown;
    const char *unknown_shown;
    const model_pick *title;
    const model_pick *body;
    const model_pick *text;
    const model_pick *note;
    const model_pick *request;
    const model_pick *duplicate;
    const model_pick *word;
    const model_pick *kind;
    const model_pick *mine;
    const model_pick *offset;
    const model_pick *from;
    uint32_t long_bytes;
} model_call;

typedef struct model_expect {
    uint32_t bytes;
    uint16_t kind;
    uint16_t spare;
    unsigned char payload[FEEDBACK_EDIT_BYTES + MODEL_VALUE_CAP + MODEL_TEXT_CAP];
} model_expect;

typedef struct model_verdict {
    char text[MODEL_TEXT_CAP];
    bool failed;
    uint8_t reserved[7];
} model_verdict;

typedef struct model_text_rule {
    const char *name;
    const char *bad;
    uint32_t high;
    bool required;
    bool nonempty;
    bool lines;
    uint8_t reserved;
} model_text_rule;

typedef struct model_value {
    char bytes[MODEL_VALUE_CAP];
    size_t length;
    uint32_t long_bytes;
    bool given;
    uint8_t reserved[3];
} model_value;

void feedback_ask_model_choose(model_call *call, uint16_t tool, const uint8_t selectors[MODEL_SELECTORS]);
uint32_t feedback_ask_model_json(const model_call *call, char *json, size_t capacity);
void feedback_ask_model_expect_of(const model_call *call, const call_request *prefix, const requests_book *book,
                     model_expect *want);

void feedback_ask_model_fail(model_verdict *verdict, const char *text);
void feedback_ask_model_text(model_verdict *verdict, const model_pick *pick, const model_text_rule *rule, model_value *value);
uint32_t feedback_ask_model_id(model_verdict *verdict, const model_pick *pick, const char *name, const requests_book *book);
bool feedback_ask_model_exists(const requests_book *book, uint32_t request);
size_t feedback_ask_model_matches(const requests_book *book, uint32_t author, uint16_t statuses, uint8_t kind);
size_t model_comments(const requests_book *book, uint32_t request);
int64_t model_range(model_verdict *verdict, const model_pick *pick, const model_bounds *bounds);

#endif
