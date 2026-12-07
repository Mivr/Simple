#ifndef TOOLS_PARITY_CASES_NOTIFICATIONS_NTCASE_BUNDLE_H
#define TOOLS_PARITY_CASES_NOTIFICATIONS_NTCASE_BUNDLE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { NTCASE_DELTA_LINES = 16384, NTCASE_DELTA_WINDOW = 256 };

typedef struct ntcase_block {
    core_str_t transcript;
    core_str_t dump;
} ntcase_block;

bool ntcase_delta_make(core_str_t base, core_str_t dump, core_buf_t *out);
bool ntcase_delta_apply(core_str_t base, core_str_t delta, core_buf_t *out);
bool ntcase_bundle_put(core_buf_t *out, core_str_t case_id, const ntcase_block *block, core_str_t base);
typedef struct ntcase_lookup {
    core_str_t bundle;
    core_str_t base;
    core_buf_t *room;
} ntcase_lookup;

bool ntcase_bundle_find(const ntcase_lookup *lookup, core_str_t case_id, ntcase_block *block);
bool ntcase_bundle_transcript(core_str_t bundle, core_str_t case_id, core_str_t *transcript);
size_t ntcase_line_difference(core_str_t left, core_str_t right);
core_str_t ntcase_line_of(core_str_t text, size_t number);

#endif
