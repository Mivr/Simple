#ifndef LIB_DRV_SECRETS_SRC_SECRETS_INTERNAL_H
#define LIB_DRV_SECRETS_SRC_SECRETS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/secrets/secrets.h"

void secrets_wipe(void *memory, size_t bytes);
bool secrets_view_ok(core_str_t view);
bool secrets_same_host(core_str_t asked, core_str_t bound);
core_str_t secrets_none(void);
core_str_t secrets_taken_at(const secrets *store, core_str_t host, uint32_t position);
core_str_t secrets_giver(const secrets *store, core_str_t host);

#endif
