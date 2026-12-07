#ifndef TOOLS_PARITY_CASES_CASH_CSCASE_BUNDLE_H
#define TOOLS_PARITY_CASES_CASH_CSCASE_BUNDLE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { CSCASE_DELTA_LINES = 16384, CSCASE_DELTA_WINDOW = 256 };

typedef struct cscase_block {
    core_str_t transcript;
    core_str_t dump;
} cscase_block;

bool cscase_delta_make(core_str_t base, core_str_t dump, core_buf_t *out);
bool cscase_delta_apply(core_str_t base, core_str_t delta, core_buf_t *out);
bool cscase_bundle_put(core_buf_t *out, core_str_t case_id, const cscase_block *block, core_str_t base);
typedef struct cscase_lookup {
    core_str_t bundle;
    core_str_t base;
    core_buf_t *room;
} cscase_lookup;

bool cscase_bundle_find(const cscase_lookup *lookup, core_str_t case_id, cscase_block *block);
bool cscase_bundle_transcript(core_str_t bundle, core_str_t case_id, core_str_t *transcript);
size_t cscase_line_difference(core_str_t left, core_str_t right);
core_str_t cscase_line_of(core_str_t text, size_t number);

#endif
