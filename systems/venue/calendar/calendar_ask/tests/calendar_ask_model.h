#ifndef SYSTEMS_VENUE_CALENDAR_CALENDAR_ASK_TESTS_CALENDAR_ASK_MODEL_H
#define SYSTEMS_VENUE_CALENDAR_CALENDAR_ASK_TESTS_CALENDAR_ASK_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { MODEL_JSON_CAP = 2048, MODEL_TEXT_CAP = 256, MODEL_SELECTORS = 9, MODEL_BRAND_NAMES = 8, MODEL_SERIES_NAMES = 8 };

enum { MODEL_ABSENT = 0, MODEL_GOOD, MODEL_WRONG, MODEL_TEXT };

enum { MODEL_UPCOMING = 0, MODEL_FIND = 1, MODEL_SERIES = 2 };

typedef struct model_pick {
    const char *json;
    const char *text;
    int64_t number;
    uint8_t shape;
    uint8_t reserved[7];
} model_pick;

typedef struct model_call {
    uint16_t tool;
    bool unknown;
    bool unknown_first;
    const model_pick *limit;
    const model_pick *brand;
    const model_pick *date;
    const model_pick *from;
    const model_pick *until;
    const model_pick *series;
    const model_pick *offset;
} model_call;

typedef struct model_expect {
    uint32_t bytes;
    unsigned char payload[CALENDAR_ANSWERED_BYTES + MODEL_TEXT_CAP];
} model_expect;

extern const char *const model_brand_names[MODEL_BRAND_NAMES];
extern const char *const model_series_names[MODEL_SERIES_NAMES];

void calendar_ask_model_choose(model_call *call, uint16_t tool, const uint8_t selectors[MODEL_SELECTORS]);
uint32_t calendar_ask_model_json(const model_call *call, char *json, size_t capacity);
void calendar_ask_model_expect_of(const model_call *call, const call_request *prefix, const venue_calendar_calendar *calendar,
                     model_expect *want);
bool calendar_ask_model_uuid(const char *text, uint8_t identity[16]);

#endif
