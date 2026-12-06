#ifndef LIB_FMT_CREDFILE_CREDFILE_H
#define LIB_FMT_CREDFILE_CREDFILE_H

#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    CREDFILE_BYTES = 16384,
    CREDFILE_KEYS = 48,
    CREDFILE_KEY_MAX = 64,
    CREDFILE_VALUE_MAX = 4096,
    CREDFILE_HOSTS = 4,
    CREDFILE_HOST_MAX = 253
};

typedef enum credfile_rc { CREDFILE_OK = 0, CREDFILE_E_ARG, CREDFILE_E_TOO_LARGE, CREDFILE_E_INVALID } credfile_rc;

typedef enum credfile_kind { CREDFILE_SECRET = 0, CREDFILE_HOST_LINE = 1, CREDFILE_PASSAGE = 2 } credfile_kind;

typedef struct credfile_entry {
    uint16_t key_at;
    uint16_t value_at;
    uint16_t value_len;
    uint16_t line;
    uint8_t key_len;
    uint8_t kind;
    uint8_t reserved[2];
} credfile_entry;

typedef struct credfile {
    const char *bytes;
    uint32_t count;
    uint32_t reserved;
    credfile_entry entry[CREDFILE_KEYS];
} credfile;

typedef struct credfile_hosts {
    uint32_t count;
    core_str_t host[CREDFILE_HOSTS];
} credfile_hosts;

credfile_rc credfile_parse(credfile *file, core_str_t bytes, core_buf_t *why);
core_str_t credfile_value(const credfile *file, core_str_t name);
credfile_hosts credfile_hosts_of(const credfile *file, core_str_t name);
credfile_hosts credfile_passage_at(const credfile *file, uint32_t position);
void credfile_forget(credfile *file);
void credfile_put_unreadable(core_buf_t *why);
void credfile_put_too_large(core_buf_t *why);

#endif
