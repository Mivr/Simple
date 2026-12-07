#ifndef SYSTEMS_OUTSIDE_VIVA_VIVA_REQUEST_VIVA_REQUEST_H
#define SYSTEMS_OUTSIDE_VIVA_VIVA_REQUEST_VIVA_REQUEST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/outside/viva/catalog/viva_catalog.h"
#include "systems/outside/viva/viva_parse/viva_parse.h"

enum {
    VIVA_REQUEST_SERVICE = 1,
    VIVA_REQUEST_SEARCH_PAGE_ROWS = 500,
    VIVA_REQUEST_LOCAL_TEXT_BYTES = 19,
    VIVA_REQUEST_OFFSET_TEXT_BYTES = 25,
    VIVA_REQUEST_UTC_OFFSET_S = 7200,
    VIVA_REQUEST_DEFAULT_HISTORY_S = 604800,
    VIVA_REQUEST_START_SECOND_OF_DAY = 43200,
    VIVA_REQUEST_START_WINDOW_S = 1800,
    VIVA_REQUEST_WINDOW_LIMIT_S = 259200,
    VIVA_REQUEST_SCRATCH_BYTES = 4096
};

static const int64_t VIVA_REQUEST_UTC_MAX = 7258032000;

typedef struct viva_request_scratch {
    _Alignas(16) unsigned char bytes[VIVA_REQUEST_SCRATCH_BYTES];
} viva_request_scratch;

extern const ev_module viva_request_module;

size_t viva_request_local_text(int64_t utc, char out[VIVA_REQUEST_LOCAL_TEXT_BYTES]);
size_t viva_request_offset_text(int64_t utc, char out[VIVA_REQUEST_OFFSET_TEXT_BYTES]);
bool viva_request_start_utc(const viva_parse_config *config, int64_t now_utc, int64_t *start_utc);

#endif
