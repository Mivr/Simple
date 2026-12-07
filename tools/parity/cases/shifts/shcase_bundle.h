#ifndef TOOLS_PARITY_CASES_SHIFTS_SHCASE_BUNDLE_H
#define TOOLS_PARITY_CASES_SHIFTS_SHCASE_BUNDLE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { SHCASE_DELTA_LINES = 16384, SHCASE_DELTA_WINDOW = 256 };

typedef struct shcase_block {
    core_str_t transcript;
    core_str_t dump;
} shcase_block;

bool shcase_delta_make(core_str_t base, core_str_t dump, core_buf_t *out);
bool shcase_delta_apply(core_str_t base, core_str_t delta, core_buf_t *out);
bool shcase_bundle_put(core_buf_t *out, core_str_t case_id, const shcase_block *block, core_str_t base);
typedef struct shcase_lookup {
    core_str_t bundle;
    core_str_t base;
    core_buf_t *room;
} shcase_lookup;

bool shcase_bundle_find(const shcase_lookup *lookup, core_str_t case_id, shcase_block *block);
bool shcase_bundle_transcript(core_str_t bundle, core_str_t case_id, core_str_t *transcript);
size_t shcase_line_difference(core_str_t left, core_str_t right);
core_str_t shcase_line_of(core_str_t text, size_t number);

#endif
