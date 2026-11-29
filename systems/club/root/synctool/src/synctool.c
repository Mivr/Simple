#include "systems/club/root/synctool/synctool.h"

static bool bind(void *ctx, const club_env_t *env) {
    (void)ctx;
    (void)env;
    return false;
}

const club_toolset_t synctool_toolset = {"synctool", NULL, 0, sizeof(synctool_ctx_t), bind};

bool synctool_use_adapters(void *ctx, const club_adapter_t *const *adapters, size_t n) {
    (void)ctx;
    (void)adapters;
    (void)n;
    return false;
}
