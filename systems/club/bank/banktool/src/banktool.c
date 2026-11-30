#include <string.h>

#include "systems/club/bank/banktool/banktool.h"

static bool banktool_bind(void *ctx, const club_env_t *env) {
    banktool_ctx_t *bound = ctx;
    if (bound == NULL || env == NULL) return false;
    memset(bound, 0, sizeof *bound);
    bound->env = *env;
    return true;
}

const club_toolset_t banktool_toolset = {
    .name = "bank",
    .tools = NULL,
    .n_tools = 0,
    .ctx_bytes = sizeof(banktool_ctx_t),
    .bind = banktool_bind,
};
