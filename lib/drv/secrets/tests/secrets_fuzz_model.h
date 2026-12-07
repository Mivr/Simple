#ifndef LIB_DRV_SECRETS_TESTS_SECRETS_FUZZ_MODEL_H
#define LIB_DRV_SECRETS_TESTS_SECRETS_FUZZ_MODEL_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"
#include "lib/drv/secrets/secrets.h"

enum { MODEL_SUFFIX_BYTES = 6 };

typedef struct model_line {
    core_str_t key;
    core_str_t value;
} model_line;

typedef struct model_file {
    model_line lines[CREDFILE_KEYS];
    size_t count;
} model_file;

typedef struct model_slot {
    char name[SECRETS_NAME_MAX];
    char host[CREDFILE_HOST_MAX];
    char value[SECRETS_VALUE_MAX];
    size_t name_len;
    size_t host_len;
    size_t value_len;
    bool used;
} model_slot;

void secrets_fuzz_require(bool holds);
const model_file *model_view(void);
void secrets_model_clear(void);
void model_parse(core_str_t bytes);
bool model_is_host_line(core_str_t key);
core_str_t model_for_host(core_str_t name, core_str_t host);
core_str_t secrets_model_local(core_str_t name);
secrets_rc secrets_model_take(core_str_t name, core_str_t host, core_str_t value);
core_str_t model_taken(core_str_t name, core_str_t host);
core_str_t model_for_host_at(core_str_t host, size_t position);
bool model_is_passage(core_str_t key);
core_str_t model_taken_for(core_str_t name, core_str_t host);
void model_check_passages(void);

#endif
