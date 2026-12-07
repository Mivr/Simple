#ifndef TOOLS_PARITY_CASES_BANK_BKCASE_BUNDLE_H
#define TOOLS_PARITY_CASES_BANK_BKCASE_BUNDLE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { BKCASE_DELTA_LINES = 16384, BKCASE_DELTA_WINDOW = 256 };

typedef struct bkcase_block {
    core_str_t transcript;
    core_str_t dump;
} bkcase_block;

bool bkcase_delta_make(core_str_t base, core_str_t dump, core_buf_t *out);
bool bkcase_delta_apply(core_str_t base, core_str_t delta, core_buf_t *out);
bool bkcase_bundle_put(core_buf_t *out, core_str_t case_id, const bkcase_block *block, core_str_t base);
typedef struct bkcase_lookup {
    core_str_t bundle;
    core_str_t base;
    core_buf_t *room;
} bkcase_lookup;

bool bkcase_bundle_find(const bkcase_lookup *lookup, core_str_t case_id, bkcase_block *block);
bool bkcase_bundle_transcript(core_str_t bundle, core_str_t case_id, core_str_t *transcript);
size_t bkcase_line_difference(core_str_t left, core_str_t right);
core_str_t bkcase_line_of(core_str_t text, size_t number);

#endif
