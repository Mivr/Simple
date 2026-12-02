#ifndef LIB_DRV_SECRETS_SRC_SECRETS_INTERNAL_H
#define LIB_DRV_SECRETS_SRC_SECRETS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/drv/secrets/secrets.h"

void secrets_wipe(void *memory, size_t bytes);
bool secrets_view_ok(core_str_t view);
bool secrets_same_host(core_str_t asked, core_str_t bound);
core_str_t secrets_none(void);

#endif
