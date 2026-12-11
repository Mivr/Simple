#ifndef TOOLS_PARITY_CASES_D1_D1CASE_H
#define TOOLS_PARITY_CASES_D1_D1CASE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    D1CASE_TEXT_BYTES = 262144,
    D1CASE_TRANSCRIPT_BYTES = 4194304,
    D1CASE_EXCHANGE_BYTES = 8388608,
    D1CASE_DUMP_BYTES = 8388608,
    D1CASE_BUNDLE_BYTES = 16777216
};

typedef struct d1case_def {
    const char *name;
    const unsigned char *text;
    const size_t *length;
    uint32_t services;
} d1case_def;

typedef struct d1case_block {
    core_str_t transcript;
    core_str_t dump;
} d1case_block;

extern const d1case_def d1case_cases[];
extern const size_t d1case_case_count;
extern const d1case_def d1case_idle_day;
extern const d1case_def d1case_idle_ticks;
extern const d1case_def d1case_idle_quarter;
extern const d1case_def d1case_crash_cases[];
extern const size_t d1case_crash_count;

const d1case_def *d1case_case_named(const char *name);
const d1case_def *d1case_crash_named(const char *name);
core_str_t d1case_text(const d1case_def *def);
core_str_t d1case_venue(void);
bool d1case_body(void *context, core_str_t path, core_buf_t *into);

void d1case_put_exchanges(core_buf_t *dump, core_str_t exchanges);
bool d1case_bundle_put(core_buf_t *out, const d1case_block *block);
bool d1case_bundle_split(core_str_t bundle, d1case_block *block);

#endif
