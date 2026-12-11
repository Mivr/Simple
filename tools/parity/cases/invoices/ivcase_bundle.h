#ifndef TOOLS_PARITY_CASES_INVOICES_IVCASE_BUNDLE_H
#define TOOLS_PARITY_CASES_INVOICES_IVCASE_BUNDLE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { IVCASE_DELTA_LINES = 16384, IVCASE_DELTA_WINDOW = 256 };

typedef struct ivcase_block {
    core_str_t transcript;
    core_str_t dump;
} ivcase_block;

bool ivcase_delta_make(core_str_t base, core_str_t dump, core_buf_t *out);
bool ivcase_delta_apply(core_str_t base, core_str_t delta, core_buf_t *out);
bool ivcase_bundle_put(core_buf_t *out, core_str_t case_id, const ivcase_block *block, core_str_t base);
typedef struct ivcase_lookup {
    core_str_t bundle;
    core_str_t base;
    core_buf_t *room;
} ivcase_lookup;

bool ivcase_bundle_find(const ivcase_lookup *lookup, core_str_t case_id, ivcase_block *block);
bool ivcase_bundle_transcript(core_str_t bundle, core_str_t case_id, core_str_t *transcript);
size_t ivcase_line_difference(core_str_t left, core_str_t right);
core_str_t ivcase_line_of(core_str_t text, size_t number);

#endif
