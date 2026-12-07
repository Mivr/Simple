#ifndef TOOLS_PARITY_CASES_RESERVATIONS_RVCASE_BUNDLE_H
#define TOOLS_PARITY_CASES_RESERVATIONS_RVCASE_BUNDLE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { RVCASE_DELTA_LINES = 16384, RVCASE_DELTA_WINDOW = 256 };

typedef struct rvcase_block {
    core_str_t transcript;
    core_str_t dump;
} rvcase_block;

bool rvcase_delta_make(core_str_t base, core_str_t dump, core_buf_t *out);
bool rvcase_delta_apply(core_str_t base, core_str_t delta, core_buf_t *out);
bool rvcase_bundle_put(core_buf_t *out, core_str_t case_id, const rvcase_block *block, core_str_t base);
typedef struct rvcase_lookup {
    core_str_t bundle;
    core_str_t base;
    core_buf_t *room;
} rvcase_lookup;

bool rvcase_bundle_find(const rvcase_lookup *lookup, core_str_t case_id, rvcase_block *block);
bool rvcase_bundle_transcript(core_str_t bundle, core_str_t case_id, core_str_t *transcript);
size_t rvcase_line_difference(core_str_t left, core_str_t right);
core_str_t rvcase_line_of(core_str_t text, size_t number);

#endif
