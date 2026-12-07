#ifndef TOOLS_PARITY_CASES_PEOPLE_PEOPLE_BUNDLE_H
#define TOOLS_PARITY_CASES_PEOPLE_PEOPLE_BUNDLE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

typedef struct people_block {
    core_str_t transcript;
    core_str_t dump;
} people_block;

void people_bundle_put(core_buf_t *out, core_str_t case_id, const people_block *block);
bool people_bundle_find(core_str_t bundle, core_str_t case_id, people_block *block);
size_t people_line_difference(core_str_t left, core_str_t right);
core_str_t people_line_of(core_str_t text, size_t number);

#endif
