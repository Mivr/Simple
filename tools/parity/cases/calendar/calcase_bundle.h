#ifndef TOOLS_PARITY_CASES_CALCASE_CALCASE_BUNDLE_H
#define TOOLS_PARITY_CASES_CALCASE_CALCASE_BUNDLE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

typedef struct calcase_block {
    core_str_t transcript;
    core_str_t dump;
} calcase_block;

void calcase_bundle_put(core_buf_t *out, core_str_t case_id, const calcase_block *block);
bool calcase_bundle_find(core_str_t bundle, core_str_t case_id, calcase_block *block);
size_t calcase_line_difference(core_str_t left, core_str_t right);
core_str_t calcase_line_of(core_str_t text, size_t number);

#endif
