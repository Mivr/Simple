#ifndef LIB_FMT_CREDFILE_SRC_CREDFILE_INTERNAL_H
#define LIB_FMT_CREDFILE_SRC_CREDFILE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/credfile/credfile.h"

typedef enum credfile_why {
    CREDFILE_WHY_CARRIAGE_RETURN = 0,
    CREDFILE_WHY_NOT_KEY_VALUE,
    CREDFILE_WHY_TOO_MANY,
    CREDFILE_WHY_EMPTY,
    CREDFILE_WHY_TOO_LONG,
    CREDFILE_WHY_NUL,
    CREDFILE_WHY_TWICE,
    CREDFILE_WHY_HOSTS_MORE,
    CREDFILE_WHY_HOST_EMPTY,
    CREDFILE_WHY_HOST_BAD,
    CREDFILE_WHY_HOST_TWICE,
    CREDFILE_WHY_UNBOUND,
    CREDFILE_WHY_TAKES_TWICE,
    CREDFILE_WHY_PASSES_TWICE,
    CREDFILE_WHY_COUNT
} credfile_why;

typedef struct credfile_place {
    uint64_t number;
    core_str_t key;
} credfile_place;

enum { CREDFILE_NONE = CREDFILE_KEYS };

void credfile_refuse(core_buf_t *why, const credfile_place *place, credfile_why reason);
core_str_t credfile_key(const credfile *file, const credfile_entry *entry);
core_str_t credfile_entry_value(const credfile *file, const credfile_entry *entry);
size_t credfile_find(const credfile *file, core_str_t key);
bool credfile_names_hosts(core_str_t key);
bool credfile_hosts_ok(core_str_t value, credfile_why *reason);
bool credfile_split_hosts(core_str_t value, credfile_hosts *hosts);
bool credfile_names_passage(core_str_t key);
bool credfile_passage_fits(const credfile *file, size_t index, credfile_why *reason);
bool credfile_bindings_ok(credfile *file, core_buf_t *why);

#endif
