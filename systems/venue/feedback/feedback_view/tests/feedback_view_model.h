#ifndef SYSTEMS_VENUE_FEEDBACK_FEEDBACK_VIEW_TESTS_FEEDBACK_VIEW_MODEL_H
#define SYSTEMS_VENUE_FEEDBACK_FEEDBACK_VIEW_TESTS_FEEDBACK_VIEW_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/feedback/requests/requests.h"
#include "systems/venue/shared/venue_people/venue_people.h"

enum { MODEL_CAP = 40000, MODEL_PAGE = 20, MODEL_RECENT = 604800, MODEL_BUDGET = 24000, MODEL_RESERVE = 200 };

typedef struct model_text {
    char bytes[MODEL_CAP];
    size_t length;
    bool is_error;
    bool overflow;
} model_text;

typedef struct model_case {
    const feedback_answered *answered;
    const unsigned char *tail;
    uint32_t tail_bytes;
    const requests_book *book;
    const venue_people_people *people;
    int64_t now;
    bool time_known;
} model_case;

typedef struct model_ids {
    uint32_t request[FEEDBACK_CAP];
    size_t count;
} model_ids;

void feedback_view_model_put(model_text *out, const char *bytes, size_t length);
void model_put_text(model_text *out, const char *text);
void feedback_view_model_put_number(model_text *out, uint64_t value);
void model_put_counted(model_text *out, uint64_t count, const char *one, const char *many);
void model_put_id(model_text *out, uint32_t request);
void feedback_view_model_put_date(model_text *out, int64_t utc);
void feedback_view_model_put_time(model_text *out, int64_t utc);
void model_put_name(const model_case *current, model_text *out, uint32_t person);
size_t model_name_bytes(const model_case *current, uint32_t person);
const char *model_status_name(uint8_t kind, uint8_t status);
void model_put_status(model_text *out, const requests_entry *entry);
const requests_entry *feedback_view_model_find(const model_case *current, uint32_t request);
bool model_title_whole(const requests_entry *entry);
bool model_body_whole(const requests_book *book, const requests_entry *entry);
void model_put_line(const model_case *current, model_text *out, uint32_t request);
void model_put_indented(model_text *out, const char *bytes, size_t length);
size_t model_indented_bytes(const char *bytes, size_t length);

uint32_t model_comment_total(const model_case *current, uint32_t request);
void model_get(const model_case *current, model_text *out);
void model_collect(const model_case *current, model_ids *ids);
const char *model_filter_name(uint8_t word);
void model_list(const model_case *current, model_text *out);

void model_reply(const model_case *current, model_text *out);
bool feedback_view_model_matches(const model_text *wanted, const unsigned char *bytes, size_t length, bool is_error);

#endif
