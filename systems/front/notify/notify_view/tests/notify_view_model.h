#ifndef SYSTEMS_FRONT_NOTIFY_NOTIFY_VIEW_TESTS_NOTIFY_VIEW_MODEL_H
#define SYSTEMS_FRONT_NOTIFY_NOTIFY_VIEW_TESTS_NOTIFY_VIEW_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/front/notify/alerts/alerts.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/front/shared/front_people/front_people.h"

enum { MODEL_TOOL_LIST = 0, MODEL_TOOLS = 2, MODEL_CAP = 60000, MODEL_BUDGET = 24000, MODEL_RESERVE = 128, MODEL_OFFSET = 7200 };

typedef struct model_text {
    char bytes[MODEL_CAP];
    size_t length;
    bool is_error;
    bool overflow;
} model_text;

typedef struct model_case {
    const notify_answered *answered;
    const unsigned char *tail;
    uint32_t tail_bytes;
    const alerts_list *list;
    const front_people_people *people;
} model_case;

void notify_view_model_put(model_text *out, const char *bytes, size_t length);
void notify_view_model_put_text(model_text *out, const char *text);
void notify_view_model_put_number(model_text *out, uint64_t value);
void notify_view_model_put_counted(model_text *out, uint64_t count, const char *one, const char *many);
void notify_view_model_put_date(model_text *out, int64_t day);
void notify_view_model_put_time(model_text *out, int64_t utc);
void notify_view_model_put_cents(model_text *out, int64_t cents);
void notify_view_model_put_person(const model_case *current, model_text *out, uint32_t person);

const alerts_record *notify_view_model_record(const model_case *current, uint32_t notification);
void model_put_subject(model_text *out, const alerts_record *record);
void notify_view_model_put_line(const model_case *current, model_text *out, uint32_t notification);
void model_put_open_left(const model_case *current, model_text *out);

void notify_view_model_list(const model_case *current, model_text *out);
void notify_view_model_reply(const model_case *current, model_text *out);
bool notify_view_model_matches(const model_text *wanted, const unsigned char *bytes, size_t length, bool is_error);

#endif
