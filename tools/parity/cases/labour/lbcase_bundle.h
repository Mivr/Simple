#ifndef TOOLS_PARITY_CASES_LABOUR_LBCASE_BUNDLE_H
#define TOOLS_PARITY_CASES_LABOUR_LBCASE_BUNDLE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { LBCASE_DELTA_LINES = 16384, LBCASE_DELTA_WINDOW = 256 };

typedef struct lbcase_block {
    core_str_t transcript;
    core_str_t dump;
} lbcase_block;

bool lbcase_delta_make(core_str_t base, core_str_t dump, core_buf_t *out);
bool lbcase_delta_apply(core_str_t base, core_str_t delta, core_buf_t *out);
bool lbcase_bundle_put(core_buf_t *out, core_str_t case_id, const lbcase_block *block, core_str_t base);
typedef struct lbcase_lookup {
    core_str_t bundle;
    core_str_t base;
    core_buf_t *room;
} lbcase_lookup;

bool lbcase_bundle_find(const lbcase_lookup *lookup, core_str_t case_id, lbcase_block *block);
bool lbcase_bundle_transcript(core_str_t bundle, core_str_t case_id, core_str_t *transcript);
size_t lbcase_line_difference(core_str_t left, core_str_t right);
core_str_t lbcase_line_of(core_str_t text, size_t number);

#endif
