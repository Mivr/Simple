#ifndef SYSTEMS_OUTSIDE_D1_D1_REQUEST_D1_REQUEST_H
#define SYSTEMS_OUTSIDE_D1_D1_REQUEST_D1_REQUEST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/shared/outside_venue/outside_venue.h"

enum {
    D1_REQUEST_SERVICE = 1,
    D1_REQUEST_MISSING_PAGE = 128,
    D1_REQUEST_KEY_TEXT_BYTES = 23,
    D1_REQUEST_UUID_TEXT_BYTES = 36,
    D1_REQUEST_TOKEN_RAW_BYTES = 18,
    D1_REQUEST_TOKEN_TEXT_BYTES = 24,
    D1_REQUEST_ARRIVAL_MAX = 1799,
    D1_REQUEST_SCRATCH_BYTES = 40960
};

typedef struct d1_request_scratch {
    _Alignas(16) unsigned char bytes[D1_REQUEST_SCRATCH_BYTES];
} d1_request_scratch;

extern const ev_module d1_request_module;

bool d1_request_change_arg(const outside_venue_outbound *change, uint8_t rounds, d1_arg_change *arg);
uint64_t d1_request_notes_hash(core_str_t notes);
size_t d1_request_key_text(int64_t millis, char out[D1_REQUEST_KEY_TEXT_BYTES]);
size_t d1_request_normalized_email(core_str_t email, char *out, size_t cap);

#endif
