#ifndef TOOLS_PARITY_CASES_FEEDBACK_FBCASE_BUNDLE_H
#define TOOLS_PARITY_CASES_FEEDBACK_FBCASE_BUNDLE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { FBCASE_DELTA_LINES = 16384, FBCASE_DELTA_WINDOW = 256 };

typedef struct fbcase_block {
    core_str_t transcript;
    core_str_t dump;
} fbcase_block;

bool fbcase_delta_make(core_str_t base, core_str_t dump, core_buf_t *out);
bool fbcase_delta_apply(core_str_t base, core_str_t delta, core_buf_t *out);
bool fbcase_bundle_put(core_buf_t *out, core_str_t case_id, const fbcase_block *block, core_str_t base);
typedef struct fbcase_lookup {
    core_str_t bundle;
    core_str_t base;
    core_buf_t *room;
} fbcase_lookup;

bool fbcase_bundle_find(const fbcase_lookup *lookup, core_str_t case_id, fbcase_block *block);
bool fbcase_bundle_transcript(core_str_t bundle, core_str_t case_id, core_str_t *transcript);
size_t fbcase_line_difference(core_str_t left, core_str_t right);
core_str_t fbcase_line_of(core_str_t text, size_t number);

#endif
