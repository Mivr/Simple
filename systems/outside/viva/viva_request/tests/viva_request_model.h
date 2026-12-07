#ifndef SYSTEMS_OUTSIDE_VIVA_VIVA_REQUEST_TESTS_VIVA_REQUEST_MODEL_H
#define SYSTEMS_OUTSIDE_VIVA_VIVA_REQUEST_TESTS_VIVA_REQUEST_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/outside/viva/viva_parse/viva_parse.h"

enum { MODEL_TEXT_BYTES = 512, MODEL_LOCAL_BYTES = 19, MODEL_ZONED_BYTES = 25 };

typedef struct model_request {
    const char *method;
    const char *host;
    const char *type;
    char path[MODEL_TEXT_BYTES];
    char auth[MODEL_TEXT_BYTES];
    char body[MODEL_TEXT_BYTES];
    bool to_blob;
    bool captures;
    uint8_t reserved[6];
} model_request;

typedef struct model_window {
    int64_t from_utc;
    int64_t to_utc;
} model_window;

bool model_build(const viva_parse_config *config, const outcall_go *outgoing, model_request *expected);
bool model_local(int64_t utc, char out[MODEL_LOCAL_BYTES + 1]);
bool model_zoned(int64_t utc, char out[MODEL_ZONED_BYTES + 1]);
void model_basic(const char *user, const char *password, char out[MODEL_TEXT_BYTES]);

#endif
