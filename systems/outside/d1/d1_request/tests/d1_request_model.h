#ifndef SYSTEMS_OUTSIDE_D1_D1_REQUEST_TESTS_D1_REQUEST_MODEL_H
#define SYSTEMS_OUTSIDE_D1_D1_REQUEST_TESTS_D1_REQUEST_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/outside/d1/d1_request/tests/d1_request_bench.h"

enum { MODEL_BODY_ROOM = 40960 };

typedef struct model_request {
    char body[MODEL_BODY_ROOM];
    size_t len;
    size_t params;
    bool broken;
} model_request;

bool d1_request_model_build(const outside_venue_venue *venue, const outcall_go *outgoing, model_request *out);
void model_change_arg(const outside_venue_outbound *outbound, uint8_t rounds, d1_arg_change *out);
void model_param_raw(model_request *out, const char *text);
void model_param_string(model_request *out, core_str_t text);
void model_param_text(model_request *out, core_str_t text);
void model_param_id(model_request *out, const uint8_t identity[D1_ID_BYTES]);
bool model_key_text(int64_t millis, char out[D1_REQUEST_KEY_TEXT_BYTES]);
size_t d1_request_model_uuid(const uint8_t identity[D1_ID_BYTES], char out[D1_REQUEST_UUID_TEXT_BYTES]);
bool d1_request_model_push(model_request *out, const outside_venue_outbound *outbound);

#endif
