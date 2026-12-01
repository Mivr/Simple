#include "systems/club/staff/labourtool/labourtool.h"

static bool labourtool_bind(void *ctx, const club_env_t *env) {
    (void)ctx;
    (void)env;
    return false;
}

const club_toolset_t labourtool_toolset = {
    .name = "labour",
    .tools = NULL,
    .n_tools = 0,
    .ctx_bytes = sizeof(labourtool_ctx_t),
    .bind = labourtool_bind,
};
