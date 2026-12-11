#ifndef TOOLS_PARITY_CASES_BOOKS_BOCASE_BUNDLE_H
#define TOOLS_PARITY_CASES_BOOKS_BOCASE_BUNDLE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { BOCASE_DELTA_LINES = 16384, BOCASE_DELTA_WINDOW = 256 };

typedef struct bocase_block {
    core_str_t transcript;
    core_str_t dump;
} bocase_block;

bool bocase_delta_make(core_str_t base, core_str_t dump, core_buf_t *out);
bool bocase_delta_apply(core_str_t base, core_str_t delta, core_buf_t *out);
bool bocase_bundle_put(core_buf_t *out, core_str_t case_id, const bocase_block *block, core_str_t base);
typedef struct bocase_lookup {
    core_str_t bundle;
    core_str_t base;
    core_buf_t *room;
} bocase_lookup;

bool bocase_bundle_find(const bocase_lookup *lookup, core_str_t case_id, bocase_block *block);
bool bocase_bundle_transcript(core_str_t bundle, core_str_t case_id, core_str_t *transcript);
size_t bocase_line_difference(core_str_t left, core_str_t right);
core_str_t bocase_line_of(core_str_t text, size_t number);

#endif
