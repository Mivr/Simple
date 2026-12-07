#ifndef TOOLS_PARITY_CASES_POS_PSCASE_BUNDLE_H
#define TOOLS_PARITY_CASES_POS_PSCASE_BUNDLE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { PSCASE_DELTA_LINES = 16384, PSCASE_DELTA_WINDOW = 256 };

typedef struct pscase_block {
    core_str_t transcript;
    core_str_t dump;
} pscase_block;

bool pscase_delta_make(core_str_t base, core_str_t dump, core_buf_t *out);
bool pscase_delta_apply(core_str_t base, core_str_t delta, core_buf_t *out);
bool pscase_bundle_put(core_buf_t *out, core_str_t case_id, const pscase_block *block, core_str_t base);
typedef struct pscase_lookup {
    core_str_t bundle;
    core_str_t base;
    core_buf_t *room;
} pscase_lookup;

bool pscase_bundle_find(const pscase_lookup *lookup, core_str_t case_id, pscase_block *block);
bool pscase_bundle_transcript(core_str_t bundle, core_str_t case_id, core_str_t *transcript);
size_t pscase_line_difference(core_str_t left, core_str_t right);
core_str_t pscase_line_of(core_str_t text, size_t number);

#endif
