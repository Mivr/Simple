#ifndef TOOLS_PARITY_CASES_SYNC_SYCASE_H
#define TOOLS_PARITY_CASES_SYNC_SYCASE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    SYCASE_TEXT_BYTES = 262144,
    SYCASE_TRANSCRIPT_BYTES = 4194304,
    SYCASE_EXCHANGE_BYTES = 8388608,
    SYCASE_DUMP_BYTES = 8388608,
    SYCASE_BUNDLE_BYTES = 16777216
};

typedef struct sycase_def {
    const char *name;
    const unsigned char *text;
    const size_t *length;
    uint32_t services;
} sycase_def;

typedef struct sycase_block {
    core_str_t transcript;
    core_str_t dump;
} sycase_block;

extern const sycase_def sycase_cases[];
extern const size_t sycase_case_count;

const sycase_def *sycase_case_named(const char *name);
core_str_t sycase_text(const sycase_def *def);
core_str_t sycase_venue(void);
bool sycase_body(void *context, core_str_t path, core_buf_t *into);

void sycase_put_exchanges(core_buf_t *dump, core_str_t exchanges);
bool sycase_bundle_put(core_buf_t *out, const sycase_block *block);
bool sycase_bundle_split(core_str_t bundle, sycase_block *block);

#endif
