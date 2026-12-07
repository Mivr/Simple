#ifndef TOOLS_PARITY_CASES_MONTHEND_MECASE_BUNDLE_H
#define TOOLS_PARITY_CASES_MONTHEND_MECASE_BUNDLE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { MECASE_DELTA_LINES = 16384, MECASE_DELTA_WINDOW = 256 };

typedef struct mecase_block {
    core_str_t transcript;
    core_str_t dump;
} mecase_block;

bool mecase_delta_make(core_str_t base, core_str_t dump, core_buf_t *out);
bool mecase_delta_apply(core_str_t base, core_str_t delta, core_buf_t *out);
bool mecase_bundle_put(core_buf_t *out, core_str_t case_id, const mecase_block *block, core_str_t base);
typedef struct mecase_lookup {
    core_str_t bundle;
    core_str_t base;
    core_buf_t *room;
} mecase_lookup;

bool mecase_bundle_find(const mecase_lookup *lookup, core_str_t case_id, mecase_block *block);
bool mecase_bundle_transcript(core_str_t bundle, core_str_t case_id, core_str_t *transcript);
size_t mecase_line_difference(core_str_t left, core_str_t right);
core_str_t mecase_line_of(core_str_t text, size_t number);

#endif
