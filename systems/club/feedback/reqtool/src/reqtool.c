#include "systems/club/feedback/reqtool/reqtool.h"

static bool reqtool_bind(void *ctx, const club_env_t *env) {
    (void)ctx;
    (void)env;
    return false;
}

const club_toolset_t reqtool_toolset = {
    .name = "reqtool",
    .tools = NULL,
    .n_tools = 0,
    .ctx_bytes = sizeof(reqtool_ctx_t),
    .bind = reqtool_bind,
};
