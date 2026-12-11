#ifndef TOOLS_PARITY_CASES_ICASH_ICCASE_H
#define TOOLS_PARITY_CASES_ICASH_ICCASE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    ICCASE_TEXT_BYTES = 262144,
    ICCASE_TRANSCRIPT_BYTES = 4194304,
    ICCASE_EXCHANGE_BYTES = 8388608,
    ICCASE_DUMP_BYTES = 8388608,
    ICCASE_BUNDLE_BYTES = 16777216
};

typedef struct iccase_def {
    const char *name;
    const unsigned char *text;
    const size_t *length;
    uint32_t services;
} iccase_def;

typedef struct iccase_block {
    core_str_t transcript;
    core_str_t dump;
} iccase_block;

extern const iccase_def iccase_cases[];
extern const size_t iccase_case_count;
extern const iccase_def iccase_idle_day;
extern const iccase_def iccase_idle_ticks;
extern const iccase_def iccase_idle_quarter;
extern const iccase_def iccase_convert_prep;
extern const iccase_def iccase_convert_whole;
extern const iccase_def iccase_convert_after;
extern const iccase_def iccase_crash_cases[];
extern const size_t iccase_crash_count;

const iccase_def *iccase_case_named(const char *name);
const iccase_def *iccase_crash_named(const char *name);
core_str_t iccase_text(const iccase_def *def);
core_str_t iccase_venue(void);
bool iccase_body(void *context, core_str_t path, core_buf_t *into);

void iccase_put_exchanges(core_buf_t *dump, core_str_t exchanges);
bool iccase_bundle_put(core_buf_t *out, const iccase_block *block);
bool iccase_bundle_split(core_str_t bundle, iccase_block *block);

#endif
