#ifndef SYNCTOOL_H
#define SYNCTOOL_H

#include <stdbool.h>
#include <stddef.h>

#include "systems/club/base/kit/kit.h"

enum { SYNCTOOL_ADAPTERS_MAX = 4 };

typedef struct {
    club_env_t env;
    const club_adapter_t *adapters[SYNCTOOL_ADAPTERS_MAX];
    size_t n_adapters;
    bool bound;
} synctool_ctx_t;

extern const club_toolset_t synctool_toolset;

bool synctool_use_adapters(void *ctx, const club_adapter_t *const *adapters, size_t n);
#endif
