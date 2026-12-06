#ifndef LIB_DRV_SECRETS_SECRETS_H
#define LIB_DRV_SECRETS_SECRETS_H

#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/fmt/credfile/credfile.h"

typedef struct secrets_store secrets;

typedef enum secrets_rc { SECRETS_OK = 0, SECRETS_E_ARG, SECRETS_E_FILE, SECRETS_E_FULL, SECRETS_E_TOO_LONG } secrets_rc;

enum { SECRETS_KEYS = 48, SECRETS_NAME_MAX = 64, SECRETS_VALUE_MAX = 4096, SECRETS_TAKEN = 8, SECRETS_HOSTS = 4 };

secrets_rc secrets_load(secrets *store, ports_kfs_t dir, core_str_t file, core_buf_t *why);
core_str_t secrets_local(const secrets *store, core_str_t name);
core_str_t secrets_for_host(const secrets *store, core_str_t name, core_str_t host);
secrets_rc secrets_take(secrets *store, core_str_t name, core_str_t host, core_str_t value);
core_str_t secrets_taken(const secrets *store, core_str_t name, core_str_t host);
core_str_t secrets_for_host_at(const secrets *store, core_str_t host, uint16_t position);
core_str_t secrets_taken_for_host(const secrets *store, core_str_t name, core_str_t host);
void secrets_forget(secrets *store);

typedef struct secrets_slot {
    uint16_t name_len;
    uint16_t host_len;
    uint16_t value_len;
    uint16_t used;
    char name[SECRETS_NAME_MAX];
    char host[CREDFILE_HOST_MAX];
    char value[SECRETS_VALUE_MAX];
} secrets_slot;

struct secrets_store {
    char bytes[CREDFILE_BYTES];
    credfile index;
    secrets_slot slots[SECRETS_TAKEN];
};

_Static_assert(SECRETS_KEYS == CREDFILE_KEYS, "the store holds every key of a file");
_Static_assert(SECRETS_NAME_MAX == CREDFILE_KEY_MAX, "a secret's name is a key of the file");
_Static_assert(SECRETS_VALUE_MAX == CREDFILE_VALUE_MAX, "a secret's value is a value of the file");
_Static_assert(SECRETS_HOSTS == CREDFILE_HOSTS, "a secret has the hosts of its host line");
_Static_assert(SECRETS_VALUE_MAX <= UINT16_MAX && CREDFILE_HOST_MAX <= UINT16_MAX, "slot lengths fit 16 bits");

#endif
