#ifndef SYSTEMS_OUTSIDE_SYNC_SYNC_VIEW_TESTS_SYNC_VIEW_MODEL_H
#define SYSTEMS_OUTSIDE_SYNC_SYNC_VIEW_TESTS_SYNC_VIEW_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/outside/sync/sync_view/tests/sync_view_bench.h"

enum { MODEL_CAP = 4096, MODEL_TAIL_CAP = 300 };

typedef struct model_case {
    sync_answered answered;
    unsigned char tail[MODEL_TAIL_CAP];
    uint32_t tail_bytes;
    bool agree;
} model_case;

typedef struct model {
    char text[MODEL_CAP];
    size_t used;
    bool is_error;
} model;

void sync_view_model_put(model *out, const char *bytes, size_t length);
void sync_view_model_put_text(model *out, const char *text);
void sync_view_model_put_number(model *out, uint64_t value);
void sync_view_model_put_time(model *out, int64_t utc);
void sync_view_model_reply(model *out, const model_case *current);

#endif
