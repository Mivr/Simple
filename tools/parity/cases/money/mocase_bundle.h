#ifndef TOOLS_PARITY_CASES_MONEY_MOCASE_BUNDLE_H
#define TOOLS_PARITY_CASES_MONEY_MOCASE_BUNDLE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { MOCASE_DELTA_LINES = 16384, MOCASE_DELTA_WINDOW = 256 };

typedef struct mocase_block {
    core_str_t transcript;
    core_str_t dump;
} mocase_block;

bool mocase_delta_make(core_str_t base, core_str_t dump, core_buf_t *out);
bool mocase_delta_apply(core_str_t base, core_str_t delta, core_buf_t *out);
bool mocase_bundle_put(core_buf_t *out, core_str_t case_id, const mocase_block *block, core_str_t base);
typedef struct mocase_lookup {
    core_str_t bundle;
    core_str_t base;
    core_buf_t *room;
} mocase_lookup;

bool mocase_bundle_find(const mocase_lookup *lookup, core_str_t case_id, mocase_block *block);
bool mocase_bundle_transcript(core_str_t bundle, core_str_t case_id, core_str_t *transcript);
size_t mocase_line_difference(core_str_t left, core_str_t right);
core_str_t mocase_line_of(core_str_t text, size_t number);

#endif
