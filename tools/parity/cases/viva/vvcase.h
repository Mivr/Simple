#ifndef TOOLS_PARITY_CASES_VIVA_VVCASE_H
#define TOOLS_PARITY_CASES_VIVA_VVCASE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    VVCASE_TEXT_BYTES = 262144,
    VVCASE_TRANSCRIPT_BYTES = 4194304,
    VVCASE_EXCHANGE_BYTES = 8388608,
    VVCASE_DUMP_BYTES = 8388608,
    VVCASE_BUNDLE_BYTES = 16777216
};

typedef struct vvcase_def {
    const char *name;
    const unsigned char *text;
    const size_t *length;
    uint32_t services;
} vvcase_def;

typedef struct vvcase_block {
    core_str_t transcript;
    core_str_t dump;
} vvcase_block;

extern const vvcase_def vvcase_cases[];
extern const size_t vvcase_case_count;
extern const vvcase_def vvcase_idle_day;
extern const vvcase_def vvcase_idle_ticks;
extern const vvcase_def vvcase_idle_quarter;
extern const vvcase_def vvcase_crash_cases[];
extern const size_t vvcase_crash_count;

const vvcase_def *vvcase_case_named(const char *name);
const vvcase_def *vvcase_crash_named(const char *name);
core_str_t vvcase_text(const vvcase_def *def);
core_str_t vvcase_venue(void);
bool vvcase_body(void *context, core_str_t path, core_buf_t *into);

void vvcase_put_exchanges(core_buf_t *dump, core_str_t exchanges);
bool vvcase_bundle_put(core_buf_t *out, const vvcase_block *block);
bool vvcase_bundle_split(core_str_t bundle, vvcase_block *block);

#endif
