#ifndef TOOLS_CONVERT_FRONT_TESTS_FRONT_MODEL_H
#define TOOLS_CONVERT_FRONT_TESTS_FRONT_MODEL_H

#include <stdbool.h>
#include <stdint.h>

enum { MODEL_EVENTS = 64, MODEL_PAYLOAD_BYTES = 176, MODEL_PAYLOAD_IN = 72 };

typedef struct model_event {
    uint16_t kind;
    uint32_t bytes;
    bool timed;
    int64_t when;
    unsigned char payload[MODEL_PAYLOAD_BYTES];
} model_event;

void convert_front_model_reset(void);
void model_preset_pool(uint32_t pool);
const char *model_field(void);
void model_call(uint32_t corr);
void model_feed(uint16_t type, uint8_t version, uint32_t corr, const unsigned char *payload);
void model_finish(void);
bool model_faulty(void);
uint32_t convert_front_model_count(void);
const model_event *model_event_at(uint32_t index);

#endif
